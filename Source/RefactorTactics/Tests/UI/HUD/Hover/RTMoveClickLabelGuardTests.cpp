// #4199, fetta 2 di #4191 -- **dove l'etichetta del click non c'e', e il nemico che non cambia niente, sul banco di Gadget**: le
// guardie di `RTMoveClickLabel::ForHoveredCell` dove il click non muove, e un nemico che la squadra non ha osservato. Il giudizio
// puro ha i suoi test in `RTMoveClickLabelTests.cpp`, l'etichetta contro il piano vero in `RTMoveClickLabelBenchTests.cpp`; gli
// aiuti comuni stanno in `RTMoveClickLabelBenchSupport.h`.
//
// Il banco e' quello dell'anteprima del costo (`RTApPreviewBenchSupport.h`): un'arena piatta, dove il costo di una cella e' la sua
// distanza.

#include "Misc/AutomationTest.h"
#include "Ability/RTActionDef.h"
#include "Ability/RTMovementProfileLibrary.h"
#include "Ability/Catalog/RTHeroCatalogLibrary.h"
#include "Combat/RTCombatLibrary.h"   // UnbalancedDurationTurns: la corsa negata, come la applica `RTUnbalancedProneTests`
#include "Core/RTGameplayTags.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Map/RTCellId.h"
#include "Map/RTHexCellData.h"
#include "Map/RTHexLibrary.h"
#include "Map/RTHexMapAsset.h"
#include "Map/Actor/RTHexMapActor.h"
#include "Map/Overlay/RTMovementFan.h"
#include "Misc/CommandLine.h"
#include "Perception/RTTeamKnowledge.h"
#include "Player/Planning/RTPlanningSnapshot.h"
#include "Player/RTPlayerController.h"
#include "RTGameMode.h"
#include "Turn/Actions/RTPlanValidationLibrary.h"
#include "Turn/Resolution/RTHexSim.h"
#include "Turn/RTTurnManager.h"
#include "UI/HUD/Hover/RTMoveClickLabel.h"
#include "Unit/RTUnit.h"
#include "Tests/Shared/RTAbilityFixtures.h"
#include "Tests/Shared/RTConsoleVariableGuardForTest.h"
#include "Tests/UI/HUD/RTApPreviewBenchSupport.h"
#include "Tests/UI/HUD/Hover/RTMoveClickLabelBenchSupport.h"

#if WITH_DEV_AUTOMATION_TESTS

/** Definite in RTGameMode.cpp e in ScenarioHarness/Report/RTTestConsole.cpp: le sorgenti «di adesso» della partita non presidiata. */
extern TAutoConsoleVariable<int32> CVarRTAutobattle;
extern TAutoConsoleVariable<float> CVarRTPlanningSeconds;
extern TAutoConsoleVariable<FString> CVarRTTestScenario;

namespace
{
	// ⚠️ Nomi tutti prefissati `ClickBench`: la unity build mette questo file accanto a `RTMoveClickLabelTests.cpp` e agli altri
	// test del banco, e un helper anonimo con lo stesso nome li' collide. Quelli comuni stanno in `RTMoveClickLabelBenchSupport.h`.

	using RTMoveClickLabelBench::ClickBenchText;
	using RTMoveClickLabelBench::ClickBenchSameLines;
	using RTMoveClickLabelBench::ClickBenchEastOf;
	using RTMoveClickLabelBench::ClickBenchOfFanCell;

	/** Un'unita' in piu' sul banco, come la posa `SpawnInertUnit` in `RTAutobattleInputInertTests.cpp`. */
	ARTUnit* ClickBenchSpawnUnit(UWorld* World, const int32 TeamId, const URTHeroData* Hero, const FRTCellId& Cell)
	{
		ARTUnit* U = World ? World->SpawnActorDeferred<ARTUnit>(ARTUnit::StaticClass(), FTransform::Identity) : nullptr;
		if (!U)
		{
			return nullptr;
		}
		U->TeamId = TeamId;
		U->ConfigureFromHeroData(Hero);
		UGameplayStatics::FinishSpawningActor(U, FTransform::Identity);
		U->bIsBotControlled = false;
		U->DispatchBeginPlay();
		U->PlaceOnCell(Cell, FVector::ZeroVector, 100.f, /*LayerHeight=*/ 250.f);
		return U;
	}

