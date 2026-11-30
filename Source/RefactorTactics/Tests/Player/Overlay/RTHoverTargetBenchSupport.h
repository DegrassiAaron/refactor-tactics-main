#pragma once

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "Combat/RTHexCombatLibrary.h"
#include "Map/Actor/RTHexMapActor.h"
#include "Map/RTHexCellData.h"
#include "Map/RTHexMapAsset.h"
#include "Player/RTPlayerController.h"
#include "Player/RTPointerInteraction.h"
#include "Player/Overlay/RTHoverTarget.h"
#include "Turn/RTUnitPlan.h"
#include "Unit/RTUnit.h"
#include "Tests/Shared/RTUnitPlanTestAccess.h"
#include "Tests/UI/HUD/RTSlotRefusalBenchSupport.h"

#if WITH_DEV_AUTOMATION_TESTS

/**
 * Cio' che i test del giudizio sotto il cursore sul banco hanno in comune (#3512, fetta 3): azzerare il piano fra un click e
 * l'altro, chiedere al piano che cosa il click ha dichiarato, confrontare le celle dell'area con quelle che l'attore mostra.
 * Lo usano `RTHoverTargetBenchTests.cpp`, `RTHoverTargetClickPathTests.cpp` e i test del cablaggio nell'arbitro
 * (`RTHoverAreaWiringTests.cpp`, `RTHoverAreaExitTests.cpp`); il banco e' quello dei rifiuti dello slot
 * (`Tests/UI/HUD/RTSlotRefusalBenchSupport.h`).
 *
 * Un namespace NOMINATO con funzioni `inline`, come `RTSlotRefusalBench`: nella unity build due namespace anonimi con lo stesso
 * nome collidono, un'entita' sola no.
 */
namespace RTHoverTargetBench
{
	/**
	 * Azzera cio' che un click scrive — azione principale, bersaglio-unita', cella, waypoint e rotta — e ASSERISCE che il piano
	 * sia vuoto: un azzeramento fallito non deve poter far passare il click successivo per il primo. L'azione resta armata:
	 * `SelectedAbilityIndex` non e' il piano.
	 */
	inline bool ResetHoverBenchPlan(FAutomationTestBase& Test, ARTUnit* Unit, const FString& What)
	{
		Unit->DisarmPlannedMainAction();
		FRTUnitPlanTestAccess::SetAttackCell(*Unit, FRTCellId());
		FRTUnitPlanTestAccess::ResetWaypoints(*Unit);
		FRTUnitPlanTestAccess::ResetPath(*Unit);
		const FRTUnitPlan& Plan = Unit->GetPlan();
		return Test.TestTrue(FString::Printf(TEXT("%s: il piano e' vuoto prima del click"), *What),
			Plan.PlannedAbilityIndex() == INDEX_NONE && Plan.PlannedAttackTarget() == nullptr && !Plan.bAttackTargetsCell()
				&& Plan.PlannedWaypoints().Num() == 0);
	}

	/** Il click ha posato un bersaglio, di qualunque forma. */
	inline bool DeclaresATarget(const ARTUnit* Unit)
	{
		return Unit->GetPlan().PlannedAttackTarget() != nullptr || Unit->GetPlan().bAttackTargetsCell();
	}

	/** Il click ha posato l'azione armata su quella cella, a terra. */
	inline bool DeclaresCell(const ARTUnit* Unit, const FRTCellId& Cell)
	{
		const FRTUnitPlan& Plan = Unit->GetPlan();
		return Plan.PlannedAbilityIndex() == Unit->SelectedAbilityIndex && Plan.bAttackTargetsCell() && Plan.PlannedAttackCell() == Cell;
	}

