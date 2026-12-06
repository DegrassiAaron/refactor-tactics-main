// Le uscite dell'area sotto il cursore (#3512, fetta 3): dove il click non poserebbe il bersaglio, o la mappa non e' del piano,
// l'arbitro la scrive vuota. Il cablaggio che la accende e' in `RTHoverAreaWiringTests.cpp`, con la stessa avvertenza: il raggio non si
// inietta attraverso il controller, e questi test usano un'azione che mira a terra (`Muiren.CircularTide`).
//
// 🔑 **Ogni uscita ha la sua premessa e il suo ritorno**: prima dell'uscita l'area e' accesa, dopo e' vuota, e tolta l'uscita torna. Senza
// il ritorno un'uscita che spegnesse per sempre passerebbe per giusta, e la premessa dell'uscita dopo non varrebbe niente.

#include "Misc/AutomationTest.h"
#include "Camera/RTCameraGestures.h"
#include "Combat/RTHexCombatLibrary.h"
#include "Kismet/GameplayStatics.h"
#include "Map/Actor/RTHexMapActor.h"
#include "Map/RTHexCellData.h"
#include "Map/RTHexMapAsset.h"
#include "Perception/RTTeamKnowledge.h"
#include "Player/RTPlayerController.h"
#include "Player/RTPointerInteraction.h"
#include "Turn/RTTurnManager.h"
#include "Unit/RTUnit.h"
#include "Tests/Player/Overlay/RTHoverTargetBenchSupport.h"
#include "Tests/Shared/RTWorldFixtures.h"
#include "Tests/UI/HUD/RTSlotRefusalBenchSupport.h"

#if WITH_DEV_AUTOMATION_TESTS

