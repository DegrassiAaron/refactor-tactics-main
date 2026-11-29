#pragma once

#include "CoreMinimal.h"
#include "Map/RTCellId.h"
#include "Map/RTHexLibrary.h"
#include "Map/Overlay/RTMovementFan.h"
#include "UI/HUD/Hover/RTMoveClickLabel.h"
#include "Unit/RTUnit.h"

#if WITH_DEV_AUTOMATION_TESTS

/**
 * Gli aiuti comuni dei test dell'etichetta del click sul banco di Gadget (#4199): `RTMoveClickLabelBenchTests.cpp` (l'etichetta
 * contro il piano vero) e `RTMoveClickLabelGuardTests.cpp` (dove non c'e', e il nemico nascosto). Un namespace NOMINATO con
 * funzioni `inline`, come `RTApPreviewBench`: nella unity build due namespace anonimi con lo stesso nome collidono, un'entita' sola no.
 */
namespace RTMoveClickLabelBench
{
	/** Le righe in una stringa sola, per i messaggi dei test. */
	inline FString ClickBenchText(const RTMoveClickLabel::FRTMoveClickLabelView& View)
	{
		return View.Lines.Num() > 0 ? FString::Join(View.Lines, TEXT(" | ")) : FString(TEXT("(nessuna riga)"));
	}

	/** Le stesse righe, carattere per carattere: `FString::operator==` non distingue le maiuscole. */
	inline bool ClickBenchSameLines(const TArray<FString>& A, const TArray<FString>& B)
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

	/** La cella a `Steps` passi verso est da `From`. */
	inline FRTCellId ClickBenchEastOf(const FRTCellId& From, const int32 Steps)
	{
		FRTCellId Cell = From;
		for (int32 k = 0; k < Steps; ++k)
		{
			Cell = URTHexLibrary::Neighbor(Cell, ERTHexDirection::E);
		}
		return Cell;
	}

	/** L'etichetta di una cella del ventaglio dell'attore, come `ForHoveredCell` la comporrebbe senza le guardie del cursore. */
	inline RTMoveClickLabel::FRTMoveClickLabelView ClickBenchOfFanCell(const ARTUnit& Unit, const FRTMovementFan& Fan, const FRTCellId& Cell)
	{
		const TOptional<ERTMoveBand> Band = Fan.BandOf(Cell);
		return Band.IsSet() ? RTMoveClickLabel::Build(RTMoveClickLabel::InputsFor(Unit, Band.GetValue(), Fan.CostOf(Cell)))
			: RTMoveClickLabel::FRTMoveClickLabelView();
	}
}

#endif // WITH_DEV_AUTOMATION_TESTS