	/** Il click ha posato l'azione armata su quell'unita'. */
	inline bool DeclaresUnit(const ARTUnit* Unit, const ARTUnit* Target)
	{
		const FRTUnitPlan& Plan = Unit->GetPlan();
		return Plan.PlannedAbilityIndex() == Unit->SelectedAbilityIndex && !Plan.bAttackTargetsCell() && Plan.PlannedAttackTarget() == Target;
	}

	/**
	 * L'attore mostra le celle dell'area, e solo quelle: lo stesso numero di celle colpite e di celle alleate, e ognuna dentro.
	 * L'attore le ha ricevute dal click (`RTPlanningPreview::Refresh`), l'area da `RTHoverTarget::BlastFor`.
	 */
	inline bool BoardShowsBlast(FAutomationTestBase& Test, const FString& What, const ARTHexMapActor* Board, const FRTBlastPreview& Blast)
	{
		bool bOk = Test.TestEqual(What + TEXT(": l'attore mostra tante celle colpite quante l'area"), Board->NumPreviewHitCells(),
			Blast.HitCells.Num());
		bOk &= Test.TestEqual(What + TEXT(": e tante celle alleate"), Board->NumPreviewAllyHitCells(), Blast.AllyCells.Num());
		for (const FRTCellId& Cell : Blast.HitCells)
		{
			bOk &= Test.TestTrue(FString::Printf(TEXT("%s: la cella colpita (%d,%d,%d) e' sull'attore"), *What, Cell.X, Cell.Y, Cell.Layer),
				Board->IsPreviewHitCell(Cell));
		}
		for (const FRTCellId& Cell : Blast.AllyCells)
		{
			bOk &= Test.TestTrue(FString::Printf(TEXT("%s: la cella alleata (%d,%d,%d) e' sull'attore"), *What, Cell.X, Cell.Y, Cell.Layer),
				Board->IsPreviewAllyHitCell(Cell));
		}
		return bOk;
	}

	/** Due aree uguali campo per campo. */
	inline bool SameBlast(const FRTBlastPreview& A, const FRTBlastPreview& B)
	{
		return A.Origin == B.Origin && A.bOriginFromPlannedDash == B.bOriginFromPlannedDash && A.HitCells == B.HitCells
			&& A.AllyCells == B.AllyCells && A.bMarksOccupants == B.bMarksOccupants;
	}

	/** Il giudizio col raggio iniettato: `UnderRay` e' l'unita' sul cui corpo sta il cursore, `nullptr` il pavimento. */
	inline FRTHoverTargetView JudgeOnBench(const RTSlotRefusalBench::FSlotRefusalBench& B, const ARTUnit* UnderRay)
	{
		return RTHoverTarget::Decide(RTHoverTarget::Gather(*B.PC, UnderRay));
	}

	// ---- L'area sotto il cursore attraverso l'arbitro (#3512): `RTHoverAreaWiringTests.cpp`, `RTHoverAreaExitTests.cpp` --------------
	//
	// ⚠️ **Il raggio non si inietta attraverso il controller**: l'arbitro chiama `RTHoverTarget::Judge`, e senza viewport il suo raggio
	// non colpisce niente. L'oracolo e' quindi il giudizio col cursore sul pavimento (`JudgeOnBench(B, nullptr)`), e questi test usano
	// un'azione che mira a terra. Il corpo di un'unita' lo inietta un host di prova davanti all'arbitro: `RTHoverAreaBodyTests.cpp`.

	/**
	 * Arma l'azione ad area del kit (`FindSlotRefusalAreaAction`) e ne ASSERISCE le premesse: armata, in `Targeting`, a bersaglio cella.
	 * `INDEX_NONE` se una manca.
	 */
	inline int32 ArmHoverBenchArea(FAutomationTestBase& Test, const RTSlotRefusalBench::FSlotRefusalBench& B)
	{
		const int32 Area = RTSlotRefusalBench::FindSlotRefusalAreaAction(B.Mine);
		if (!Test.TestTrue(TEXT("premessa: il kit ha un'azione ad area"), Area != INDEX_NONE))
		{
			return INDEX_NONE;
		}
		B.PC->ArmKitAbility(Area);
		const bool bOk = Test.TestEqual(TEXT("premessa: l'area e' armata"), B.Mine->SelectedAbilityIndex, Area)
			&& Test.TestEqual(TEXT("premessa: in Targeting"), B.PC->GetPointerContext(), ERTPointerContext::Targeting)
			&& Test.TestEqual(TEXT("premessa: l'area mira a una cella"), B.PC->GetPointerTargetKind(), ERTPointerTargetKind::Cell);
		return bOk ? Area : INDEX_NONE;
	}