/**
 * 🔴 **OGNI USCITA SPEGNE L'AREA SOTTO IL CURSORE**, col cursore fermo sulla stessa cella accettata: disarmare l'azione; uscire da
 * `Targeting` con l'azione ancora armata (il selettore del verso: la mappa resta del piano, la vista e' quella di default); la barra che
 * diventa in sola lettura (un nemico fissato nella scheda); `Ctrl` tenuto (il click sarebbe un gesto della camera); l'unita' selezionata
 * che cade; la fine della pianificazione, cioe' il reset che il commit chiama (`HandleLockInCommitted` -> `RefreshPlanningOverlay(nullptr)`),
 * guardato SUBITO e senza tick — il tick dopo la riaccende, perche' sul banco lo stato dice ancora pianificazione —; e per ultima
 * nessuna unita' selezionata. Dopo ogni uscita anche la vista che l'HUD legge non mostra l'area, e dove la mappa non e' piu' del piano
 * (KO, il reset del commit, nessuna selezione) e' quella di default: la vista da cui la board e' stata disegnata.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTHoverAreaEveryExitTest,
	"RefactorTactics.HoverArea.EveryExitTurnsItOff",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTHoverAreaEveryExitTest::RunTest(const FString&)
{
	using namespace RTHoverTargetBench;
	RTSlotRefusalBench::FSlotRefusalBench B;
	const int32 Area = TestTrue(TEXT("banco di prova"), RTSlotRefusalBench::SetUpSlotRefusalBench(B)) ? ArmHoverBenchArea(*this, B) : INDEX_NONE;
	TArray<FRTCellId> Shown;
	TArray<FRTCellId> Refused;
	if (Area != INDEX_NONE)
	{
		SplitHoverBenchCells(B, Shown, Refused);
	}
	if (Area == INDEX_NONE || !TestTrue(TEXT("premessa: una cella che mostra l'area"), Shown.Num() > 0))
	{
		RTWorldFixtures::DestroyWorld(B.World);
		return false;
	}
	const FRTBlastPreview Expected = ExpectedHoverArea(B, Shown[0]);
	const auto IsLit = [this, &B, &Expected](const FString& What)
	{
		return TestTrue(What + TEXT(": premessa, l'area ha celle"), Expected.HitCells.Num() > 0)
			&& BoardHoverIs(*this, What, B.MapActor, Expected);
	};
	HoverBenchTick(B, Shown[0]);

	const int32 Health = B.Mine->Health;
	struct FHoverAreaExit
	{
		const TCHAR* Name;
		TFunction<bool()> Leave; // applica l'uscita e ne asserisce la premessa
		TFunction<void()> Back;  // la toglie
		bool bBoardLeavesThePlan; // la mappa non e' piu' del piano: la vista che l'HUD legge e' quella di default
	};
	const FHoverAreaExit Exits[] = {
		{ TEXT("disarmare l'azione"),
			[this, &B, Area]() { B.PC->ArmKitAbility(Area); return TestEqual(TEXT("disarmare: niente armato"), B.Mine->SelectedAbilityIndex, INDEX_NONE); },
			[&B, Area]() { B.PC->ArmKitAbility(Area); }, false },
		{ TEXT("uscire da Targeting"),
			[this, &B, Area]()
			{
				B.PC->BeginFacingDeclaration();
				return TestEqual(TEXT("uscire da Targeting: il contesto e' Facing"), B.PC->GetPointerContext(), ERTPointerContext::Facing)
					&& TestEqual(TEXT("uscire da Targeting: l'azione resta armata"), B.Mine->SelectedAbilityIndex, Area);
			},
			[&B]() { B.PC->EndFacingDeclaration(); }, false },
		{ TEXT("la barra in sola lettura"),
			[this, &B]() { B.PC->PinInspectionForTest(B.Nemico); return TestTrue(TEXT("barra: in sola lettura"), B.PC->IsDockReadOnly()); },
			[&B]() { B.PC->PinInspectionForTest(nullptr); }, false },
		{ TEXT("Ctrl tenuto"),
			[this, &B]() { B.PC->GetCameraGestures().PressModifier(); return TestTrue(TEXT("Ctrl: tenuto"), B.PC->GetCameraGestures().IsModifierDown()); },
			[&B]() { B.PC->GetCameraGestures().ReleaseModifier(); }, false },
		{ TEXT("l'unita' selezionata cade"),
			[this, &B]() { B.Mine->Health = 0; return TestFalse(TEXT("KO: l'unita' non e' viva"), B.Mine->IsAlive()); },
			[&B, Health]() { B.Mine->Health = Health; }, true },
	};
	for (const FHoverAreaExit& Exit : Exits)
	{
		if (!IsLit(FString::Printf(TEXT("%s, prima"), Exit.Name)))
		{
			break; // l'uscita di prima non e' tornata: le premesse da qui in poi non valgono
		}
		// ⚠️ `Back` gira sempre dopo `Leave`: e' cio' che rilascia `Ctrl` prima che il test finisca.
		const bool bLeft = Exit.Leave();
		B.PC->UpdatePlanningOverlay();
		if (bLeft)
		{
			BoardHoverIsEmpty(*this, FString::Printf(TEXT("%s, dopo"), Exit.Name), B.MapActor);
			// L'area e il segno accanto al cursore hanno una condizione sola: dove la board tace, la vista che l'HUD legge non la mostra.
			TestFalse(FString::Printf(TEXT("%s, dopo: la vista che l'HUD legge non mostra l'area"), Exit.Name),
				B.PC->GetHoverTargetView().ShowsArea());
			if (Exit.bBoardLeavesThePlan)
			{
				TestTrue(FString::Printf(TEXT("%s, dopo: ed e' quella di default"), Exit.Name), B.PC->GetHoverTargetView() == FRTHoverTargetView());
			}
		}
		Exit.Back();
		B.PC->UpdatePlanningOverlay();
	}

	// La fine della pianificazione: il giudizio accetterebbe ancora (l'unita' e' selezionata e in `Targeting`), ma la board e' spenta.
	if (IsLit(TEXT("la fine della pianificazione, prima")))
	{
		B.PC->RefreshPlanningOverlay(nullptr);
		BoardHoverIsEmpty(*this, TEXT("la fine della pianificazione, subito"), B.MapActor);
		TestTrue(TEXT("la fine della pianificazione, premessa: il giudizio accetterebbe ancora"), JudgeOnBench(B, nullptr).ShowsArea());
		TestTrue(TEXT("la fine della pianificazione, subito: la vista che l'HUD legge e' quella di default"),
			B.PC->GetHoverTargetView() == FRTHoverTargetView());
		B.PC->UpdatePlanningOverlay();
		IsLit(TEXT("la fine della pianificazione, controllo: lo stato dice pianificazione e il tick la riaccende"));
	}

	// Nessuna unita' selezionata: per ultima, perche' non si torna indietro (riselezionare non e' un'uscita tolta).
	if (IsLit(TEXT("nessuna selezione, prima")))
	{
		B.PC->SelectActorForTest(nullptr);
		B.PC->UpdatePlanningOverlay();
		if (TestTrue(TEXT("nessuna selezione: premessa, il controller non ha un'unita'"), B.PC->GetSelectedUnit() == nullptr))
		{
			BoardHoverIsEmpty(*this, TEXT("nessuna selezione"), B.MapActor);
			TestTrue(TEXT("nessuna selezione: la vista che l'HUD legge e' quella di default"), B.PC->GetHoverTargetView() == FRTHoverTargetView());
		}
	}

	RTWorldFixtures::DestroyWorld(B.World);
	return true;
}

/**
 * 🔴 **CON LA PORTATA DI UNA SKILL A TENERE LA MAPPA L'AREA SOTTO IL CURSORE NON SI ACCENDE**: l'hover su uno slot della barra
 * (`SetSkillHover`) prende la mappa, e cambiare la cella sotto il cursore — un ricalcolo dell'arbitro, nessuno del piano, su una cella in
 * cui il giudizio mostrerebbe l'area — la lascia vuota. Uscito dallo slot l'area torna.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTHoverAreaSkillHoverTest,
	"RefactorTactics.HoverArea.ASkillHoverKeepsItOff",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTHoverAreaSkillHoverTest::RunTest(const FString&)
{
	using namespace RTHoverTargetBench;
	RTSlotRefusalBench::FSlotRefusalBench B;
	if (!TestTrue(TEXT("banco di prova"), RTSlotRefusalBench::SetUpSlotRefusalBench(B)))
	{
		RTWorldFixtures::DestroyWorld(B.World);
		return false;
	}
	// La portata in hover si mostra solo da una cella che la squadra vede: il banco non ha chi rinfreschi la conoscenza, e la si dichiara.
	ARTTurnManager* TM = Cast<ARTTurnManager>(UGameplayStatics::GetActorOfClass(B.World, ARTTurnManager::StaticClass()));
	FRTTeamKnowledge AllSeen;
	AllSeen.TeamId = B.Mine->TeamId;
	for (const FRTHexCellData& Cell : B.Map->Cells)
	{
		AllSeen.VisibleCells.Add(Cell.Id);
		AllSeen.ExploredCells.Add(Cell.Id);
	}
	if (TM)
	{
		TM->SetTeamKnowledgeForTest(AllSeen);
	}
	const int32 Area = ArmHoverBenchArea(*this, B);
	TArray<FRTCellId> Shown;
	TArray<FRTCellId> Refused;
	if (Area != INDEX_NONE)
	{
		SplitHoverBenchCells(B, Shown, Refused);
	}
	if (!TestNotNull(TEXT("premessa: il manager del turno"), TM) || Area == INDEX_NONE
		|| !TestTrue(TEXT("premessa: due celle che mostrano l'area"), Shown.Num() >= 2))
	{
		RTWorldFixtures::DestroyWorld(B.World);
		return false;
	}
	const FRTBlastPreview AtSecond = ExpectedHoverArea(B, Shown[1]);
	const FRTBlastPreview AtFirst = ExpectedHoverArea(B, Shown[0]);
	HoverBenchTick(B, Shown[0]);
	if (!TestTrue(TEXT("premessa: le due aree hanno celle"), AtFirst.HitCells.Num() > 0 && AtSecond.HitCells.Num() > 0)
		|| !BoardHoverIs(*this, TEXT("premessa, prima dello slot"), B.MapActor, AtFirst)
		|| !TestTrue(TEXT("premessa: prima dello slot la vista che l'HUD legge mostra l'area"), B.PC->GetHoverTargetView().ShowsArea()))
	{
		RTWorldFixtures::DestroyWorld(B.World);
		return false;
	}

	B.PC->SetSkillHover(B.Mine, Area);
	B.PC->UpdatePlanningOverlay();
	if (TestTrue(TEXT("premessa: la portata della skill tiene la mappa"), B.MapActor->GetPreviewSkillFreeCells().Num() > 0))
	{
		BoardHoverIsEmpty(*this, TEXT("la skill prende la mappa"), B.MapActor);
		TestTrue(TEXT("la skill prende la mappa: la vista che l'HUD legge e' quella di default"),
			B.PC->GetHoverTargetView() == FRTHoverTargetView());
		const int32 Computations = B.PC->GetPlanningOverlayComputations();
		const int32 PlanComputations = B.PC->GetPlanningOverlayPlanComputations();
		HoverBenchTick(B, Shown[1]);
		TestEqual(TEXT("premessa: la cella nuova e' un ricalcolo"), B.PC->GetPlanningOverlayComputations(), Computations + 1);
		TestEqual(TEXT("premessa: e non un ricalcolo del piano"), B.PC->GetPlanningOverlayPlanComputations(), PlanComputations);
		TestTrue(TEXT("premessa: sulla cella nuova il giudizio mostrerebbe l'area"), JudgeOnBench(B, nullptr).ShowsArea());
		BoardHoverIsEmpty(*this, TEXT("la cella cambia sotto la portata della skill"), B.MapActor);
		// La board non mostra niente, e la vista che l'HUD legge nemmeno: l'area e il segno hanno una condizione sola.
		TestTrue(TEXT("la cella cambia sotto la portata della skill: la vista che l'HUD legge e' quella di default"),
			B.PC->GetHoverTargetView() == FRTHoverTargetView());
		TestTrue(TEXT("e la portata resta"), B.MapActor->GetPreviewSkillFreeCells().Num() > 0);
	}

	B.PC->ClearSkillHover(B.Mine, Area);
	B.PC->UpdatePlanningOverlay();
	BoardHoverIs(*this, TEXT("controllo: uscito dallo slot l'area torna"), B.MapActor, AtSecond);
	TestTrue(TEXT("controllo: e la vista che l'HUD legge la mostra"), B.PC->GetHoverTargetView().ShowsArea());

	RTWorldFixtures::DestroyWorld(B.World);
	return true;
}

/**
 * 🔴 **LA RISOLUZIONE SPEGNE L'AREA SOTTO IL CURSORE, DALLO STATO**: con l'area accesa il turno si risolve (`LockInAndResolve`), e finche'
 * il playback scorre il puntatore e' in `ResolutionPlayback`. Al primo aggiornamento dell'arbitro la board non mostra niente sotto il
 * cursore e la vista che l'HUD legge e' quella di default. Nessuno chiama il reset del commit: il controller del banco non e' iscritto agli
 * eventi del turno, quindi a spegnere e' lo stato.
 *
 * ⚠️ **Il playback dura solo se ha qualcosa da mostrare** (vedi `Turn.AUnitKilledInTheCleanupStaysArmedUntilDestroyedOutOfReachOfInput`):
 * il nemico del banco pianifica il suo attacco base su Muiren, e la premessa chiede che la risoluzione sia ancora in corso.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTHoverAreaPlaybackTest,
	"RefactorTactics.HoverArea.PlaybackTurnsItOff",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTHoverAreaPlaybackTest::RunTest(const FString&)
{
	using namespace RTHoverTargetBench;
	RTSlotRefusalBench::FSlotRefusalBench B;
	const int32 Area = TestTrue(TEXT("banco di prova"), RTSlotRefusalBench::SetUpSlotRefusalBench(B)) ? ArmHoverBenchArea(*this, B) : INDEX_NONE;
	ARTTurnManager* TM = B.World ? Cast<ARTTurnManager>(UGameplayStatics::GetActorOfClass(B.World, ARTTurnManager::StaticClass())) : nullptr;
	TArray<FRTCellId> Shown;
	TArray<FRTCellId> Refused;
	if (Area != INDEX_NONE)
	{
		SplitHoverBenchCells(B, Shown, Refused);
	}
	if (Area == INDEX_NONE || !TestNotNull(TEXT("premessa: il manager del turno"), TM)
		|| !TestTrue(TEXT("premessa: una cella che mostra l'area"), Shown.Num() > 0))
	{
		RTWorldFixtures::DestroyWorld(B.World);
		return false;
	}
	const FRTBlastPreview Expected = ExpectedHoverArea(B, Shown[0]);
	HoverBenchTick(B, Shown[0]);
	if (!TestTrue(TEXT("premessa: l'area ha celle"), Expected.HitCells.Num() > 0)
		|| !BoardHoverIs(*this, TEXT("premessa, in pianificazione"), B.MapActor, Expected)
		|| !TestTrue(TEXT("premessa: la vista che l'HUD legge mostra l'area"), B.PC->GetHoverTargetView().ShowsArea()))
	{
		RTWorldFixtures::DestroyWorld(B.World);
		return false;
	}

	// Qualcosa da mostrare: l'attacco base del nemico (`Hero.Gadget.ArcPulse`, indice 0) su Muiren, adiacente. Tutti fermi dove sono.
	B.Mine->SetPlannedCell(B.Mine->Cell);
	B.Nemico->SetPlannedCell(B.Nemico->Cell);
	B.Nemico->SetPlannedMainAction(0);
	B.Nemico->DeclareAttackOnUnit(B.Mine);
	TM->bEnablePlayback = true;
	TM->LockInAndResolve();
	if (TestTrue(TEXT("premessa: il playback e' in corso"), TM->IsResolving())
		&& TestEqual(TEXT("premessa: e il puntatore e' in ResolutionPlayback"), B.PC->GetPointerContext(), ERTPointerContext::ResolutionPlayback))
	{
		// Il lock-in da solo non la tocca: a spegnerla e' l'aggiornamento che legge la fase, non un reset del commit.
		BoardHoverIs(*this, TEXT("dopo il lock-in, prima dell'aggiornamento: l'area e' ancora quella"), B.MapActor, Expected);
		B.PC->UpdatePlanningOverlay();
		BoardHoverIsEmpty(*this, TEXT("durante il playback"), B.MapActor);
		TestTrue(TEXT("durante il playback: la vista che l'HUD legge e' quella di default"), B.PC->GetHoverTargetView() == FRTHoverTargetView());
	}

	RTWorldFixtures::DestroyWorld(B.World);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
