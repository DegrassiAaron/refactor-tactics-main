// `M_HexAreaBorder` e `M_HexAreaBorderFront` (#4192, D-635): gli asset sono l'output di una ricetta (`D-229`), e
// questi test tengono insieme i due asset, la ricetta e la libreria esagonale.
//
// 🔑 **Che cosa proteggono.** Il materiale legge i dati per istanza a indici che il runtime decide (`RTAreaBorder`), e
// accende il lato `i` leggendo il bit `i` di una maschera che il runtime costruisce con `EdgeIndexForDirection`. Se
// un asset restasse indietro rispetto alla ricetta, o se la ricetta scrivesse le normali in un'altra numerazione dei
// lati (#712), un'area accenderebbe i lati sbagliati senza un errore.
//
// ⚠️ **Si misura l'asset, non lo shader**: la suite gira in `-NullRHI`. Che il bordo si VEDA resta della tavola.

#include "Misc/AutomationTest.h"

#include "Materials/Material.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionPerInstanceCustomData.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"

#include "Content/Materials/RTHexAreaBorderMaterial.h"
#include "Content/Materials/RTMaterialRecipe.h"
#include "Map/Overlay/RTAreaBorderTypes.h"
#include "Map/RTHexLibrary.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	/** Nomi distinti per file: il progetto usa unity build. */
	UMaterialExpressionCustom* HabFindCustom(UMaterial* Material, int32& OutCount)
	{
		UMaterialExpressionCustom* Found = nullptr;
		OutCount = 0;
		for (UMaterialExpression* Expression : Material->GetExpressions())
		{
			if (UMaterialExpressionCustom* Custom = Cast<UMaterialExpressionCustom>(Expression))
			{
				++OutCount;
				Found = Custom;
			}
		}
		return Found;
	}

	const UMaterialExpression* HabPin(const UMaterialExpressionCustom* Custom, const TCHAR* Name)
	{
		const FCustomInput* Pin = Custom->Inputs.FindByPredicate([Name](const FCustomInput& I) { return I.InputName == FName(Name); });
		return Pin ? Pin->Input.Expression : nullptr;
	}

	/** Un dato per istanza scalare al pin `Name`: legge il canale `Channel` ed e' neutro a zero. */
	void HabCheckScalarChannel(FAutomationTestBase& Test, const UMaterialExpressionCustom* Custom, const TCHAR* Name,
		int32 Channel, const TCHAR* Chi)
	{
		const UMaterialExpressionPerInstanceCustomData* Nodo = Cast<UMaterialExpressionPerInstanceCustomData>(HabPin(Custom, Name));
		if (Test.TestNotNull(*FString::Printf(TEXT("%s: il pin %s e' un dato per istanza"), Chi, Name), Nodo))
		{
			Test.TestEqual(*FString::Printf(TEXT("%s: il pin %s legge il canale che la componente scrive"), Chi, Name),
				static_cast<int32>(Nodo->DataIndex), Channel);
			Test.TestEqual(*FString::Printf(TEXT("%s: il pin %s e' neutro a zero (nessun lato acceso)"), Chi, Name),
				Nodo->ConstDefaultValue, 0.f);
		}
	}

	/**
	 * Le asserzioni che valgono per entrambi gli asset. `bFront` e' l'unica cosa che le distingue: tutto il resto e'
	 * asserito uguale per i due, quindi due asset che passano differiscono SOLO per il test di profondita'.
	 */
	void HabCheckGraph(FAutomationTestBase& Test, UMaterial* Material, const bool bFront, const TCHAR* Chi)
	{
		Test.TestTrue(*FString::Printf(TEXT("%s: e' un materiale di superficie"), Chi), Material->MaterialDomain == MD_Surface);
		Test.TestTrue(*FString::Printf(TEXT("%s: e' traslucido, perche' il bagliore sfuma sul terreno"), Chi),
			Material->GetBlendMode() == BLEND_Translucent);
		Test.TestTrue(*FString::Printf(TEXT("%s: e' Unlit: il colore del bordo non dipende dalla luce della scena"), Chi),
			Material->GetShadingModels().HasOnlyShadingModel(MSM_Unlit));
		Test.TestTrue(*FString::Printf(TEXT("%s: e' usabile sulle mesh istanziate (senza, il pacchetto disegna il materiale di default)"), Chi),
			Material->GetUsageByFlag(MATUSAGE_InstancedStaticMeshes));
		Test.TestTrue(*FString::Printf(TEXT("%s: %s"), Chi, bFront
				? TEXT("non ha il test di profondita': si vede attraverso le unita'")
				: TEXT("ha il test di profondita': un'unita' lo copre")),
			static_cast<bool>(Material->bDisableDepthTest) == bFront);

		// 🔴 Si contano TUTTE le espressioni: una ricostruzione che lasciasse indietro dei nodi li lascerebbe nel binario.
		Test.TestEqual(*FString::Printf(TEXT("%s: il grafo ha le espressioni della ricetta, e nessun nodo orfano"), Chi),
			RTMaterialRecipe::ExpressionCount(Material), RTHexAreaBorderMaterial::ExpressionCount);

		int32 Quanti = 0;
		UMaterialExpressionCustom* Custom = HabFindCustom(Material, Quanti);
		if (!Test.TestEqual(*FString::Printf(TEXT("%s: un solo nodo Custom"), Chi), Quanti, 1) || Custom == nullptr)
		{
			return;
		}
		Test.TestTrue(*FString::Printf(TEXT("%s: il nodo e' quello della ricetta"), Chi),
			Custom->Description == RTHexAreaBorderMaterial::CustomDescription);
		Test.TestTrue(*FString::Printf(TEXT("%s: il codice del nodo e' quello generato dalla ricetta (rilancia RTBuildHexAreaBorderMaterial)"), Chi),
			!Custom->Code.IsEmpty() && Custom->Code.Equals(RTHexAreaBorderMaterial::CustomCode(), ESearchCase::CaseSensitive));
		Test.TestTrue(*FString::Printf(TEXT("%s: l'uscita principale e' il colore, tre canali"), Chi), Custom->OutputType == CMOT_Float3);

		// La UV0: il materiale decide i lati dalla posizione locale che la mesh vi scrive.
		const UMaterialExpressionTextureCoordinate* UV = Cast<UMaterialExpressionTextureCoordinate>(HabPin(Custom, RTHexAreaBorderMaterial::PinUV));
		if (Test.TestNotNull(*FString::Printf(TEXT("%s: il pin della UV e' una coordinata di texture"), Chi), UV))
		{
			Test.TestEqual(*FString::Printf(TEXT("%s: ed e' la UV0, quella che la mesh scrive"), Chi), UV->CoordinateIndex, 0);
			Test.TestTrue(*FString::Printf(TEXT("%s: senza ripetizione"), Chi), UV->UTiling == 1.f && UV->VTiling == 1.f);
		}

		// 🔴 Gli indici dei dati per istanza: sono il contratto fra la componente e il materiale.
		const UMaterialExpressionPerInstanceCustomData3Vector* Colore =
			Cast<UMaterialExpressionPerInstanceCustomData3Vector>(HabPin(Custom, RTHexAreaBorderMaterial::PinColor));
		if (Test.TestNotNull(*FString::Printf(TEXT("%s: il colore sono tre dati per istanza"), Chi), Colore))
		{
			Test.TestEqual(*FString::Printf(TEXT("%s: il colore parte dal canale che la componente scrive"), Chi),
				static_cast<int32>(Colore->DataIndex), RTAreaBorder::ColorChannel);
		}
		HabCheckScalarChannel(Test, Custom, RTHexAreaBorderMaterial::PinGlowMask, RTAreaBorder::GlowMaskChannel, Chi);
		HabCheckScalarChannel(Test, Custom, RTHexAreaBorderMaterial::PinThinMask, RTAreaBorder::ThinMaskChannel, Chi);
		Test.TestEqual(*FString::Printf(TEXT("%s: il nodo riceve la UV e i cinque dati per istanza, e nient'altro"), Chi),
			Custom->Inputs.Num(), 4);

		// L'opacita': dall'uscita in piu' del nodo. Se arrivasse dall'uscita principale, l'opacita' sarebbe il colore.
		if (Test.TestEqual(*FString::Printf(TEXT("%s: il nodo Custom ha una sola uscita in piu'"), Chi), Custom->AdditionalOutputs.Num(), 1))
		{
			Test.TestTrue(*FString::Printf(TEXT("%s: e si chiama come la variabile che il codice scrive"), Chi),
				Custom->AdditionalOutputs[0].OutputName == FName(RTHexAreaBorderMaterial::OutputOpacity));
			Test.TestTrue(*FString::Printf(TEXT("%s: ed e' uno scalare"), Chi), Custom->AdditionalOutputs[0].OutputType == CMOT_Float1);
		}

		// Le due uscite: collegate allo stesso nodo, ciascuna alla sua uscita, con la costante in linea SPENTA (#3704).
		const TPair<EMaterialProperty, int32> Uscite[] = { { MP_EmissiveColor, 0 }, { MP_Opacity, 1 } };
		for (const TPair<EMaterialProperty, int32>& Uscita : Uscite)
		{
			FMaterialInputDescription Ingresso;
			const bool bHa = Material->GetExpressionInputDescription(Uscita.Key, Ingresso);
			const FString Nome = UEnum::GetValueAsString(Uscita.Key);
			if (Test.TestTrue(*FString::Printf(TEXT("%s: %s ha un nodo collegato"), Chi, *Nome),
				bHa && Ingresso.Input != nullptr && Ingresso.Input->Expression != nullptr))
			{
				Test.TestFalse(*FString::Printf(TEXT("%s: la costante in linea di %s e' spenta (altrimenti il nodo non si compila)"), Chi, *Nome),
					Ingresso.bUseConstant);
				Test.TestTrue(*FString::Printf(TEXT("%s: a %s arriva il nodo Custom"), Chi, *Nome), Ingresso.Input->Expression == Custom);
				Test.TestEqual(*FString::Printf(TEXT("%s: %s legge l'uscita %d del nodo"), Chi, *Nome, Uscita.Value),
					Ingresso.Input->OutputIndex, Uscita.Value);
			}
		}
	}

	/** Legge dal codice la normale che la ricetta vi ha scritto all'indice `Index`. Falso se la riga non c'e'. */
	bool HabParseWrittenNormal(const FString& Code, const int32 Index, FVector2D& Out)
	{
		const FString Prefisso = FString::Printf(TEXT("Normals[%d] = float2("), Index);
		const int32 Inizio = Code.Find(Prefisso, ESearchCase::CaseSensitive);
		if (Inizio == INDEX_NONE)
		{
			return false;
		}
		const int32 Valori = Inizio + Prefisso.Len();
		const int32 Fine = Code.Find(TEXT(")"), ESearchCase::CaseSensitive, ESearchDir::FromStart, Valori);
		FString X;
		FString Y;
		if (Fine == INDEX_NONE || !Code.Mid(Valori, Fine - Valori).Split(TEXT(","), &X, &Y))
		{
			return false;
		}
		Out = FVector2D(FCString::Atod(*X.TrimStartAndEnd()), FCString::Atod(*Y.TrimStartAndEnd()));
		return true;
	}
}

