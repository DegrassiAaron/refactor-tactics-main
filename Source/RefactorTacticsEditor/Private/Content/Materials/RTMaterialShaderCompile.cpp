#include "Content/Materials/RTMaterialShaderCompile.h"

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
#include "RenderingThread.h"
#include "ShaderCompiler.h"

DEFINE_LOG_CATEGORY_STATIC(LogRTMaterialShaderCompile, Log, All);

namespace
{
	/**
	 * Il tetto oltre il quale la compilazione si dichiara non finita: una difesa dal worker di shader appeso, non un
	 * tempo da aspettare. Un materiale a ricetta compila in pochi secondi (misurato, vedi il rapporto del Task 4b).
	 */
	constexpr double RTCompileCeilingSeconds = 300.0;

	/** Ogni quanto si pompa la coda del gestore di compilazione mentre si aspetta: un sondaggio, non un'attesa a tempo. */
	constexpr float RTCompilePollSeconds = 0.01f;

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

bool RTMaterialShaderCompile::Compile(UMaterial& Material, EShaderPlatform Platform, TArray<FString>& OutErrors, FReport* OutReport)
{
	OutErrors.Reset();
	FReport Report;
	const double StartTime = FPlatformTime::Seconds();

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

	// Una risorsa nostra, come quelle che il cook alloca per il materiale: l'unico modo di leggerne gli errori, perche'
	// quelle del cook (`CachedMaterialResourcesForCooking`) sono protette. Qualita' di default, come il cook quando il
	// materiale non ha un'uscita per qualita'.
	TArray<TRefCountPtr<FMaterialResource>> Owned;
	Owned.Emplace(Material.AllocateResource());
	FMaterialResource& Resource = *Owned[0];
	Resource.SetMaterial(&Material, nullptr, Platform);

	// ⚠️ Si rilascia dopo aver svuotato la coda del render thread: i suoi comandi tengono un puntatore alla risorsa.
	const auto Release = [&Owned]()
	{
		FlushRenderingCommands();
		FMaterial::DeferredDeleteArray(Owned);
		FlushRenderingCommands();
	};

	// `Background` come il cook (`CacheResourceShadersForCooking`): parte la traduzione del grafo e i lavori di shader
	// vanno ai worker. Falso solo se la TRADUZIONE e' fallita; gli errori del compilatore arrivano dopo.
	const bool bTranslated = Resource.CacheShaders(EMaterialShaderPrecompileMode::Background, TargetPlatform);

	bool bFinished = false;
	while (true)
	{
		GShaderCompilingManager->ProcessAsyncResults(/*bLimitExecutionTime=*/ false, /*bBlockOnGlobalShaderCompletion=*/ false);
		if (Resource.IsCompilationFinished())
		{
			bFinished = true;
			break;
		}
		if (FPlatformTime::Seconds() - StartTime > RTCompileCeilingSeconds)
		{
			break;
		}
		FPlatformProcess::SleepNoStats(RTCompilePollSeconds);
	}
	if (!bFinished)
	{
		Resource.CancelCompilation();
		Release();
		return Fail(FString::Printf(TEXT("la compilazione non e' finita entro %.0f secondi: annullata"), RTCompileCeilingSeconds));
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
	Release();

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
