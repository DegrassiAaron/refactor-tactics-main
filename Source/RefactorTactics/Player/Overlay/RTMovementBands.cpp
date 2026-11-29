#include "Player/Overlay/RTMovementBands.h"
#include "Ability/RTMovementProfileLibrary.h"
#include "Core/RTGameplayTags.h"
#include "Turn/Actions/RTPlanValidationLibrary.h" // MakePlanFor: la riserva si legge dal piano, come fa `ARTUnit::MoveLegsForCost`
#include "Turn/Resolution/RTHexSim.h"             // FRTHexReachableCell
#include "Unit/RTUnit.h"

namespace
{
	/**
	 * I tre tetti in Movement Point che separano le fasce interne, per un movimento base e una corsa concessa o negata.
	 *
	 * Si calcolano una volta per ventaglio e non per cella: `FindProfile` ricostruisce il catalogo a ogni chiamata, e il ventaglio
	 * ha centinaia di celle.
	 */
	struct FMovementBandCeilings
	{
		int32 Silent = 0;
		int32 Move = 0;
		/** Il tetto NUDO del primo tratto: con la corsa negata e' quello di `Move`, e la fascia `Run` non ha celle. */
		int32 FirstLeg = 0;
	};

	FMovementBandCeilings MovementBandCeilings(const RTMovementBands::FRTMoveBandInputs& In)
	{
		FMovementBandCeilings Ceilings;
		Ceilings.Silent = URTMovementProfileLibrary::FindProfile(URTMovementProfileLibrary::ProfileSneak).ResolveMoveBudget(In.UnitMoveRange);
		Ceilings.Move = URTMovementProfileLibrary::FindProfile(URTMovementProfileLibrary::ProfileMove).ResolveMoveBudget(In.UnitMoveRange);
		Ceilings.FirstLeg = URTMovementProfileLibrary::MoveBudgetForLegs(1, In.UnitMoveRange, NAME_None, NAME_None, In.bRunDenied);
		return Ceilings;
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
			return ERTMoveBand::Silent; // il tetto dichiarato vale sull'intero movimento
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
		const int32 ExtraLegs = URTMovementProfileLibrary::ExtraMoveLegsForCost(Cost, In.UnitMoveRange, NAME_None, NAME_None, In.bRunDenied);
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
	const FMovementBandCeilings Ceilings = MovementBandCeilings(In);

	FRTMovementFan Fan;
	for (const FRTHexReachableCell& Reachable : Cells)
	{
		const int32 TotalCost = WaypointCost + Reachable.Cost;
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
