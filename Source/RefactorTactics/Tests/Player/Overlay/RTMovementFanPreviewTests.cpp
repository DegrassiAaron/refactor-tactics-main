// #4199, fetta 2 di #4191 — **l'anteprima divide il ventaglio in fasce, per costo**: dopo `RTPlanningPreview::Refresh`, su un'unita'
// vera, ogni cella del ventaglio sta nella fascia del costo del percorso che un click comporrebbe: i confini ai tetti, la cella cara,
// i waypoint gia' posati. I casi che dipendono dallo stato dell'unita' (Sneak dichiarato, tratti in piu', riserva, azione armata,
// residuo, corsa negata) stanno in `RTMovementFanStateTests.cpp`; gli aiuti comuni in `RTMovementFanPreviewSupport.h`.
//
// I tetti si leggono dall'unita' (`MoveBudgetForLegs`) e dalla libreria dei profili (`FindProfile(...).ResolveMoveBudget`), mai si
// scrivono qui. Il banco e' quello dell'anteprima del costo (`RTApPreviewBenchSupport.h`): un'arena piatta, dove il costo di una cella
// e' la sua distanza; ogni test lo controlla come premessa sulle celle che legge, cosi' un banco cambiato fa fallire la premessa e non
// l'asserto.

#include "Misc/AutomationTest.h"
#include "Ability/RTActionData.h"
#include "Ability/RTMovementProfileLibrary.h"
#include "Combat/RTCombatLibrary.h"   // UnbalancedDurationTurns: la corsa negata, come la applica `RTUnbalancedProneTests`
#include "Core/RTGameplayTags.h"
#include "Map/RTCellId.h"
#include "Map/RTHexCellData.h"
#include "Map/RTHexLibrary.h"
#include "Map/RTHexMapAsset.h"
#include "Map/Actor/RTHexMapActor.h"
#include "Map/Overlay/RTAreaBorderComponent.h"
#include "Map/Overlay/RTAreaBorderSlots.h"
#include "Map/Overlay/RTMovementFan.h"
#include "Player/Overlay/RTMovementBands.h"
#include "Player/Overlay/RTPlanningPreview.h"
#include "Player/RTPlayerController.h"
#include "Turn/Actions/RTPlanValidationLibrary.h"
#include "UI/HUD/Hover/RTMoveClickLabel.h" // l'etichetta della cella sotto il cursore, nella corsa negata (#4199 F1)
#include "Unit/RTUnit.h"
#include "Tests/Map/Overlay/RTAreaBorderTestSupport.h"
#include "Tests/Shared/RTAbilityFixtures.h"
#include "Tests/UI/HUD/RTApPreviewBenchSupport.h"
#include "Tests/Player/Overlay/RTMovementFanPreviewSupport.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	using RTMovementFanPreview::FanPreviewBandName;
	using RTMovementFanPreview::FanPreviewCeiling;
	using RTMovementFanPreview::FanPreviewRow;
	using RTMovementFanPreview::FanPreviewBandIs;
	using RTMovementFanPreview::FanPreviewCostIs;
}

