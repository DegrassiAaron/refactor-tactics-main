#include "Content/Materials/RTMaterialShaderCompile.h"

#include "Async/TaskGraphInterfaces.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformProcess.h"
#include "HAL/PlatformTime.h"
#include "Interfaces/ITargetPlatform.h"
#include "Interfaces/ITargetPlatformManagerModule.h"
#include "LocalVertexFactory.h"
#include "MaterialShaderPrecompileMode.h"
#include "MaterialShared.h"
#include "Materials/Material.h"
#include "Misc/CoreMisc.h"
#include "RHIShaderPlatform.h"
#include "RHIStrings.h"
#include "RenderCommandFence.h"
#include "RenderingThread.h"
#include "ShaderCompiler.h"

DEFINE_LOG_CATEGORY_STATIC(LogRTMaterialShaderCompile, Log, All);

namespace
{
	/** Ogni quanto si pompa la coda del gestore di compilazione mentre si aspetta: un sondaggio, non un'attesa a tempo. */
	constexpr float RTCompilePollSeconds = 0.01f;

	/**
	 * Dopo la rinuncia, o a compilazione finita, il rilascio ha comunque bisogno del render thread: gli si da' questo
	 * tempo, indipendente dal tetto della compilazione (che puo' essere gia' scaduto).
	 */
	constexpr double RTReleaseGraceSeconds = 10.0;

	/**
	 * Porta una variabile di console a un valore per la durata dello scope, poi la rimette. Non fa niente se il motore non
	 * l'ha. ⚠️ `Set(..., ECVF_SetByCode)` esplicito: `SetWithCurrentPriority` su una variabile "SetByConstructor" il motore
	 * lo RIFIUTA (e lo scrive nel log) senza cambiare il valore, ed e' proprio il caso di queste. Dopo il ripristino il valore
	 * e' quello di prima, la priorita' resta quella del codice.
	 */
	class FRTScopedConsoleInt
	{
	public:
		FRTScopedConsoleInt(const TCHAR* Name, const int32 Value)
			: Variable(IConsoleManager::Get().FindConsoleVariable(Name))
		{
			if (Variable != nullptr)
			{
				Previous = Variable->GetInt();
				Variable->Set(Value, ECVF_SetByCode);
			}
		}

		~FRTScopedConsoleInt()
		{
			if (Variable != nullptr)
			{
				Variable->Set(Previous, ECVF_SetByCode);
			}
		}

		FRTScopedConsoleInt(const FRTScopedConsoleInt&) = delete;
		FRTScopedConsoleInt& operator=(const FRTScopedConsoleInt&) = delete;

	private:
		IConsoleVariable* Variable = nullptr;
		int32 Previous = 0;
	};

	/**
	 * 🔑 La scadenza del motore sull'attesa che il sondaggio NON controlla.
	 *
	 * Quando un lavoro di shader fallisce (il controllo positivo, un materiale rotto) `ProcessAsyncResults` lo RIEMETTE per
	 * scriverne le informazioni di debug (`HandlePotentialRetry`) e aspetta il risultato dentro la stessa chiamata, con
	 * `BlockOnShaderMapCompletion`: un ciclo con `Sleep(0.01)` che non ha tetto, e dal quale il tetto di `Compile`, controllato
	 * fra una chiamata e l'altra, non puo' scattare. Lo si e' misurato: ogni compilazione lenta del controllo positivo era UNA
	 * chiamata a `ProcessAsyncResults` da 2,4 a 11,6 s, con i sondaggi prima e dopo da 10 ms.
	 *
	 * Non si evita con una variabile: misurato, con `r.DumpShaderDebugInfo=0` l'errore porta ancora il percorso del dump
	 * («Shader debug info dumped to», 40 compilazioni su 40), cioe' la riemissione c'e' ancora; il codice la forza dal
	 * compilatore D3D (`Output.bForceDumpDebugInfo`, `D3DShaderCompiler.cpp`) quando FXC fallisce. Ma quel ciclo ha una
	 * scadenza sua, quella che il motore usa sulle macchine di build per non girare per giorni:
	 * `r.ShaderCompiler.ShadermapCompilationTimeout` (default due ore) e `r.ShaderCompiler.CrashOnHungShaderMaps`. Scaduta,
	 * scrive `Hung shadermap detected` con i lavori ancora in attesa e fa cadere il processo: un esito rumoroso e con il nome
	 * del lavoro, invece del silenzio. Provato: con la scadenza forzata a zero, il controllo positivo cade al primo controllo
	 * del ciclo con «Hung shadermap detected ... NumPendingJobs: 4».
	 *
	 * Vale solo per la durata di `Compile`. Il valore e' `EngineHangDeadlineSeconds` (header): una costante propria, con il
	 * conto del margine e con che cosa succede allo scadere, che NON dipende dal tetto del sondaggio passato dal chiamante.
	 */
	class FRTEngineHangDeadline
	{
	public:
		FRTEngineHangDeadline()
			: Timeout(TEXT("r.ShaderCompiler.ShadermapCompilationTimeout"), FMath::CeilToInt(RTMaterialShaderCompile::EngineHangDeadlineSeconds))
			, Crash(TEXT("r.ShaderCompiler.CrashOnHungShaderMaps"), 1)
		{
		}