	/** Il cursore su `Cell` e poi un tick dell'arbitro, nell'ordine di `PlayerTick`: prima l'hover, poi il confronto. */
	inline void HoverBenchTick(const RTSlotRefusalBench::FSlotRefusalBench& B, const FRTCellId& Cell)
	{
		B.MapActor->SetHoveredCell(Cell, B.Map->ContainsCell(Cell));
		B.PC->UpdatePlanningOverlay();
	}

	/** L'area che il giudizio darebbe col cursore sul pavimento di `Cell`. ⚠️ Sposta l'hover del banco, e non chiama l'arbitro. */
	inline FRTBlastPreview ExpectedHoverArea(const RTSlotRefusalBench::FSlotRefusalBench& B, const FRTCellId& Cell)
	{
		B.MapActor->SetHoveredCell(Cell, B.Map->ContainsCell(Cell));
		return RTHoverTarget::BlastFor(B.World, *B.Mine, JudgeOnBench(B, nullptr));
	}

	/**
	 * Le celle della mappa, col cursore sul pavimento e l'azione armata: quelle su cui l'area si mostra e quelle che la porta del click
	 * RIFIUTA (`Refusal != None`, lo slot rosso). Una cella che non e' ne' l'una ne' l'altra non e' in nessuna delle due. ⚠️ Sposta l'hover.
	 */
	inline void SplitHoverBenchCells(const RTSlotRefusalBench::FSlotRefusalBench& B, TArray<FRTCellId>& OutShown,
		TArray<FRTCellId>& OutRefused)
	{
		for (const FRTHexCellData& C : B.Map->Cells)
		{
			B.MapActor->SetHoveredCell(C.Id, /*bValid=*/ true);
			const FRTHoverTargetView View = JudgeOnBench(B, nullptr);
			if (View.ShowsArea())
			{
				OutShown.Add(C.Id);
			}
			else if (View.Refusal != ERTTargetRefusal::None)
			{
				OutRefused.Add(C.Id);
			}
		}
	}

	/** La board mostra sotto il cursore esattamente l'area: le colpite e le alleate di `BlastFor`, nello stesso ordine. */
	inline bool BoardHoverIs(FAutomationTestBase& Test, const FString& What, const ARTHexMapActor* Board, const FRTBlastPreview& Blast)
	{
		const bool bHit = Test.TestTrue(What + TEXT(": sotto il cursore la board ha le celle colpite dell'area"),
			Board->GetPreviewHoverHitArea().Cells == Blast.HitCells);
		const bool bAlly = Test.TestTrue(What + TEXT(": e le sue celle alleate"), Board->GetPreviewHoverAllyArea().Cells == Blast.AllyCells);
		return bHit && bAlly;
	}

	/** La board non mostra niente sotto il cursore: ne' colpite ne' alleate. */
	inline bool BoardHoverIsEmpty(FAutomationTestBase& Test, const FString& What, const ARTHexMapActor* Board)
	{
		return Test.TestTrue(What + TEXT(": sotto il cursore la board non mostra niente"),
			Board->GetPreviewHoverHitArea().Cells.Num() == 0 && Board->GetPreviewHoverAllyArea().Cells.Num() == 0);
	}
}

#endif // WITH_DEV_AUTOMATION_TESTS
