#include "Misc/AutomationTest.h"
#include "Map/RTCellId.h"
#include "Map/RTHexLibrary.h"
#include "Map/Actor/RTHexMapActor.h"
#include "Map/Actor/RTOverlayArea.h"
#include "Map/Overlay/RTAreaBorderComposer.h"
#include "Map/Overlay/RTAreaBorderSlots.h"
#include "Map/Overlay/RTAreaBorderTypes.h"
#include "Perception/RTEnemyArcLibrary.h"
#include "Tests/Map/Overlay/Planning/RTAreaBorderEnemyArcSupport.h"

#if WITH_DEV_AUTOMATION_TESTS

/**
 * L'arco di vista del nemico e' lo slot `EnemyArc` (#4192, Task 8): non piu' linee rosse nel batcher in primo piano ma un
 * tracciato di istanze nella famiglia davanti, nel colore dell'arco, piu' il contorno della cella del nemico. Qui: la richiesta
 * (pura), il Tick, il cambio di fuoco e di arco, e i sei lati del nemico. Quale arco si sceglie (mouse, ispezione) lo prova
 * `RTEnemyArcTests.cpp`. Il rig sta in `RTAreaBorderPlanningSupport.h`, gli helper dell'arco in `RTAreaBorderEnemyArcSupport.h`.
 */

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderEnemyArcRequestIsTheArcPlusTheOwnerCellTest,
	"RefactorTactics.AreaBorder.EnemyArc.RequestIsTheArcPlusTheOwnerCell",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderEnemyArcRequestIsTheArcPlusTheOwnerCellTest::RunTest(const FString&)
{
	using namespace RTAreaBorderTest;
	using namespace RTAreaBorderEnemyArcTest;

	const FRTCellId Owner(-2, 1, 0);
	const FRTCellId SeenA(4, -1, 0);
	const FRTCellId SeenB(5, -1, 0);
	FRTEnemyArcView Arc;
	Arc.Color = EnemyRed();
	Arc.Edges = { FRTExposedEdge(SeenA, ERTHexDirection::E), FRTExposedEdge(SeenA, ERTHexDirection::SW),
		FRTExposedEdge(SeenB, ERTHexDirection::NE) };

	const FRTAreaBorderRequest Request = RTAreaBorderSlots::EnemyArcRequest(Arc, Owner);

	// I lati: quelli dell'arco, nell'ordine in cui arrivano, e poi i sei della cella del nemico, nell'ordine dell'enum.
	const TArray<FRTExposedEdge> Expected = {
		FRTExposedEdge(SeenA, ERTHexDirection::E), FRTExposedEdge(SeenA, ERTHexDirection::SW),
		FRTExposedEdge(SeenB, ERTHexDirection::NE),
		FRTExposedEdge(Owner, ERTHexDirection::E), FRTExposedEdge(Owner, ERTHexDirection::NE),
		FRTExposedEdge(Owner, ERTHexDirection::NW), FRTExposedEdge(Owner, ERTHexDirection::W),
		FRTExposedEdge(Owner, ERTHexDirection::SW), FRTExposedEdge(Owner, ERTHexDirection::SE) };
	TestTrue(TEXT("i lati dell'arco, poi i sei della cella del nemico"), Request.Edges == Expected);

	// Un tracciato nel colore dell'arco, davanti alle unita', come la tabella degli slot descrive la riga `EnemyArc`.
	if (TestTrue(TEXT("il colore e' dato"), Request.ColorOverride.IsSet()))
	{
		TestTrue(TEXT("ed e' quello dell'arco"), Request.ColorOverride.GetValue() == Arc.Color);
	}
	if (TestTrue(TEXT("la profondita' e' data"), Request.FrontOverride.IsSet()))
	{
		TestTrue(TEXT("ed e' davanti alle unita'"), Request.FrontOverride.GetValue());
	}
	TestTrue(TEXT("significato: la vista"), Request.Area.Meaning == ERTOverlayMeaning::Vision);
	TestEqual(TEXT("un tracciato non contende celle: Area.Cells vuoto"), Request.Area.Cells.Num(), 0);
	TestTrue(TEXT("modo: perimetro"), Request.Mode == ERTAreaBorderMode::Perimeter);
	TestTrue(TEXT("strato: base"), Request.Layer == ERTAreaBorderLayer::Base);
	TestFalse(TEXT("non tratteggiato"), Request.bDashed);

	// Gli stessi ingressi, la stessa richiesta: e' cio' che lascia fermo il presentatore a ogni giro che non cambia niente.
	TestTrue(TEXT("stessi ingressi, richiesta uguale"), Request == RTAreaBorderSlots::EnemyArcRequest(Arc, Owner));
	TestFalse(TEXT("un altro nemico, un'altra richiesta"),
		Request == RTAreaBorderSlots::EnemyArcRequest(Arc, FRTCellId(-3, 1, 0)));
	FRTEnemyArcView OtherColor = Arc;
	OtherColor.Color = FColor(255, 153, 0);
	TestFalse(TEXT("un altro colore, un'altra richiesta"), Request == RTAreaBorderSlots::EnemyArcRequest(OtherColor, Owner));

	// Un arco senza lati (il nemico non vede niente) contorna comunque la cella del nemico: e' il tracciato dei suoi sei lati.
	const FRTAreaBorderRequest Bare = RTAreaBorderSlots::EnemyArcRequest(FRTEnemyArcView(), Owner);
	TestEqual(TEXT("arco vuoto: restano i sei lati del nemico"), Bare.Edges.Num(), 6);

	// Passata dal compositore, senza mondo: una istanza per cella con un lato, i sei lati del nemico accesi anche dove l'arco
	// non ne ha nessuno, il colore e la profondita' della richiesta.
	const TArray<FRTAreaBorderInstance> Shown = URTAreaBorderComposer::Compose({ Request }, /*bShowEveryCell=*/ false);
	TestEqual(TEXT("compositore: le due celle dell'arco e quella del nemico"), Shown.Num(), 3);
	const auto GlowOf = [&Shown](const FRTCellId& Cell)
	{
		const FRTAreaBorderInstance* Instance = FindInstance(Shown, Cell, ERTAreaBorderLayer::Base);
		return Instance ? static_cast<int32>(Instance->GlowMask) : -1;
	};
	TestEqual(TEXT("compositore: la prima cella dell'arco, E e SW"), GlowOf(SeenA),
		static_cast<int32>(BitOf(ERTHexDirection::E) | BitOf(ERTHexDirection::SW)));
	TestEqual(TEXT("compositore: la seconda cella dell'arco, NE"), GlowOf(SeenB), static_cast<int32>(BitOf(ERTHexDirection::NE)));
	TestEqual(TEXT("compositore: la cella del nemico ha tutti e sei i lati"), GlowOf(Owner), static_cast<int32>(AllSides));
	for (const FRTAreaBorderInstance& Instance : Shown)
	{
		TestTrue(TEXT("compositore: nel colore dell'arco"), SameColor(Instance.Color, FLinearColor::FromSRGBColor(Arc.Color)));
		TestTrue(TEXT("compositore: davanti alle unita'"), Instance.bFront);
		TestMask(*this, TEXT("compositore: nessun lato sottile"), Instance.ThinMask, 0);
	}

	// Un arco che ha gia' alcuni lati sulla cella del nemico: non ne nasce una seconda istanza, e i lati restano sei.
	FRTEnemyArcView Touching = Arc;
	Touching.Edges.Add(FRTExposedEdge(Owner, ERTHexDirection::W));
	const TArray<FRTAreaBorderInstance> ShownTouching =
		URTAreaBorderComposer::Compose({ RTAreaBorderSlots::EnemyArcRequest(Touching, Owner) }, /*bShowEveryCell=*/ false);
	TestEqual(TEXT("compositore, arco sulla cella del nemico: ancora una istanza per cella"), ShownTouching.Num(), 3);
	TestEqual(TEXT("e sulla cella del nemico ce n'e' una sola"), CountOn(ShownTouching, Owner), 1);
	const FRTAreaBorderInstance* OwnerInstance = FindInstance(ShownTouching, Owner, ERTAreaBorderLayer::Base);
	if (TestNotNull(TEXT("la cella del nemico c'e'"), OwnerInstance))
	{
		TestMask(*this, TEXT("tutti e sei i lati"), OwnerInstance->GlowMask, AllSides);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderEnemyArcAnArcAloneDoesNotKeepTheTickOnTest,
	"RefactorTactics.AreaBorder.EnemyArc.AnArcAloneDoesNotKeepTheTickOn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderEnemyArcAnArcAloneDoesNotKeepTheTickOnTest::RunTest(const FString&)
{
	using namespace RTAreaBorderPlanningTest;
	using namespace RTAreaBorderEnemyArcTest;

	FPlanningRig Rig;
	if (!TestTrue(TEXT("premessa: la board, le sue due famiglie e i due line batcher"), Rig.IsReady())) { return false; }
	ARTHexMapActor* Board = Rig.Board;
	const FRTCellId Enemy(2, 0, 0);
	const TArray<FRTCellId> Seen = IslandOf(1);
	const FColor Red = EnemyRed();

	TestFalse(TEXT("premessa: la board nasce a Tick spento"), Board->IsActorTickEnabled());

	// L'arco e' un'istanza e non una linea da riemettere: non chiede il Tick. Prima del Task 8 lo teneva acceso per tutto il
	// tempo in cui il giocatore ci passava sopra il mouse.
	TMap<FRTCellId, FRTEnemyArcView> Arcs;
	Arcs.Add(Enemy, MakeArcOver(*Board, Seen, Red));
	Board->SetEnemyArcs(Arcs);
	TestFalse(TEXT("gli archi dei nemici in vista, senza nessun fuoco, non accendono il Tick"), Board->IsActorTickEnabled());

	Board->SetEnemyArcFocus(Enemy, /*bHasHover=*/ true, FRTCellId(), /*bHasInspected=*/ false);
	TestEqual(TEXT("col mouse sul nemico l'arco si vede"), Board->GetShownEnemyArcs().Num(), 1);
	TestTrue(TEXT("...ed e' fatto di istanze"), Rig.Front->GetShown().Num() > 0);
	TestFalse(TEXT("l'arco del nemico sotto il mouse non accende il Tick"), Board->IsActorTickEnabled());

	Board->SetEnemyArcFocus(FRTCellId(), /*bHasHover=*/ false, Enemy, /*bHasInspected=*/ true);
	TestEqual(TEXT("col nemico ispezionato l'arco si vede"), Board->GetShownEnemyArcs().Num(), 1);
	TestFalse(TEXT("l'arco del nemico ispezionato non accende il Tick"), Board->IsActorTickEnabled());

	// Controllo positivo: una linea che il Tick lo vuole lo accende davvero, e lasciata sola con l'arco lo spegne. L'arco non
	// e' un motivo per tenerlo acceso nemmeno quando e' li' da prima.
	Board->SetPreviewPath({ Seen[0], Seen[1] });
	TestTrue(TEXT("controllo: la polilinea del percorso accende il Tick"), Board->IsActorTickEnabled());
	Board->ClearPlanningPreview();
	TestFalse(TEXT("tolta l'ultima linea il Tick si spegne, con l'arco ancora li'"), Board->IsActorTickEnabled());
	TestEqual(TEXT("e l'arco e' ancora li': l'azzeramento dell'anteprima non e' suo"), Board->GetShownEnemyArcs().Num(), 1);
	ExpectArcShown(*this, Rig, TEXT("dopo l'azzeramento dell'anteprima"), WantsForArcOver(Seen, Enemy), Red);

	// E se il Tick gira lo stesso (il motore lo chiama finche' ce n'e' bisogno), non riemette l'arco a linee.
	Rig.Frame();
	TestEqual(TEXT("un fotogramma non emette segmenti dell'arco"), SegmentsInColor(Rig, Red), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderEnemyArcChangingFocusReplacesTheInstancesAndTheColourTest,
	"RefactorTactics.AreaBorder.EnemyArc.ChangingFocusReplacesTheInstancesAndTheColour",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderEnemyArcChangingFocusReplacesTheInstancesAndTheColourTest::RunTest(const FString&)
{
	using namespace RTAreaBorderTest;
	using namespace RTAreaBorderPlanningTest;
	using namespace RTAreaBorderEnemyArcTest;

	FPlanningRig Rig;
	if (!TestTrue(TEXT("premessa: la board, le sue due famiglie e i due line batcher"), Rig.IsReady())) { return false; }
	ARTHexMapActor* Board = Rig.Board;

	// Due nemici, due archi di forma e di colore diversi, lontani dai loro nemici: quel che resta di uno sull'altro si vede.
	const FRTCellId EnemyA(2, 0, 0);
	const FRTCellId EnemyB(-2, 0, 0);
	const TArray<FRTCellId> SeenA = IslandOf(1);
	const TArray<FRTCellId> SeenB = { FRTCellId(0, 3, 0), FRTCellId(1, 3, 0) };
	const FColor RedA = EnemyRed();
	const FColor OrangeB(255, 153, 0);
	TMap<FRTCellId, FRTEnemyArcView> Arcs;
	Arcs.Add(EnemyA, MakeArcOver(*Board, SeenA, RedA));
	Arcs.Add(EnemyB, MakeArcOver(*Board, SeenB, OrangeB));
	Board->SetEnemyArcs(Arcs);
	TestTrue(TEXT("premessa: i due colori sono diversi"), RedA != OrangeB);

	Board->SetEnemyArcFocus(EnemyA, /*bHasHover=*/ true, FRTCellId(), /*bHasInspected=*/ false);
	ExpectArcShown(*this, Rig, TEXT("fuoco su A"), WantsForArcOver(SeenA, EnemyA), RedA);
	const int32 ShowsAfterA = Rig.Front->GetShowCount();

	// Da un nemico all'altro: le istanze di A se ne vanno tutte, ne arrivano quelle di B, e il colore e' quello di B.
	Board->SetEnemyArcFocus(EnemyB, /*bHasHover=*/ true, FRTCellId(), /*bHasInspected=*/ false);
	ExpectArcShown(*this, Rig, TEXT("fuoco su B"), WantsForArcOver(SeenB, EnemyB), OrangeB);
	TestNull(TEXT("fuoco su B: la cella del nemico A non e' piu' contornata"), Rig.Find(EnemyA, ERTAreaBorderLayer::Base));
	TestNull(TEXT("fuoco su B: ne' la prima cella dell'arco di A"), Rig.Find(SeenA[0], ERTAreaBorderLayer::Base));
	TestEqual(TEXT("fuoco su B: la famiglia davanti si e' riscritta una volta"), Rig.Front->GetShowCount(), ShowsAfterA + 1);

	// E ritorno: il colore di A torna con l'arco di A.
	Board->SetEnemyArcFocus(EnemyA, /*bHasHover=*/ true, FRTCellId(), /*bHasInspected=*/ false);
	ExpectArcShown(*this, Rig, TEXT("di nuovo fuoco su A"), WantsForArcOver(SeenA, EnemyA), RedA);

	// Lo stesso fuoco ripetuto non riscrive niente: il controller lo chiama a ogni fotogramma.
	const int32 ShowsSteady = Rig.Front->GetShowCount();
	Board->SetEnemyArcFocus(EnemyA, /*bHasHover=*/ true, FRTCellId(), /*bHasInspected=*/ false);
	TestEqual(TEXT("stesso fuoco: la famiglia davanti non si riscrive"), Rig.Front->GetShowCount(), ShowsSteady);

	// Il fuoco se ne va: nessuna istanza.
	Board->SetEnemyArcFocus(FRTCellId(), /*bHasHover=*/ false, FRTCellId(), /*bHasInspected=*/ false);
	TestEqual(TEXT("nessun fuoco: nessuna istanza"), Rig.ShownCount(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderEnemyArcOwnerCellHasAllSixSidesLitTest,
	"RefactorTactics.AreaBorder.EnemyArc.OwnerCellHasAllSixSidesLit",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderEnemyArcOwnerCellHasAllSixSidesLitTest::RunTest(const FString&)
{
	using namespace RTAreaBorderTest;
	using namespace RTAreaBorderPlanningTest;
	using namespace RTAreaBorderEnemyArcTest;

	FPlanningRig Rig;
	if (!TestTrue(TEXT("premessa: la board, le sue due famiglie e i due line batcher"), Rig.IsReady())) { return false; }
	ARTHexMapActor* Board = Rig.Board;
	const FColor Red = EnemyRed();

	// Le maschere sono scritte a mano: sei bit, uno per direzione, dal ponte fra le due numerazioni.
	const uint8 SixSides = static_cast<uint8>(BitOf(ERTHexDirection::E) | BitOf(ERTHexDirection::NE) | BitOf(ERTHexDirection::NW)
		| BitOf(ERTHexDirection::W) | BitOf(ERTHexDirection::SW) | BitOf(ERTHexDirection::SE));
	TestMask(*this, TEXT("premessa: le sei direzioni accendono i sei bit"), SixSides, AllSides);

	// (1) L'arco sta lontano dal nemico e non ha nessun lato sulla sua cella: la cella ha comunque tutti e sei i lati.
	const FRTCellId Enemy(2, 0, 0);
	const TArray<FRTCellId> Far = IslandOf(1);
	const FRTEnemyArcView FarArc = MakeArcOver(*Board, Far, Red);
	int32 FarEdgesOnEnemy = 0;
	for (const FRTExposedEdge& Edge : FarArc.Edges)
	{
		FarEdgesOnEnemy += (Edge.Cell == Enemy) ? 1 : 0;
	}
	TestEqual(TEXT("premessa: l'arco lontano non ha nessun lato sulla cella del nemico"), FarEdgesOnEnemy, 0);
	TMap<FRTCellId, FRTEnemyArcView> Arcs;
	Arcs.Add(Enemy, FarArc);
	Board->SetEnemyArcs(Arcs);
	Board->SetEnemyArcFocus(Enemy, /*bHasHover=*/ true, FRTCellId(), /*bHasInspected=*/ false);
	TestEqual(TEXT("arco lontano: una sola istanza sulla cella del nemico"), CountOn(Rig.Front->GetShown(), Enemy), 1);
	const FRTAreaBorderInstance* Outline = Rig.Find(Enemy, ERTAreaBorderLayer::Base);
	if (TestNotNull(TEXT("arco lontano: la cella del nemico e' contornata"), Outline))
	{
		TestMask(*this, TEXT("arco lontano: i sei lati luminosi"), Outline->GlowMask, SixSides);
		TestMask(*this, TEXT("arco lontano: nessun lato sottile"), Outline->ThinMask, 0);
		TestTrue(TEXT("arco lontano: nel rosso dell'arco"), SameColor(Outline->Color, FLinearColor::FromSRGBColor(Red)));
		TestTrue(TEXT("arco lontano: davanti alle unita'"), Outline->bFront);
	}

	// (2) L'arco copre il nemico e il vicino a ovest: sulla cella del nemico ha cinque lati su sei, quello verso ovest no. La
	// cella ha lo stesso tutti e sei i lati, in una istanza sola.
	const FRTCellId West = URTHexLibrary::Neighbor(Enemy, ERTHexDirection::W);
	const TArray<FRTCellId> Around = { Enemy, West };
	const FRTEnemyArcView Touching = MakeArcOver(*Board, Around, Red);
	uint8 ArcOnEnemy = 0;
	for (const FRTExposedEdge& Edge : Touching.Edges)
	{
		if (Edge.Cell == Enemy)
		{
			ArcOnEnemy |= BitOf(Edge.Direction);
		}
	}
	TestMask(*this, TEXT("premessa: l'arco ha sulla cella del nemico tutti i lati meno quello verso ovest"), ArcOnEnemy,
		AllSidesBut(ERTHexDirection::W));
	Arcs.Reset();
	Arcs.Add(Enemy, Touching);
	Board->SetEnemyArcs(Arcs);
	TestEqual(TEXT("arco sul nemico: una sola istanza sulla sua cella"), CountOn(Rig.Front->GetShown(), Enemy), 1);
	const FRTAreaBorderInstance* Whole = Rig.Find(Enemy, ERTAreaBorderLayer::Base);
	if (TestNotNull(TEXT("arco sul nemico: la cella del nemico e' contornata"), Whole))
	{
		TestMask(*this, TEXT("arco sul nemico: i sei lati luminosi, anche dove l'arco non ne ha"), Whole->GlowMask, SixSides);
	}
	const FRTAreaBorderInstance* Neighbour = Rig.Find(West, ERTAreaBorderLayer::Base);
	if (TestNotNull(TEXT("arco sul nemico: la cella a ovest e' dell'arco"), Neighbour))
	{
		TestMask(*this, TEXT("arco sul nemico: la cella a ovest ha i suoi cinque lati, non sei"), Neighbour->GlowMask,
			AllSidesBut(ERTHexDirection::E));
	}
	TestEqual(TEXT("arco sul nemico: due istanze in tutto"), Rig.ShownCount(), 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderEnemyArcNewArcsReachTheFamiliesWithoutAFocusChangeTest,
	"RefactorTactics.AreaBorder.EnemyArc.NewArcsReachTheFamiliesWithoutAFocusChange",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderEnemyArcNewArcsReachTheFamiliesWithoutAFocusChangeTest::RunTest(const FString&)
{
	using namespace RTAreaBorderPlanningTest;
	using namespace RTAreaBorderEnemyArcTest;

	FPlanningRig Rig;
	if (!TestTrue(TEXT("premessa: la board, le sue due famiglie e i due line batcher"), Rig.IsReady())) { return false; }
	ARTHexMapActor* Board = Rig.Board;

	// Il giocatore tiene il mouse sul nemico e la conoscenza si aggiorna: gli archi arrivano, cambiano e se ne vanno senza che
	// il fuoco si muova. Se `SetEnemyArcs` non rinfrescasse lo slot, l'arco comparirebbe solo al prossimo cambio di fuoco.
	const FRTCellId Enemy(2, 0, 0);
	const TArray<FRTCellId> SeenFirst = IslandOf(1);
	const TArray<FRTCellId> SeenSecond = IslandOf(0);
	const FColor Red = EnemyRed();
	const FColor Orange(255, 153, 0);

	Board->SetEnemyArcFocus(Enemy, /*bHasHover=*/ true, FRTCellId(), /*bHasInspected=*/ false);
	TestEqual(TEXT("fuoco su un nemico ancora senza arco: niente da mostrare"), Rig.ShownCount(), 0);

	TMap<FRTCellId, FRTEnemyArcView> Arcs;
	Arcs.Add(Enemy, MakeArcOver(*Board, SeenFirst, Red));
	Board->SetEnemyArcs(Arcs);
	ExpectArcShown(*this, Rig, TEXT("l'arco arriva"), WantsForArcOver(SeenFirst, Enemy), Red);

	// Lo stesso arco di nuovo (un refresh della conoscenza che non cambia niente): nessuna riscrittura.
	const int32 Shows = Rig.Front->GetShowCount();
	Board->SetEnemyArcs(Arcs);
	TestEqual(TEXT("stesso arco: la famiglia davanti non si riscrive"), Rig.Front->GetShowCount(), Shows);

	Arcs.Reset();
	Arcs.Add(Enemy, MakeArcOver(*Board, SeenSecond, Orange));
	Board->SetEnemyArcs(Arcs);
	ExpectArcShown(*this, Rig, TEXT("l'arco cambia forma e colore"), WantsForArcOver(SeenSecond, Enemy), Orange);

	Board->SetEnemyArcs(TMap<FRTCellId, FRTEnemyArcView>());
	TestEqual(TEXT("il nemico esce di vista: l'arco sparisce"), Rig.ShownCount(), 0);
	TestEqual(TEXT("...e con lui l'arco mostrato"), Board->GetShownEnemyArcs().Num(), 0);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
