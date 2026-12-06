// L'area sotto il cursore scritta dall'arbitro (#3512, fetta 3; [D-128]: l'hover annuncia cio' che il click esegue).
//
// 🔑 **Qui si prova il CABLAGGIO, non il giudizio**: che il giudizio accetti dove il click accetta e che `BlastFor` dia le celle che il
// click disegna lo provano `RTHoverTargetBenchTests.cpp` e `RTHoverTargetClickPathTests.cpp`. Qui si guida l'arbitro come `PlayerTick`
// (`UpdatePlanningOverlay`, dopo aver posato l'hover) e si legge che cosa la BOARD mostra sotto il cursore, quando lo ricalcola, e con
// quale certezza.
//
// ⚠️ **Il raggio non si inietta attraverso il controller**: l'arbitro chiama `RTHoverTarget::Judge`, il cui raggio senza viewport non
// colpisce niente. L'oracolo e' quindi il giudizio col cursore sul pavimento, e questi test usano un'azione che mira a terra
// (`Muiren.CircularTide`). Un bersaglio-unita' attraverso l'arbitro, col corpo iniettato da un host di prova, e' in
// `RTHoverAreaBodyTests.cpp`. Le uscite sono in `RTHoverAreaExitTests.cpp`.

#include "Misc/AutomationTest.h"
#include "Ability/RTActionData.h"
#include "Combat/RTHexCombatLibrary.h"
#include "Map/Actor/RTHexMapActor.h"
#include "Map/Actor/RTOverlayArea.h"
#include "Player/Overlay/RTHoverTarget.h"
#include "Player/RTPlayerController.h"
#include "Unit/RTUnit.h"
#include "Tests/Player/Overlay/RTHoverTargetBenchSupport.h"
#include "Tests/Shared/RTWorldFixtures.h"
#include "Tests/UI/HUD/RTSlotRefusalBenchSupport.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	/**
	 * Il banco con l'area armata e, fra le celle su cui la mostra, due le cui aree hanno celle colpite DIVERSE: la premessa che rende
	 * «le celle cambiano» non vacuo. Falso se una premessa manca; il chiamante distrugge il mondo.
	 */
	bool HoverWiringBench(FAutomationTestBase& Test, RTSlotRefusalBench::FSlotRefusalBench& B, FRTCellId& OutFirst,
		FRTCellId& OutSecond, TArray<FRTCellId>* OutRefused = nullptr)
	{
		using namespace RTHoverTargetBench;
		if (!Test.TestTrue(TEXT("banco di prova"), RTSlotRefusalBench::SetUpSlotRefusalBench(B)) || ArmHoverBenchArea(Test, B) == INDEX_NONE)
		{
			return false;
		}
		TArray<FRTCellId> Shown;
		TArray<FRTCellId> Refused;
		SplitHoverBenchCells(B, Shown, Refused);
		if (OutRefused)
		{
			*OutRefused = Refused;
		}
		for (const FRTCellId& A : Shown)
		{
			const FRTBlastPreview AreaA = ExpectedHoverArea(B, A);
			if (AreaA.HitCells.Num() == 0)
			{
				continue;
			}
			for (const FRTCellId& C : Shown)
			{
				const FRTBlastPreview AreaC = ExpectedHoverArea(B, C);
				if (AreaC.HitCells.Num() > 0 && AreaA.HitCells != AreaC.HitCells)
				{
					OutFirst = A;
					OutSecond = C;
					return true;
				}
			}
		}
		return Test.TestTrue(TEXT("premessa: due celle accettate con aree diverse"), false);
	}
}