	private:
		FRTScopedConsoleInt Timeout;
		FRTScopedConsoleInt Crash;
	};

	/**
	 * Vero se il render thread risponde a un fence entro la scadenza. `FlushRenderingCommands` aspetta senza tetto (il
	 * timeout del render thread e' compilato fuori dall'Editor: `RenderingThread.cpp`, `#if !WITH_EDITOR`), quindi la si
	 * chiama solo dopo che il render thread ha dimostrato di rispondere. `IsFenceComplete` non blocca.
	 */
	bool RTRenderThreadAnswersBefore(const double DeadlineSeconds)
	{
		FRenderCommandFence Fence;
		Fence.BeginFence();
		while (!Fence.IsFenceComplete())
		{
			if (FPlatformTime::Seconds() >= DeadlineSeconds)
			{
				return false;
			}
			// Come l'attesa del motore: i comandi del render thread possono lasciare lavoro al thread di gioco.
			if (!FTaskGraphInterface::Get().IsThreadProcessingTasks(ENamedThreads::GameThread))
			{
				FTaskGraphInterface::Get().ProcessThreadUntilIdle(ENamedThreads::GameThread);
			}
			FPlatformProcess::SleepNoStats(RTCompilePollSeconds);
		}
		return true;
	}

	FString RTReleaseTimeoutMessage()
	{
		return FString::Printf(TEXT("il render thread non ha risposto entro %g secondi mentre si rilasciava la risorsa"), RTReleaseGraceSeconds);
	}

	/** Che cosa aspetta una risorsa che non ha finito: per l'errore della scadenza, che dice cosa stava aspettando. */
	FString RTDescribeWait(const FMaterialResource& Resource)
	{
		if (Resource.IsCachingShaders())
		{
			return TEXT("la traduzione del grafo o la cache dei dati di piattaforma");
		}
		// `GetNumPendingJobs`: in coda per un worker. `GetNumOutstandingJobs`: tutti quelli non ancora finiti, quindi anche quelli
		// ancora in sottomissione (ricerca nella cache dei lavori) o gia' in esecuzione in un worker: «0 in coda» non vuol dire «niente».
		return FString::Printf(TEXT("i lavori di shader nel gestore: %d in coda per un worker, %d non ancora finiti in tutto (in sottomissione, in coda o in esecuzione)"),
			GShaderCompilingManager->GetNumPendingJobs(), GShaderCompilingManager->GetNumOutstandingJobs());
	}

	/** Il target platform di Windows come lo usa il cook di un pacchetto Windows (non l'Editor che ci sta girando). */
	ITargetPlatform* FindRTWindowsTargetPlatform()
	{
		ITargetPlatformManagerModule* Manager = GetTargetPlatformManager();
		return Manager ? Manager->FindTargetPlatform(TEXT("Windows")) : nullptr;
	}

	/**
	 * Il vertex factory che disegna le mesh istanziate su questa piattaforma. ⚠️ Non e' sempre `FInstancedStaticMesh...`:
	 * con la GPU Scene piena (PC, SM5 e SM6) il motore usa `FLocalVertexFactory` in modo istanziato, e la classe
	 * dedicata solo dove manca (`LocalVertexFactory.cpp`, "We use the local vertex factory in instanced mode...").
	 */
	FHashedName InstancedMeshVertexFactoryName(const EShaderPlatform Platform)
	{
		return FHashedName(DoesPlatformUseInstancedStaticMeshVertexFactory(Platform)
			? TEXT("FInstancedStaticMeshVertexFactory")
			: TEXT("FLocalVertexFactory"));
	}
}

