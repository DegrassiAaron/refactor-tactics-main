#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Map/RTCellId.h"
#include "Map/RTHexCellData.h"
#include "Map/RTHexLibrary.h"
#include "Map/RTHexMapAsset.h"
#include "Map/Actor/RTHexMapActor.h"
#include "Map/Actor/RTMapVisuals.h"
#include "Map/Actor/RTOverlayPalette.h"
#include "Map/Overlay/RTAreaBorderComponent.h"
#include "Map/Overlay/RTAreaBorderMesh.h"
#include "Map/Overlay/RTAreaBorderPresenter.h"
#include "Map/Overlay/RTAreaBorderSlots.h"
#include "Map/Overlay/RTAreaBorderTypes.h"
#include "Turn/Format/RTMatchSetupLibrary.h"
#include "Tests/Map/Overlay/RTAreaBorderTestSupport.h"
#include "Tests/Shared/RTWorldFixtures.h"

#if WITH_DEV_AUTOMATION_TESTS

/**
 * Le due famiglie delle aree a bordo e il loro presentatore (#4192), posate su una board vera. Si misurano le ISTANZE,
 * le loro trasformate e i cinque dati per istanza, non i pixel: i test girano con un RHI nullo, e che il materiale li
 * legga davvero e' della finestra di gioco.
 */

namespace
{
	/** Un'istanza come la darebbe la composizione, con i valori scelti dal test. */
	FRTAreaBorderInstance AreaBorderComponentTestInstance(const FRTCellId& Cell, const FLinearColor& Color,
		const uint8 GlowMask, const uint8 ThinMask, const bool bDashed,
		const ERTAreaBorderLayer Layer = ERTAreaBorderLayer::Base)
	{
		FRTAreaBorderInstance Instance;
		Instance.Cell = Cell;
		Instance.Color = Color;
		Instance.GlowMask = GlowMask;
		Instance.ThinMask = ThinMask;
		Instance.bDashed = bDashed;
		Instance.Layer = Layer;
		return Instance;
	}

	/** Il canale `Channel` dei dati dell'istanza `Index`, letto dal buffer della componente; `-999` se non c'e'. */
	float AreaBorderComponentTestChannel(const URTAreaBorderComponent* Family, const int32 Index, const int32 Channel)
	{
		const int32 At = Index * Family->NumCustomDataFloats + Channel;
		return Family->PerInstanceSMCustomData.IsValidIndex(At) ? Family->PerInstanceSMCustomData[At] : -999.f;
	}

	/** La posizione mondo dell'istanza `Index`; `Z = -1e9` se l'istanza non c'e'. */
	FVector AreaBorderComponentTestWhere(const URTAreaBorderComponent* Family, const int32 Index)
	{
		FTransform Xf;
		return Family->GetInstanceTransform(Index, Xf, /*bWorldSpace=*/ true) ? Xf.GetLocation() : FVector(0.0, 0.0, -1.e9);
	}

	/** La quota a cui la board ha posato la propria istanza di `Cell` nella famiglia `Cells`; `-1e9` se non l'ha posata. */
	double AreaBorderComponentTestBoardCellZ(const ARTHexMapActor* Board, const FRTCellId& Cell)
	{
		TArray<UInstancedStaticMeshComponent*> Isms;
		Board->GetComponents(Isms);
		const UInstancedStaticMeshComponent* const* Cells = Isms.FindByPredicate(
			[](const UInstancedStaticMeshComponent* Ism) { return Ism && Ism->GetName() == TEXT("Cells"); });
		for (int32 I = 0; Cells && I < Board->NumInstanceCells(); ++I)
		{
			FTransform Xf;
			if (Board->CellForInstance(I) == Cell && (*Cells)->GetInstanceTransform(I, Xf, /*bWorldSpace=*/ true))
			{
				return Xf.GetLocation().Z;
			}
		}
		return -1.e9;
	}

