// #4199, fetta 2 di #4191 -- **l'etichetta del click contro il piano vero, sul banco di Gadget**: l'etichetta della cella sotto il
// cursore confrontata col piano DOPO il click vero (`HandleClickOnCellForTest`, poi `MakePlanFor`), non con un numero scritto qui.
// Il giudizio puro (`RTMoveClickLabel::Build`) ha i suoi test in `RTMoveClickLabelTests.cpp`; le guardie che spengono l'etichetta e
// il nemico nascosto stanno in `RTMoveClickLabelGuardTests.cpp`; gli aiuti comuni in `RTMoveClickLabelBenchSupport.h`.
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

namespace
{
	// ⚠️ Nomi tutti prefissati `ClickBench`: la unity build mette questo file accanto a `RTMoveClickLabelTests.cpp` e agli altri
	// test del banco, e un helper anonimo con lo stesso nome li' collide. Quelli comuni stanno in `RTMoveClickLabelBenchSupport.h`.

	using RTMoveClickLabelBench::ClickBenchText;
	using RTMoveClickLabelBench::ClickBenchSameLines;
	using RTMoveClickLabelBench::ClickBenchEastOf;
	using RTMoveClickLabelBench::ClickBenchOfFanCell;

	bool ClickBenchHasLineStartingWith(const RTMoveClickLabel::FRTMoveClickLabelView& View, const TCHAR* Prefix)
	{
		return View.Lines.ContainsByPredicate([Prefix](const FString& Line) { return Line.StartsWith(Prefix); });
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
 * I passaggi, uno per stato. Senza riserva fascia e profilo dicono la stessa cosa in ogni cella. Con `Sneak` dichiarato il profilo non ha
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

#endif // WITH_DEV_AUTOMATION_TESTS
