#pragma once

#include "CoreMinimal.h"
#include "Map/Overlay/RTMovementFan.h" // ERTMoveBand, FRTMovementFan

class ARTUnit;
struct FRTHexReachableCell;

/**
 * **LE FASCE DEL VENTAGLIO DI MOVIMENTO** — `#4199`, fetta 2 di `#4191`.
 *
 * Dal costo in Movement Point del percorso a una cella alla fascia in cui la cella cade: `Silent`, `Move`, `Run`, i tratti in
 * piu' alternati (`Chained`, `ChainedAlt`) e `Unpaid` oltre cio' che il residuo paga.
 *
 * Il giudizio e' PURO: ingressi per valore, nessun mondo. Non cambia nessuna regola — i tetti non sono scritti qui, si
 * leggono da `URTMovementProfileLibrary` (`FindProfile`, `MoveBudgetForLegs`, `ExtraMoveLegsForCost`), le stesse chiamate che
 * il gioco fa per prezzare il piano. Questa libreria li mette in fila e dice a quale fascia appartiene un costo.
 */
namespace RTMovementBands
{
	struct FRTMoveBandInputs
	{
		int32 UnitMoveRange = 0;        // ARTUnit::GetEffectiveMoveRange()
		FName DeclaredProfileId;        // FRTUnitPlan::PlannedMovementProfileId(): NAME_None o Sneak
		FName ReservedProfileId;        // ReservedProfileForPlan(MakePlanFor(unita')): NAME_None o Withdraw
		bool bRunDenied = false;        // HasStatus(TAG_Status_Unbalanced)
		int32 PaidBudget = INDEX_NONE;  // il budget in Movement Point dei tratti che il residuo paga; INDEX_NONE se nessuno
	};

	/**
	 * La fascia di un costo, in quest'ordine:
	 *
	 * 1. nessun budget pagato, o costo oltre `PaidBudget` → `Unpaid`;
	 * 2. un profilo riservato (il ripiegamento dell'Overwatch) → `Move`: e' un movimento ordinario piu' corto;
	 * 3. `Sneak` dichiarato → `Silent`: il tetto vale sull'intero movimento, anche quando tronca a 0 (il ventaglio e' allora la cella
	 *    dell'unita');
	 * 4. altrimenti sul costo, saltando una fascia il cui tetto e' 0 (un movimento base di 1 tronca il tetto di `Sneak` a 0):
	 *    tetto di `Sneak` → `Silent`; tetto di `Move` → `Move`; tetto nudo del primo tratto → `Run`; oltre, i tratti in piu'
	 *    `E`: dispari → `Chained`, pari → `ChainedAlt`; se nessun tratto in piu' esiste (`E == 0`: un'unita' senza movimento base,
	 *    tutti i tetti a 0) → `Move`, perche' il ventaglio di chi non si muove e' la sua cella e non un tratto concatenato.
	 *
	 * Il costo 0 (la cella da cui parte il movimento) segue la stessa regola: sta nella fascia piu' interna che esiste.
	 */
	REFACTORTACTICS_API ERTMoveBand BandForCost(int32 Cost, const FRTMoveBandInputs& In);

	/**
	 * Il ventaglio diviso per fasce: ogni cella cade nella fascia di `WaypointCost + Cell.Cost` (il costo fino al waypoint da
	 * cui il ventaglio parte, piu' quello dal waypoint alla cella), nell'ordine d'ingresso, e `bChainedIsRun` e' falso con la
	 * corsa negata. `WaypointCost` e' `>= 0`: un valore negativo (`INDEX_NONE`, il costo ignoto) vale 0. A ogni costo la fascia e'
	 * quella di `BandForCost`; tetti e budget dei tratti si chiedono alla libreria una volta per ventaglio, non per cella.
	 */
	REFACTORTACTICS_API FRTMovementFan BuildFan(const TArray<FRTHexReachableCell>& Cells, int32 WaypointCost, const FRTMoveBandInputs& In);

	/** I quattro ingressi di un'unita', letti con le stesse chiamate di `ARTUnit::MoveLegsForCost`, piu' il budget pagato. */
	REFACTORTACTICS_API FRTMoveBandInputs InputsFor(const ARTUnit& Unit, int32 PaidBudget);
}