/**
 * 🔴 **L'AREA SEGUE IL CURSORE**: su una cella che il click accetterebbe la board mostra le celle di `BlastFor`, su un'altra cella
 * accettata le celle cambiano, su una cella che la porta del click rifiuta non c'e' niente — e li' il click non dichiara niente. Per
 * tutto il tempo l'anteprima del bersaglio DICHIARATO resta vuota: l'area sotto il cursore e' un dato suo.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTHoverAreaFollowsTheCursorTest,
	"RefactorTactics.HoverArea.TheAreaFollowsTheCursor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTHoverAreaFollowsTheCursorTest::RunTest(const FString&)
{
	using namespace RTHoverTargetBench;
	RTSlotRefusalBench::FSlotRefusalBench B;
	FRTCellId First;
	FRTCellId Second;
	TArray<FRTCellId> Refused;
	if (!HoverWiringBench(*this, B, First, Second, &Refused) || !TestTrue(TEXT("premessa: una cella rifiutata"), Refused.Num() > 0))
	{
		RTWorldFixtures::DestroyWorld(B.World);
		return false;
	}
	const FRTBlastPreview AreaFirst = ExpectedHoverArea(B, First);
	const FRTBlastPreview AreaSecond = ExpectedHoverArea(B, Second);

	HoverBenchTick(B, First);
	BoardHoverIs(*this, TEXT("prima cella accettata"), B.MapActor, AreaFirst);
	TestEqual(TEXT("prima cella: l'anteprima dichiarata resta vuota"), B.MapActor->NumPreviewHitCells(), 0);

	HoverBenchTick(B, Second);
	BoardHoverIs(*this, TEXT("seconda cella accettata"), B.MapActor, AreaSecond);

	HoverBenchTick(B, Refused[0]);
	BoardHoverIsEmpty(*this, TEXT("cella rifiutata"), B.MapActor);
	TestEqual(TEXT("cella rifiutata: l'anteprima dichiarata resta vuota"), B.MapActor->NumPreviewHitCells(), 0);
	if (ResetHoverBenchPlan(*this, B.Mine, TEXT("cella rifiutata")))
	{
		B.PC->HandleClickOnCellForTest(Refused[0]);
		TestFalse(TEXT("cella rifiutata: e il click li' non dichiara niente"), DeclaresATarget(B.Mine));
	}

	RTWorldFixtures::DestroyWorld(B.World);
	return true;
}

/**
 * ⚡ **SPOSTARE IL CURSORE RIFA' SOLO L'AREA** (guardia del criterio di `#711`): ogni cambio di cella e' un ricalcolo dell'arbitro e
 * nessun ricalcolo del piano; due aggiornamenti sulla stessa cella non ricalcolano niente, e l'area resta com'era.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTHoverAreaRedoesOnlyTheAreaTest,
	"RefactorTactics.HoverArea.MovingTheCursorRedoesOnlyTheArea",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTHoverAreaRedoesOnlyTheAreaTest::RunTest(const FString&)
{
	using namespace RTHoverTargetBench;
	RTSlotRefusalBench::FSlotRefusalBench B;
	FRTCellId First;
	FRTCellId Second;
	TArray<FRTCellId> Refused;
	if (!HoverWiringBench(*this, B, First, Second, &Refused) || !TestTrue(TEXT("premessa: una cella rifiutata"), Refused.Num() > 0))
	{
		RTWorldFixtures::DestroyWorld(B.World);
		return false;
	}
	HoverBenchTick(B, First);
	const TPair<const TCHAR*, FRTCellId> Moves[] = {
		{ TEXT("su un'altra cella accettata"), Second }, { TEXT("su una cella rifiutata"), Refused[0] }, { TEXT("di nuovo accettata"), Second },
	};
	for (const TPair<const TCHAR*, FRTCellId>& Move : Moves)
	{
		const int32 Computations = B.PC->GetPlanningOverlayComputations();
		const int32 PlanComputations = B.PC->GetPlanningOverlayPlanComputations();
		HoverBenchTick(B, Move.Value);
		TestEqual(FString::Printf(TEXT("%s: un ricalcolo"), Move.Key), B.PC->GetPlanningOverlayComputations(), Computations + 1);
		TestEqual(FString::Printf(TEXT("%s: e nessun ricalcolo del piano"), Move.Key), B.PC->GetPlanningOverlayPlanComputations(),
			PlanComputations);
	}

	const TArray<FRTCellId> Shown = B.MapActor->GetPreviewHoverHitArea().Cells;
	const int32 Computations = B.PC->GetPlanningOverlayComputations();
	const int32 PlanComputations = B.PC->GetPlanningOverlayPlanComputations();
	if (TestTrue(TEXT("premessa: l'area e' accesa"), Shown.Num() > 0))
	{
		B.PC->UpdatePlanningOverlay();
		B.PC->UpdatePlanningOverlay();
		TestEqual(TEXT("due aggiornamenti sulla stessa cella non ricalcolano"), B.PC->GetPlanningOverlayComputations(), Computations);
		TestEqual(TEXT("ne' il piano"), B.PC->GetPlanningOverlayPlanComputations(), PlanComputations);
		TestTrue(TEXT("e l'area resta com'era"), B.MapActor->GetPreviewHoverHitArea().Cells == Shown);
	}

	RTWorldFixtures::DestroyWorld(B.World);
	return true;
}

/**
 * 🔴 **IL CLICK TRASFORMA L'AREA SOTTO IL CURSORE IN QUELLA DICHIARATA**: dopo il click accettato sulla cella l'area sotto il cursore e'
 * vuota (il bersaglio ora e' dichiarato), subito e al tick dopo, e l'anteprima dichiarata ha le celle che l'area aveva un attimo prima.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTHoverAreaTheClickDeclaresItTest,
	"RefactorTactics.HoverArea.TheClickTurnsTheHoverAreaIntoTheDeclaredOne",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTHoverAreaTheClickDeclaresItTest::RunTest(const FString&)
{
	using namespace RTHoverTargetBench;
	RTSlotRefusalBench::FSlotRefusalBench B;
	FRTCellId First;
	FRTCellId Second;
	if (!HoverWiringBench(*this, B, First, Second))
	{
		RTWorldFixtures::DestroyWorld(B.World);
		return false;
	}
	const FRTBlastPreview Area = ExpectedHoverArea(B, First);
	HoverBenchTick(B, First);
	if (!BoardHoverIs(*this, TEXT("premessa, prima del click"), B.MapActor, Area)
		|| !TestEqual(TEXT("premessa: prima del click non c'e' niente di dichiarato"), B.MapActor->NumPreviewHitCells(), 0))
	{
		RTWorldFixtures::DestroyWorld(B.World);
		return false;
	}

	B.PC->HandleClickOnCellForTest(First);
	if (TestTrue(TEXT("il click dichiara la cella"), DeclaresCell(B.Mine, First)))
	{
		BoardHoverIsEmpty(*this, TEXT("subito dopo il click"), B.MapActor);
		BoardShowsBlast(*this, TEXT("l'anteprima dichiarata"), B.MapActor, Area);
		B.PC->UpdatePlanningOverlay();
		BoardHoverIsEmpty(*this, TEXT("al tick dopo"), B.MapActor);
		const FRTHoverTargetView View = B.PC->GetHoverTargetView();
		TestTrue(TEXT("la vista dice: il click accetterebbe, ma il bersaglio e' gia' dichiarato"), View.bAccepted && View.bTargetDeclared);
	}

	RTWorldFixtures::DestroyWorld(B.World);
	return true;
}

/**
 * 🔑 **LA VISTA CHE L'HUD LEGGE E' QUELLA DELL'ARBITRO**: dopo un aggiornamento `GetHoverTargetView()` e' la vista con cui l'area e' stata
 * scritta; col cursore spostato e senza aggiornamento resta quella (si legge, non si rigiudica); dopo l'aggiornamento e' quella nuova.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTHoverAreaHudViewTest,
	"RefactorTactics.HoverArea.TheViewTheHudReadsIsTheArbiterS",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTHoverAreaHudViewTest::RunTest(const FString&)
{
	using namespace RTHoverTargetBench;
	RTSlotRefusalBench::FSlotRefusalBench B;
	FRTCellId First;
	FRTCellId Second;
	if (!HoverWiringBench(*this, B, First, Second))
	{
		RTWorldFixtures::DestroyWorld(B.World);
		return false;
	}
	HoverBenchTick(B, First);
	const FRTHoverTargetView AtFirst = B.PC->GetHoverTargetView();
	TestTrue(TEXT("premessa: la vista mostra l'area"), AtFirst.ShowsArea());
	TestTrue(TEXT("dopo il tick e' la vista del giudizio"), AtFirst == JudgeOnBench(B, nullptr));
	BoardHoverIs(*this, TEXT("prima cella: l'area e' quella della vista"), B.MapActor, RTHoverTarget::BlastFor(B.World, *B.Mine, AtFirst));

	B.MapActor->SetHoveredCell(Second, /*bValid=*/ true);
	TestFalse(TEXT("controllo: sulla cella nuova il giudizio e' un altro"), JudgeOnBench(B, nullptr) == AtFirst);
	TestTrue(TEXT("senza tick l'HUD legge ancora la vista dell'ultimo aggiornamento"), B.PC->GetHoverTargetView() == AtFirst);

	B.PC->UpdatePlanningOverlay();
	const FRTHoverTargetView AtSecond = B.PC->GetHoverTargetView();
	TestFalse(TEXT("col tick la vista cambia"), AtSecond == AtFirst);
	TestTrue(TEXT("ed e' il giudizio della cella nuova"), AtSecond == JudgeOnBench(B, nullptr));
	BoardHoverIs(*this, TEXT("seconda cella: l'area e' quella della vista"), B.MapActor, RTHoverTarget::BlastFor(B.World, *B.Mine, AtSecond));

	RTWorldFixtures::DestroyWorld(B.World);
	return true;
}