/**
 * **Sulla riga dritta il costo cambia fascia ai tetti**: l'ultima cella entro il tetto di `Sneak` e' `Silent` e la successiva
 * `Move`; l'ultima entro il tetto di `Move` e' `Move` e la successiva `Run`. E ogni cella del ventaglio sta nella fascia che
 * `BandForCost` da' al suo costo: l'anteprima non decide niente che la regola pura non dica.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTFanHasThreeBandsByCostTest,
	"RefactorTactics.ScreenHud.FanHasThreeBandsByCost",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTFanHasThreeBandsByCostTest::RunTest(const FString&)
{
	using namespace RTApPreviewBench;
	FApPreviewBench B = MakeApPreviewBench();
	if (!TestTrue(TEXT("il banco esiste"), B.IsValid()))
	{
		DestroyApPreviewBench(B);
		return false;
	}
	const int32 Sneak = FanPreviewCeiling(URTMovementProfileLibrary::ProfileSneak, *B.Unit);
	const int32 Walk = FanPreviewCeiling(URTMovementProfileLibrary::ProfileMove, *B.Unit);
	const int32 FirstLeg = B.Unit->MoveBudgetForLegs(1);
	const int32 Paid = B.Unit->AffordableMoveLegs();
	// Senza tetti distinti e crescenti i confini sotto non separerebbero niente; e la corsa deve essere pagata.
	if (!TestTrue(TEXT("premessa: 0 < Sneak < Move < primo tratto"), 0 < Sneak && Sneak < Walk && Walk < FirstLeg)
		|| !TestTrue(TEXT("premessa: il click posa un waypoint"), B.Unit->WaypointClickIsOpen())
		|| !TestTrue(TEXT("premessa: il residuo paga il primo tratto"), Paid >= 1))
	{
		DestroyApPreviewBench(B);
		return false;
	}
	B.PC->RefreshPlanningOverlay(B.Unit);

	const TArray<FRTCellId> Row = FanPreviewRow(B.Unit->Cell, Walk + 1);
	for (const int32 Step : { Sneak, Sneak + 1, Walk, Walk + 1 })
	{
		FanPreviewCostIs(*this, B.Map, Row[Step], Step);
	}
	FanPreviewBandIs(*this, TEXT("l'ultima entro il tetto di Sneak"), B.Map, Row[Sneak], ERTMoveBand::Silent);
	FanPreviewBandIs(*this, TEXT("la successiva"), B.Map, Row[Sneak + 1], ERTMoveBand::Move);
	FanPreviewBandIs(*this, TEXT("l'ultima entro il tetto di Move"), B.Map, Row[Walk], ERTMoveBand::Move);
	FanPreviewBandIs(*this, TEXT("la successiva"), B.Map, Row[Walk + 1], ERTMoveBand::Run);

	// Ogni cella, non solo la riga: la fascia e' quella che la regola pura da' al costo che il ventaglio porta.
	const FRTMovementFan& Fan = B.Map->GetPreviewMovementFan();
	const RTMovementBands::FRTMoveBandInputs In = RTMovementBands::InputsFor(*B.Unit, B.Unit->MoveBudgetForLegs(Paid));
	int32 Wrong = 0;
	for (int32 Index = 0; Index < static_cast<int32>(ERTMoveBand::Count); ++Index)
	{
		const ERTMoveBand Band = static_cast<ERTMoveBand>(Index);
		for (const FRTCellId& Cell : Fan.CellsOf(Band))
		{
			const ERTMoveBand Expected = RTMovementBands::BandForCost(B.Map->GetPreviewMoveCost(Cell), In);
			if (Expected != Band && ++Wrong <= 3)
			{
				AddError(FString::Printf(TEXT("%s a costo %d: fascia %s, BandForCost dice %s"), *Cell.ToString(),
					B.Map->GetPreviewMoveCost(Cell), FanPreviewBandName(Band), FanPreviewBandName(Expected)));
			}
		}
	}
	TestTrue(TEXT("premessa: il ventaglio ha celle"), Fan.Num() > 0);
	TestEqual(TEXT("ogni cella del ventaglio sta nella fascia di BandForCost del suo costo"), Wrong, 0);
	DestroyApPreviewBench(B);
	return true;
}

/**
 * **La fascia e' del costo, non della distanza**: un sovrapprezzo di occupazione sull'ultima cella `Silent` della riga la porta oltre
 * il tetto di `Sneak`, e la cella diventa `Move`. Il controllo positivo e' la stessa cella prima del sovrapprezzo.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTACostlyCellMovesTheBandTest,
	"RefactorTactics.ScreenHud.ACostlyCellMovesTheBand",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTACostlyCellMovesTheBandTest::RunTest(const FString&)
{
	using namespace RTApPreviewBench;
	FApPreviewBench B = MakeApPreviewBench();
	if (!TestTrue(TEXT("il banco esiste"), B.IsValid()) || !TestNotNull(TEXT("la mappa ha l'asset"), B.Map->MapAsset.Get()))
	{
		DestroyApPreviewBench(B);
		return false;
	}
	const int32 Sneak = FanPreviewCeiling(URTMovementProfileLibrary::ProfileSneak, *B.Unit);
	const FRTCellId Cara = FanPreviewRow(B.Unit->Cell, Sneak)[Sneak];
	B.PC->RefreshPlanningOverlay(B.Unit);
	FanPreviewCostIs(*this, B.Map, Cara, Sneak);
	FanPreviewBandIs(*this, TEXT("controllo: senza sovrapprezzo l'ultima entro il tetto di Sneak"), B.Map, Cara, ERTMoveBand::Silent);

	// Come `SetSurcharge` in `Tests/Map/RTHexOccupancyTests.cpp`: entrare nella cella costa un Movement Point in piu'.
	const FRTHexCellData* Dati = B.Map->MapAsset->FindCell(Cara);
	if (!TestNotNull(TEXT("premessa: la cella e' nell'arena"), Dati))
	{
		DestroyApPreviewBench(B);
		return false;
	}
	FRTHexCellData Stretta = *Dati;
	Stretta.OccupancySurcharge = 1;
	B.Map->MapAsset->AddOrUpdateCell(Stretta);
	B.PC->RefreshPlanningOverlay(B.Unit);

	if (!TestEqual(TEXT("premessa: il sovrapprezzo porta la cella oltre il tetto di Sneak"), B.Map->GetPreviewMoveCost(Cara), Sneak + 1))
	{
		DestroyApPreviewBench(B);
		return false;
	}
	FanPreviewBandIs(*this, TEXT("con il sovrapprezzo la stessa cella"), B.Map, Cara, ERTMoveBand::Move);
	DestroyApPreviewBench(B);
	return true;
}

/**
 * **I waypoint gia' posati contano nella fascia**: il ventaglio riparte dall'ultimo waypoint, e il costo di una cella e' quello del
 * percorso intero. Con un waypoint sul tetto di `Move`, un suo vicino fuori dal percorso, alla stessa distanza dall'unita' (che da li'
 * sarebbe `Move`), costa un passo in piu' del tetto ed e' `Run`.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTWaypointsCountInTheBandTest,
	"RefactorTactics.ScreenHud.WaypointsCountInTheBand",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTWaypointsCountInTheBandTest::RunTest(const FString&)
{
	using namespace RTApPreviewBench;
	FApPreviewBench B = MakeApPreviewBench();
	if (!TestTrue(TEXT("il banco esiste"), B.IsValid()))
	{
		DestroyApPreviewBench(B);
		return false;
	}
	const int32 Walk = FanPreviewCeiling(URTMovementProfileLibrary::ProfileMove, *B.Unit);
	if (!TestTrue(TEXT("premessa: il tetto di Move e' sotto il primo tratto"), 0 < Walk && Walk < B.Unit->MoveBudgetForLegs(1)))
	{
		DestroyApPreviewBench(B);
		return false;
	}
	const FRTCellId Waypoint = FanPreviewRow(B.Unit->Cell, Walk)[Walk];
	// Il contrasto: il ventaglio prima del waypoint, copiato perche' il click lo rinfresca.
	B.PC->RefreshPlanningOverlay(B.Unit);
	const FRTMovementFan Prima = B.Map->GetPreviewMovementFan();
	B.PC->HandleClickOnCellForTest(Waypoint);
	if (!TestEqual(TEXT("premessa: il waypoint si posa"), B.Unit->GetPlan().PlannedWaypoints().Num(), 1)
		|| !TestEqual(TEXT("premessa: e costa il tetto di Move"), B.Unit->GetPlan().PlannedPathCost(), Walk))
	{
		DestroyApPreviewBench(B);
		return false;
	}
	B.PC->RefreshPlanningOverlay(B.Unit);

	const TArray<FRTCellId> Vicini = URTHexLibrary::Neighbors(Waypoint);
	const FRTCellId* Vicino = Vicini.FindByPredicate([&B, Walk](const FRTCellId& Cell)
	{
		return URTHexLibrary::HexDistance(B.Unit->Cell, Cell) == Walk && !B.Unit->GetPlan().PlannedPath().Contains(Cell);
	});
	if (!TestNotNull(TEXT("premessa: il waypoint ha un vicino fuori dal percorso, a distanza pari al tetto di Move"), Vicino))
	{
		DestroyApPreviewBench(B);
		return false;
	}
	const FRTCellId Cella = *Vicino;
	// Il controllo di contrasto: prima del waypoint la stessa cella costa il tetto di Move e sta nel movimento. E' il waypoint, non la
	// cella, a portarla nella corsa.
	const TOptional<ERTMoveBand> PrimaDelWaypoint = Prima.BandOf(Cella);
	TestEqual(TEXT("controllo: prima del waypoint la cella costa il tetto di Move"), Prima.CostOf(Cella), Walk);
	TestTrue(*FString::Printf(TEXT("controllo: prima del waypoint la cella e' Move, letta %s"), FanPreviewBandName(PrimaDelWaypoint)),
		PrimaDelWaypoint.IsSet() && PrimaDelWaypoint.GetValue() == ERTMoveBand::Move);
	FanPreviewCostIs(*this, B.Map, Cella, Walk + 1);
	FanPreviewBandIs(*this, TEXT("il vicino del waypoint, oltre il tetto di Move"), B.Map, Cella, ERTMoveBand::Run);
	DestroyApPreviewBench(B);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
