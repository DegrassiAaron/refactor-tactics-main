// #4199, fetta 2 di #4191 -- **l'etichetta del click sul banco di Gadget**: la cella sotto il cursore, le guardie che la spengono dove
// il click non muove, e l'etichetta confrontata col piano DOPO il click vero (`HandleClickOnCellForTest`, poi `MakePlanFor`), non con un
// numero scritto qui. Il giudizio puro (`RTMoveClickLabel::Build`) ha i suoi test in `RTMoveClickLabelTests.cpp`.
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

#if WITH_DEV_AUTOMATION_TESTS

/** Definite in RTGameMode.cpp e in ScenarioHarness/Report/RTTestConsole.cpp: le sorgenti «di adesso» della partita non presidiata. */
extern TAutoConsoleVariable<int32> CVarRTAutobattle;
extern TAutoConsoleVariable<float> CVarRTPlanningSeconds;
extern TAutoConsoleVariable<FString> CVarRTTestScenario;

namespace
{
	// ⚠️ Nomi tutti prefissati `ClickBench`: la unity build mette questo file accanto a `RTMoveClickLabelTests.cpp`, e un helper
	// anonimo con lo stesso nome li' collide.

	/** Le righe in una stringa sola, per i messaggi dei test. */
	FString ClickBenchText(const RTMoveClickLabel::FRTMoveClickLabelView& View)
	{
		return View.Lines.Num() > 0 ? FString::Join(View.Lines, TEXT(" | ")) : FString(TEXT("(nessuna riga)"));
	}

	bool ClickBenchHasLineStartingWith(const RTMoveClickLabel::FRTMoveClickLabelView& View, const TCHAR* Prefix)
	{
		return View.Lines.ContainsByPredicate([Prefix](const FString& Line) { return Line.StartsWith(Prefix); });
	}

	/** Le stesse righe, carattere per carattere: `FString::operator==` non distingue le maiuscole. */
	bool ClickBenchSameLines(const TArray<FString>& A, const TArray<FString>& B)
	{
		if (A.Num() != B.Num())
		{
			return false;
		}
		for (int32 i = 0; i < A.Num(); ++i)
		{
			if (!A[i].Equals(B[i], ESearchCase::CaseSensitive))
			{
				return false;
			}
		}
		return true;
	}

	/** Il movimento del piano composto: il profilo e l'azione della prima voce di movimento, e gli AP di tutte. */
	struct FClickBenchPlannedMove
	{
		FName ProfileId;
		FRTActionDef FirstAction;
		int32 ActionPoints = 0;
		int32 Entries = 0;
	};

	FClickBenchPlannedMove ClickBenchPlannedMove(const ARTUnit* Unit)
	{
		FClickBenchPlannedMove Out;
		for (const FRTPlannedAction& Entry : URTPlanValidationLibrary::MakePlanFor(Unit))
		{
			if (Entry.Def.MovementProfileId.IsNone())
			{
				continue;
			}
			if (Out.Entries == 0)
			{
				Out.ProfileId = Entry.Def.MovementProfileId;
				Out.FirstAction = Entry.Def;
			}
			Out.ActionPoints += FMath::Max(0, Entry.Def.ActionPointCost);
			++Out.Entries;
		}
		return Out;
	}

	/** La cella a `Steps` passi verso est da `From`. */
	FRTCellId ClickBenchEastOf(const FRTCellId& From, const int32 Steps)
	{
		FRTCellId Cell = From;
		for (int32 k = 0; k < Steps; ++k)
		{
			Cell = URTHexLibrary::Neighbor(Cell, ERTHexDirection::E);
		}
		return Cell;
	}

