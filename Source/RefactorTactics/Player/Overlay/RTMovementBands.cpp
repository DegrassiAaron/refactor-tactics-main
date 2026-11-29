#include "Player/Overlay/RTMovementBands.h"
#include "Ability/RTMovementProfileLibrary.h"
#include "Core/RTGameplayTags.h"
#include "Turn/Actions/RTPlanValidationLibrary.h" // MakePlanFor: la riserva si legge dal piano, come fa `ARTUnit::MoveLegsForCost`
#include "Turn/Resolution/RTHexSim.h"             // FRTHexReachableCell
#include "Unit/RTUnit.h"

namespace
{
	/**
	 * I tre tetti in Movement Point che separano le fasce interne, per un movimento base e una corsa concessa o negata, e (per
	 * `BuildFan`) i budget dei tratti fino al budget pagato.
	 *
	 * `BuildFan` li calcola una volta per ventaglio e non per cella: `FindProfile` ricostruisce il catalogo a ogni chiamata, e il
	 * ventaglio ha centinaia di celle. `BandForCost`, che giudica un costo solo, li calcola per quel costo.
	 */
	struct FMovementBandCeilings
	{
		int32 Silent = 0;
		int32 Move = 0;
		/** Il tetto NUDO del primo tratto: con la corsa negata e' quello di `Move`, e la fascia `Run` non ha celle. */
		int32 FirstLeg = 0;
		/**
		 * `LegBudgets[k]` e' il budget di `k + 1` tratti (`MoveBudgetForLegs`), dal primo fino al primo che copre il budget pagato. Li
		 * riempie solo `BuildFan`: vuoto, i tratti in piu' di un costo si chiedono a `ExtraMoveLegsForCost`.
		 */
		TArray<int32> LegBudgets;
	};

	FMovementBandCeilings MovementBandCeilings(const RTMovementBands::FRTMoveBandInputs& In)
	{
		FMovementBandCeilings Ceilings;
		Ceilings.Silent = URTMovementProfileLibrary::FindProfile(URTMovementProfileLibrary::ProfileSneak).ResolveMoveBudget(In.UnitMoveRange);
		Ceilings.Move = URTMovementProfileLibrary::FindProfile(URTMovementProfileLibrary::ProfileMove).ResolveMoveBudget(In.UnitMoveRange);
		Ceilings.FirstLeg = URTMovementProfileLibrary::MoveBudgetForLegs(1, In.UnitMoveRange, NAME_None, NAME_None, In.bRunDenied);
		return Ceilings;
	}

	/**
	 * I budget di 1, 2, ... tratti, chiesti a `MoveBudgetForLegs` e non ricavati qui: una divisione locale sarebbe una seconda copia
	 * di `ExtraMoveLegsForCost`. Ci si ferma al primo che copre il budget pagato, perche' oltre ogni costo e' `Unpaid`, o al primo
	 * che non cresce: un'unita' senza movimento base non ha tratti in piu'.
	 */
	TArray<int32> MovementBandLegBudgets(const RTMovementBands::FRTMoveBandInputs& In, const int32 FirstLeg)
	{
		TArray<int32> Budgets;
		if (In.PaidBudget == INDEX_NONE)
		{
			return Budgets;
		}
		Budgets.Add(FirstLeg);
		while (Budgets.Last() < In.PaidBudget)
		{
			const int32 Next = URTMovementProfileLibrary::MoveBudgetForLegs(Budgets.Num() + 1, In.UnitMoveRange, NAME_None, NAME_None,
				In.bRunDenied);
			if (Next <= Budgets.Last())
			{
				break;
			}
			Budgets.Add(Next);
		}
		return Budgets;
	}

	/**
	 * I tratti oltre il primo che un costo oltre il primo tratto chiede. Con i budget gia' calcolati, il primo tratto che lo copre
	 * (`LegBudgets[k]` copre `k` tratti in piu'); senza, la libreria. Le due vie danno la stessa risposta, e
	 * `MovementBands.TheFanAgreesWithBandForCost` lo misura.
	 */
	int32 MovementBandExtraLegs(const int32 Cost, const RTMovementBands::FRTMoveBandInputs& In, const FMovementBandCeilings& Ceilings)
	{
		if (Ceilings.LegBudgets.IsEmpty())
		{
			return URTMovementProfileLibrary::ExtraMoveLegsForCost(Cost, In.UnitMoveRange, NAME_None, NAME_None, In.bRunDenied);
		}
		for (int32 Extra = 1; Extra < Ceilings.LegBudgets.Num(); ++Extra)
		{
			if (Cost <= Ceilings.LegBudgets[Extra])
			{
				return Extra;
			}
		}
		return 0;
	}