TArray<EShaderPlatform> RTMaterialShaderCompile::PlatformsToProve()
{
	TArray<EShaderPlatform> Platforms;

	// 1. Tutti i formati che il target Windows dichiara: sono quelli per cui un pacchetto cuoce.
	if (const ITargetPlatform* Windows = FindRTWindowsTargetPlatform())
	{
		TArray<FName> Formats;
		Windows->GetAllTargetedShaderFormats(Formats);
		for (const FName Format : Formats)
		{
			const EShaderPlatform Platform = ShaderFormatToLegacyShaderPlatform(Format);
			if (Platform != SP_NumPlatforms)
			{
				Platforms.AddUnique(Platform);
			}
		}
	}

	// 2. La piattaforma del processo che gira: quella su cui un'Editor compila i materiali. Sotto `-nullrhi` la dice
	// `FPlatformMisc::GetNullRHIShaderFormat()` (SM6, o SM5 con `-sm5`), non la scheda video: vedi l'header.
	if (GMaxRHIShaderPlatform != SP_NumPlatforms)
	{
		Platforms.AddUnique(GMaxRHIShaderPlatform);
	}
	return Platforms;
}

bool RTMaterialShaderCompile::Compile(UMaterial& Material, EShaderPlatform Platform, TArray<FString>& OutErrors, FReport* OutReport, const double TimeoutSeconds)
{
	OutErrors.Reset();
	FReport Report;
	const double StartTime = FPlatformTime::Seconds();
	const double Deadline = StartTime + TimeoutSeconds;

	const auto Finish = [&](const bool bCompiled)
	{
		Report.Seconds = FPlatformTime::Seconds() - StartTime;
		if (OutReport != nullptr)
		{
			*OutReport = Report;
		}
		return bCompiled;
	};
	const auto Fail = [&](const FString& Message)
	{
		OutErrors.Add(Message);
		return Finish(false);
	};

	if (Platform == SP_NumPlatforms)
	{
		return Fail(TEXT("nessuna piattaforma di shader: il target Windows non ne dichiara"));
	}
	ITargetPlatform* TargetPlatform = FindRTWindowsTargetPlatform();
	if (TargetPlatform == nullptr)
	{
		return Fail(TEXT("il gestore dei target platform non ha il target \"Windows\""));
	}
	if (GShaderCompilingManager == nullptr || GShaderCompilingManager->IsShaderCompilationSkipped())
	{
		return Fail(TEXT("la compilazione degli shader e' spenta in questo processo (-NoShaderCompile?)"));
	}

	// Un'unica riga all'inizio: se un giorno il processo si appende DENTRO una chiamata del motore che il tetto non controlla,
	// il log si ferma qui, senza la riga di riepilogo in fondo, ed e' cosi' che lo si riconosce.
	UE_LOG(LogRTMaterialShaderCompile, Log, TEXT("%s per %s: avvio, tetto %g s"), *Material.GetName(), *LexToString(Platform), TimeoutSeconds);

	// La scadenza del motore sulle attese che questa funzione non puo' controllare (vedi la classe): per tutta la durata.
	const FRTEngineHangDeadline EngineHangDeadline;

	// Una risorsa nostra, come quelle che il cook alloca per il materiale: l'unico modo di leggerne gli errori, perche'
	// quelle del cook (`CachedMaterialResourcesForCooking`) sono protette. Qualita' di default, come il cook quando il
	// materiale non ha un'uscita per qualita'.
	TArray<TRefCountPtr<FMaterialResource>> Owned;
	Owned.Emplace(Material.AllocateResource());
	FMaterialResource& Resource = *Owned[0];
	Resource.SetMaterial(&Material, nullptr, Platform);

	// ⚠️ Si rilascia dopo aver svuotato la coda del render thread: i suoi comandi tengono un puntatore alla risorsa. Vero se
	// il render thread ha risposto entro la grazia. Se non risponde, la risorsa si LASCIA VIVA (una perdita voluta): cancellare
	// cio' che il render thread puo' ancora toccare e' peggio, e `FlushRenderingCommands` aspetterebbe senza tetto.
	const auto Release = [&Owned]() -> bool
	{
		const double ReleaseDeadline = FPlatformTime::Seconds() + RTReleaseGraceSeconds;
		if (!RTRenderThreadAnswersBefore(ReleaseDeadline))
		{
			new TArray<TRefCountPtr<FMaterialResource>>(MoveTemp(Owned));
			return false;
		}
		FlushRenderingCommands();
		FMaterial::DeferredDeleteArray(Owned);
		if (!RTRenderThreadAnswersBefore(ReleaseDeadline))
		{
			return false;
		}
		FlushRenderingCommands();
		return true;
	};

	// `Background` come il cook (`CacheResourceShadersForCooking`): parte la traduzione del grafo e i lavori di shader
	// vanno ai worker. ASINCRONO: `CacheShaders` e' `BeginCacheShaders` + `FinishCacheShaders`, e la seconda meta' aspetta
	// senza tetto la cache dei dati di piattaforma. Qui si comincia soltanto; la seconda meta' la fa `IsCompilationFinished`
	// dentro il sondaggio, come fa il cook (`UMaterial::IsCachedCookedPlatformDataLoaded`), e solo quando e' pronta.
	// `bTranslated` e' falso solo se la TRADUZIONE e' fallita; gli errori del compilatore arrivano dopo.
	bool bTranslated = false;
	Resource.BeginCacheShaders(EMaterialShaderPrecompileMode::Background, TargetPlatform, [&bTranslated](const bool bSuccess) { bTranslated = bSuccess; });

	bool bFinished = false;
	while (true)
	{
		GShaderCompilingManager->ProcessAsyncResults(/*bLimitExecutionTime=*/ false, /*bBlockOnGlobalShaderCompletion=*/ false);
		if (Resource.IsCompilationFinished())
		{
			bFinished = true;
			break;
		}
		if (FPlatformTime::Seconds() >= Deadline)
		{
			break;
		}
		FPlatformProcess::SleepNoStats(RTCompilePollSeconds);
	}
	if (!bFinished)
	{
		// Annulla e rilascia: i lavori ancora in coda escono dal gestore, quelli gia' in mano a un worker finiscono e il loro
		// risultato viene buttato (la mappa non e' piu' in compilazione). Poi risponde falso con un errore leggibile.
		Report.bTimedOut = true;
		const FString Waiting = RTDescribeWait(Resource);
		Resource.CancelCompilation();
		const bool bReleased = Release();
		FString Message = FString::Printf(TEXT("la compilazione non ha finito entro %g secondi (stava aspettando: %s): annullata"), TimeoutSeconds, *Waiting);
		if (!bReleased)
		{
			Message += TEXT("; ") + RTReleaseTimeoutMessage();
		}
		UE_LOG(LogRTMaterialShaderCompile, Display, TEXT("%s per %s: %s"), *Material.GetName(), *LexToString(Platform), *Message);
		return Fail(Message);
	}

	OutErrors = Resource.GetCompileErrors();
	const FMaterialShaderMap* ShaderMap = Resource.GetGameThreadShaderMap();
	Report.bUsedWithInstancedMeshes = Resource.IsUsedWithInstancedStaticMeshes();
	if (ShaderMap != nullptr)
	{
		Report.NumShaders = ShaderMap->GetShaderNum();
		Report.bHasShadersForInstancedMeshVertexFactory = ShaderMap->GetMeshShaderMap(InstancedMeshVertexFactoryName(Platform)) != nullptr;
	}
	// 🔑 "Completa" lo dice il motore (`IsComplete`: ogni shader che la risorsa richiede e' nella mappa), NON i flag
	// `CompiledSuccessfully` e `HasValidGameThreadShaderMap`. Nell'Editor `r.ShaderCompiler.JobCacheDDC` e' acceso di
	// default, e allora il motore non li alza mai dopo una compilazione buona (`ShaderCompiler.cpp`, `if (NumIncomplete
	// Materials == 0 && (IsMaterialMapDDCEnabled() || bRequiredComplete))`): misurato, una mappa completa e senza errori
	// li ha entrambi falsi. Una compilazione fallita non lascia dubbi: errori e nessuna mappa.
	const bool bCompleteMap = ShaderMap != nullptr && Resource.IsGameThreadShaderMapComplete();
	if (!Release())
	{
		OutErrors.Add(RTReleaseTimeoutMessage());
	}

	// Un esito senza errori ne' mappa non e' un esito verde: il test non deve poter confondere "non ha compilato" con "ha compilato".
	if (OutErrors.IsEmpty() && !bCompleteMap)
	{
		OutErrors.Add(bTranslated
			? TEXT("la compilazione e' finita senza errori ma anche senza una mappa di shader completa")
			: TEXT("la traduzione del grafo e' fallita senza un messaggio"));
	}

	const bool bCompiled = bTranslated && bCompleteMap && OutErrors.IsEmpty();
	Finish(bCompiled);
	UE_LOG(LogRTMaterialShaderCompile, Display, TEXT("%s per %s: %s, %u shader (VF delle istanze: %s), %d errori, %.2f s"),
		*Material.GetName(), *LexToString(Platform), bCompiled ? TEXT("compilato") : TEXT("NON compilato"),
		Report.NumShaders, Report.bHasShadersForInstancedMeshVertexFactory ? TEXT("si'") : TEXT("no"), OutErrors.Num(), Report.Seconds);
	return bCompiled;
}