	/**
	 * La conoscenza della squadra 0 dichiarata dal test, come nei banchi di `#2794` (`ARTTurnManager::SetTeamKnowledgeForTest`): l'arena
	 * intera esplorata, e in vista ogni cella tranne `Unseen`.
	 */
	FRTTeamKnowledge ClickBenchKnowledge(const URTHexMapAsset* Map, const TArray<FRTCellId>& Unseen)
	{
		FRTTeamKnowledge K;
		K.TeamId = 0;
		K.TurnNumber = 1;
		for (const FRTHexCellData& Cell : Map->Cells)
		{
			K.ExploredCells.Add(Cell.Id);
			if (!Unseen.Contains(Cell.Id))
			{
				K.VisibleCells.Add(Cell.Id);
			}
		}
		const auto Less = [](const FRTCellId& L, const FRTCellId& R) { return URTHexLibrary::StableLess(L, R); };
		K.ExploredCells.Sort(Less);
		K.VisibleCells.Sort(Less);
		return K;
	}

	/** La fotografia della pianificazione ha un occupante su `Cell`: e' cio' che chi pianifica sa che c'e' (`[D-371]`). */
	bool ClickBenchPlannerSeesSomeoneOn(const UWorld* World, const ARTUnit* Unit, const FRTCellId& Cell)
	{
		FRTHexSnapshot Snapshot;
		int32 UnitId = INDEX_NONE;
		return RTPlanningSnapshot::For(World, Unit, Snapshot, UnitId) && Snapshot.Occupancy.Contains(Cell);
	}

	/**
	 * Riga di comando e console variable della partita non presidiata com'erano, qualunque cosa succeda nel test: stessa guardia, e stessa
	 * ragione, di `FRTScopedInertSessionState` in `RTAutobattleInputInertTests.cpp`. La modalita' la decide la proprieta' del GameMode.
	 */
	struct FClickBenchUnattendedGuard
	{
		FString SavedCommandLine;
		RTTestConsoleVariable::TGuardia<int32> Mode{ *CVarRTAutobattle.AsVariable() };
		RTTestConsoleVariable::TGuardia<float> Planning{ *CVarRTPlanningSeconds.AsVariable() };
		RTTestConsoleVariable::TGuardia<FString> Scenario{ *CVarRTTestScenario.AsVariable() };

		FClickBenchUnattendedGuard()
			: SavedCommandLine(FCommandLine::Get())
		{
			FCommandLine::Set(*SavedCommandLine);
			Mode.Imposta(-1);
			Scenario.Imposta(FString());
		}

		~FClickBenchUnattendedGuard()
		{
			FCommandLine::Set(*SavedCommandLine);
		}
	};
}