	/** L'etichetta di una cella del ventaglio dell'attore, come `ForHoveredCell` la comporrebbe senza le guardie del cursore. */
	RTMoveClickLabel::FRTMoveClickLabelView ClickBenchOfFanCell(const ARTUnit& Unit, const FRTMovementFan& Fan, const FRTCellId& Cell)
	{
		const TOptional<ERTMoveBand> Band = Fan.BandOf(Cell);
		return Band.IsSet() ? RTMoveClickLabel::Build(RTMoveClickLabel::InputsFor(Unit, Band.GetValue(), Fan.CostOf(Cell)))
			: RTMoveClickLabel::FRTMoveClickLabelView();
	}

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
 * **L'etichetta nomina il profilo che il piano produce, e la spesa del movimento in quel piano.** Su ogni cella pagata del ventaglio
 * l'etichetta si compone prima del click; poi il click vero posa il percorso, e il piano composto e' l'oracolo. Il piano si azzera fra
 * una cella e l'altra. E l'etichetta composta con l'azione che la voce di movimento del piano porta davvero dice le stesse righe: le
 * conseguenze sono quelle della voce, non quelle di un'azione indovinata.
 *
 * Il sovrapprezzo di occupazione sulla cella al tetto di `Move` separa passi e Movement Point: a passi la cella e' `Move`, a Movement
 * Point e' oltre il tetto, e il piano la legge `Sprint` ([D-629]). Un'etichetta che leggesse la distanza la direbbe `Move`.
 *
 * Quattro passaggi. Senza riserva fascia e profilo dicono la stessa cosa in ogni cella. Con `Sneak` dichiarato il profilo non ha
 * un'azione sua e il piano porta `Action.Move` ([D-425]). Con la corsa negata (`Unbalanced`, applicato come in `RTUnbalancedProneTests`)
 * oltre il tetto di `Move` non c'e' corsa: un'etichetta che non leggesse lo stato direbbe `Sprint` dove il piano muove. Con l'Overwatch
 * armato la fascia e' `Move` ovunque, il piano produce `Withdraw`, e un profilo letto dalla fascia sbaglierebbe ogni cella.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTMoveClickLabelNamesTheProfileThePlanProducesTest,
	"RefactorTactics.MoveClickLabel.NamesTheProfileThePlanProduces",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTMoveClickLabelNamesTheProfileThePlanProducesTest::RunTest(const FString&)
{
	using namespace RTApPreviewBench;
	using Lib = URTMovementProfileLibrary;
	FApPreviewBench B = MakeApPreviewBench();
	if (!TestTrue(TEXT("il banco esiste"), B.IsValid()) || !TestNotNull(TEXT("la mappa ha l'asset"), B.Map->MapAsset.Get()))
	{
		DestroyApPreviewBench(B);
		return false;
	}
	const int32 Raggio = B.Unit->GetEffectiveMoveRange();
	const int32 Walk = Lib::FindProfile(Lib::ProfileMove).ResolveMoveBudget(Raggio);
	const FRTCellId Cara = ClickBenchEastOf(B.Unit->Cell, Walk);
	const FRTHexCellData* Dati = B.Map->MapAsset->FindCell(Cara);
	if (!TestTrue(TEXT("premessa: il tetto di Move e' positivo"), Walk > 0)
		|| !TestNotNull(TEXT("premessa: la cella al tetto di Move e' nell'arena"), Dati)
		|| !TestEqual(TEXT("premessa: a passi la cella al tetto di Move e' Move"),
			Lib::ProfileForPlannedSteps(Walk, Raggio, NAME_None, NAME_None).Id, Lib::ProfileMove)
		|| !TestEqual(TEXT("premessa: un Movement Point in piu' e' Sprint"),
			Lib::ProfileForPlannedSteps(Walk + 1, Raggio, NAME_None, NAME_None).Id, Lib::ProfileSprint))
	{
		DestroyApPreviewBench(B);
		return false;
	}
	FRTHexCellData Stretta = *Dati;
	Stretta.OccupancySurcharge = 1;
	B.Map->MapAsset->AddOrUpdateCell(Stretta);
	B.PC->RefreshPlanningOverlay(B.Unit);

	// Una copia: ogni click rinfresca il ventaglio dell'attore, e la cella dopo deve leggere quello del piano vuoto.
	const FRTMovementFan Fan = B.Map->GetPreviewMovementFan();
	if (!TestEqual(TEXT("premessa: la cella cara costa il tetto di Move piu' uno"), Fan.CostOf(Cara), Walk + 1)
		|| !TestEqual(TEXT("premessa: e sta a passi pari al tetto"), URTHexLibrary::HexDistance(B.Unit->Cell, Cara), Walk)
		|| !TestTrue(TEXT("premessa: il ventaglio ha celle pagate"), Fan.PaidCells().Num() > 1))
	{
		DestroyApPreviewBench(B);
		return false;
	}

	// Ogni cella pagata di `Ventaglio`: l'etichetta prima del click, il piano dopo. Torna i profili che il piano ha prodotto.
	FName ProfiloDellaCara;
	const auto OgniCellaPagata = [this, &B, &Cara, &ProfiloDellaCara](const TCHAR* Caso, const FRTMovementFan& Ventaglio)
	{
		TSet<FName> Visti;
		int32 Sbagliate = 0;
		int32 Cliccate = 0;
		int32 RigheDiverse = 0;
		for (const FRTCellId& Cella : Ventaglio.PaidCells())
		{
			const int32 Costo = Ventaglio.CostOf(Cella);
			const TOptional<ERTMoveBand> Fascia = Ventaglio.BandOf(Cella);
			if (Cella == B.Unit->Cell || !Fascia.IsSet())
			{
				// La cella da cui si parte: il click apre il verso e non muove. Il piano non ha un movimento da confrontare.
				continue;
			}
			// Gli ingressi PRIMA del click, come li comporrebbe `ForHoveredCell`: dopo, il piano dell'unita' e' un altro.
			RTMoveClickLabel::FRTMoveClickLabelInputs Ingressi = RTMoveClickLabel::InputsFor(*B.Unit, Fascia.GetValue(), Costo);
			const RTMoveClickLabel::FRTMoveClickLabelView Vista = RTMoveClickLabel::Build(Ingressi);

			B.PC->HandleClickOnCellForTest(Cella);
			++Cliccate;
			const FClickBenchPlannedMove Piano = ClickBenchPlannedMove(B.Unit);
			const int32 CostoPosato = B.Unit->GetPlan().PlannedPathCost();
			const bool bGiusta = Piano.Entries > 0 && CostoPosato == Costo && Vista.ProfileId == Piano.ProfileId
				&& Vista.ActionPoints == Piano.ActionPoints && Vista.Lines.Num() > 0;
			if (!bGiusta && ++Sbagliate <= 5)
			{
				AddError(FString::Printf(TEXT("%s: %s a costo %d (posato %d): etichetta %s, %d AP [%s]; piano %s, %d AP in %d voci"),
					Caso, *Cella.ToString(), Costo, CostoPosato, *Vista.ProfileId.ToString(), Vista.ActionPoints,
					*ClickBenchText(Vista), *Piano.ProfileId.ToString(), Piano.ActionPoints, Piano.Entries));
			}

			// Le stesse righe con l'azione che la voce di movimento del piano porta: le conseguenze non vengono da un'azione indovinata.
			Ingressi.ProfileAction = Piano.FirstAction;
			const RTMoveClickLabel::FRTMoveClickLabelView DalPiano = RTMoveClickLabel::Build(Ingressi);
			if (Piano.Entries > 0 && !ClickBenchSameLines(Vista.Lines, DalPiano.Lines) && ++RigheDiverse <= 5)
			{
				AddError(FString::Printf(TEXT("%s: %s, con l'azione della voce del piano (%s) l'etichetta dice [%s], non [%s]"), Caso,
					*Cella.ToString(), *Piano.FirstAction.ActionId.ToString(), *ClickBenchText(DalPiano), *ClickBenchText(Vista)));
			}

			Visti.Add(Piano.ProfileId);
			if (Cella == Cara)
			{
				ProfiloDellaCara = Vista.ProfileId;
			}
			B.Unit->ClearPlannedMove();
		}
		TestTrue(*FString::Printf(TEXT("%s: premessa, il test ha cliccato delle celle"), Caso), Cliccate > 0);
		TestEqual(*FString::Printf(TEXT("%s: su ogni cella pagata l'etichetta nomina il profilo e la spesa del piano dopo il click"), Caso),
			Sbagliate, 0);
		TestEqual(*FString::Printf(TEXT("%s: e dice le righe che darebbe l'azione della voce di movimento del piano"), Caso), RigheDiverse, 0);
		return Visti;
	};

	const TSet<FName> Visti = OgniCellaPagata(TEXT("senza riserva"), Fan);
	TestTrue(TEXT("il profilo Move compare"), Visti.Contains(Lib::ProfileMove));
	TestTrue(TEXT("il profilo Sprint compare"), Visti.Contains(Lib::ProfileSprint));
	TestEqual(TEXT("la cella cara si legge a Movement Point: Sprint"), ProfiloDellaCara, Lib::ProfileSprint);

	// --- Sneak dichiarato: il profilo non ha un'azione sua, e la voce del piano porta `Action.Move` ([D-425]) ----------------------
	B.Unit->SetPlannedMovementProfile(Lib::ProfileSneak);
	B.PC->RefreshPlanningOverlay(B.Unit);
	const FRTMovementFan Sguscio = B.Map->GetPreviewMovementFan();
	if (!TestTrue(TEXT("premessa: lo Sneak non ha un'azione nel catalogo"), Lib::FindActionForProfile(Lib::ProfileSneak).ActionId.IsNone())
		|| !TestTrue(TEXT("premessa: il ventaglio di Sneak ha celle pagate oltre quella dell'unita'"), Sguscio.PaidCells().Num() > 1))
	{
		DestroyApPreviewBench(B);
		return false;
	}
	const TSet<FName> VistiSneak = OgniCellaPagata(TEXT("Sneak dichiarato"), Sguscio);
	TestTrue(TEXT("con Sneak dichiarato il piano produce solo Sneak"), VistiSneak.Num() == 1 && VistiSneak.Contains(Lib::ProfileSneak));
	B.Unit->SetPlannedMovementProfile(NAME_None);

	// --- La corsa negata, sull'unita' vera (#4199 F1) -------------------------------------------------------------------------
	B.Unit->ApplyStatus(TAG_Status_Unbalanced, URTCombatLibrary::UnbalancedDurationTurns);
	B.PC->RefreshPlanningOverlay(B.Unit);
	const FRTMovementFan Sbilanciato = B.Map->GetPreviewMovementFan();
	if (!TestTrue(TEXT("premessa: l'unita' e' sbilanciata"), B.Unit->HasStatus(TAG_Status_Unbalanced))
		|| !TestTrue(TEXT("premessa: il ventaglio va oltre il tetto di Move, in un tratto in piu'"),
			Sbilanciato.CellsOf(ERTMoveBand::Chained).Num() > 0))
	{
		DestroyApPreviewBench(B);
		return false;
	}
	const TSet<FName> VistiSbilanciato = OgniCellaPagata(TEXT("corsa negata"), Sbilanciato);
	TestTrue(TEXT("a corsa negata il profilo Move compare"), VistiSbilanciato.Contains(Lib::ProfileMove));
	TestFalse(TEXT("e lo Sprint no"), VistiSbilanciato.Contains(Lib::ProfileSprint));
	B.Unit->RemoveStatus(TAG_Status_Unbalanced);
	if (!TestFalse(TEXT("premessa: lo stato e' tolto prima della riserva"), B.Unit->HasStatus(TAG_Status_Unbalanced)))
	{
		DestroyApPreviewBench(B);
		return false;
	}

	// Il profilo non e' la fascia: con il ripiegamento riservato dall'Overwatch ogni cella e' nella fascia `Move` (#4199), e il piano
	// produce `Withdraw`. Un'etichetta che leggesse il profilo dal colore della cella direbbe `Move`.
	const int32 Sentinella = RTAbilityFixtures::AddCoreAbilityInSlot(B.Unit, TEXT("Action.Overwatch"), B.Guardia);
	if (!TestTrue(TEXT("premessa: l'Overwatch e' nel kit"), Sentinella != INDEX_NONE))
	{
		DestroyApPreviewBench(B);
		return false;
	}
	B.PC->SelectAbilityForCurrentForTest(Sentinella);
	B.Unit->SelectAbility(INDEX_NONE);
	B.PC->RefreshPlanningOverlay(B.Unit);
	const FRTMovementFan Riservato = B.Map->GetPreviewMovementFan();
	if (!TestEqual(TEXT("premessa: l'Overwatch riserva il ripiegamento"),
			Lib::ReservedProfileForPlan(URTPlanValidationLibrary::MakePlanFor(B.Unit)), Lib::ProfileWithdraw)
		|| !TestTrue(TEXT("premessa: il ventaglio riservato ha celle pagate oltre quella dell'unita'"), Riservato.PaidCells().Num() > 1)
		|| !TestEqual(TEXT("premessa: ogni cella pagata e' nella fascia Move"), Riservato.CellsOf(ERTMoveBand::Move).Num(),
			Riservato.PaidCells().Num()))
	{
		DestroyApPreviewBench(B);
		return false;
	}
	TestTrue(TEXT("con la riserva il profilo Withdraw compare"), OgniCellaPagata(TEXT("con la riserva"), Riservato).Contains(Lib::ProfileWithdraw));
	DestroyApPreviewBench(B);
	return true;
}

/**
 * **Con un waypoint gia' posato, gli AP dell'etichetta sono quelli dell'intero movimento dopo il click**: il waypoint al tetto di `Move`,
 * poi una cella sulla stessa riga oltre il primo tratto. L'etichetta di quella cella dice gli AP di tutto il percorso, e sono quelli che il
 * piano spende per il movimento dopo il click vero: non quelli del solo tratto che il click aggiunge, ne' quelli del waypoint di prima.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTMoveClickLabelTheCostIsTheWholeMoveAfterAWaypointTest,
	"RefactorTactics.MoveClickLabel.TheCostIsTheWholeMoveAfterAWaypoint",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTMoveClickLabelTheCostIsTheWholeMoveAfterAWaypointTest::RunTest(const FString&)
{
	using namespace RTApPreviewBench;
	using Lib = URTMovementProfileLibrary;
	FApPreviewBench B = MakeApPreviewBench();
	if (!TestTrue(TEXT("il banco esiste"), B.IsValid()))
	{
		DestroyApPreviewBench(B);
		return false;
	}
	const int32 Walk = Lib::FindProfile(Lib::ProfileMove).ResolveMoveBudget(B.Unit->GetEffectiveMoveRange());
	const int32 FirstLeg = B.Unit->MoveBudgetForLegs(1);
	if (!TestTrue(TEXT("premessa: il tetto di Move e' sotto il primo tratto"), 0 < Walk && Walk < FirstLeg)
		|| !TestTrue(TEXT("premessa: il residuo paga due tratti"), B.Unit->AffordableMoveLegs() >= 2))
	{
		DestroyApPreviewBench(B);
		return false;
	}

	B.PC->HandleClickOnCellForTest(ClickBenchEastOf(B.Unit->Cell, Walk));
	if (!TestEqual(TEXT("premessa: il primo waypoint si posa"), B.Unit->GetPlan().PlannedWaypoints().Num(), 1))
	{
		DestroyApPreviewBench(B);
		return false;
	}
	const FClickBenchPlannedMove PrimaDelClick = ClickBenchPlannedMove(B.Unit);
	B.PC->RefreshPlanningOverlay(B.Unit);

	const FRTCellId Oltre = ClickBenchEastOf(B.Unit->Cell, FirstLeg + 1);
	B.Map->SetHoveredCell(Oltre, /*bValid=*/ true);
	const RTMoveClickLabel::FRTMoveClickLabelView Vista = RTMoveClickLabel::ForHoveredCell(*B.PC, *B.Map);
	if (!TestEqual(TEXT("premessa: la cella oltre il primo tratto costa, dall'unita', il tratto piu' uno"),
			B.Map->GetPreviewMoveCost(Oltre), FirstLeg + 1)
		|| !TestTrue(*FString::Printf(TEXT("premessa: la cella ha l'etichetta: %s"), *ClickBenchText(Vista)), Vista.Lines.Num() > 0))
	{
		DestroyApPreviewBench(B);
		return false;
	}

	B.PC->HandleClickOnCellForTest(Oltre);
	if (!TestEqual(TEXT("premessa: il secondo waypoint si posa"), B.Unit->GetPlan().PlannedWaypoints().Num(), 2))
	{
		DestroyApPreviewBench(B);
		return false;
	}
	const FClickBenchPlannedMove Piano = ClickBenchPlannedMove(B.Unit);
	TestTrue(TEXT("premessa: il percorso intero chiede piu' AP del solo primo waypoint"), Piano.ActionPoints > PrimaDelClick.ActionPoints);
	TestEqual(*FString::Printf(TEXT("gli AP dell'etichetta sono quelli dell'intero movimento nel piano: %s"), *ClickBenchText(Vista)),
		Vista.ActionPoints, Piano.ActionPoints);
	TestEqual(TEXT("e il profilo e' quello del piano"), Vista.ProfileId, Piano.ProfileId);
	DestroyApPreviewBench(B);
	return true;
}