	ERTMoveBand MovementBandAt(int32 Cost, const RTMovementBands::FRTMoveBandInputs& In, const FMovementBandCeilings& Ceilings)
	{
		if (In.PaidBudget == INDEX_NONE || Cost > In.PaidBudget)
		{
			return ERTMoveBand::Unpaid;
		}
		if (!In.ReservedProfileId.IsNone())
		{
			return ERTMoveBand::Move; // il ripiegamento e' un movimento ordinario piu' corto
		}
		if (In.DeclaredProfileId == URTMovementProfileLibrary::ProfileSneak)
		{
			// Il tetto dichiarato vale sull'intero movimento, anche quando tronca a 0: il ventaglio e' allora la sola cella dell'unita', e
			// con `Sneak` dichiarato il disegno vuole l'area gialla da sola (`MovementBands.ADeclaredSneakIsYellowEvenAtZero`). Il salto
			// delle fasce di tetto 0, piu' sotto, vale per il costo letto senza dichiarazione.
			return ERTMoveBand::Silent;
		}

		// Una fascia con tetto 0 non esiste: il costo 0 non vi cade solo perche' `0 <= 0`.
		if (Ceilings.Silent > 0 && Cost <= Ceilings.Silent)
		{
			return ERTMoveBand::Silent;
		}
		if (Ceilings.Move > 0 && Cost <= Ceilings.Move)
		{
			return ERTMoveBand::Move;
		}
		// Con la corsa negata `FirstLeg` e' `Move`, e il controllo sopra ha gia' risposto: la fascia di corsa non ha celle.
		if (Ceilings.FirstLeg > 0 && Cost <= Ceilings.FirstLeg)
		{
			return ERTMoveBand::Run;
		}

		// Oltre il primo tratto: i tratti in piu' si alternano, cosi' due consecutivi non stanno nella stessa fascia.
		const int32 ExtraLegs = MovementBandExtraLegs(Cost, In, Ceilings);
		if (ExtraLegs <= 0)
		{
			// Nessun tratto in piu' esiste: succede solo a un'unita' che non si muove (movimento base 0, tutti i tetti a 0). Il suo
			// ventaglio e' la sua cella, e non deve disegnarsi come un tratto concatenato.
			return ERTMoveBand::Move;
		}
		return (ExtraLegs % 2 != 0) ? ERTMoveBand::Chained : ERTMoveBand::ChainedAlt;
	}
}

ERTMoveBand RTMovementBands::BandForCost(int32 Cost, const FRTMoveBandInputs& In)
{
	return MovementBandAt(Cost, In, MovementBandCeilings(In));
}

FRTMovementFan RTMovementBands::BuildFan(const TArray<FRTHexReachableCell>& Cells, int32 WaypointCost, const FRTMoveBandInputs& In)
{
	// Una volta per ventaglio: classificare una cella non chiede piu' niente alla libreria dei profili.
	FMovementBandCeilings Ceilings = MovementBandCeilings(In);
	Ceilings.LegBudgets = MovementBandLegBudgets(In, Ceilings.FirstLeg);
	// `INDEX_NONE` e' il «costo ignoto» del codice: inoltrato per sbaglio sposterebbe ogni fascia di uno.
	const int32 KnownWaypointCost = FMath::Max(0, WaypointCost);

	FRTMovementFan Fan;
	for (const FRTHexReachableCell& Reachable : Cells)
	{
		const int32 TotalCost = KnownWaypointCost + Reachable.Cost;
		Fan.Add(MovementBandAt(TotalCost, In, Ceilings), Reachable.Cell, TotalCost);
	}
	Fan.bChainedIsRun = !In.bRunDenied;
	return Fan;
}

RTMovementBands::FRTMoveBandInputs RTMovementBands::InputsFor(const ARTUnit& Unit, int32 PaidBudget)
{
	// Le stesse chiamate di `ARTUnit::MoveLegsForCost`: il tetto dichiarato, la riserva del piano e la corsa negata.
	FRTMoveBandInputs In;
	In.UnitMoveRange = Unit.GetEffectiveMoveRange();
	In.DeclaredProfileId = Unit.GetPlan().PlannedMovementProfileId();
	In.ReservedProfileId = URTMovementProfileLibrary::ReservedProfileForPlan(URTPlanValidationLibrary::MakePlanFor(&Unit));
	In.bRunDenied = Unit.HasStatus(TAG_Status_Unbalanced);
	In.PaidBudget = PaidBudget;
	return In;
}