/**
 * 🔴 **Gli asset salvati sono quelli che la ricetta scrive oggi, e differiscono solo per il test di profondita'.** Se
 * cade dopo un cambio della ricetta o di `RTAreaBorder`, un asset e' rimasto indietro: si rilancia
 * `RTBuildHexAreaBorderMaterial` e si committano i due binari.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTHexAreaBorderAssetMatchesRecipeTest,
	"RefactorTactics.HexAreaBorder.MaterialMatchesTheRecipe",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRTHexAreaBorderAssetMatchesRecipeTest::RunTest(const FString&)
{
	UMaterial* Dietro = LoadObject<UMaterial>(nullptr, RTAreaBorder::MaterialPath);
	UMaterial* Davanti = LoadObject<UMaterial>(nullptr, RTAreaBorder::FrontMaterialPath);
	const bool bDietro = TestNotNull(*FString::Printf(TEXT("l'asset %s esiste (lo scrive RTBuildHexAreaBorderMaterial)"),
		RTAreaBorder::MaterialPath), Dietro);
	const bool bDavanti = TestNotNull(*FString::Printf(TEXT("l'asset %s esiste (lo scrive RTBuildHexAreaBorderMaterial)"),
		RTAreaBorder::FrontMaterialPath), Davanti);
	if (!bDietro || !bDavanti)
	{
		return false;
	}
	TestTrue(TEXT("sono due asset distinti"), Dietro != Davanti);
	HabCheckGraph(*this, Dietro, /*bFront=*/ false, TEXT("M_HexAreaBorder"));
	HabCheckGraph(*this, Davanti, /*bFront=*/ true, TEXT("M_HexAreaBorderFront"));
	return true;
}

