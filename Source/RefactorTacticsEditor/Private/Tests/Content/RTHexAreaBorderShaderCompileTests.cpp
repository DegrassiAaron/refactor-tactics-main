// Lo shader di `M_HexAreaBorder` e `M_HexAreaBorderFront` compila davvero (#4192, Ruling 16).
//
// 🔑 **Che cosa chiudono.** `RTHexAreaBorderMaterialTests.cpp` misura l'asset contro la ricetta: il codice del nodo
// `Custom` e' quello giusto, il grafo e' collegato bene. Ma quel codice HLSL non e' mai passato da un compilatore di
// shader: commandlet e suite girano con un RHI nullo, e una prova a schermo dipende da chi sta alla tastiera. Qui le
// mappe di shader si compilano come fa il cook, per OGNI piattaforma che il target Windows del progetto dichiara e per
// quella su cui gira il processo (`RTMaterialShaderCompile::PlatformsToProve`), e si asserisce che non ci siano errori.
// Le due possono coincidere o no: il target del progetto dichiara il solo `PCD3D_SM5` e un processo con RHI vero e'
// anch'esso SM5 (l'insieme ha una voce), mentre sotto `-nullrhi` il processo si dichiara SM6 (due voci). Il test non
// chiede un numero di voci: chiede che l'insieme CONTENGA l'una e l'altra provenienza.
//
// 🔴 **Il controllo positivo e' obbligatorio.** Un test che "compila" e non compila niente e' verde sempre. Il terzo
// test costruisce in memoria la stessa ricetta con una riga di HLSL rotta e asserisce che passi dalla STESSA via dei
// primi due e dia errori, e che un errore nomini l'identificatore sbagliato: e' il compilatore che ha parlato, non un
// puntatore nullo o un caricamento fallito.
//
// ⏱ **E la scadenza.** Una compilazione appesa non e' rossa, e' muta: `Compile` ha sempre un tetto di orologio. Il quarto test,
// `CompileGivesUpAfterItsCap`, esercita il ramo che scade: tetto minuscolo su un codice mai compilato, rinuncia leggibile, e la
// stessa copia che compila subito dopo.
//
// ⚠️ **Che cosa NON provano.** Che il bordo si disegni come voluto a schermo (resta della tavola), e le piattaforme di
// shader che non sono nell'insieme (mobile, Vulkan, Linux, Mac). Il controllo positivo gira su una piattaforma sola.

#include "Misc/AutomationTest.h"

#include "HAL/IConsoleManager.h"
#include "Interfaces/ITargetPlatform.h"
#include "Interfaces/ITargetPlatformManagerModule.h"
#include "Materials/Material.h"
#include "Misc/Guid.h"
#include "RHIShaderPlatform.h"
#include "RHIStrings.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"

