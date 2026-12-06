// L'area sotto il cursore contro il click VERO (#3512, fetta 3; [D-128]: l'hover annuncia cio' che il click esegue).
//
// 🔑 **Il giudizio non si confronta con una regola scritta nel test, ma col gestore del click**: per ogni caso si chiede
// a `RTHoverTarget` se il click poserebbe il bersaglio e quali celle colpirebbe, POI si clicca con la seam del controller
// (`HandleClickOnCellForTest`, `DispatchUnitClickForTest`) e si legge che cosa il piano ha dichiarato e che cosa l'attore mostra.
//
// Il raggio non gira senza viewport, quindi si inietta: `Gather(PC, Unita')` e' «il cursore sul corpo di quell'unita'»,
// `Gather(PC, nullptr)` «il cursore sul pavimento». Il banco e' quello dei rifiuti dello slot (`RTSlotRefusalBenchSupport.h`):
// Muiren in `(-1,0)`, un nemico noto in `(-2,0)`, il muro alla vista lungo `q = 0`.

#include "Misc/AutomationTest.h"
#include "Ability/RTActionData.h"
#include "Ability/Catalog/RTHeroCatalogLibrary.h"
#include "Combat/RTCombatLibrary.h"
#include "Combat/RTHexCombatLibrary.h"
#include "Map/RTHexCellData.h"
#include "Map/RTHexLibrary.h"
#include "Map/RTHexMapAsset.h"
#include "Player/Overlay/RTHoverTarget.h"
#include "Player/RTPlayerController.h"
#include "Player/RTPointerInteraction.h"
#include "Unit/RTUnit.h"
#include "Tests/Player/Overlay/RTHoverTargetBenchSupport.h"
#include "Tests/Shared/RTWorldFixtures.h"
#include "Tests/UI/HUD/RTSlotRefusalBenchSupport.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	/** Che cosa ha incontrato la passata: sono le premesse che rendono il confronto non vacuo. */
	struct FHoverBenchSweepSeen
	{
		int32 Refused = 0;               // celle in mappa che il click rifiuta
		int32 Accepted = 0;
		int32 AcceptedWithAlly = 0;      // l'alleato sta su una cella colpita
		int32 AcceptedWithAllyCells = 0; // ...e l'area lo segna come fuoco amico
		int32 AcceptedLeavingMap = 0;    // una cella colpita sta fuori dalla mappa
	};

	/**
	 * Per ogni cella entro la portata piu' un anello dall'origine di mira, col cursore sul pavimento: il giudizio, poi il click.
	 * L'area si mostra se e solo se il click posa il bersaglio; dove si mostra, le sue celle sono quelle che l'attore mostra dopo.
	 */
	bool HoverBenchGroundSweep(FAutomationTestBase& Test, const TCHAR* Name, RTSlotRefusalBench::FSlotRefusalBench& B,
		const ARTUnit* Ally, FHoverBenchSweepSeen& Seen)
	{
		const URTActionData* Armed = B.Mine->GetAbility(B.Mine->SelectedAbilityIndex);
		if (!Test.TestNotNull(FString::Printf(TEXT("%s: premessa, un'azione armata"), Name), Armed))
		{
			return false;
		}
		const FRTCellId Origin = B.Mine->AimOriginFor(Armed->Def.ResolutionPhase);
		for (const FRTCellId& Cell : URTHexLibrary::HexArea(Origin, Armed->RangeCells + 1))
		{
			const FString What = FString::Printf(TEXT("%s, cella (%d,%d,%d)"), Name, Cell.X, Cell.Y, Cell.Layer);
			if (!RTHoverTargetBench::ResetHoverBenchPlan(Test, B.Mine, What))
			{
				return false;
			}
			// Come l'hover del controller: la cella e' valida se la mappa la contiene.
			B.MapActor->SetHoveredCell(Cell, B.Map->ContainsCell(Cell));
			const FRTHoverTargetView View = RTHoverTargetBench::JudgeOnBench(B, nullptr);
			const FRTBlastPreview Blast = RTHoverTarget::BlastFor(B.World, *B.Mine, View);
			B.PC->HandleClickOnCellForTest(Cell);
			const bool bDeclared = RTHoverTargetBench::DeclaresCell(B.Mine, Cell);

			Test.TestEqual(What + TEXT(": l'area si mostra se e solo se il click posa il bersaglio"), View.ShowsArea(), bDeclared);
			if (!View.ShowsArea())
			{
				Test.TestEqual(What + TEXT(": senza area, BlastFor e' vuota"), Blast.HitCells.Num(), 0);
				Seen.Refused += (B.Map->ContainsCell(Cell) && !bDeclared) ? 1 : 0;
				continue;
			}
			if (!bDeclared)
			{
				continue; // il disaccordo e' gia' rosso qui sopra
			}
			++Seen.Accepted;
			Test.TestTrue(What + TEXT(": un bersaglio a terra"), View.bTargetsCell && View.TargetCell == Cell);
			RTHoverTargetBench::BoardShowsBlast(Test, What, B.MapActor, Blast);
			if (Ally && Blast.HitCells.Contains(Ally->Cell))
			{
				++Seen.AcceptedWithAlly;
				Seen.AcceptedWithAllyCells += Blast.AllyCells.Contains(Ally->Cell) ? 1 : 0;
			}
			const URTHexMapAsset* Map = B.Map;
			Seen.AcceptedLeavingMap += Blast.HitCells.ContainsByPredicate(
				[Map](const FRTCellId& C) { return !Map->ContainsCell(C); }) ? 1 : 0;
		}
		return true;
	}
}