/**
 * 🔴 **La normale che la ricetta scrive all'indice di un lato e' quella di quel lato, nella libreria.** E' la difesa
 * contro la seconda numerazione dei lati (#712): il runtime accende il bit `EdgeIndexForDirection(D)`, e il materiale
 * deve disegnare a quell'indice il lato `D`. Si misura contro una cella qualunque, non contro l'origine da cui la
 * ricetta calcola, e anche contro il codice che la ricetta scrive davvero nel nodo.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTHexAreaBorderEdgeNormalsTest,
	"RefactorTactics.HexAreaBorder.EdgeNormalsFollowTheLibrary",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRTHexAreaBorderEdgeNormalsTest::RunTest(const FString&)
{
	const TArray<FVector2D> Normali = RTHexAreaBorderMaterial::EdgeNormals();
	if (!TestEqual(TEXT("la ricetta ha sei normali, una per lato"), Normali.Num(), 6))
	{
		return false;
	}

	// Una cella lontana dall'origine, su un piano qualunque, con una scala e un'origine che la ricetta non usa.
	const FRTCellId Cella(3, -2, 1);
	const FVector Origine(120.0, -45.0, 30.0);
	const float Scala = 75.f;
	const float Piano = 200.f;
	const FVector Centro = URTHexLibrary::AxialToWorld(Cella, Origine, Scala, Piano);
	const FString Codice = RTHexAreaBorderMaterial::CustomCode();

	for (int32 Valore = 0; Valore < 6; ++Valore)
	{
		const ERTHexDirection Direzione = static_cast<ERTHexDirection>(Valore);
		const int32 Indice = URTHexLibrary::EdgeIndexForDirection(Direzione);
		const FString Nome = UEnum::GetValueAsString(Direzione);
		const FVector2D Attesa = FVector2D(URTHexLibrary::EdgeMidpointWorld(Cella, Direzione, Origine, Scala, Piano) - Centro).GetSafeNormal();
		const FVector2D Scritta = Normali[Indice];

		TestEqual(*FString::Printf(TEXT("%s: la normale all'indice %d e' unitaria"), *Nome, Indice), Scritta.Size(), 1.0, 1.e-6);
		TestEqual(*FString::Printf(TEXT("%s: la normale all'indice %d e' parallela al lato"), *Nome, Indice),
			FVector2D::CrossProduct(Scritta, Attesa), 0.0, 1.e-5);
		TestTrue(*FString::Printf(TEXT("%s: e concorde, verso il lato e non verso quello opposto"), *Nome),
			FVector2D::DotProduct(Scritta, Attesa) > 0.0);

		// E' la stessa normale che il nodo Custom contiene a quell'indice, non solo quella che la funzione restituisce.
		FVector2D NelCodice;
		if (TestTrue(*FString::Printf(TEXT("%s: il codice del nodo scrive la normale all'indice %d"), *Nome, Indice),
			HabParseWrittenNormal(Codice, Indice, NelCodice)))
		{
			TestTrue(*FString::Printf(TEXT("%s: e la scrive come la ricetta la calcola"), *Nome), NelCodice.Equals(Scritta, 1.e-5));
		}
	}

	// 🔴 Il lato `k` della mesh va dall'angolo `k` all'angolo `k+1` di `HexCorners` (numerazione geometrica), e la UV
	// degli angoli e' `HexCorners(ZeroVector, 1)`: entrambi gli angoli stanno sulla riga del lato `k`, a distanza zero.
	const double Apotema = RTHexAreaBorderMaterial::Apothem();
	TestEqual(TEXT("l'apotema a circumraggio 1 e' cos 30"), Apotema, FMath::Cos(FMath::DegreesToRadians(30.0)), 1.e-6);
	const TArray<FVector> Angoli = URTHexLibrary::HexCorners(FVector::ZeroVector, 1.f);
	if (TestEqual(TEXT("sei angoli"), Angoli.Num(), 6))
	{
		for (int32 Bordo = 0; Bordo < 6; ++Bordo)
		{
			for (const int32 Angolo : { Bordo, (Bordo + 1) % 6 })
			{
				const double D = Apotema - FVector2D::DotProduct(FVector2D(Angoli[Angolo]), Normali[Bordo]);
				TestEqual(*FString::Printf(TEXT("l'angolo %d della mesh sta sulla riga del lato %d"), Angolo, Bordo), D, 0.0, 1.e-5);
			}
		}
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