#include "Content/Materials/RTHexAreaBorderMaterial.h"
#include "Content/Materials/RTMaterialShaderCompile.h"
#include "Map/Overlay/RTAreaBorderTypes.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	/** L'esito di una compilazione. Nomi distinti per file: il progetto usa unity build. */
	struct FHascOutcome
	{
		/** La compilazione e' partita davvero (la piattaforma c'e'): senza, un "falso" non prova niente. */
		bool bRan = false;
		bool bCompiled = false;
		TArray<FString> Errors;
		RTMaterialShaderCompile::FReport Report;
	};

	/**
	 * 🔑 L'UNICA via di compilazione dei tre test: i due asset e la copia rotta passano da qui, e solo qui. Se il
	 * controllo positivo usasse una via diversa, il suo "rosso" non direbbe niente degli altri due.
	 */
	FHascOutcome HascCompile(FAutomationTestBase& Test, UMaterial& Material, const EShaderPlatform Platform, const TCHAR* Chi)
	{
		FHascOutcome Outcome;
		// Senza piattaforma `Compile` risponde falso con un errore: il controllo positivo sarebbe verde senza compilare.
		if (!Test.TestTrue(*FString::Printf(TEXT("%s: la piattaforma di shader e' valida"), Chi), Platform != SP_NumPlatforms))
		{
			return Outcome;
		}
		Outcome.bRan = true;
		Outcome.bCompiled = RTMaterialShaderCompile::Compile(Material, Platform, Outcome.Errors, &Outcome.Report);
		Test.AddInfo(*FString::Printf(TEXT("%s: piattaforma %s, %s, %u shader, VF delle istanze %s, %.2f s, %d errori"), Chi,
			*LexToString(Platform), Outcome.bCompiled ? TEXT("compilato") : TEXT("NON compilato"), Outcome.Report.NumShaders,
			Outcome.Report.bHasShadersForInstancedMeshVertexFactory ? TEXT("si'") : TEXT("no"), Outcome.Report.Seconds, Outcome.Errors.Num()));
		return Outcome;
	}

	/** L'insieme da provare, con una riga che dice da dove viene ciascuna voce. */
	TArray<EShaderPlatform> HascPlatforms(FAutomationTestBase& Test)
	{
		const TArray<EShaderPlatform> Platforms = RTMaterialShaderCompile::PlatformsToProve();
		FString Names;
		for (const EShaderPlatform Platform : Platforms)
		{
			Names += (Names.IsEmpty() ? TEXT("") : TEXT(", ")) + LexToString(Platform);
		}
		Test.AddInfo(FString::Printf(TEXT("piattaforme da provare: %s (il processo gira su %s)"), *Names, *LexToString(GMaxRHIShaderPlatform)));
		return Platforms;
	}

	/**
	 * I formati di shader che il target Windows dichiara, letti dal target stesso e non da `PlatformsToProve`: e' l'oracolo
	 * contro cui l'insieme si misura. Vuoto se il target non c'e'.
	 */
	TArray<EShaderPlatform> HascDeclaredPlatforms()
	{
		TArray<EShaderPlatform> Declared;
		ITargetPlatformManagerModule* Manager = GetTargetPlatformManager();
		const ITargetPlatform* Windows = Manager ? Manager->FindTargetPlatform(TEXT("Windows")) : nullptr;
		if (Windows == nullptr)
		{
			return Declared;
		}
		TArray<FName> Formats;
		Windows->GetAllTargetedShaderFormats(Formats);
		for (const FName Format : Formats)
		{
			const EShaderPlatform Platform = ShaderFormatToLegacyShaderPlatform(Format);
			if (Platform != SP_NumPlatforms)
			{
				Declared.AddUnique(Platform);
			}
		}
		return Declared;
	}

	/**
	 * 🔴 L'insieme da provare CONTIENE ogni formato che il target Windows dichiara e la piattaforma del processo. Non si chiede
	 * "almeno due": il target del progetto dichiara il solo `PCD3D_SM5` e un processo con RHI vero risulta anch'esso
	 * `PCD3D_SM5`, quindi l'insieme ha UNA voce ed e' giusto cosi'; sotto `-nullrhi` il processo si dichiara `PCD3D_SM6` e le
	 * voci sono due. Che cosa conta e' che nessuna delle due provenienze sparisca: una mutazione che toglie l'una o l'altra
	 * deve dare rosso qui. Ogni voce e' scritta con `AddInfo`, cosi' un rosso (o un verde) dice che cosa si e' provato.
	 */
	void HascCheckSetCoversWhatMustBeProven(FAutomationTestBase& Test, const TArray<EShaderPlatform>& Platforms, const TCHAR* Chi)
	{
		const TArray<EShaderPlatform> Declared = HascDeclaredPlatforms();
		FString DeclaredNames;
		for (const EShaderPlatform Platform : Declared)
		{
			DeclaredNames += (DeclaredNames.IsEmpty() ? TEXT("") : TEXT(", ")) + LexToString(Platform);
		}
		Test.AddInfo(FString::Printf(TEXT("%s: formati dichiarati dal target Windows: %s"), Chi, DeclaredNames.IsEmpty() ? TEXT("nessuno") : *DeclaredNames));
		Test.AddInfo(FString::Printf(TEXT("%s: piattaforma del processo: %s"), Chi, *LexToString(GMaxRHIShaderPlatform)));

		// Senza un formato dichiarato "contiene ogni formato" sarebbe vero per niente.
		Test.TestTrue(*FString::Printf(TEXT("%s: il target Windows dichiara almeno un formato di shader"), Chi), Declared.Num() > 0);
		for (const EShaderPlatform Platform : Declared)
		{
			Test.TestTrue(*FString::Printf(TEXT("%s: l'insieme contiene il formato dichiarato dal target Windows %s"), Chi, *LexToString(Platform)),
				Platforms.Contains(Platform));
		}
		if (Test.TestTrue(*FString::Printf(TEXT("%s: il processo ha una piattaforma di shader"), Chi), GMaxRHIShaderPlatform != SP_NumPlatforms))
		{
			Test.TestTrue(*FString::Printf(TEXT("%s: l'insieme contiene la piattaforma del processo %s"), Chi, *LexToString(GMaxRHIShaderPlatform)),
				Platforms.Contains(GMaxRHIShaderPlatform));
		}
	}

	/**
	 * Carica l'asset e lo compila PER OGNI piattaforma dell'insieme, asserendo zero errori. Vero se almeno una compilazione
	 * e' partita. Ogni messaggio nomina la piattaforma: un rosso dice su quale.
	 */
	bool HascCheckAsset(FAutomationTestBase& Test, const TCHAR* Path, const TCHAR* Chi)
	{
		UMaterial* Material = LoadObject<UMaterial>(nullptr, Path);
		if (!Test.TestNotNull(*FString::Printf(TEXT("%s: l'asset %s esiste (lo scrive RTBuildHexAreaBorderMaterial)"), Chi, Path), Material))
		{
			return false;
		}
		const TArray<EShaderPlatform> Platforms = HascPlatforms(Test);
		HascCheckSetCoversWhatMustBeProven(Test, Platforms, Chi);

		bool bAnyRan = false;
		for (const EShaderPlatform Platform : Platforms)
		{
			const FString Label = FString::Printf(TEXT("%s [%s]"), Chi, *LexToString(Platform));
			const FHascOutcome Outcome = HascCompile(Test, *Material, Platform, *Label);
			if (!Outcome.bRan)
			{
				continue;
			}
			bAnyRan = true;
			// Gli errori del compilatore alla lettera: sono cio' che chi legge deve poter correggere.
			for (const FString& Error : Outcome.Errors)
			{
				Test.AddError(FString::Printf(TEXT("%s: errore del compilatore: %s"), *Label, *Error));
			}
			Test.TestTrue(*FString::Printf(TEXT("%s: la mappa di shader compila"), *Label), Outcome.bCompiled);
			Test.TestEqual(*FString::Printf(TEXT("%s: nessun errore"), *Label), Outcome.Errors.Num(), 0);
			Test.TestTrue(*FString::Printf(TEXT("%s: la mappa ha degli shader"), *Label), Outcome.Report.NumShaders > 0);
			// Senza l'uso ISM i nodi `PerInstanceCustomData` diventano il valore di default e il codice del nodo non vede mai i
			// canali: e' QUESTO asserto a dire che il compilatore ha letto i dati per istanza.
			Test.TestTrue(*FString::Printf(TEXT("%s: la risorsa compilata ha l'uso con le mesh istanziate acceso"), *Label),
				Outcome.Report.bUsedWithInstancedMeshes);
			// Questo NON lo prova: `FLocalVertexFactory` ha gli shader di ogni materiale con l'uso mesh statica, marcato per le
			// istanze o no. Dice soltanto che la mappa ha gli shader del vertex factory che il motore usa per le istanze qui.
			Test.TestTrue(*FString::Printf(TEXT("%s: la mappa ha gli shader del vertex factory che il motore usa per le mesh istanziate su questa piattaforma"), *Label),
				Outcome.Report.bHasShadersForInstancedMeshVertexFactory);
		}
		return bAnyRan;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTHexAreaBorderShaderBehindTest,
	"RefactorTactics.HexAreaBorder.ShaderCompilesBehindVariant",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRTHexAreaBorderShaderBehindTest::RunTest(const FString&)
{
	return HascCheckAsset(*this, RTAreaBorder::MaterialPath, TEXT("M_HexAreaBorder"));
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTHexAreaBorderShaderFrontTest,
	"RefactorTactics.HexAreaBorder.ShaderCompilesFrontVariant",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRTHexAreaBorderShaderFrontTest::RunTest(const FString&)
{
	return HascCheckAsset(*this, RTAreaBorder::FrontMaterialPath, TEXT("M_HexAreaBorderFront"));
}

/**
 * 🔴 **Il controllo positivo: una riga di HLSL rotta DEVE dare errori.** Stessa ricetta, stessi pin, stesso grafo dei
 * due asset, in un pacchetto transient (niente su disco); cambia una sola riga del codice del nodo `Custom`, un
 * identificatore che nessuno dichiara. Se la compilazione non compilasse niente, questo test sarebbe l'unico a
 * accorgersene.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTHexAreaBorderShaderBrokenTest,
	"RefactorTactics.HexAreaBorder.BrokenShaderIsCaughtByTheCompile",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRTHexAreaBorderShaderBrokenTest::RunTest(const FString&)
{
	const FString Anchor = TEXT("return Color;");
	const FString Marker = TEXT("RTUndeclaredOnPurpose");
	const FString GoodCode = RTHexAreaBorderMaterial::CustomCode();
	if (!TestTrue(TEXT("il codice della ricetta ha l'ancora dove si inserisce la riga rotta"), GoodCode.Contains(Anchor, ESearchCase::CaseSensitive)))
	{
		return false;
	}
	const FString BrokenCode = GoodCode.Replace(*Anchor, *FString::Printf(TEXT("Alpha = %s;\n%s"), *Marker, *Anchor), ESearchCase::CaseSensitive);
	if (!TestTrue(TEXT("il codice rotto differisce da quello della ricetta"), BrokenCode != GoodCode))
	{
		return false;
	}

	// 🔑 Tenuto vivo per la durata del test: la compilazione gira fra piu' pompate del gestore di shader.
	TStrongObjectPtr<UMaterial> Broken(NewObject<UMaterial>(GetTransientPackage(), NAME_None, RF_Transient));
	if (!TestTrue(TEXT("la ricetta costruisce il grafo con il codice rotto"), RTHexAreaBorderMaterial::BuildGraph(Broken.Get(), /*bFront=*/ false, BrokenCode)))
	{
		return false;
	}

	// Il motore dichiara il fallimento con un avviso (`LogShaderCompilers`, "Failed to compile Material ... Default Material
	// will be used in game"): e' atteso, e se non arrivasse sarebbe un secondo segnale che la compilazione non e' avvenuta.
	AddExpectedMessagePlain(TEXT("Failed to compile Material"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, /*Occurrences=*/ 0);

	// Il controllo gira su UNA piattaforma, la prima dell'insieme: basta a provare che la via compila e che il compilatore parla.
	const TArray<EShaderPlatform> Platforms = HascPlatforms(*this);
	if (!TestTrue(TEXT("l'insieme delle piattaforme non e' vuoto"), Platforms.Num() > 0))
	{
		return false;
	}
	const FHascOutcome Outcome = HascCompile(*this, *Broken, Platforms[0], TEXT("copia rotta"));
	if (!Outcome.bRan)
	{
		return false;
	}
	for (const FString& Error : Outcome.Errors)
	{
		AddInfo(FString::Printf(TEXT("il compilatore, come previsto: %s"), *Error));
	}
	TestFalse(TEXT("la compilazione della copia rotta risponde falso"), Outcome.bCompiled);
	TestTrue(TEXT("e porta degli errori"), Outcome.Errors.Num() > 0);
	// Il motivo giusto: un errore del compilatore sulla NOSTRA riga, non un puntatore nullo o un caricamento fallito.
	TestTrue(TEXT("e un errore nomina l'identificatore rotto: ha parlato il compilatore, sulla riga che abbiamo rotto"),
		Outcome.Errors.ContainsByPredicate([&Marker](const FString& Error) { return Error.Contains(Marker); }));
	return true;
}

