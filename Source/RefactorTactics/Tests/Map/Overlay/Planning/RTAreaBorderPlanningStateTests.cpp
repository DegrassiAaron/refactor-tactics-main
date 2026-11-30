#include "Misc/AutomationTest.h"
#include "Map/RTCellId.h"
#include "Map/Actor/RTHexMapActor.h"
#include "Map/Actor/RTOverlayArea.h"
#include "Map/Overlay/RTAreaBorderPresenter.h"
#include "Map/Overlay/RTAreaBorderSlots.h"
#include "Map/Overlay/RTAreaBorderTypes.h"
#include "Map/Overlay/RTMovementFan.h"
#include "Perception/RTTeamKnowledge.h"
#include "Tests/Map/Overlay/Planning/RTAreaBorderPlanningSupport.h"

#if WITH_DEV_AUTOMATION_TESTS

/**
 * Le aree di pianificazione passano dai segmenti alle famiglie di istanze (#4192, Task 6): lo STATO. Un'anteprima fatta di
 * sole aree non accende il Tick dell'attore, `ClearPlanningPreview` svuota ogni slot di pianificazione senza toccare il
 * cursore e l'arco di vista, l'area di una cella sola e' la cella o niente, e il ventaglio arriva alla board fascia per fascia
 * (#4199). La resa (istanze e segmenti) e' in
 * `RTAreaBorderPlanningTests.cpp`; il rig sta in `RTAreaBorderPlanningSupport.h`.
 */

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderPlanningAreasAloneDoNotTurnTheTickOnTest,
	"RefactorTactics.AreaBorder.Planning.AreasAloneDoNotTurnTheTickOn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderPlanningAreasAloneDoNotTurnTheTickOnTest::RunTest(const FString&)
{
	using namespace RTAreaBorderPlanningTest;

	FPlanningRig Rig;
	if (!TestTrue(TEXT("premessa: la board, le sue due famiglie e i due line batcher"), Rig.IsReady())) { return false; }

	const TArray<FRTCellId> Island0 = IslandOf(0);
	const TArray<FRTCellId> Island1 = IslandOf(1);
	const TArray<FRTCellId> Island2 = IslandOf(2);
	ARTHexMapActor* Board = Rig.Board;

	TestFalse(TEXT("premessa: la board nasce a Tick spento"), Board->IsActorTickEnabled());

	// Il cursore e' un'istanza e non una linea (#4192, Task 7): da solo non accende il Tick. Che l'interruttore risponda lo
	// provano il percorso e la mira piu' sotto; con il cursore insieme a una linea, `Hover.CursorDoesNotKeepTheTickOn`.
	Board->SetHoveredCell(Island0[0], /*bValid=*/ true);
	TestFalse(TEXT("il cursore, che e' un'istanza, non accende il Tick"), Board->IsActorTickEnabled());
	Board->SetHoveredCell(Island0[0], /*bValid=*/ false);

	// Le sole aree: le raggiungibili (come chiede il Task), e ciascun'altra area migrata da sola. Ora le disegnano le
	// famiglie, che si riscrivono quando una richiesta cambia: niente da rifare a ogni fotogramma.
	Board->SetPreviewReachableCells(Island0);
	TestFalse(TEXT("le sole raggiungibili non accendono il Tick"), Board->IsActorTickEnabled());
	TestTrue(TEXT("...e ci sono: le famiglie le mostrano"), Rig.ShownCount() > 0);
	Board->ClearPlanningPreview();

	Board->SetPreviewReachableCells({}, Island0);
	TestFalse(TEXT("le sole oltre il residuo"), Board->IsActorTickEnabled());
	Board->ClearPlanningPreview();
	Board->SetPreviewRangeCells(Island0);
	TestFalse(TEXT("la sola portata armata"), Board->IsActorTickEnabled());
	Board->ClearPlanningPreview();
	Board->SetPreviewFocusAreas(Island0, Island1);
	TestFalse(TEXT("le due aree del fuoco"), Board->IsActorTickEnabled());
	Board->ClearPlanningPreview();
	Board->SetPreviewSkillRange(Island0, Island1, Island2);
	TestFalse(TEXT("i tre stati della portata"), Board->IsActorTickEnabled());
	Board->ClearPlanningPreview();
	Board->SetPreviewHitCells(Island0, Island1);
	TestFalse(TEXT("le colpite e le alleate"), Board->IsActorTickEnabled());
	Board->ClearPlanningPreview();
	Board->SetPreviewHoverHit(Island0, Island1, /*bPredicted=*/ false);
	TestFalse(TEXT("le colpite e le alleate sotto il cursore (#3512)"), Board->IsActorTickEnabled());
	Board->ClearPlanningPreview();

	// Le linee che restano si ridisegnano a ogni fotogramma, quindi il Tick serve: toglierle da `HasAnythingToDraw`
	// le farebbe sparire dal gioco, perche' il test del line batcher chiama `Tick` a mano e non se ne accorgerebbe.
	Board->SetPreviewPath({ Island0[0], Island0[1] });
	TestTrue(TEXT("il percorso, con la sua polilinea, accende il Tick"), Board->IsActorTickEnabled());
	Board->ClearPlanningPreview();
	Board->SetPreviewAttack(Island0[0], Island1[0], /*bValid=*/ true, /*bOriginPredicted=*/ false);
	TestTrue(TEXT("la mira accende il Tick"), Board->IsActorTickEnabled());
	Board->ClearPlanningPreview();
	Board->SetPreviewSightBlock(/*bBlocked=*/ true, Island0[0], Island1[0]);
	TestTrue(TEXT("il tiro interrotto accende il Tick"), Board->IsActorTickEnabled());
	Board->ClearPlanningPreview();
	TestFalse(TEXT("controllo: azzerata l'anteprima il Tick si spegne"), Board->IsActorTickEnabled());

	// La dissolvenza del velo e' lavoro per fotogramma: un setter di un'area, che ricalcola l'interruttore, non deve
	// spegnerla a meta'. Il velo con la memoria attenuata (la meccanica dissolve, come nei test del velo).
	Board->SetVeilMemoryAttenuatedForTest(true);
	Board->RebuildInstances();
	const FRTCellId Cell(0, 0, 0);
	const auto Knowledge = [](const TArray<FRTCellId>& Visible, const TArray<FRTCellId>& Explored)
	{
		FRTTeamKnowledge K;
		K.Version = FRTTeamKnowledge::CurrentVersion;
		K.TeamId = 0;
		K.TurnNumber = 1;
		K.VisibleCells = Visible;
		K.ExploredCells = Explored;
		return K;
	};
	Board->ApplyKnowledgeVeil(Knowledge({ Cell }, { Cell }));
	Board->ApplyKnowledgeVeil(Knowledge({}, { Cell }));
	if (!TestTrue(TEXT("premessa: la dissolvenza del velo e' in corso"), Board->GetVeilCellsInTransition() > 0)) { return false; }
	TestTrue(TEXT("premessa: il Tick e' acceso dalla dissolvenza"), Board->IsActorTickEnabled());

	Board->SetPreviewReachableCells(Island0);
	TestTrue(TEXT("con la dissolvenza in corso un'area impostata non spegne il Tick"), Board->IsActorTickEnabled());

	int32 Steps = 0;
	while (Board->GetVeilCellsInTransition() > 0 && Steps < 600)
	{
		Board->TickActor(1.f / 60.f, LEVELTICK_All, Board->PrimaryActorTick);
		++Steps;
	}
	TestEqual(TEXT("la dissolvenza arriva in fondo"), Board->GetVeilCellsInTransition(), 0);
	TestTrue(TEXT("e le raggiungibili sono ancora impostate"), Board->NumPreviewReachableCells() > 0);
	TestFalse(TEXT("finita la dissolvenza il Tick si spegne: le raggiungibili da sole non lo tengono acceso"),
		Board->IsActorTickEnabled());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderPlanningClearLeavesNoPlanningInstancesTest,
	"RefactorTactics.AreaBorder.Planning.ClearLeavesNoPlanningInstances",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderPlanningClearLeavesNoPlanningInstancesTest::RunTest(const FString&)
{
	using namespace RTAreaBorderTest;
	using namespace RTAreaBorderPlanningTest;

	FPlanningRig Rig;
	if (!TestTrue(TEXT("premessa: la board, le sue due famiglie e i due line batcher"), Rig.IsReady())) { return false; }

	// Il cursore e l'arco di vista NON sono anteprima di pianificazione: li tengono altri, e `ClearPlanningPreview` non li
	// tocca. Si impostano per primi, e le famiglie cosi' come stanno sono il testimone di cio' che deve restare.
	const FRTCellId HoverCell(3, -1, 0);
	FRTOverlayArea Hover;
	Hover.Meaning = ERTOverlayMeaning::Hover;
	Hover.Cells = { HoverCell };
	FRTOverlayArea Arc;
	Arc.Meaning = ERTOverlayMeaning::Vision;
	Arc.Cells = SevenAround(FRTCellId(-3, 3, 0));
	FRTAreaBorderPresenter& Presenter = Rig.Board->GetAreaBorderPresenter();
	Presenter.SetSlotArea(ERTAreaBorderSlot::Hover, Hover);
	Presenter.SetSlotArea(ERTAreaBorderSlot::EnemyArc, Arc);
	const TArray<FRTAreaBorderInstance> BehindOnlyHoverAndArc = Rig.Behind->GetShown();
	const TArray<FRTAreaBorderInstance> FrontOnlyHoverAndArc = Rig.Front->GetShown();
	if (!TestTrue(TEXT("premessa: il cursore e l'arco si vedono"),
			BehindOnlyHoverAndArc.Num() + FrontOnlyHoverAndArc.Num() > 0))
	{
		return false;
	}

	// Ogni slot di pianificazione, dal suo setter: ventaglio e oltre il residuo, portata armata, le due del fuoco, i tre
	// stati della portata, colpite e alleate, quelle sotto il cursore (#3512), percorso, origine dell'attacco e cella che blocca
	// il tiro.
	const TArray<FRTCellId> Island0 = IslandOf(0);
	const TArray<FRTCellId> Island1 = IslandOf(1);
	const TArray<FRTCellId> Island2 = IslandOf(2);
	const TArray<FRTCellId> Island3 = IslandOf(3);
	ARTHexMapActor* Board = Rig.Board;
	Board->SetPreviewReachableCells(Island0, Island1);
	Board->SetPreviewRangeCells(Island2);
	Board->SetPreviewFocusAreas(Island3, Island0);
	Board->SetPreviewSkillRange(Island1, Island2, Island3);
	Board->SetPreviewHitCells(Island0, { Island0[0] });
	Board->SetPreviewHoverHit(Island2, { Island2[0] }, /*bPredicted=*/ true);
	Board->SetPreviewPath({ Island1[0], Island1[1], Island1[2] });
	Board->SetPreviewAttack(Island2[0], Island3[0], /*bValid=*/ true, /*bOriginPredicted=*/ false);
	Board->SetPreviewSightBlock(/*bBlocked=*/ true, Island3[1], Island0[2]);
	TestTrue(TEXT("premessa: le famiglie mostrano piu' del solo cursore e arco"),
		Rig.ShownCount() > BehindOnlyHoverAndArc.Num() + FrontOnlyHoverAndArc.Num());

	Board->ClearPlanningPreview();

	// Restano ESATTAMENTE le istanze di prima: nessuna di pianificazione, e nessuna in meno fra quelle che non lo sono.
	TestTrue(TEXT("dietro: restano solo quelle dell'arco di vista"), Rig.Behind->GetShown() == BehindOnlyHoverAndArc);
	TestTrue(TEXT("davanti: resta solo quella del cursore"), Rig.Front->GetShown() == FrontOnlyHoverAndArc);

	// E non ritornano: un secondo azzeramento non cambia niente.
	Board->ClearPlanningPreview();
	TestEqual(TEXT("un secondo azzeramento lascia le istanze com'erano"), Rig.ShownCount(),
		BehindOnlyHoverAndArc.Num() + FrontOnlyHoverAndArc.Num());

	// I conti dell'attore dicono lo stesso: niente area di pianificazione rimasta nel modello.
	TestEqual(TEXT("e il modello e' vuoto"), Board->NumPreviewReachableCells() + Board->NumPreviewHitCells()
		+ Board->NumPreviewAllyHitCells() + Board->NumPreviewPathCells() + Board->GetPreviewHoverHitArea().Cells.Num()
		+ Board->GetPreviewHoverAllyArea().Cells.Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderPlanningTheFanReachesTheBoardBandByBandTest,
	"RefactorTactics.AreaBorder.Planning.TheFanReachesTheBoardBandByBand",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderPlanningTheFanReachesTheBoardBandByBandTest::RunTest(const FString&)
{
	using namespace RTAreaBorderPlanningTest;

	FPlanningRig Rig;
	if (!TestTrue(TEXT("premessa: la board, le sue due famiglie e i due line batcher"), Rig.IsReady())) { return false; }
	ARTHexMapActor* Board = Rig.Board;

	// Una cella per fascia, cosi' lontane fra loro che nessuna ha un lato in comune con un'altra: la prova e' del setter, non
	// della contesa. Il costo di ognuna e' il suo indice, per vedere che il costo arriva al getter dal ventaglio.
	const FRTCellId Cells[] = { FRTCellId(-5, 0, 0), FRTCellId(5, 0, 0), FRTCellId(0, 5, 0), FRTCellId(0, -5, 0),
		FRTCellId(5, -5, 0), FRTCellId(-5, 5, 0) };
	constexpr int32 NumBands = static_cast<int32>(ERTMoveBand::Count);
	static_assert(static_cast<int32>(UE_ARRAY_COUNT(Cells)) == NumBands, "una cella per fascia");
	FRTMovementFan Fan;
	TArray<FPlanningWant> Wants;
	for (int32 Band = 0; Band < NumBands; ++Band)
	{
		const ERTMoveBand MoveBand = static_cast<ERTMoveBand>(Band);
		Fan.Add(MoveBand, Cells[Band], /*Cost=*/ Band);
		// Il colore e' quello del significato della fascia; tratteggiati i due tratti in piu' oltre il primo (spec §5.2).
		const bool bDashed = MoveBand == ERTMoveBand::Chained || MoveBand == ERTMoveBand::ChainedAlt;
		Wants.Add(MakeWant({ Cells[Band] }, RTAreaBorderSlots::MeaningForBand(MoveBand, Fan.bChainedIsRun),
			ERTAreaBorderLayer::Base, bDashed));
	}

	Board->SetPreviewMovementFan(Fan);
	TestEqual(TEXT("la famiglia dietro ha sei istanze, una per fascia"), Rig.Behind->GetShown().Num(), NumBands);
	ExpectShown(*this, Rig, TEXT("il ventaglio a sei fasce"), Wants);

	// Il conto per significato: le tre fasce di corsa sono la corsa e i due tratti in piu'.
	TestEqual(TEXT("una cella silenziosa"), Board->NumPlanningPreviewCells(ERTOverlayMeaning::MovementSilent), 1);
	TestEqual(TEXT("una cella di movimento"), Board->NumPlanningPreviewCells(ERTOverlayMeaning::Movement), 1);
	TestEqual(TEXT("tre celle di corsa"), Board->NumPlanningPreviewCells(ERTOverlayMeaning::MovementRun), 3);
	TestEqual(TEXT("una cella che il residuo non paga"), Board->NumPlanningPreviewCells(ERTOverlayMeaning::MovementOverBudget), 1);

	// I getter del modello leggono il ventaglio: raggiungibile e' ogni fascia, pagata ogni fascia tranne quella che il residuo
	// non paga.
	const FRTCellId Unpaid = Cells[static_cast<int32>(ERTMoveBand::Unpaid)];
	for (int32 Band = 0; Band < NumBands; ++Band)
	{
		const FString Who = FString::Printf(TEXT("fascia %d"), Band);
		TestTrue(*(Who + TEXT(": raggiungibile")), Board->IsPreviewReachableCell(Cells[Band]));
		TestEqual(*(Who + TEXT(": oltre il residuo solo se e' quella che non si paga")),
			Board->IsPreviewOverBudgetCell(Cells[Band]), Cells[Band] == Unpaid);
		TestEqual(*(Who + TEXT(": il costo dal ventaglio")), Board->GetPreviewMoveCost(Cells[Band]), Band);
	}
	TestTrue(TEXT("le pagate sono le cinque fasce interne, nell'ordine d'ingresso"),
		Board->GetPreviewReachableCells() == TArray<FRTCellId>({ Cells[0], Cells[1], Cells[2], Cells[3], Cells[4] }));
	TestTrue(TEXT("quella oltre il residuo e' la sola che non si paga"),
		Board->GetPreviewOverBudgetCells() == TArray<FRTCellId>({ Unpaid }));
	TestEqual(TEXT("il ventaglio conta sei celle"), Board->NumPreviewReachableCells(), NumBands);

	// L'azzeramento spegne ogni fascia, sulla board e nel modello.
	Board->ClearPlanningPreview();
	TestEqual(TEXT("dopo l'azzeramento nessuna istanza di pianificazione"), Rig.ShownCount(), 0);
	TestEqual(TEXT("e il ventaglio e' vuoto"), Board->GetPreviewMovementFan().Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderPlanningTheTwoListFanIsMoveAndUnpaidTest,
	"RefactorTactics.AreaBorder.Planning.TheTwoListFanIsMoveAndUnpaid",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderPlanningTheTwoListFanIsMoveAndUnpaidTest::RunTest(const FString&)
{
	using namespace RTAreaBorderPlanningTest;

	FPlanningRig Rig;
	if (!TestTrue(TEXT("premessa: la board, le sue due famiglie e i due line batcher"), Rig.IsReady())) { return false; }
	ARTHexMapActor* Board = Rig.Board;

	// Il setter delle due liste, quello che l'anteprima chiama finche' non divide il ventaglio: le raggiungibili sono `Move`, le
	// altre `Unpaid`, e i costi arrivano dalla mappa data. Una cella senza costo risponde `INDEX_NONE`.
	const TArray<FRTCellId> Paid = IslandOf(0);
	const TArray<FRTCellId> Over = IslandOf(1);
	const TMap<FRTCellId, int32> Costs = { { Paid[0], 3 }, { Over[0], 7 } };
	Board->SetPreviewReachableCells(Paid, Over, Costs);

	const FRTMovementFan& Fan = Board->GetPreviewMovementFan();
	TestTrue(TEXT("le raggiungibili sono la fascia del movimento, nell'ordine dato"), Fan.CellsOf(ERTMoveBand::Move) == Paid);
	TestTrue(TEXT("le altre sono il tratto che il residuo non paga"), Fan.CellsOf(ERTMoveBand::Unpaid) == Over);
	TestEqual(TEXT("e nessun'altra fascia"), Fan.Num(), Paid.Num() + Over.Num());
	TestEqual(TEXT("il costo di una raggiungibile"), Board->GetPreviewMoveCost(Paid[0]), 3);
	TestEqual(TEXT("il costo di una oltre il residuo"), Board->GetPreviewMoveCost(Over[0]), 7);
	TestEqual(TEXT("una cella senza costo"), Board->GetPreviewMoveCost(Paid[1]), INDEX_NONE);

	// Sulla board, le due aree di sempre: verde e rosso cupo, ciascuna col suo perimetro.
	ExpectShown(*this, Rig, TEXT("il ventaglio a due liste"), {
		MakeWant(Paid, ERTOverlayMeaning::Movement), MakeWant(Over, ERTOverlayMeaning::MovementOverBudget) });
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderPlanningOneCellAreaIsTheCellOrNothingTest,
	"RefactorTactics.AreaBorder.Planning.OneCellAreaIsTheCellOrNothing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderPlanningOneCellAreaIsTheCellOrNothingTest::RunTest(const FString&)
{
	// L'origine dell'attacco e la cella che blocca il tiro sono una cella piu' un flag nell'attore: la funzione ne fa
	// un'area da passare allo slot, e il flag falso e' l'area vuota (che svuota lo slot).
	const FRTCellId Cell(2, -1, 0);
	const FRTOverlayArea Present = RTAreaBorderSlots::SingleCellArea(ERTOverlayMeaning::AttackOriginAim, true, Cell);
	TestTrue(TEXT("presente: la sola cella data"), Present.Cells == TArray<FRTCellId>({ Cell }));
	TestTrue(TEXT("presente: nel significato dato"), Present.Meaning == ERTOverlayMeaning::AttackOriginAim);

	const FRTOverlayArea Absent = RTAreaBorderSlots::SingleCellArea(ERTOverlayMeaning::Vision, false, Cell);
	TestEqual(TEXT("assente: nessuna cella, anche se una cella e' data"), Absent.Cells.Num(), 0);
	TestTrue(TEXT("assente: il significato resta quello dato"), Absent.Meaning == ERTOverlayMeaning::Vision);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
