#pragma once

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "Combat/RTHexCombatLibrary.h"
#include "Map/Actor/RTHexMapActor.h"
#include "Player/Overlay/RTHoverTarget.h"
#include "Turn/RTUnitPlan.h"
#include "Unit/RTUnit.h"
#include "Tests/Shared/RTUnitPlanTestAccess.h"
#include "Tests/UI/HUD/RTSlotRefusalBenchSupport.h"

#if WITH_DEV_AUTOMATION_TESTS

/**
 * Cio' che i test del giudizio sotto il cursore sul banco hanno in comune (#3512, fetta 3): azzerare il piano fra un click e
 * l'altro, chiedere al piano che cosa il click ha dichiarato, confrontare le celle dell'area con quelle che l'attore mostra.
 * Lo usano `RTHoverTargetBenchTests.cpp` e `RTHoverTargetClickPathTests.cpp`; il banco e' quello dei rifiuti dello slot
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
}

#endif // WITH_DEV_AUTOMATION_TESTS