/**
 * 🔴 **Il ramo della scadenza ha il suo test.** Un tetto che non e' mai scattato non e' un tetto: e' una speranza. Qui `Compile`
 * riceve un tetto di un millisecondo su un materiale che nessun lavoro di shader gia' compilato puo' rispondere, e deve
 * rinunciare: falso, UN errore che dice «non ha finito entro N secondi» e che cosa stava aspettando, compilazione annullata
 * e risorsa rilasciata. Poi la stessa copia, con il tetto di default, deve compilare: la rinuncia non lascia stato sporco
 * nel gestore dei lavori.
 *
 * 🔑 **Il "sale".** Una costante diversa a ogni giro nel codice del nodo: la sorgente HLSL preprocessata cambia, quindi la chiave
 * della cache dei lavori (l'intero input del lavoro) non e' mai stata vista e nessuna risposta puo' arrivare dalla cache. Senza,
 * un lavoro gia' compilato risponderebbe subito e la compilazione finirebbe prima del primo controllo del tetto.
 *
 * ⚠️ Un commento col GUID NON basta: misurato, il preprocessore lo toglie prima della chiave e `Compile` ha risposto vero in
 * 0,05 s, dalla cache, col tetto di un millisecondo. La costante sta nell'inizializzatore di `Alpha`, moltiplicata per zero:
 * il valore del materiale non cambia.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTHexAreaBorderShaderGivesUpTest,
	"RefactorTactics.HexAreaBorder.CompileGivesUpAfterItsCap",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRTHexAreaBorderShaderGivesUpTest::RunTest(const FString&)
{
	const TArray<EShaderPlatform> Platforms = HascPlatforms(*this);
	if (!TestTrue(TEXT("l'insieme delle piattaforme non e' vuoto"), Platforms.Num() > 0))
	{
		return false;
	}
	const EShaderPlatform Platform = Platforms[0];

	const FString GoodCode = RTHexAreaBorderMaterial::CustomCode();
	const FString SaltAnchor = TEXT("float Alpha = 0.0;");
	if (!TestTrue(TEXT("il codice della ricetta ha l'ancora dove si inserisce il sale"), GoodCode.Contains(SaltAnchor, ESearchCase::CaseSensitive)))
	{
		return false;
	}
	// Un numero nuovo a ogni giro, per zero: `Alpha` parte da 0 come prima, ma la sorgente HLSL non e' mai stata compilata.
	// Il sale e' scritto fra le informazioni: se un giorno il test e' rosso, si sa con quale sorgente.
	const uint32 Salt = FGuid::NewGuid().A;
	AddInfo(FString::Printf(TEXT("sale di questo giro: %u (\"float Alpha = 0.0 * %u.0;\" al posto di \"%s\")"), Salt, Salt, *SaltAnchor));
	const FString SaltedCode = GoodCode.Replace(*SaltAnchor, *FString::Printf(TEXT("float Alpha = 0.0 * %u.0;"), Salt), ESearchCase::CaseSensitive);
	if (!TestTrue(TEXT("il codice salato differisce da quello della ricetta"), SaltedCode != GoodCode))
	{
		return false;
	}
	// 🔑 Tenuto vivo per la durata del test: la stessa copia si compila due volte.
	TStrongObjectPtr<UMaterial> Material(NewObject<UMaterial>(GetTransientPackage(), NAME_None, RF_Transient));
	if (!TestTrue(TEXT("la ricetta costruisce il grafo con il codice salato"), RTHexAreaBorderMaterial::BuildGraph(Material.Get(), /*bFront=*/ false, SaltedCode)))
	{
		return false;
	}

	// Le due variabili del motore che `Compile` porta con se' mentre compila (la scadenza del motore sull'attesa dei lavori
	// falliti): al ritorno devono avere il valore di prima, qualunque strada abbia preso.
	IConsoleVariable* EngineTimeout = IConsoleManager::Get().FindConsoleVariable(TEXT("r.ShaderCompiler.ShadermapCompilationTimeout"));
	IConsoleVariable* EngineCrash = IConsoleManager::Get().FindConsoleVariable(TEXT("r.ShaderCompiler.CrashOnHungShaderMaps"));
	if (!TestNotNull(TEXT("il motore ha la variabile della scadenza sulle mappe di shader"), EngineTimeout)
		|| !TestNotNull(TEXT("il motore ha la variabile che fa cadere il processo su una mappa appesa"), EngineCrash))
	{
		return false;
	}
	const int32 EngineTimeoutBefore = EngineTimeout->GetInt();
	const int32 EngineCrashBefore = EngineCrash->GetInt();

	// Si guardano le due variabili MENTRE `Compile` gira: il motore avvisa a ogni cambio. Il valore piu' basso e il piu' alto
	// della scadenza che `Compile` ha impostato, e se ha acceso la caduta del processo.
	int32 EngineTimeoutLowestSet = MAX_int32;
	int32 EngineTimeoutHighestSet = MIN_int32;
	bool bEngineCrashWasSwitchedOn = false;
	const FDelegateHandle TimeoutWatch = EngineTimeout->OnChangedDelegate().AddLambda([&EngineTimeoutLowestSet, &EngineTimeoutHighestSet, EngineTimeoutBefore](IConsoleVariable* Variable)
	{
		if (Variable->GetInt() != EngineTimeoutBefore)
		{
			EngineTimeoutLowestSet = FMath::Min(EngineTimeoutLowestSet, Variable->GetInt());
			EngineTimeoutHighestSet = FMath::Max(EngineTimeoutHighestSet, Variable->GetInt());
		}
	});
	const FDelegateHandle CrashWatch = EngineCrash->OnChangedDelegate().AddLambda([&bEngineCrashWasSwitchedOn](IConsoleVariable* Variable)
	{
		bEngineCrashWasSwitchedOn |= Variable->GetInt() == 1;
	});
	// La scadenza che deve vedere, sempre: quella propria dell'helper, non il tetto del chiamante. Un LETTERALE, non la costante
	// di produzione: se `EngineHangDeadlineSeconds` cambia, questo test lo dice (e chi lo cambia deve cambiare anche il conto
	// del suo commento).
	constexpr int32 ExpectedEngineDeadline = 900;

	// 1. Il tetto minuscolo: un millisecondo non basta a nessun lavoro di shader.
	constexpr double TinyCapSeconds = 0.001;
	TArray<FString> GiveUpErrors;
	RTMaterialShaderCompile::FReport GiveUpReport;
	const bool bGaveUpCompiled = RTMaterialShaderCompile::Compile(*Material, Platform, GiveUpErrors, &GiveUpReport, TinyCapSeconds);
	AddInfo(FString::Printf(TEXT("tetto di %g s su %s: %s, %.2f s, %d errori: %s"), TinyCapSeconds, *LexToString(Platform),
		bGaveUpCompiled ? TEXT("compilato") : TEXT("NON compilato"), GiveUpReport.Seconds, GiveUpErrors.Num(),
		GiveUpErrors.IsEmpty() ? TEXT("nessuno") : *GiveUpErrors[0]));
	TestFalse(TEXT("con un tetto di un millisecondo Compile rinuncia e risponde falso"), bGaveUpCompiled);
	TestTrue(TEXT("il rapporto dice che la scadenza e' scattata"), GiveUpReport.bTimedOut);
	TestEqual(TEXT("e porta un solo errore: la scadenza"), GiveUpErrors.Num(), 1);
	const FString GiveUpMessage = GiveUpErrors.IsEmpty() ? FString() : GiveUpErrors[0];
	TestTrue(TEXT("l'errore dice «non ha finito entro»"), GiveUpMessage.Contains(TEXT("non ha finito entro")));
	TestTrue(TEXT("e nomina il tetto, in secondi"), GiveUpMessage.Contains(TEXT("0.001 secondi")));
	TestTrue(TEXT("e dice che cosa stava aspettando"), GiveUpMessage.Contains(TEXT("stava aspettando")));
	TestEqual(TEXT("la mappa di shader di una compilazione annullata e' vuota"), GiveUpReport.NumShaders, 0u);
	// La scadenza del motore c'era mentre compilava, ed e' la costante propria dell'helper anche con un tetto di un millisecondo:
	// il tetto del sondaggio da' un rosso, questa fa cadere il processo, e un chiamante che passa un tetto piccolo non la abbassa.
	TestEqual(TEXT("mentre compilava col tetto di un millisecondo, la scadenza del motore e' quella propria dell'helper (non scende col tetto)"),
		EngineTimeoutLowestSet, ExpectedEngineDeadline);
	TestEqual(TEXT("e non e' salita sopra"), EngineTimeoutHighestSet, ExpectedEngineDeadline);
	TestTrue(TEXT("e ha acceso la caduta del processo sulle mappe appese"), bEngineCrashWasSwitchedOn);
	TestEqual(TEXT("la scadenza del motore e' tornata al valore di prima"), EngineTimeout->GetInt(), EngineTimeoutBefore);
	TestEqual(TEXT("e cosi' la variabile che lo fa cadere"), EngineCrash->GetInt(), EngineCrashBefore);

	// 2. La rinuncia non lascia stato sporco: la stessa copia, col tetto di default, compila.
	TArray<FString> AfterErrors;
	RTMaterialShaderCompile::FReport AfterReport;
	const bool bAfterCompiled = RTMaterialShaderCompile::Compile(*Material, Platform, AfterErrors, &AfterReport);
	AddInfo(FString::Printf(TEXT("dopo la rinuncia, tetto di default (%g s): %s, %u shader, %.2f s, %d errori"), RTMaterialShaderCompile::DefaultTimeoutSeconds,
		bAfterCompiled ? TEXT("compilato") : TEXT("NON compilato"), AfterReport.NumShaders, AfterReport.Seconds, AfterErrors.Num()));
	for (const FString& Error : AfterErrors)
	{
		AddError(FString::Printf(TEXT("dopo la rinuncia: errore: %s"), *Error));
	}
	TestTrue(TEXT("dopo la rinuncia, una compilazione normale dello stesso materiale riesce"), bAfterCompiled);
	TestFalse(TEXT("senza scadenza"), AfterReport.bTimedOut);
	TestTrue(TEXT("con una mappa di shader"), AfterReport.NumShaders > 0);
	EngineTimeout->OnChangedDelegate().Remove(TimeoutWatch);
	EngineCrash->OnChangedDelegate().Remove(CrashWatch);
	// Col tetto di default (120 s) la scadenza del motore non e' 120: e' la stessa di prima. Non deriva dal tetto del chiamante.
	TestEqual(TEXT("col tetto di default la scadenza del motore e' ancora quella propria: non segue il tetto del chiamante (piu' basso)"),
		EngineTimeoutLowestSet, ExpectedEngineDeadline);
	TestEqual(TEXT("e non lo segue nemmeno al rialzo"), EngineTimeoutHighestSet, ExpectedEngineDeadline);
	TestEqual(TEXT("la scadenza del motore e' tornata al valore di prima anche dopo una compilazione normale"), EngineTimeout->GetInt(), EngineTimeoutBefore);
	TestEqual(TEXT("e la variabile che lo fa cadere"), EngineCrash->GetInt(), EngineCrashBefore);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
