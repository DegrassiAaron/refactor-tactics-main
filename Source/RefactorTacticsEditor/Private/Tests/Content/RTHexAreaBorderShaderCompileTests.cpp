// Lo shader di `M_HexAreaBorder` e `M_HexAreaBorderFront` compila davvero (#4192, Ruling 16).
//
// 🔑 **Che cosa chiudono.** `RTHexAreaBorderMaterialTests.cpp` misura l'asset contro la ricetta: il codice del nodo
// `Custom` e' quello giusto, il grafo e' collegato bene. Ma quel codice HLSL non e' mai passato da un compilatore di
// shader: commandlet e suite girano con un RHI nullo, e una prova a schermo dipende da chi sta alla tastiera. Qui le
// mappe di shader si compilano come fa il cook, per OGNI piattaforma che il target Windows del progetto dichiara e per
// quella su cui gira il processo (`RTMaterialShaderCompile::PlatformsToProve`), e si asserisce che non ci siano errori.
// Le due non coincidono: il cook del progetto e' SM5, l'Editor gira su SM6, ed e' li' che si vedrebbe il materiale di
// default in PIE.
//
// 🔴 **Il controllo positivo e' obbligatorio.** Un test che "compila" e non compila niente e' verde sempre. Il terzo
// test costruisce in memoria la stessa ricetta con una riga di HLSL rotta e asserisce che passi dalla STESSA via dei
// primi due e dia errori, e che un errore nomini l'identificatore sbagliato: e' il compilatore che ha parlato, non un
// puntatore nullo o un caricamento fallito.
//
// ⚠️ **Che cosa NON provano.** Che il bordo si disegni come voluto a schermo (resta della tavola), e le piattaforme di
// shader che non sono nell'insieme (mobile, Vulkan, Linux, Mac). Il controllo positivo gira su una piattaforma sola.

#include "Misc/AutomationTest.h"

#include "Materials/Material.h"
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
		// 🔴 Oggi sono due: SM5 che il target dichiara e SM6 su cui gira l'Editor. Se un giorno fosse una sola, meta' della
		// copertura sparirebbe in silenzio: il test lo dice invece di passare.
		Test.TestTrue(*FString::Printf(TEXT("%s: l'insieme ha almeno due piattaforme diverse (quella dichiarata dal target e quella del processo)"), Chi),
			Platforms.Num() >= 2);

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

#endif // WITH_DEV_AUTOMATION_TESTS
