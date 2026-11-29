#pragma once

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "Ability/RTMovementProfileLibrary.h"
#include "Map/RTCellId.h"
#include "Map/RTHexLibrary.h"
#include "Map/Actor/RTHexMapActor.h"
#include "Map/Overlay/RTMovementFan.h"
#include "Unit/RTUnit.h"

#if WITH_DEV_AUTOMATION_TESTS

/**
 * Gli aiuti comuni dei test del ventaglio diviso in fasce (#4199): `RTMovementFanPreviewTests.cpp` (per costo) e
 * `RTMovementFanStateTests.cpp` (per stato dell'unita'). Un namespace NOMINATO con funzioni `inline`, come
 * `RTApPreviewBench`: nella unity build due namespace anonimi con lo stesso nome collidono, un'entita' sola no.
 */
namespace RTMovementFanPreview
{
	inline const TCHAR* FanPreviewBandName(const TOptional<ERTMoveBand> Band)
	{
		if (!Band.IsSet())
		{
			return TEXT("fuori dal ventaglio");
		}
		switch (Band.GetValue())
		{
		case ERTMoveBand::Silent:     return TEXT("Silent");
		case ERTMoveBand::Move:       return TEXT("Move");
		case ERTMoveBand::Run:        return TEXT("Run");
		case ERTMoveBand::Chained:    return TEXT("Chained");
		case ERTMoveBand::ChainedAlt: return TEXT("ChainedAlt");
		case ERTMoveBand::Unpaid:     return TEXT("Unpaid");
		default:                      return TEXT("Count");
		}
	}

	/** Il tetto di Movement Point di un profilo per il movimento base dell'unita': la stessa lettura che fa il gioco. */
	inline int32 FanPreviewCeiling(const FName ProfileId, const ARTUnit& Unit)
	{
		return URTMovementProfileLibrary::FindProfile(ProfileId).ResolveMoveBudget(Unit.GetEffectiveMoveRange());
	}

	/** La riga dritta verso est che parte da `From`: `Row[k]` e' a `k` passi, da 0 a `Length` compresi. */
	inline TArray<FRTCellId> FanPreviewRow(const FRTCellId& From, const int32 Length)
	{
		TArray<FRTCellId> Row = { From };
		while (Row.Num() <= Length)
		{
			Row.Add(URTHexLibrary::Neighbor(Row.Last(), ERTHexDirection::E));
		}
		return Row;
	}

	/** Asserisce la fascia di una cella del ventaglio dell'attore e, se sbaglia, dice la cella, il suo costo e le due fasce. */
	inline bool FanPreviewBandIs(FAutomationTestBase& Test, const TCHAR* What, const ARTHexMapActor* Map, const FRTCellId& Cell,
		const ERTMoveBand Expected)
	{
		const TOptional<ERTMoveBand> Got = Map->GetPreviewMovementFan().BandOf(Cell);
		return Test.TestTrue(*FString::Printf(TEXT("%s: %s a costo %d, attesa %s, letta %s"), What, *Cell.ToString(),
			Map->GetPreviewMoveCost(Cell), FanPreviewBandName(Expected), FanPreviewBandName(Got)), Got == Expected);
	}

	/** Le premesse del banco piano: la cella `Row[k]` e' nel ventaglio e costa `k`. */
	inline bool FanPreviewCostIs(FAutomationTestBase& Test, const ARTHexMapActor* Map, const FRTCellId& Cell, const int32 Expected)
	{
		return Test.TestEqual(*FString::Printf(TEXT("premessa: %s costa %d"), *Cell.ToString(), Expected),
			Map->GetPreviewMoveCost(Cell), Expected);
	}
}

#endif // WITH_DEV_AUTOMATION_TESTS