/**
 * 🔴 **UN BERSAGLIO A TERRA: L'AREA SOTTO IL CURSORE E' QUELLA CHE IL CLICK DISEGNA** — per un'azione ad area (`Muiren.CircularTide`)
 * e per la predittiva `Hero.Ivrin.InterceptShot`, che e' singola ma mira a una cella (`TargetKindForAction`).
 *
 * Le premesse: per l'area una cella rifiutata, una accettata con un alleato dentro (segnato come fuoco amico) e una accettata la cui
 * area esce dalla mappa. Per la predittiva una cella rifiutata e una accettata con l'alleato SULLA cella colpita, che l'area — come
 * l'attore — non segna come fuoco amico ([D-610] (3)). ⚠️ Che l'area della predittiva esca dalla mappa non puo' succedere: e' la sola
 * cella mirata, e una cella fuori mappa il click non la accetta.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTHoverTargetGroundAimTest,
	"RefactorTactics.HoverTarget.AGroundAimIsWhatTheClickDraws",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTHoverTargetGroundAimTest::RunTest(const FString&)
{
	using namespace RTSlotRefusalBench;
	FSlotRefusalBench B;
	if (!TestTrue(TEXT("banco di prova"), SetUpSlotRefusalBench(B)))
	{
		RTWorldFixtures::DestroyWorld(B.World);
		return false;
	}
	// Un'alleata comandabile, a due passi: dentro le aree di piu' celle accettate.
	ARTUnit* Ally = SpawnSlotRefusalUnit(B.World, B.Mine->TeamId, URTHeroCatalogLibrary::MakeIvrin(), FRTCellId(-3, 1, 0));
	const int32 Area = FindSlotRefusalAreaAction(B.Mine);
	B.PC->ArmKitAbility(Area);
	if (!TestNotNull(TEXT("premessa: l'alleata"), Ally)
		|| !TestTrue(TEXT("premessa: il kit ha un'azione ad area"), Area != INDEX_NONE)
		|| !TestEqual(TEXT("premessa: l'area e' armata"), B.Mine->SelectedAbilityIndex, Area)
		|| !TestEqual(TEXT("premessa: in Targeting"), B.PC->GetPointerContext(), ERTPointerContext::Targeting)
		|| !TestEqual(TEXT("premessa: l'area mira a una cella"), B.PC->GetPointerTargetKind(), ERTPointerTargetKind::Cell))
	{
		RTWorldFixtures::DestroyWorld(B.World);
		return false;
	}
	FHoverBenchSweepSeen AreaSeen;
	if (HoverBenchGroundSweep(*this, TEXT("area"), B, Ally, AreaSeen))
	{
		TestTrue(TEXT("area, premessa: una cella rifiutata"), AreaSeen.Refused > 0);
		TestTrue(TEXT("area, premessa: un'area accettata con l'alleata dentro, segnata come fuoco amico"),
			AreaSeen.AcceptedWithAllyCells > 0);
		TestTrue(TEXT("area, premessa: un'area accettata che esce dalla mappa"), AreaSeen.AcceptedLeavingMap > 0);
	}

	// --- La predittiva: una cella adiacente, accanto all'alleata -----------------------------------------------------------
	const int32 Intercept = AddSlotRefusalHeroAction(B.Mine, URTHeroCatalogLibrary::MakeIvrin(), TEXT("Hero.Ivrin.InterceptShot"));
	MoveSlotRefusalUnit(Ally, FRTCellId(-1, 1, 0)); // adiacente all'attaccante: la portata della predittiva e' 1
	if (TestTrue(TEXT("premessa: la predittiva e' nel kit"), Intercept != INDEX_NONE))
	{
		RTHoverTargetBench::ResetHoverBenchPlan(*this, B.Mine, TEXT("predittiva"));
		B.PC->ArmKitAbility(Intercept);
		const URTActionData* A = B.Mine->GetAbility(Intercept);
		if (TestEqual(TEXT("premessa: la predittiva e' armata"), B.Mine->SelectedAbilityIndex, Intercept)
			&& TestTrue(TEXT("premessa: e' predittiva"), A && A->Def.PredictiveTargeting != ERTPredictiveTargeting::None)
			&& TestEqual(TEXT("premessa: mira a una cella"), B.PC->GetPointerTargetKind(), ERTPointerTargetKind::Cell))
		{
			FHoverBenchSweepSeen Seen;
			if (HoverBenchGroundSweep(*this, TEXT("predittiva"), B, Ally, Seen))
			{
				TestTrue(TEXT("predittiva, premessa: una cella rifiutata"), Seen.Refused > 0);
				TestTrue(TEXT("predittiva, premessa: una cella accettata con l'alleata sopra"), Seen.AcceptedWithAlly > 0);
				TestEqual(TEXT("predittiva: chi c'e' gia' non e' fuoco amico (D-610 (3))"), Seen.AcceptedWithAllyCells, 0);
			}
		}
	}

	RTWorldFixtures::DestroyWorld(B.World);
	return true;
}

/**
 * 🔴 **UN BERSAGLIO-UNITA': COL CURSORE SUL CORPO DI UN NEMICO NOTO L'AREA E' QUELLA CHE IL CLICK DISEGNA**, per un colpo singolo
 * (`Hero.Ivrin.PulseShot`, in coda al kit) e per una linea (`Hero.Muiren.PressureJet`). Fuori portata o dietro il muro l'area non
 * c'e', e il click non pianifica.
 *
 * ⚠️ Entrambe le azioni chiedono la linea di tiro su una COPIA del banco: da D-490 (#3608) l'attacco base mira al buio, e oltre il
 * muro il click accetterebbe. La premessa di ogni caso e' chiesta al classificatore del click.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTHoverTargetUnitAimTest,
	"RefactorTactics.HoverTarget.AUnitAimIsWhatTheClickDraws",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTHoverTargetUnitAimTest::RunTest(const FString&)
{
	using namespace RTSlotRefusalBench;
	FSlotRefusalBench B;
	if (!TestTrue(TEXT("banco di prova"), SetUpSlotRefusalBench(B)))
	{
		RTWorldFixtures::DestroyWorld(B.World);
		return false;
	}
	const int32 Single = AddSlotRefusalHeroAction(B.Mine, URTHeroCatalogLibrary::MakeIvrin(), TEXT("Hero.Ivrin.PulseShot"));
	if (!TestTrue(TEXT("premessa: il colpo singolo e' nel kit"), Single != INDEX_NONE))
	{
		RTWorldFixtures::DestroyWorld(B.World);
		return false;
	}
	B.Mine->Abilities[Single]->Def.LineOfSightPolicy = ERTLineOfSightPolicy::Required; // copia del banco: vedi sopra

	const TPair<const TCHAR*, int32> Actions[] = { { TEXT("colpo singolo"), Single }, { TEXT("linea"), GSlotRefusalAttacco } };
	int32 OutOfRangeCases = 0;
	for (const TPair<const TCHAR*, int32>& Entry : Actions)
	{
		const TCHAR* Name = Entry.Key;
		RTHoverTargetBench::ResetHoverBenchPlan(*this, B.Mine, Name);
		B.PC->ArmKitAbility(Entry.Value);
		const URTActionData* A = B.Mine->GetAbility(Entry.Value);
		if (!TestEqual(FString::Printf(TEXT("%s, premessa: armata"), Name), B.Mine->SelectedAbilityIndex, Entry.Value)
			|| !TestEqual(FString::Printf(TEXT("%s, premessa: mira a un'unita'"), Name), B.PC->GetPointerTargetKind(),
				ERTPointerTargetKind::Unit)
			|| !TestTrue(FString::Printf(TEXT("%s, premessa: la forma"), Name),
				A && (Entry.Value == Single ? A->Shape == ERTAbilityShape::Single : A->Shape == ERTAbilityShape::Line)))
		{
			continue;
		}
		const FRTCellId Origin = B.Mine->AimOriginFor(A->Def.ResolutionPhase);
		const auto Reason = [&B, A, &Origin](const FRTCellId& To)
		{
			return URTCombatLibrary::ClassifyHexTargeting(B.Map, Origin, To, A->RangeCells, A->Def.LineOfSightPolicy,
				A->Def.MinRangeCells, URTCombatLibrary::CrossLayerAimFor(A->Def));
		};

		// I casi, ciascuno con la cella del nemico e il motivo atteso dal classificatore del click.
		TArray<TPair<FRTCellId, ERTHexTargetReason>> Cases = {
			{ GSlotRefusalInVista, ERTHexTargetReason::Ok },
			{ GSlotRefusalDietroIlMuro, ERTHexTargetReason::NoLineOfSight },
		};
		for (const FRTHexCellData& C : B.Map->Cells)
		{
			if (C.Id != B.Mine->Cell && Reason(C.Id) == ERTHexTargetReason::OutOfRange)
			{
				Cases.Add({ C.Id, ERTHexTargetReason::OutOfRange });
				++OutOfRangeCases;
				break;
			}
		}
		for (const TPair<FRTCellId, ERTHexTargetReason>& Case : Cases)
		{
			const FString What = FString::Printf(TEXT("%s, nemico in (%d,%d,%d)"), Name, Case.Key.X, Case.Key.Y, Case.Key.Layer);
			MoveSlotRefusalUnit(B.Nemico, Case.Key);
			B.MapActor->SetHoveredCell(Case.Key, /*bValid=*/ true);
			if (!TestEqual(What + TEXT(": premessa, il motivo del classificatore"), Reason(Case.Key), Case.Value)
				|| !RTHoverTargetBench::ResetHoverBenchPlan(*this, B.Mine, What))
			{
				continue;
			}
			const FRTHoverTargetView View = RTHoverTargetBench::JudgeOnBench(B, B.Nemico);
			const FRTBlastPreview Blast = RTHoverTarget::BlastFor(B.World, *B.Mine, View);
			TestTrue(What + TEXT(": il click sul corpo e' consumato"), B.PC->DispatchUnitClickForTest(B.Nemico, B.Mine));
			if (Case.Value == ERTHexTargetReason::Ok)
			{
				TestTrue(What + TEXT(": l'area si mostra"), View.ShowsArea());
				TestTrue(What + TEXT(": sul nemico, alla sua cella"),
					!View.bTargetsCell && View.TargetUnit.Get() == B.Nemico && View.TargetCell == Case.Key);
				TestTrue(What + TEXT(": il click lo bersaglia"), RTHoverTargetBench::DeclaresUnit(B.Mine, B.Nemico));
				TestTrue(What + TEXT(": premessa, l'area ha celle"), Blast.HitCells.Num() > 0);
				RTHoverTargetBench::BoardShowsBlast(*this, What, B.MapActor, Blast);
			}
			else
			{
				TestFalse(What + TEXT(": nessuna area"), View.ShowsArea());
				TestEqual(What + TEXT(": BlastFor e' vuota"), Blast.HitCells.Num(), 0);
				TestFalse(What + TEXT(": e il click non pianifica"), RTHoverTargetBench::DeclaresATarget(B.Mine));
			}
		}
		MoveSlotRefusalUnit(B.Nemico, GSlotRefusalInVista);
	}
	TestTrue(TEXT("premessa: almeno un nemico fuori portata (il colpo singolo, portata 4)"), OutOfRangeCases > 0);

	RTWorldFixtures::DestroyWorld(B.World);
	return true;
}

