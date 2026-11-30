// Le uscite dell'area sotto il cursore (#3512, fetta 3, Task 6): dove il click non poserebbe il bersaglio, o la mappa non e' del piano,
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
 * guardato SUBITO e senza tick — il tick dopo la riaccende, perche' sul banco lo stato dice ancora pianificazione.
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
	};
	const FHoverAreaExit Exits[] = {
		{ TEXT("disarmare l'azione"),
			[this, &B, Area]() { B.PC->ArmKitAbility(Area); return TestEqual(TEXT("disarmare: niente armato"), B.Mine->SelectedAbilityIndex, INDEX_NONE); },
			[&B, Area]() { B.PC->ArmKitAbility(Area); } },
		{ TEXT("uscire da Targeting"),
			[this, &B, Area]()
			{
				B.PC->BeginFacingDeclaration();
				return TestEqual(TEXT("uscire da Targeting: il contesto e' Facing"), B.PC->GetPointerContext(), ERTPointerContext::Facing)
					&& TestEqual(TEXT("uscire da Targeting: l'azione resta armata"), B.Mine->SelectedAbilityIndex, Area);
			},
			[&B]() { B.PC->EndFacingDeclaration(); } },
		{ TEXT("la barra in sola lettura"),
			[this, &B]() { B.PC->PinInspectionForTest(B.Nemico); return TestTrue(TEXT("barra: in sola lettura"), B.PC->IsDockReadOnly()); },
			[&B]() { B.PC->PinInspectionForTest(nullptr); } },
		{ TEXT("Ctrl tenuto"),
			[this, &B]() { B.PC->GetCameraGestures().PressModifier(); return TestTrue(TEXT("Ctrl: tenuto"), B.PC->GetCameraGestures().IsModifierDown()); },
			[&B]() { B.PC->GetCameraGestures().ReleaseModifier(); } },
		{ TEXT("l'unita' selezionata cade"),
			[this, &B]() { B.Mine->Health = 0; return TestFalse(TEXT("KO: l'unita' non e' viva"), B.Mine->IsAlive()); },
			[&B, Health]() { B.Mine->Health = Health; } },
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
		}
		Exit.Back();
		B.PC->UpdatePlanningOverlay();
	}

	if (IsLit(TEXT("la fine della pianificazione, prima")))
	{
		B.PC->RefreshPlanningOverlay(nullptr);
		BoardHoverIsEmpty(*this, TEXT("la fine della pianificazione, subito"), B.MapActor);
		B.PC->UpdatePlanningOverlay();
		IsLit(TEXT("la fine della pianificazione, controllo: lo stato dice pianificazione e il tick la riaccende"));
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
		|| !BoardHoverIs(*this, TEXT("premessa, prima dello slot"), B.MapActor, AtFirst))
	{
		RTWorldFixtures::DestroyWorld(B.World);
		return false;
	}

	B.PC->SetSkillHover(B.Mine, Area);
	B.PC->UpdatePlanningOverlay();
	if (TestTrue(TEXT("premessa: la portata della skill tiene la mappa"), B.MapActor->GetPreviewSkillFreeCells().Num() > 0))
	{
		BoardHoverIsEmpty(*this, TEXT("la skill prende la mappa"), B.MapActor);
		const int32 Computations = B.PC->GetPlanningOverlayComputations();
		const int32 PlanComputations = B.PC->GetPlanningOverlayPlanComputations();
		HoverBenchTick(B, Shown[1]);
		TestEqual(TEXT("premessa: la cella nuova e' un ricalcolo"), B.PC->GetPlanningOverlayComputations(), Computations + 1);
		TestEqual(TEXT("premessa: e non un ricalcolo del piano"), B.PC->GetPlanningOverlayPlanComputations(), PlanComputations);
		TestTrue(TEXT("premessa: sulla cella nuova il giudizio mostrerebbe l'area"), B.PC->GetHoverTargetView().ShowsArea());
		BoardHoverIsEmpty(*this, TEXT("la cella cambia sotto la portata della skill"), B.MapActor);
		TestTrue(TEXT("e la portata resta"), B.MapActor->GetPreviewSkillFreeCells().Num() > 0);
	}

	B.PC->ClearSkillHover(B.Mine, Area);
	B.PC->UpdatePlanningOverlay();
	BoardHoverIs(*this, TEXT("controllo: uscito dallo slot l'area torna"), B.MapActor, AtSecond);

	RTWorldFixtures::DestroyWorld(B.World);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