	/** Il centro POSATO della cella, ricalcolato dal test: il piano alla quota posata piu' la `Height` della cella. */
	FVector AreaBorderComponentTestCellCenter(const ARTHexMapActor* Board, const FRTCellId& Cell)
	{
		const FRTHexCellData* Data = Board->MapAsset ? Board->MapAsset->FindCell(Cell) : nullptr;
		const double Height = Data ? static_cast<double>(Data->Height) : 0.0;
		return URTHexLibrary::AxialToWorld(Cell, Board->GetActorLocation(), Board->MapAsset->HexSize,
			Board->GetPosedLayerHeight()) + FVector(0.0, 0.0, Height);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderComponentShowsOneInstancePerGivenCellTest,
	"RefactorTactics.AreaBorder.Component.ShowsOneInstancePerGivenCell",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderComponentShowsOneInstancePerGivenCellTest::RunTest(const FString&)
{
	using namespace RTAreaBorderTest;

	UWorld* World = RTWorldFixtures::MakeWorld();
	if (!TestNotNull(TEXT("il mondo di prova"), World)) { return false; }
	ON_SCOPE_EXIT { RTWorldFixtures::DestroyWorld(World); };

	ARTHexMapActor* Board = SpawnBoard(World, URTMatchSetupLibrary::MakeFlatArena(World, /*Radius=*/ 2));
	URTAreaBorderComponent* Family = Board ? Board->GetAreaBorderFamily(/*bFront=*/ false) : nullptr;
	if (!TestNotNull(TEXT("la famiglia dietro"), Family)) { return false; }

	TestEqual(TEXT("cinque float per istanza"), Family->NumCustomDataFloats, 5);
	TestTrue(TEXT("non collide"), Family->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
	TestFalse(TEXT("non fa ombra"), Family->CastShadow);

	// Tre istanze con valori tutti diversi fra loro, canale per canale: un dato scritto nel canale sbagliato, o
	// sull'istanza sbagliata, non torna. La prima e' tratteggiata: il suo canale dei lati luminosi vale `Mask + 64`.
	const TArray<FRTAreaBorderInstance> Given = {
		AreaBorderComponentTestInstance(FRTCellId(0, 0, 0), FLinearColor(0.11f, 0.22f, 0.33f), 5, 0, true),
		AreaBorderComponentTestInstance(FRTCellId(1, 0, 0), FLinearColor(0.44f, 0.55f, 0.66f), 9, 63, false,
			ERTAreaBorderLayer::Cells),
		AreaBorderComponentTestInstance(FRTCellId(-1, 1, 0), FLinearColor(0.77f, 0.88f, 0.99f), 0, 18, false,
			ERTAreaBorderLayer::Cursor),
	};
	Family->Show(Given, PoseOn(Board));

	if (!TestEqual(TEXT("tre istanze date, tre istanze"), Family->GetInstanceCount(), 3)
		|| !TestEqual(TEXT("e tre posate"), Family->GetShown().Num(), 3))
	{
		return false;
	}

	// L'oracolo dei canali e' la disposizione scritta nei Global Constraints del piano (`0..2` colore, `3` lati luminosi
	// piu' `64` se tratteggiati, `4` lati sottili), in numeri e non con le costanti di `RTAreaBorder`: confrontare la
	// componente con le costanti che lei stessa usa non vedrebbe una costante sbagliata.
	const float PlanarScale = Board->MapAsset->HexSize / RTAreaBorderMesh::Radius;
	for (int32 I = 0; I < Given.Num(); ++I)
	{
		const FRTAreaBorderInstance& Want = Given[I];
		const FString Who = Want.Cell.ToString();
		TestTrue(*FString::Printf(TEXT("%s: posata nell'ordine dato"), *Who), Family->GetShown()[I].Cell == Want.Cell);

		TestEqual(*FString::Printf(TEXT("%s: rosso nel canale 0"), *Who), AreaBorderComponentTestChannel(Family, I, 0), Want.Color.R);
		TestEqual(*FString::Printf(TEXT("%s: verde nel canale 1"), *Who), AreaBorderComponentTestChannel(Family, I, 1), Want.Color.G);
		TestEqual(*FString::Printf(TEXT("%s: blu nel canale 2"), *Who), AreaBorderComponentTestChannel(Family, I, 2), Want.Color.B);
		TestEqual(*FString::Printf(TEXT("%s: lati luminosi nel canale 3, +64 se tratteggiati"), *Who),
			AreaBorderComponentTestChannel(Family, I, 3), static_cast<float>(Want.GlowMask + (Want.bDashed ? 64 : 0)));
		TestEqual(*FString::Printf(TEXT("%s: lati sottili nel canale 4"), *Who),
			AreaBorderComponentTestChannel(Family, I, 4), static_cast<float>(Want.ThinMask));

		// Sulla sua cella e alla scala che porta la mesh del piano a `HexSize`.
		FTransform Xf;
		Family->GetInstanceTransform(I, Xf, /*bWorldSpace=*/ true);
		const FVector Center = AreaBorderComponentTestCellCenter(Board, Want.Cell);
		TestTrue(*FString::Printf(TEXT("%s: sopra il centro della cella"), *Who),
			FVector2D(Xf.GetLocation()).Equals(FVector2D(Center), 0.01));
		TestEqual(*FString::Printf(TEXT("%s: scala planare X"), *Who), Xf.GetScale3D().X, static_cast<double>(PlanarScale), 1.e-4);
		TestEqual(*FString::Printf(TEXT("%s: scala planare Y"), *Who), Xf.GetScale3D().Y, static_cast<double>(PlanarScale), 1.e-4);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderComponentSkipsCellsTheMapDoesNotHaveTest,
	"RefactorTactics.AreaBorder.Component.SkipsCellsTheMapDoesNotHave",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderComponentSkipsCellsTheMapDoesNotHaveTest::RunTest(const FString&)
{
	using namespace RTAreaBorderTest;

	UWorld* World = RTWorldFixtures::MakeWorld();
	if (!TestNotNull(TEXT("il mondo di prova"), World)) { return false; }
	ON_SCOPE_EXIT { RTWorldFixtures::DestroyWorld(World); };

	ARTHexMapActor* Board = SpawnBoard(World, URTMatchSetupLibrary::MakeFlatArena(World, /*Radius=*/ 2));
	URTAreaBorderComponent* Family = Board ? Board->GetAreaBorderFamily(/*bFront=*/ false) : nullptr;
	if (!TestNotNull(TEXT("la famiglia dietro"), Family)) { return false; }

	const FRTCellId Inside(0, 0, 0);
	const FRTCellId Outside(3, 0, 0);       // oltre il raggio 2
	const FRTCellId OtherLayer(0, 0, 1);    // la mappa ha un piano solo
	const FRTCellId InsideToo(1, 0, 0);
	TestFalse(TEXT("premessa: fuori raggio la mappa non ha la cella"), Board->MapAsset->ContainsCell(Outside));
	TestFalse(TEXT("premessa: ne' sul piano 1"), Board->MapAsset->ContainsCell(OtherLayer));

	// La quarta istanza ha un colore suo: dopo due celle saltate deve stare sulla seconda istanza posata, non sulla quarta.
	const FLinearColor Last(0.3f, 0.6f, 0.9f);
	Family->Show({
		AreaBorderComponentTestInstance(Inside, FLinearColor::White, 63, 0, false),
		AreaBorderComponentTestInstance(Outside, FLinearColor::Red, 63, 0, false),
		AreaBorderComponentTestInstance(OtherLayer, FLinearColor::Green, 63, 0, false),
		AreaBorderComponentTestInstance(InsideToo, Last, 63, 0, false),
	}, PoseOn(Board));

	if (TestEqual(TEXT("due celle della mappa, due istanze"), Family->GetInstanceCount(), 2)
		&& TestEqual(TEXT("e due posate"), Family->GetShown().Num(), 2))
	{
		TestTrue(TEXT("la prima e' la cella dentro"), Family->GetShown()[0].Cell == Inside);
		TestTrue(TEXT("la seconda e' l'ultima data"), Family->GetShown()[1].Cell == InsideToo);
		TestEqual(TEXT("e i suoi dati stanno sulla sua istanza"), AreaBorderComponentTestChannel(Family, 1, 2), Last.B);
	}

	// Lo stesso dalla porta d'ingresso vera: una richiesta con una cella fuori mappa non fa cadere niente e non posa
	// niente per lei. Due celle lontane, due perimetri da sei lati: ne resta quello sulla mappa.
	FRTOverlayArea Area;
	Area.Cells = { Inside, Outside };
	Area.Meaning = ERTOverlayMeaning::Movement;
	TestTrue(TEXT("la richiesta entra"), Board->GetAreaBorderPresenter().SetSlotArea(ERTAreaBorderSlot::Reachable, Area));
	if (TestEqual(TEXT("una sola istanza: quella sulla mappa"), Family->GetInstanceCount(), 1))
	{
		TestTrue(TEXT("sulla cella dentro"), Family->GetShown()[0].Cell == Inside);
	}

	// Tutte fuori: zero istanze, niente di rotto.
	Area.Cells = { Outside, OtherLayer };
	Board->GetAreaBorderPresenter().SetSlotArea(ERTAreaBorderSlot::Reachable, Area);
	TestEqual(TEXT("tutte fuori: nessuna istanza"), Family->GetInstanceCount(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderComponentBoardWithoutAssetStillShowsAreasTest,
	"RefactorTactics.AreaBorder.Component.BoardWithoutAssetStillShowsAreas",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderComponentBoardWithoutAssetStillShowsAreasTest::RunTest(const FString&)
{
	using namespace RTAreaBorderTest;

	UWorld* World = RTWorldFixtures::MakeWorld();
	if (!TestNotNull(TEXT("il mondo di prova"), World)) { return false; }
	ON_SCOPE_EXIT { RTWorldFixtures::DestroyWorld(World); };

	// Il graybox demo: nessun asset, un esagono di raggio 2 sul piano attivo. Sul piano 1, cosi' "la quota del piano
	// della board" non coincide con lo zero e una posa che ignorasse il piano si vedrebbe.
	ARTHexMapActor* Board = SpawnBoard(World, /*Asset=*/ nullptr);
	if (!TestNotNull(TEXT("la board"), Board)) { return false; }
	Board->ActiveLayer = 1;
	Board->DemoRadius = 2;
	Board->RebuildInstances();
	URTAreaBorderComponent* Family = Board->GetAreaBorderFamily(/*bFront=*/ false);
	const FRTCellId Here(0, 0, 1);
	const FRTCellId There(2, 0, 1);
	if (!TestNotNull(TEXT("la famiglia dietro"), Family)
		|| !TestTrue(TEXT("premessa: nessun asset"), Board->MapAsset == nullptr)
		|| !TestEqual(TEXT("premessa: la board demo ha le sue 19 celle"), Board->NumInstanceCells(), 19)
		|| !TestTrue(TEXT("premessa: la board ha posato le due celle"),
			AreaBorderComponentTestBoardCellZ(Board, Here) > -1.e8 && AreaBorderComponentTestBoardCellZ(Board, There) > -1.e8))
	{
		return false;
	}

	// Dalla porta vera: due celle lontane, due perimetri, due istanze. L'anteprima a segmenti di oggi le disegna, e le
	// famiglie non devono essere un passo indietro.
	FRTOverlayArea Area;
	Area.Cells = { Here, There };
	Area.Meaning = ERTOverlayMeaning::Movement;
	Board->GetAreaBorderPresenter().SetSlotArea(ERTAreaBorderSlot::Reachable, Area);
	if (!TestEqual(TEXT("senza asset le due celle hanno la loro istanza"), Family->GetInstanceCount(), 2))
	{
		return false;
	}

	// Alla quota del piano della board: quella a cui la board stessa ha posato la cella, piu' la quota delle aree.
	for (int32 I = 0; I < Family->GetInstanceCount(); ++I)
	{
		const FRTCellId Cell = Family->GetShown()[I].Cell;
		const FVector Where = AreaBorderComponentTestWhere(Family, I);
		TestEqual(*FString::Printf(TEXT("%s: sulla cella della board, alla quota delle aree"), *Cell.ToString()),
			Where.Z, AreaBorderComponentTestBoardCellZ(Board, Cell) + RTLiftAreaBorder, 0.01);
		FVector Origin;
		float Size = 0.f;
		float LayerH = 0.f;
		Board->GetHexContext(Origin, Size, LayerH);
		TestTrue(*FString::Printf(TEXT("%s: sopra il centro della cella"), *Cell.ToString()),
			FVector2D(Where).Equals(FVector2D(URTHexLibrary::AxialToWorld(Cell, Origin, Size, LayerH)), 0.01));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderComponentLayersSitAtTheirOwnHeightTest,
	"RefactorTactics.AreaBorder.Component.LayersSitAtTheirOwnHeight",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderComponentLayersSitAtTheirOwnHeightTest::RunTest(const FString&)
{
	using namespace RTAreaBorderTest;

	UWorld* World = RTWorldFixtures::MakeWorld();
	if (!TestNotNull(TEXT("il mondo di prova"), World)) { return false; }
	ON_SCOPE_EXIT { RTWorldFixtures::DestroyWorld(World); };

	// `LayerStack`: il piano 1 sta sopra il piano 0, quindi `(0,0)` ha una cella su entrambi.
	ARTHexMapActor* Board = SpawnBoard(World, URTMatchSetupLibrary::MakeLayerStackArena(World));
	URTAreaBorderComponent* Family = Board ? Board->GetAreaBorderFamily(/*bFront=*/ false) : nullptr;
	if (!TestNotNull(TEXT("la famiglia dietro"), Family)) { return false; }

	const FRTCellId Low(0, 0, 0);
	const FRTCellId High(0, 0, 1);
	if (!TestTrue(TEXT("premessa: la colonna (0,0) ha una cella su ciascun piano"),
			Board->MapAsset->ContainsCell(Low) && Board->MapAsset->ContainsCell(High))
		|| !TestTrue(TEXT("premessa: i piani hanno una quota"), Board->GetPosedLayerHeight() > 1.f))
	{
		return false;
	}

	// Indici: 0 = basso Base, 1 = alto Base, 2 = basso Cells, 3 = basso Cursor.
	Family->Show({
		AreaBorderComponentTestInstance(Low, FLinearColor::White, 63, 0, false, ERTAreaBorderLayer::Base),
		AreaBorderComponentTestInstance(High, FLinearColor::White, 63, 0, false, ERTAreaBorderLayer::Base),
		AreaBorderComponentTestInstance(Low, FLinearColor::White, 63, 63, false, ERTAreaBorderLayer::Cells),
		AreaBorderComponentTestInstance(Low, FLinearColor::White, 0, 63, false, ERTAreaBorderLayer::Cursor),
	}, PoseOn(Board));
	if (!TestEqual(TEXT("quattro istanze"), Family->GetInstanceCount(), 4)) { return false; }

	const FVector LowBase = AreaBorderComponentTestWhere(Family, 0);
	const FVector HighBase = AreaBorderComponentTestWhere(Family, 1);
	const FVector LowCells = AreaBorderComponentTestWhere(Family, 2);
	const FVector LowCursor = AreaBorderComponentTestWhere(Family, 3);

	// Ogni istanza alla quota del suo piano: il centro posato della sua cella piu' la quota delle aree.
	TestEqual(TEXT("(0,0,0): alla quota del piano 0"), LowBase.Z,
		AreaBorderComponentTestCellCenter(Board, Low).Z + RTLiftAreaBorder, 0.01);
	TestEqual(TEXT("(0,0,1): alla quota del piano 1"), HighBase.Z,
		AreaBorderComponentTestCellCenter(Board, High).Z + RTLiftAreaBorder, 0.01);
	// Lo stesso, senza ricalcolare la quota: fra i due piani c'e' un piano intero (piu' la differenza di `Height`).
	const double HeightStep = static_cast<double>(Board->MapAsset->FindCell(High)->Height - Board->MapAsset->FindCell(Low)->Height);
	TestEqual(TEXT("fra (0,0,0) e (0,0,1) c'e' la quota di un piano"), HighBase.Z - LowBase.Z,
		static_cast<double>(Board->GetPosedLayerHeight()) + HeightStep, 0.01);
	TestTrue(TEXT("e stanno sulla stessa colonna"), FVector2D(HighBase).Equals(FVector2D(LowBase), 0.01));

	// Sulla stessa cella gli strati salgono, un passo l'uno: Base sotto Cells, Cells sotto Cursor.
	TestTrue(TEXT("Base sotto Cells"), LowBase.Z < LowCells.Z);
	TestTrue(TEXT("Cells sotto Cursor"), LowCells.Z < LowCursor.Z);
	TestEqual(TEXT("da Base a Cells un passo"), LowCells.Z - LowBase.Z, static_cast<double>(RTLiftAreaBorderLayerStep), 0.001);
	TestEqual(TEXT("da Cells a Cursor un passo"), LowCursor.Z - LowCells.Z, static_cast<double>(RTLiftAreaBorderLayerStep), 0.001);

	// E sopra la griglia, che e' il fondo della pila: sotto, l'anello di confine ne coprirebbe il bordo.
	TestTrue(TEXT("Base sta sopra la griglia"),
		LowBase.Z > AreaBorderComponentTestCellCenter(Board, Low).Z + RTLiftCellBorder);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderComponentFrontInstancesGoToTheFrontFamilyTest,
	"RefactorTactics.AreaBorder.Component.FrontInstancesGoToTheFrontFamily",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderComponentFrontInstancesGoToTheFrontFamilyTest::RunTest(const FString&)
{
	using namespace RTAreaBorderTest;

	UWorld* World = RTWorldFixtures::MakeWorld();
	if (!TestNotNull(TEXT("il mondo di prova"), World)) { return false; }
	ON_SCOPE_EXIT { RTWorldFixtures::DestroyWorld(World); };

	ARTHexMapActor* Board = SpawnBoard(World, URTMatchSetupLibrary::MakeFlatArena(World, /*Radius=*/ 2));
	URTAreaBorderComponent* Behind = Board ? Board->GetAreaBorderFamily(/*bFront=*/ false) : nullptr;
	URTAreaBorderComponent* Front = Board ? Board->GetAreaBorderFamily(/*bFront=*/ true) : nullptr;
	if (!TestNotNull(TEXT("la famiglia dietro"), Behind) || !TestNotNull(TEXT("la famiglia davanti"), Front))
	{
		return false;
	}
	TestTrue(TEXT("sono due famiglie, non una"), Behind != Front);

	// Le due famiglie si distinguono per il materiale: quella davanti e' quella senza test di profondita'.
	const UMaterialInterface* BehindMaterial = Behind->GetMaterial(0);
	const UMaterialInterface* FrontMaterial = Front->GetMaterial(0);
	TestEqual(TEXT("dietro: il materiale con la profondita'"),
		BehindMaterial ? BehindMaterial->GetPathName() : FString(TEXT("<nessuno>")), FString(RTAreaBorder::MaterialPath));
	TestEqual(TEXT("davanti: il materiale senza profondita'"),
		FrontMaterial ? FrontMaterial->GetPathName() : FString(TEXT("<nessuno>")), FString(RTAreaBorder::FrontMaterialPath));
	TestTrue(TEXT("dietro: la mesh del piano"), Behind->GetStaticMesh() == RTAreaBorderMesh::Get());
	TestTrue(TEXT("davanti: la mesh del piano"), Front->GetStaticMesh() == RTAreaBorderMesh::Get());

	// Tre istanze, due davanti: dalla porta vera, la tabella degli slot e la palette. Le celle colpite stanno davanti
	// (si vedono attraverso chi le occupa), le raggiungibili dietro.
	TestFalse(TEXT("premessa: Movement sta dietro"), URTOverlayPalette::DrawsThroughUnits(ERTOverlayMeaning::Movement));
	TestTrue(TEXT("premessa: Attack sta davanti"), URTOverlayPalette::DrawsThroughUnits(ERTOverlayMeaning::Attack));

	FRTOverlayArea Reach;
	Reach.Cells = { FRTCellId(0, 0, 0) };
	Reach.Meaning = ERTOverlayMeaning::Movement;
	FRTOverlayArea Hit;
	Hit.Cells = { FRTCellId(2, 0, 0), FRTCellId(-2, 0, 0) };   // lontane: due perimetri, due istanze
	Hit.Meaning = ERTOverlayMeaning::Attack;

	FRTAreaBorderPresenter& Presenter = Board->GetAreaBorderPresenter();
	Presenter.SetSlotArea(ERTAreaBorderSlot::Reachable, Reach);
	Presenter.SetSlotArea(ERTAreaBorderSlot::Hit, Hit);

	if (TestEqual(TEXT("dietro: una istanza"), Behind->GetInstanceCount(), 1))
	{
		TestTrue(TEXT("dietro: la raggiungibile"), Behind->GetShown()[0].Cell == FRTCellId(0, 0, 0));
		TestFalse(TEXT("dietro: non e' un'istanza davanti"), Behind->GetShown()[0].bFront);
	}
	if (TestEqual(TEXT("davanti: due istanze"), Front->GetInstanceCount(), 2))
	{
		for (const FRTAreaBorderInstance& Instance : Front->GetShown())
		{
			TestTrue(*FString::Printf(TEXT("davanti: %s e' colpita"), *Instance.Cell.ToString()), Hit.Cells.Contains(Instance.Cell));
			TestTrue(*FString::Printf(TEXT("davanti: %s e' un'istanza davanti"), *Instance.Cell.ToString()), Instance.bFront);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderComponentSurvivesRebuildAndStrategicViewTest,
	"RefactorTactics.AreaBorder.Component.SurvivesRebuildAndStrategicView",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderComponentSurvivesRebuildAndStrategicViewTest::RunTest(const FString&)
{
	using namespace RTAreaBorderTest;

	UWorld* World = RTWorldFixtures::MakeWorld();
	if (!TestNotNull(TEXT("il mondo di prova"), World)) { return false; }
	ON_SCOPE_EXIT { RTWorldFixtures::DestroyWorld(World); };

	// Una cella del piano 1: la vista strategica separa i piani, e una cella del piano 0 non si muoverebbe.
	URTHexMapAsset* Asset = URTMatchSetupLibrary::MakeLayerStackArena(World);
	ARTHexMapActor* Board = SpawnBoard(World, Asset);
	URTAreaBorderComponent* Family = Board ? Board->GetAreaBorderFamily(/*bFront=*/ false) : nullptr;
	const FRTCellId High(0, 0, 1);
	if (!TestNotNull(TEXT("la famiglia dietro"), Family)
		|| !TestTrue(TEXT("premessa: la mappa ha (0,0,1)"), Asset->ContainsCell(High)))
	{
		return false;
	}

	FRTOverlayArea Area;
	Area.Cells = { High };
	Area.Meaning = ERTOverlayMeaning::Movement;
	Board->GetAreaBorderPresenter().SetSlotArea(ERTAreaBorderSlot::Reachable, Area);
	if (!TestEqual(TEXT("premessa: un'istanza"), Family->GetInstanceCount(), 1)) { return false; }
	const double Before = AreaBorderComponentTestWhere(Family, 0).Z;

	// 1. La ricostruzione: la cella si alza, la board si ricostruisce, l'area la segue.
	constexpr int32 Raise = 30;
	FRTHexCellData Raised = *Asset->FindCell(High);
	Raised.Height += Raise;
	Asset->AddOrUpdateCell(Raised);
	Board->RebuildInstances();
	if (TestEqual(TEXT("dopo la ricostruzione l'istanza c'e' ancora"), Family->GetInstanceCount(), 1))
	{
		TestEqual(TEXT("e sta all'altezza nuova della cella"), AreaBorderComponentTestWhere(Family, 0).Z,
			Before + static_cast<double>(Raise), 0.01);
	}
	const double Rebuilt = AreaBorderComponentTestWhere(Family, 0).Z;

	// 2. La vista strategica: i piani si separano, l'area sale con il suo.
	const float TacticalLayerH = Board->GetPosedLayerHeight();
	Board->SetStrategicLayerSeparationForTest(3.f);
	if (!TestTrue(TEXT("premessa: la vista strategica ricostruisce"), Board->SyncStrategicPresentation(true)))
	{
		return false;
	}
	const float StrategicLayerH = Board->GetPosedLayerHeight();
	TestTrue(TEXT("premessa: la quota dei piani e' cambiata"), StrategicLayerH > TacticalLayerH + 1.f);
	if (TestEqual(TEXT("dopo il cambio di vista l'istanza c'e' ancora"), Family->GetInstanceCount(), 1))
	{
		TestEqual(TEXT("e sta alla quota nuova del piano 1"), AreaBorderComponentTestWhere(Family, 0).Z,
			Rebuilt + static_cast<double>(StrategicLayerH - TacticalLayerH), 0.01);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderPresenterUnchangedSlotDoesNotRecomposeTest,
	"RefactorTactics.AreaBorder.Presenter.UnchangedSlotDoesNotRecompose",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderPresenterUnchangedSlotDoesNotRecomposeTest::RunTest(const FString&)
{
	using namespace RTAreaBorderTest;

	UWorld* World = RTWorldFixtures::MakeWorld();
	if (!TestNotNull(TEXT("il mondo di prova"), World)) { return false; }
	ON_SCOPE_EXIT { RTWorldFixtures::DestroyWorld(World); };

	ARTHexMapActor* Board = SpawnBoard(World, URTMatchSetupLibrary::MakeFlatArena(World, /*Radius=*/ 2));
	URTAreaBorderComponent* Family = Board ? Board->GetAreaBorderFamily(/*bFront=*/ false) : nullptr;
	if (!TestNotNull(TEXT("la famiglia dietro"), Family)) { return false; }
	FRTAreaBorderPresenter& Presenter = Board->GetAreaBorderPresenter();

	const FRTAreaBorderRequest Request = MakeRequest(ERTOverlayMeaning::Movement, { FRTCellId(0, 0, 0) });
	TestTrue(TEXT("la prima volta la richiesta cambia"), Presenter.SetSlot(ERTAreaBorderSlot::Reachable, Request));
	TestEqual(TEXT("e si posa"), Family->GetInstanceCount(), 1);

	// Il testimone: la famiglia si svuota a mano. Se la seconda chiamata ricomponesse, la riempirebbe di nuovo.
	Family->ClearInstances();
	TestFalse(TEXT("la stessa richiesta non cambia niente"), Presenter.SetSlot(ERTAreaBorderSlot::Reachable, Request));
	TestEqual(TEXT("e non si riposa"), Family->GetInstanceCount(), 0);

	// Controllo positivo: una richiesta diversa ricompone davvero.
	const FRTAreaBorderRequest Wider = MakeRequest(ERTOverlayMeaning::Movement, { FRTCellId(0, 0, 0), FRTCellId(1, 0, 0) });
	TestTrue(TEXT("una richiesta diversa cambia"), Presenter.SetSlot(ERTAreaBorderSlot::Reachable, Wider));
	TestEqual(TEXT("e si posa: due celle"), Family->GetInstanceCount(), 2);

	// Lo stesso per lo svuotamento: il secondo non ha niente da togliere.
	TestTrue(TEXT("svuotare uno slot pieno cambia"), Presenter.ClearSlot(ERTAreaBorderSlot::Reachable));
	TestEqual(TEXT("e la famiglia si svuota"), Family->GetInstanceCount(), 0);
	TestFalse(TEXT("svuotarlo di nuovo non cambia niente"), Presenter.ClearSlot(ERTAreaBorderSlot::Reachable));
	TestFalse(TEXT("e Count non e' uno slot"), Presenter.SetSlot(ERTAreaBorderSlot::Count, Request));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderPresenterUnchangedFamilyIsNotReshownTest,
	"RefactorTactics.AreaBorder.Presenter.UnchangedFamilyIsNotReshown",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderPresenterUnchangedFamilyIsNotReshownTest::RunTest(const FString&)
{
	using namespace RTAreaBorderTest;

	UWorld* World = RTWorldFixtures::MakeWorld();
	if (!TestNotNull(TEXT("il mondo di prova"), World)) { return false; }
	ON_SCOPE_EXIT { RTWorldFixtures::DestroyWorld(World); };

	ARTHexMapActor* Board = SpawnBoard(World, URTMatchSetupLibrary::MakeFlatArena(World, /*Radius=*/ 2));
	URTAreaBorderComponent* Behind = Board ? Board->GetAreaBorderFamily(/*bFront=*/ false) : nullptr;
	URTAreaBorderComponent* Front = Board ? Board->GetAreaBorderFamily(/*bFront=*/ true) : nullptr;
	if (!TestNotNull(TEXT("la famiglia dietro"), Behind) || !TestNotNull(TEXT("la famiglia davanti"), Front))
	{
		return false;
	}
	TestFalse(TEXT("premessa: Movement sta dietro"), URTOverlayPalette::DrawsThroughUnits(ERTOverlayMeaning::Movement));
	TestTrue(TEXT("premessa: Hover sta davanti"), URTOverlayPalette::DrawsThroughUnits(ERTOverlayMeaning::Hover));
	FRTAreaBorderPresenter& Presenter = Board->GetAreaBorderPresenter();

	// Le raggiungibili, dietro: e' la famiglia che puo' contare centinaia di istanze.
	FRTOverlayArea Reach;
	Reach.Cells = SevenAround(FRTCellId(0, 0, 0));
	Reach.Meaning = ERTOverlayMeaning::Movement;
	Presenter.SetSlotArea(ERTAreaBorderSlot::Reachable, Reach);
	if (!TestTrue(TEXT("premessa: le raggiungibili sono dietro"), Behind->GetInstanceCount() > 0)) { return false; }

	// Il cursore cambia cella due volte: si riscrive solo la famiglia davanti, e dietro nessuno tocca niente.
	FRTOverlayArea Hover;
	Hover.Meaning = ERTOverlayMeaning::Hover;
	for (const FRTCellId& Cell : { FRTCellId(1, 0, 0), FRTCellId(2, 0, 0) })
	{
		const int32 BehindBefore = Behind->GetShowCount();
		const int32 FrontBefore = Front->GetShowCount();
		Hover.Cells = { Cell };
		TestTrue(*FString::Printf(TEXT("il cursore su %s cambia lo slot"), *Cell.ToString()),
			Presenter.SetSlotArea(ERTAreaBorderSlot::Hover, Hover));
		TestEqual(*FString::Printf(TEXT("cursore su %s: la famiglia dietro non si riscrive"), *Cell.ToString()),
			Behind->GetShowCount(), BehindBefore);
		TestEqual(*FString::Printf(TEXT("cursore su %s: quella davanti si'"), *Cell.ToString()),
			Front->GetShowCount(), FrontBefore + 1);
		if (TestEqual(*FString::Printf(TEXT("cursore su %s: un'istanza davanti"), *Cell.ToString()), Front->GetInstanceCount(), 1))
		{
			TestTrue(*FString::Printf(TEXT("cursore su %s: sulla sua cella"), *Cell.ToString()), Front->GetShown()[0].Cell == Cell);
		}
	}

	// Il verso opposto: cambiano le raggiungibili, e il cursore davanti resta com'e'.
	{
		const int32 BehindBefore = Behind->GetShowCount();
		const int32 FrontBefore = Front->GetShowCount();
		Reach.Cells = { FRTCellId(0, 0, 0) };
		Presenter.SetSlotArea(ERTAreaBorderSlot::Reachable, Reach);
		TestEqual(TEXT("raggiungibili nuove: dietro si riscrive"), Behind->GetShowCount(), BehindBefore + 1);
		TestEqual(TEXT("raggiungibili nuove: davanti no"), Front->GetShowCount(), FrontBefore);
	}

	// `Repose` e' un'altra cosa: le trasformate cambiano per tutte e due, quindi riposa tutte e due.
	{
		const int32 BehindBefore = Behind->GetShowCount();
		const int32 FrontBefore = Front->GetShowCount();
		Presenter.Repose();
		TestEqual(TEXT("Repose riposa dietro"), Behind->GetShowCount(), BehindBefore + 1);
		TestEqual(TEXT("Repose riposa davanti"), Front->GetShowCount(), FrontBefore + 1);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderPresenterKeepsRequestsUntilBoundTest,
	"RefactorTactics.AreaBorder.Presenter.KeepsRequestsUntilBound",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderPresenterKeepsRequestsUntilBoundTest::RunTest(const FString&)
{
	using namespace RTAreaBorderTest;

	// Slegato: tiene le richieste e risponde come sempre, senza componenti da posare.
	FRTAreaBorderPresenter Loose;
	const FRTAreaBorderRequest Request = MakeRequest(ERTOverlayMeaning::Movement, { FRTCellId(0, 0, 0) });
	TestTrue(TEXT("slegato: la richiesta entra"), Loose.SetSlot(ERTAreaBorderSlot::Reachable, Request));
	TestFalse(TEXT("slegato: la stessa non cambia"), Loose.SetSlot(ERTAreaBorderSlot::Reachable, Request));
	Loose.Repose();   // niente da posare, niente di rotto

	UWorld* World = RTWorldFixtures::MakeWorld();
	if (!TestNotNull(TEXT("il mondo di prova"), World)) { return false; }
	ON_SCOPE_EXIT { RTWorldFixtures::DestroyWorld(World); };

	ARTHexMapActor* Board = SpawnBoard(World, URTMatchSetupLibrary::MakeFlatArena(World, /*Radius=*/ 2));
	URTAreaBorderComponent* Behind = Board ? Board->GetAreaBorderFamily(/*bFront=*/ false) : nullptr;
	URTAreaBorderComponent* Front = Board ? Board->GetAreaBorderFamily(/*bFront=*/ true) : nullptr;
	if (!TestNotNull(TEXT("la famiglia dietro"), Behind) || !TestNotNull(TEXT("la famiglia davanti"), Front))
	{
		return false;
	}

	// Legato, non posa ancora: lo fa il primo `Repose`, con la richiesta tenuta da prima.
	Loose.Bind(Behind, Front, PoseOn(Board));
	TestEqual(TEXT("legarlo non posa"), Behind->GetInstanceCount(), 0);
	Loose.Repose();
	if (TestEqual(TEXT("il primo Repose posa la richiesta tenuta"), Behind->GetInstanceCount(), 1))
	{
		TestTrue(TEXT("sulla sua cella"), Behind->GetShown()[0].Cell == FRTCellId(0, 0, 0));
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