/**
 * **Nessuna etichetta dove il click non muove**, con le guardie di `ARTPlayerController::HoveredMoveRefusal`: nessuna unita' selezionata,
 * il cursore fuori dal ventaglio, sulla cella dell'unita', sulla cella finale del percorso pianificato (apre il verso), uno scatto armato
 * (la cella e' la sua meta), il verso gia' dichiarato (il movimento e' chiuso), la barra in sola lettura (un alleato di un altro gruppo
 * fissato nella scheda: il ventaglio resta disegnato, ma `HandleClickOnCell` rifiuta il click) e la partita non presidiata (l'input di
 * pianificazione e' inerte). Dove la cella e' nel ventaglio, la premessa e' che senza la guardia l'etichetta ci sarebbe; per le due
 * guardie proprie di `ForHoveredCell`, anche che le altre passino. Il controllo positivo e' una cella pagata del ventaglio, che l'etichetta
 * ce l'ha.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTMoveClickLabelNoLabelWhereTheClickDoesNotMoveTest,
	"RefactorTactics.MoveClickLabel.NoLabelWhereTheClickDoesNotMove",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTMoveClickLabelNoLabelWhereTheClickDoesNotMoveTest::RunTest(const FString&)
{
	using namespace RTApPreviewBench;
	FClickBenchUnattendedGuard Sessione;
	FApPreviewBench B = MakeApPreviewBench();
	if (!TestTrue(TEXT("il banco esiste"), B.IsValid()))
	{
		DestroyApPreviewBench(B);
		return false;
	}
	const FRTCellId Pagata(2, 0, 0);
	const auto Etichetta = [&B](const FRTCellId& Cell)
	{
		B.Map->SetHoveredCell(Cell, /*bValid=*/ true);
		return RTMoveClickLabel::ForHoveredCell(*B.PC, *B.Map);
	};
	/** Senza le guardie del cursore: cio' che la cella direbbe se il click la' muovesse. */
	const auto SenzaGuardie = [&B](const FRTCellId& Cell)
	{
		return ClickBenchOfFanCell(*B.Unit, B.Map->GetPreviewMovementFan(), Cell).Lines.Num();
	};

	B.PC->RefreshPlanningOverlay(B.Unit);
	const TOptional<ERTMoveBand> Fascia = B.Map->GetPreviewMovementFan().BandOf(Pagata);
	if (!TestTrue(TEXT("premessa: la cella e' in una fascia pagata"), Fascia.IsSet() && Fascia.GetValue() != ERTMoveBand::Unpaid))
	{
		DestroyApPreviewBench(B);
		return false;
	}

	// --- Il controllo positivo: una cella pagata del ventaglio ------------------------------------------------------------
	const RTMoveClickLabel::FRTMoveClickLabelView Positiva = Etichetta(Pagata);
	TestTrue(*FString::Printf(TEXT("controllo: sulla cella pagata l'etichetta c'e': %s"), *ClickBenchText(Positiva)), Positiva.Lines.Num() > 0);

	// --- Nessuna unita' selezionata --------------------------------------------------------------------------------------
	B.PC->SelectActorForTest(nullptr);
	TestEqual(TEXT("senza unita' selezionata: nessuna riga"), Etichetta(Pagata).Lines.Num(), 0);
	B.PC->SelectActorForTest(B.Unit);
	TestTrue(TEXT("controllo: riselezionata, l'etichetta torna"), Etichetta(Pagata).Lines.Num() > 0);

	// --- Il cursore fuori dal ventaglio ----------------------------------------------------------------------------------
	const FRTCellId Fuori(30, 0, 0);
	TestFalse(TEXT("premessa: la cella e' fuori dal ventaglio"), B.Map->GetPreviewMovementFan().Contains(Fuori));
	TestEqual(TEXT("fuori dal ventaglio: nessuna riga"), Etichetta(Fuori).Lines.Num(), 0);

	// --- La cella dell'unita' --------------------------------------------------------------------------------------------
	// Con `Sneak` dichiarato la cella da cui si parte ha un profilo, `Sneak`, e senza la guardia avrebbe un'etichetta.
	B.Unit->SetPlannedMovementProfile(URTMovementProfileLibrary::ProfileSneak);
	B.PC->RefreshPlanningOverlay(B.Unit);
	TestTrue(TEXT("premessa: con Sneak la cella dell'unita' avrebbe un'etichetta"), SenzaGuardie(B.Unit->Cell) > 0);
	TestEqual(TEXT("sulla cella dell'unita': nessuna riga"), Etichetta(B.Unit->Cell).Lines.Num(), 0);
	TestTrue(TEXT("controllo: con Sneak una cella pagata ha l'etichetta"), Etichetta(FRTCellId(1, 0, 0)).Lines.Num() > 0);
	B.Unit->SetPlannedMovementProfile(NAME_None);
	B.PC->RefreshPlanningOverlay(B.Unit);

	// --- La cella finale del percorso pianificato ------------------------------------------------------------------------
	B.PC->HandleClickOnCellForTest(Pagata);
	if (TestEqual(TEXT("premessa: il waypoint si posa"), B.Unit->GetPlan().PlannedWaypoints().Num(), 1))
	{
		B.PC->RefreshPlanningOverlay(B.Unit);
		TestTrue(TEXT("premessa: senza la guardia la cella finale avrebbe un'etichetta"), SenzaGuardie(Pagata) > 0);
		TestEqual(TEXT("sulla cella finale del percorso: nessuna riga"), Etichetta(Pagata).Lines.Num(), 0);
		TestTrue(TEXT("controllo: una cella oltre la finale ha l'etichetta"), Etichetta(FRTCellId(4, 0, 0)).Lines.Num() > 0);
	}
	B.Unit->ClearPlannedMove();
	B.PC->RefreshPlanningOverlay(B.Unit);

	// --- Uno scatto armato: la cella e' la sua meta ------------------------------------------------------------------------
	B.Unit->SelectAbility(B.Scatto);
	B.PC->UpdatePlanningOverlay(B.Map);
	TestFalse(TEXT("premessa: con lo scatto armato il click non posa un waypoint"), B.Unit->WaypointClickIsOpen());
	TestTrue(TEXT("premessa: senza la guardia la cella avrebbe un'etichetta"), SenzaGuardie(Pagata) > 0);
	TestEqual(TEXT("scatto armato: nessuna riga"), Etichetta(Pagata).Lines.Num(), 0);
	B.Unit->SelectAbility(INDEX_NONE);
	B.PC->UpdatePlanningOverlay(B.Map);
	TestTrue(TEXT("controllo: disarmato lo scatto l'etichetta torna"), Etichetta(Pagata).Lines.Num() > 0);

	// --- Il verso gia' dichiarato: il movimento e' chiuso ([D-367]) ----------------------------------------------------------
	B.Unit->DeclarePlannedFacing(ERTHexDirection::E);
	B.PC->UpdatePlanningOverlay(B.Map);
	TestFalse(TEXT("premessa: col verso dichiarato il click non posa un waypoint"), B.Unit->WaypointClickIsOpen());
	TestTrue(TEXT("premessa: senza la guardia la cella col verso dichiarato avrebbe un'etichetta"), SenzaGuardie(Pagata) > 0);
	TestEqual(TEXT("verso dichiarato: nessuna riga"), Etichetta(Pagata).Lines.Num(), 0);
	B.Unit->RetractPlannedFacing();
	B.PC->UpdatePlanningOverlay(B.Map);
	TestTrue(TEXT("controllo: ritirato il verso l'etichetta torna"), Etichetta(Pagata).Lines.Num() > 0);

	// --- La barra in sola lettura: un alleato di un altro gruppo fissato nella scheda (`#3748`) ---------------------------------
	// L'unita' selezionata resta quella del banco e il suo ventaglio resta disegnato: solo la barra non scrive. Senza la guardia l'etichetta
	// prometterebbe un click che `HandleClickOnCell` rifiuta.
	ARTUnit* Altro = ClickBenchSpawnUnit(B.World, B.Unit->TeamId, URTHeroCatalogLibrary::MakeGadget(), FRTCellId(-3, 0, 0));
	if (!TestNotNull(TEXT("premessa: l'alleato del banco"), Altro))
	{
		DestroyApPreviewBench(B);
		return false;
	}
	Altro->ControlGroup = B.Unit->ControlGroup + 1;
	B.PC->PinInspectionForTest(Altro);
	B.Map->SetHoveredCell(Pagata, /*bValid=*/ true);
	if (!TestTrue(TEXT("premessa: la barra e' in sola lettura"), B.PC->IsDockReadOnly())
		|| !TestTrue(TEXT("premessa: e l'unita' selezionata e' ancora quella del banco"), B.PC->GetSelectedUnit() == B.Unit)
		|| !TestFalse(TEXT("premessa: l'input di pianificazione non e' inerte"), B.PC->IsPlanningInputInert())
		|| !TestTrue(TEXT("premessa: la cella sotto il cursore e' una cella di movimento"), B.PC->IsMoveCellUnderCursor(B.Unit))
		|| !TestTrue(TEXT("premessa: senza la guardia la cella avrebbe un'etichetta"), SenzaGuardie(Pagata) > 0))
	{
		DestroyApPreviewBench(B);
		return false;
	}
	TestEqual(TEXT("barra in sola lettura: nessuna riga"), Etichetta(Pagata).Lines.Num(), 0);
	B.PC->PinInspectionForTest(nullptr);
	TestFalse(TEXT("premessa: sciolta la fissazione la barra torna scrivibile"), B.PC->IsDockReadOnly());
	TestTrue(TEXT("controllo: sciolta la fissazione l'etichetta torna"), Etichetta(Pagata).Lines.Num() > 0);

	// --- La partita non presidiata: l'input di pianificazione e' inerte (#971) ----------------------------------------------
	// La modalita' si latcha dalla porta vera, `SetupHexMatch`, come in `RTAutobattleInputInertTests`.
	ARTGameMode* GameMode = B.World->SpawnActor<ARTGameMode>();
	if (!TestNotNull(TEXT("premessa: il GameMode del banco"), GameMode))
	{
		DestroyApPreviewBench(B);
		return false;
	}
	GameMode->bAutobattle = true;
	GameMode->SetupHexMatch(B.Map);
	B.PC->SelectActorForTest(B.Unit);
	B.Map->SetHoveredCell(Pagata, /*bValid=*/ true);
	if (!TestTrue(TEXT("premessa: l'input di pianificazione e' inerte"), B.PC->IsPlanningInputInert())
		|| !TestFalse(TEXT("premessa: la barra non e' in sola lettura"), B.PC->IsDockReadOnly())
		|| !TestTrue(TEXT("premessa: la cella sotto il cursore e' una cella di movimento"), B.PC->IsMoveCellUnderCursor(B.Unit))
		|| !TestTrue(TEXT("premessa: senza la guardia la cella avrebbe un'etichetta"), SenzaGuardie(Pagata) > 0))
	{
		DestroyApPreviewBench(B);
		return false;
	}
	TestEqual(TEXT("partita non presidiata: nessuna riga"), Etichetta(Pagata).Lines.Num(), 0);
	GameMode->bAutobattle = false;
	GameMode->SetupHexMatch(B.Map);
	B.PC->SelectActorForTest(B.Unit);
	TestFalse(TEXT("premessa: presidiata di nuovo, l'input non e' inerte"), B.PC->IsPlanningInputInert());
	TestTrue(TEXT("controllo: presidiata di nuovo l'etichetta torna"), Etichetta(Pagata).Lines.Num() > 0);

	DestroyApPreviewBench(B);
	return true;
}