/**
 * **Con un movimento base di 1 il silenzio non si offre**: il tetto di `Sneak` si tronca a 0, e il promemoria prometterebbe un movimento
 * che non esiste. Su ogni cella del ventaglio nessuna riga comincia con "In silenzio". Il controllo e' lo stesso banco col movimento base
 * di Gadget, dove il promemoria c'e'.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTMoveClickLabelATinyRangeNeverOffersSilenceTest,
	"RefactorTactics.MoveClickLabel.ATinyRangeNeverOffersSilence",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTMoveClickLabelATinyRangeNeverOffersSilenceTest::RunTest(const FString&)
{
	using namespace RTApPreviewBench;
	FApPreviewBench B = MakeApPreviewBench();
	if (!TestTrue(TEXT("il banco esiste"), B.IsValid()))
	{
		DestroyApPreviewBench(B);
		return false;
	}
	const auto CelleCheOffronoIlSilenzio = [&B]()
	{
		const FRTMovementFan& Fan = B.Map->GetPreviewMovementFan();
		int32 Offerte = 0;
		for (int32 Index = 0; Index < static_cast<int32>(ERTMoveBand::Count); ++Index)
		{
			for (const FRTCellId& Cell : Fan.CellsOf(static_cast<ERTMoveBand>(Index)))
			{
				Offerte += ClickBenchHasLineStartingWith(ClickBenchOfFanCell(*B.Unit, Fan, Cell), TEXT("In silenzio")) ? 1 : 0;
			}
		}
		return Offerte;
	};

	B.PC->RefreshPlanningOverlay(B.Unit);
	TestTrue(TEXT("controllo: col movimento base di Gadget il silenzio si offre"), CelleCheOffronoIlSilenzio() > 0);

	// `MoveRange` e' il movimento base dell'unita', pubblico come lo scrivono `RTUnbalancedProneTests`.
	B.Unit->MoveRange = 1;
	if (!TestEqual(TEXT("premessa: il movimento base e' 1"), B.Unit->GetEffectiveMoveRange(), 1)
		|| !TestEqual(TEXT("premessa: il tetto di Sneak si tronca a 0"),
			URTMovementProfileLibrary::FindProfile(URTMovementProfileLibrary::ProfileSneak).ResolveMoveBudget(1), 0))
	{
		DestroyApPreviewBench(B);
		return false;
	}
	B.PC->RefreshPlanningOverlay(B.Unit);
	const FRTMovementFan& Fan = B.Map->GetPreviewMovementFan();
	if (!TestTrue(TEXT("premessa: il ventaglio ha celle pagate oltre quella dell'unita'"), Fan.PaidCells().Num() > 1))
	{
		DestroyApPreviewBench(B);
		return false;
	}
	TestEqual(TEXT("con movimento base 1 nessuna cella offre il silenzio"), CelleCheOffronoIlSilenzio(), 0);
	DestroyApPreviewBench(B);
	return true;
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
