// Lo shader di `M_HexAreaBorder` e `M_HexAreaBorderFront` compila davvero (#4192, Ruling 16).
//
// 🔑 **Che cosa chiudono.** `RTHexAreaBorderMaterialTests.cpp` misura l'asset contro la ricetta: il codice del nodo
// `Custom` e' quello giusto, il grafo e' collegato bene. Ma quel codice HLSL non e' mai passato da un compilatore di
// shader: commandlet e suite girano con un RHI nullo, e una prova a schermo dipende da chi sta alla tastiera. Qui le
// mappe di shader si compilano per la piattaforma Windows del progetto, come fa il cook, e si asserisce che non ci
// siano errori.
//
// 🔴 **Il controllo positivo e' obbligatorio.** Un test che "compila" e non compila niente e' verde sempre. Il terzo
// test costruisce in memoria la stessa ricetta con una riga di HLSL rotta e asserisce che passi dalla STESSA via dei
// primi due e dia errori, e che un errore nomini l'identificatore sbagliato: e' il compilatore che ha parlato, non un
// puntatore nullo o un caricamento fallito.
//
// ⚠️ **Che cosa NON provano.** Che il bordo si disegni come voluto a schermo (resta della tavola), e le piattaforme di
// shader diverse da quella che il progetto cuoce (`RTMaterialShaderCompile::ProjectWindowsShaderPlatform`).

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
	FHascOutcome HascCompile(FAutomationTestBase& Test, UMaterial& Material, const TCHAR* Chi)
	{
		FHascOutcome Outcome;
		const EShaderPlatform Platform = RTMaterialShaderCompile::ProjectWindowsShaderPlatform();
		// Senza piattaforma `Compile` risponde falso con un errore: il controllo positivo sarebbe verde senza compilare.
		if (!Test.TestTrue(*FString::Printf(TEXT("%s: il target Windows dichiara una piattaforma di shader"), Chi),
			Platform != SP_NumPlatforms))
		{
			return Outcome;
		}
		Outcome.bRan = true;
		Outcome.bCompiled = RTMaterialShaderCompile::Compile(Material, Platform, Outcome.Errors, &Outcome.Report);
		Test.AddInfo(*FString::Printf(TEXT("%s: piattaforma %s, %s, %u shader, istanze %s, %.2f s, %d errori"), Chi,
			*LexToString(Platform), Outcome.bCompiled ? TEXT("compilato") : TEXT("NON compilato"), Outcome.Report.NumShaders,
			Outcome.Report.bHasInstancedMeshShaders ? TEXT("si'") : TEXT("no"), Outcome.Report.Seconds, Outcome.Errors.Num()));
		return Outcome;
	}

	/** Carica l'asset, lo compila e asserisce zero errori. Vero se la compilazione e' partita. */
	bool HascCheckAsset(FAutomationTestBase& Test, const TCHAR* Path, const TCHAR* Chi)
	{
		UMaterial* Material = LoadObject<UMaterial>(nullptr, Path);
		if (!Test.TestNotNull(*FString::Printf(TEXT("%s: l'asset %s esiste (lo scrive RTBuildHexAreaBorderMaterial)"), Chi, Path), Material))
		{
			return false;
		}
		const FHascOutcome Outcome = HascCompile(Test, *Material, Chi);
		if (!Outcome.bRan)
		{
			return false;
		}
		// Gli errori del compilatore alla lettera: sono cio' che chi legge deve poter correggere.
		for (const FString& Error : Outcome.Errors)
		{
			Test.AddError(FString::Printf(TEXT("%s: errore del compilatore: %s"), Chi, *Error));
		}
		Test.TestTrue(*FString::Printf(TEXT("%s: la mappa di shader compila"), Chi), Outcome.bCompiled);
		Test.TestEqual(*FString::Printf(TEXT("%s: nessun errore"), Chi), Outcome.Errors.Num(), 0);
		Test.TestTrue(*FString::Printf(TEXT("%s: la mappa ha degli shader"), Chi), Outcome.Report.NumShaders > 0);
		// Il compilatore ha letto i dati per istanza (senza l'uso ISM i nodi `PerInstanceCustomData` diventano il valore
		// di default e il codice del nodo non vede mai i canali), e la mappa ha il vertex factory che li disegna.
		Test.TestTrue(*FString::Printf(TEXT("%s: la compilazione e' per le mesh istanziate"), Chi), Outcome.Report.bUsedWithInstancedMeshes);
		Test.TestTrue(*FString::Printf(TEXT("%s: e la mappa ha gli shader del vertex factory che le disegna su questa piattaforma"), Chi),
			Outcome.Report.bHasInstancedMeshShaders);
		return true;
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

	const FHascOutcome Outcome = HascCompile(*this, *Broken, TEXT("copia rotta"));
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