/**
 * **Un nemico che la squadra non ha osservato non cambia niente** (spec, primo anti-obiettivo del testo nuovo; [D-371]): con un nemico
 * fermo su una cella della riga che la squadra non vede, la fascia (`BandOf`), il costo (`CostOf`) e le righe dell'etichetta di quella
 * cella e delle sue vicine sono quelle del banco senza il nemico, carattere per carattere.
 *
 * La conoscenza si dichiara con `ARTTurnManager::SetTeamKnowledgeForTest`, come nei banchi di `#2794`: la squadra ha esplorato tutta
 * l'arena e vede ogni cella tranne quella del nemico. Il controllo positivo e' lo stesso nemico OSSERVATO, con la sua cella in vista: la
 * regola di produzione lo dice noto (`URTTeamKnowledgeLibrary::ClassifyTarget`) e la fotografia della pianificazione
 * (`RTPlanningSnapshot::For`) lo mette nell'occupazione. Senza, «nascosto» potrebbe voler dire «assente dal mondo», e il confronto
 * passerebbe a vuoto.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTMoveClickLabelAHiddenEnemyChangesNothingTest,
	"RefactorTactics.MoveClickLabel.AHiddenEnemyChangesNothing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTMoveClickLabelAHiddenEnemyChangesNothingTest::RunTest(const FString&)
{
	using namespace RTApPreviewBench;
	FApPreviewBench B = MakeApPreviewBench();
	ARTTurnManager* TM = B.World ? Cast<ARTTurnManager>(UGameplayStatics::GetActorOfClass(B.World, ARTTurnManager::StaticClass())) : nullptr;
	if (!TestTrue(TEXT("il banco esiste"), B.IsValid()) || !TestNotNull(TEXT("il manager del turno"), TM)
		|| !TestNotNull(TEXT("la mappa ha l'asset"), B.Map->MapAsset.Get()))
	{
		DestroyApPreviewBench(B);
		return false;
	}
	const FRTCellId Posto = ClickBenchEastOf(B.Unit->Cell, 2);
	TArray<FRTCellId> Celle = { Posto };
	Celle.Append(URTHexLibrary::Neighbors(Posto));

	// Cio' che la cella sotto il cursore dice: fascia, costo e l'etichetta che l'HUD comporrebbe.
	struct FClickBenchCellView
	{
		TOptional<ERTMoveBand> Band;
		int32 Cost = INDEX_NONE;
		RTMoveClickLabel::FRTMoveClickLabelView Label;
	};
	const auto Leggi = [&B, &Celle]()
	{
		B.PC->RefreshPlanningOverlay(B.Unit);
		TArray<FClickBenchCellView> Out;
		for (const FRTCellId& Cella : Celle)
		{
			FClickBenchCellView View;
			View.Band = B.Map->GetPreviewMovementFan().BandOf(Cella);
			View.Cost = B.Map->GetPreviewMovementFan().CostOf(Cella);
			B.Map->SetHoveredCell(Cella, /*bValid=*/ true);
			View.Label = RTMoveClickLabel::ForHoveredCell(*B.PC, *B.Map);
			Out.Add(View);
		}
		return Out;
	};
	const auto Diverse = [this, &Celle](const TCHAR* Caso, const TArray<FClickBenchCellView>& Prima, const TArray<FClickBenchCellView>& Dopo,
		const bool bReport)
	{
		int32 Count = 0;
		for (int32 i = 0; i < Celle.Num(); ++i)
		{
			const bool bSame = Prima[i].Band == Dopo[i].Band && Prima[i].Cost == Dopo[i].Cost
				&& Prima[i].Label.ProfileId == Dopo[i].Label.ProfileId && Prima[i].Label.ActionPoints == Dopo[i].Label.ActionPoints
				&& ClickBenchSameLines(Prima[i].Label.Lines, Dopo[i].Label.Lines);
			if (!bSame && ++Count <= 3 && bReport)
			{
				AddError(FString::Printf(TEXT("%s: %s costa %d [%s] senza il nemico, %d [%s] col nemico"), Caso, *Celle[i].ToString(),
					Prima[i].Cost, *ClickBenchText(Prima[i].Label), Dopo[i].Cost, *ClickBenchText(Dopo[i].Label)));
			}
		}
		return Count;
	};

	// --- Senza il nemico: la squadra vede tutto tranne la cella su cui il nemico stara' --------------------------------------
	TM->SetTeamKnowledgeForTest(ClickBenchKnowledge(B.Map->MapAsset, { Posto }));
	const TArray<FClickBenchCellView> Senza = Leggi();
	if (!TestTrue(TEXT("premessa: la cella del nemico e' pagata e ha un'etichetta"), Senza[0].Band.IsSet()
			&& Senza[0].Band.GetValue() != ERTMoveBand::Unpaid && Senza[0].Label.Lines.Num() > 0))
	{
		DestroyApPreviewBench(B);
		return false;
	}

	// --- Il nemico nascosto, sulla stessa cella -------------------------------------------------------------------------------
	ARTUnit* Nemico = ClickBenchSpawnUnit(B.World, B.Unit->TeamId + 1, URTHeroCatalogLibrary::MakeIvrin(), Posto);
	if (!TestNotNull(TEXT("premessa: il nemico del banco"), Nemico))
	{
		DestroyApPreviewBench(B);
		return false;
	}
	Nemico->bIsBotControlled = true; // l'avversaria e' del bot, come in ogni partita (`RTAutobattleInputInertTests`)
	if (!TestEqual(TEXT("premessa: il nemico sta sulla cella della riga"), Nemico->Cell, Posto)
		|| !TestEqual(TEXT("premessa: per la regola di produzione la squadra non lo conosce"),
			static_cast<int32>(URTTeamKnowledgeLibrary::ClassifyTarget(TM->KnowledgeForTeamPublic(B.Unit->TeamId), Nemico->StableUnitId,
				Nemico->TeamId, Nemico->Cell)), static_cast<int32>(ERTTargetKnowledge::Rejected))
		|| !TestFalse(TEXT("premessa: e chi pianifica non lo ha nell'occupazione"), ClickBenchPlannerSeesSomeoneOn(B.World, B.Unit, Posto)))
	{
		DestroyApPreviewBench(B);
		return false;
	}
	const TArray<FClickBenchCellView> Nascosto = Leggi();
	TestEqual(TEXT("col nemico nascosto fascia, costo ed etichetta della sua cella e delle vicine non cambiano"),
		Diverse(TEXT("nemico nascosto"), Senza, Nascosto, /*bReport=*/ true), 0);

	// --- Il controllo positivo: lo stesso nemico, osservato ---------------------------------------------------------------------
	TM->SetTeamKnowledgeForTest(ClickBenchKnowledge(B.Map->MapAsset, {}));
	TestEqual(TEXT("controllo: con la sua cella in vista la squadra lo conosce"),
		static_cast<int32>(URTTeamKnowledgeLibrary::ClassifyTarget(TM->KnowledgeForTeamPublic(B.Unit->TeamId), Nemico->StableUnitId,
			Nemico->TeamId, Nemico->Cell)), static_cast<int32>(ERTTargetKnowledge::Allowed));
	TestTrue(TEXT("controllo: e chi pianifica lo ha nell'occupazione, sulla sua cella"), ClickBenchPlannerSeesSomeoneOn(B.World, B.Unit, Posto));
	AddInfo(FString::Printf(TEXT("col nemico osservato, celle che cambiano fascia, costo o etichetta: %d su %d"),
		Diverse(TEXT("nemico osservato"), Senza, Leggi(), /*bReport=*/ false), Celle.Num()));
	DestroyApPreviewBench(B);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