/**
 * 🔴 **UN BERSAGLIO GIA' DICHIARATO NON MOSTRA UN'AREA SOTTO IL CURSORE**: dopo un click accettato, col cursore su un altro
 * bersaglio che il click accetterebbe — un'altra cella, e il corpo del nemico — la vista dice accettato e dichiarato, l'area non
 * si mostra, `BlastFor` e' vuota, e l'anteprima dichiarata sull'attore resta com'era.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTHoverTargetDeclaredTest,
	"RefactorTactics.HoverTarget.ADeclaredTargetShowsNoArea",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTHoverTargetDeclaredTest::RunTest(const FString&)
{
	using namespace RTSlotRefusalBench;
	FSlotRefusalBench B;
	if (!TestTrue(TEXT("banco di prova"), SetUpSlotRefusalBench(B)))
	{
		RTWorldFixtures::DestroyWorld(B.World);
		return false;
	}
	const int32 Area = FindSlotRefusalAreaAction(B.Mine);
	B.PC->ArmKitAbility(Area);
	const URTActionData* A = B.Mine->GetAbility(Area);
	if (!TestNotNull(TEXT("premessa: l'area"), A)
		|| !TestEqual(TEXT("premessa: armata"), B.Mine->SelectedAbilityIndex, Area))
	{
		RTWorldFixtures::DestroyWorld(B.World);
		return false;
	}
	// Due celle che la porta del click accetta, chieste a lei.
	const FRTCellId Origin = B.Mine->AimOriginFor(A->Def.ResolutionPhase);
	TArray<FRTCellId> Accepted;
	for (const FRTHexCellData& C : B.Map->Cells)
	{
		if (Accepted.Num() < 2 && URTCombatLibrary::DescribeCellTargetRefusal(B.Map, Origin, C.Id, A->RangeCells,
				A->Def.LineOfSightPolicy, A->Def.MinRangeCells, URTCombatLibrary::CrossLayerAimFor(A->Def)).Refusal
			== ERTTargetRefusal::None)
		{
			Accepted.Add(C.Id);
		}
	}
	if (!TestEqual(TEXT("premessa: due celle accettate"), Accepted.Num(), 2))
	{
		RTWorldFixtures::DestroyWorld(B.World);
		return false;
	}
	B.MapActor->SetHoveredCell(Accepted[0], /*bValid=*/ true);
	B.PC->HandleClickOnCellForTest(Accepted[0]);
	if (!TestTrue(TEXT("premessa: il click ha dichiarato la prima cella"), RTHoverTargetBench::DeclaresCell(B.Mine, Accepted[0]))
		|| !TestTrue(TEXT("premessa: e l'attore mostra la sua area"), B.MapActor->NumPreviewHitCells() > 0))
	{
		RTWorldFixtures::DestroyWorld(B.World);
		return false;
	}
	// L'anteprima dichiarata, fotografata sulle celle che un'area di questa azione puo' toccare.
	const auto Snapshot = [&B, A, &Origin]()
	{
		TArray<FRTCellId> Hit;
		TArray<FRTCellId> Ally;
		for (const FRTCellId& C : URTHexLibrary::HexArea(Origin, A->RangeCells + A->AreaRadius + 1))
		{
			if (B.MapActor->IsPreviewHitCell(C)) { Hit.Add(C); }
			if (B.MapActor->IsPreviewAllyHitCell(C)) { Ally.Add(C); }
		}
		return TPair<TArray<FRTCellId>, TArray<FRTCellId>>(Hit, Ally);
	};
	const TPair<TArray<FRTCellId>, TArray<FRTCellId>> Before = Snapshot();
	const int32 HitBefore = B.MapActor->NumPreviewHitCells();
	const int32 AllyBefore = B.MapActor->NumPreviewAllyHitCells();

	B.MapActor->SetHoveredCell(Accepted[1], /*bValid=*/ true);
	const TPair<const TCHAR*, const ARTUnit*> Pointers[] = { { TEXT("un'altra cella"), nullptr }, { TEXT("il corpo del nemico"), B.Nemico } };
	for (const TPair<const TCHAR*, const ARTUnit*>& Pointer : Pointers)
	{
		const FRTHoverTargetView View = RTHoverTargetBench::JudgeOnBench(B, Pointer.Value);
		const FRTBlastPreview Blast = RTHoverTarget::BlastFor(B.World, *B.Mine, View);
		TestTrue(FString::Printf(TEXT("%s: il click lo accetterebbe"), Pointer.Key), View.bAccepted);
		TestTrue(FString::Printf(TEXT("%s: il bersaglio e' gia' dichiarato"), Pointer.Key), View.bTargetDeclared);
		TestFalse(FString::Printf(TEXT("%s: quindi nessuna area sotto il cursore"), Pointer.Key), View.ShowsArea());
		TestTrue(FString::Printf(TEXT("%s: e BlastFor e' vuota"), Pointer.Key), Blast.HitCells.Num() == 0 && Blast.AllyCells.Num() == 0);
	}
	TestEqual(TEXT("l'attore ha le stesse celle colpite"), B.MapActor->NumPreviewHitCells(), HitBefore);
	TestEqual(TEXT("e le stesse alleate"), B.MapActor->NumPreviewAllyHitCells(), AllyBefore);
	const TPair<TArray<FRTCellId>, TArray<FRTCellId>> After = Snapshot();
	TestTrue(TEXT("e sono le stesse celle"), After.Key == Before.Key && After.Value == Before.Value);

	RTWorldFixtures::DestroyWorld(B.World);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