/**
 * 🔴 **UN RICALCOLO DEL PIANO NON SPEGNE L'AREA**: col cursore fermo su una cella accettata, un ricalcolo del piano
 * (`RefreshPlanningOverlay`, cio' che chiama chi cambia il piano) lascia l'area con le stesse celle. ⚠️ L'arbitro scrive l'area DOPO i
 * rami del piano: se la scrivesse prima, un reset che la azzera (`ClearPlanningPreview`) la spegnerebbe fino alla cella dopo. Oggi il
 * ramo del piano con un'unita' non la azzera: questo test e' la guardia del giorno in cui un ramo del piano lo facesse.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTHoverAreaPlanRefreshTest,
	"RefactorTactics.HoverArea.APlanRefreshKeepsItOn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTHoverAreaPlanRefreshTest::RunTest(const FString&)
{
	using namespace RTHoverTargetBench;
	RTSlotRefusalBench::FSlotRefusalBench B;
	FRTCellId First;
	FRTCellId Second;
	if (!HoverWiringBench(*this, B, First, Second))
	{
		RTWorldFixtures::DestroyWorld(B.World);
		return false;
	}
	HoverBenchTick(B, First);
	const TArray<FRTCellId> Hit = B.MapActor->GetPreviewHoverHitArea().Cells;
	const TArray<FRTCellId> Ally = B.MapActor->GetPreviewHoverAllyArea().Cells;
	if (TestTrue(TEXT("premessa: l'area e' accesa"), Hit.Num() > 0))
	{
		const int32 PlanComputations = B.PC->GetPlanningOverlayPlanComputations();
		B.PC->RefreshPlanningOverlay(B.Mine);
		TestEqual(TEXT("premessa: il piano e' stato ricalcolato"), B.PC->GetPlanningOverlayPlanComputations(), PlanComputations + 1);
		TestTrue(TEXT("dopo il ricalcolo del piano l'area ha le stesse celle"),
			B.MapActor->GetPreviewHoverHitArea().Cells == Hit && B.MapActor->GetPreviewHoverAllyArea().Cells == Ally);
		B.PC->UpdatePlanningOverlay();
		TestTrue(TEXT("e anche al tick dopo"), B.MapActor->GetPreviewHoverHitArea().Cells == Hit);
	}

	RTWorldFixtures::DestroyWorld(B.World);
	return true;
}

/**
 * 🔑 **UNO SCATTO PIANIFICATO RENDE L'AREA UNA PREVISIONE**: con lo scatto di Muiren (`Hero.Muiren.FluidTrail`) pianificato l'area mira
 * da dove lo scatto arrivera' (`bOriginFromPlannedDash`), e la board la segna `Predicted`; senza scatto `Confirmed`. La certezza la decide
 * `RTHoverTarget::IsPredicted`, che l'arbitro chiama.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTHoverAreaDashPredictedTest,
	"RefactorTactics.HoverArea.APlannedDashMakesItPredicted",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTHoverAreaDashPredictedTest::RunTest(const FString&)
{
	using namespace RTHoverTargetBench;
	RTSlotRefusalBench::FSlotRefusalBench B;
	FRTCellId First;
	FRTCellId Second;
	if (!HoverWiringBench(*this, B, First, Second))
	{
		RTWorldFixtures::DestroyWorld(B.World);
		return false;
	}
	const auto CertaintyIs = [this, &B](const TCHAR* What, ERTOverlayCertainty Expected)
	{
		TestTrue(FString::Printf(TEXT("%s: la certezza delle colpite"), What), B.MapActor->GetPreviewHoverHitArea().Certainty == Expected);
		TestTrue(FString::Printf(TEXT("%s: e delle alleate"), What), B.MapActor->GetPreviewHoverAllyArea().Certainty == Expected);
	};

	const FRTBlastPreview Still = ExpectedHoverArea(B, First);
	HoverBenchTick(B, First);
	if (TestFalse(TEXT("senza scatto, premessa: l'origine non viene da uno scatto"), Still.bOriginFromPlannedDash)
		&& BoardHoverIs(*this, TEXT("senza scatto"), B.MapActor, Still))
	{
		CertaintyIs(TEXT("senza scatto"), ERTOverlayCertainty::Confirmed);
	}

	int32 Dash = INDEX_NONE;
	for (int32 i = 0; i < B.Mine->NumAbilities(); ++i)
	{
		const URTActionData* A = B.Mine->GetAbility(i);
		Dash = (Dash == INDEX_NONE && A && A->Def.ActionId == FName(TEXT("Hero.Muiren.FluidTrail"))) ? i : Dash;
	}
	const FRTCellId DashCell(-1, 1, 0); // accanto a Muiren, in mappa e libera
	B.Mine->SetPlannedDash(Dash, DashCell);
	B.PC->RefreshPlanningOverlay(B.Mine);
	TArray<FRTCellId> Shown;
	TArray<FRTCellId> Refused;
	SplitHoverBenchCells(B, Shown, Refused);
	const FRTBlastPreview Dashed = Shown.Num() > 0 ? ExpectedHoverArea(B, Shown[0]) : FRTBlastPreview();
	if (TestTrue(TEXT("con lo scatto, premessa: lo scatto e' nel kit e si compie"), Dash != INDEX_NONE && B.Mine->PlannedDashMoves())
		&& TestTrue(TEXT("con lo scatto, premessa: una cella mostra l'area"), Shown.Num() > 0)
		&& TestTrue(TEXT("con lo scatto, premessa: l'area mira dallo scatto, e ha celle"),
			Dashed.bOriginFromPlannedDash && Dashed.Origin == DashCell && Dashed.HitCells.Num() > 0))
	{
		HoverBenchTick(B, Shown[0]);
		if (BoardHoverIs(*this, TEXT("con lo scatto"), B.MapActor, Dashed))
		{
			CertaintyIs(TEXT("con lo scatto"), ERTOverlayCertainty::Predicted);
		}
	}

	// Controllo: tolto lo scatto, la stessa cella di prima torna confermata.
	B.Mine->ClearPlannedDash();
	B.PC->RefreshPlanningOverlay(B.Mine);
	HoverBenchTick(B, First);
	if (BoardHoverIs(*this, TEXT("tolto lo scatto"), B.MapActor, Still))
	{
		CertaintyIs(TEXT("tolto lo scatto"), ERTOverlayCertainty::Confirmed);
	}

	RTWorldFixtures::DestroyWorld(B.World);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
