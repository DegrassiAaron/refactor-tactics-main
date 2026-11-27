#include "Map/Overlay/RTAreaBorderPresenter.h"

#include "Map/Overlay/RTAreaBorderComponent.h"
#include "Map/Overlay/RTAreaBorderComposer.h"
#include "Map/Overlay/RTAreaBorderSlots.h"

namespace
{
	/** L'indice dello slot nella tabella, o `INDEX_NONE` per `Count` e per un valore fuori dall'enum. */
	int32 AreaBorderPresenterIndex(const ERTAreaBorderSlot Slot)
	{
		const int32 Index = static_cast<int32>(Slot);
		return Index < static_cast<int32>(ERTAreaBorderSlot::Count) ? Index : INDEX_NONE;
	}

	/**
	 * Due richieste uguali in ogni campo, anche in quelli che oggi la composizione non legge (`Source`, `Certainty`): una
	 * richiesta che li cambia ricompone per niente, una che li ignorasse resterebbe ferma il giorno in cui contano.
	 */
	bool AreaBorderPresenterSameRequest(const FRTAreaBorderRequest& A, const FRTAreaBorderRequest& B)
	{
		return A.Area.Cells == B.Area.Cells && A.Area.Meaning == B.Area.Meaning && A.Area.Source == B.Area.Source
			&& A.Area.Certainty == B.Area.Certainty && A.Mode == B.Mode && A.Layer == B.Layer && A.bDashed == B.bDashed
			&& A.Edges == B.Edges && A.ColorOverride == B.ColorOverride && A.FrontOverride == B.FrontOverride;
	}
}

void FRTAreaBorderPresenter::Bind(URTAreaBorderComponent* InBehind, URTAreaBorderComponent* InFront, FRTAreaBorderPoseFn InPoseOf)
{
	Behind = InBehind;
	Front = InFront;
	PoseOf = MoveTemp(InPoseOf);
}

bool FRTAreaBorderPresenter::SetSlot(const ERTAreaBorderSlot Slot, const FRTAreaBorderRequest& Request)
{
	const int32 Index = AreaBorderPresenterIndex(Slot);
	if (Index == INDEX_NONE)
	{
		return false;
	}
	TOptional<FRTAreaBorderRequest>& Stored = Slots[Index];
	if (Stored.IsSet() && AreaBorderPresenterSameRequest(Stored.GetValue(), Request))
	{
		return false;
	}
	Stored = Request;
	Recompose();
	return true;
}

bool FRTAreaBorderPresenter::SetSlotArea(const ERTAreaBorderSlot Slot, const FRTOverlayArea& Area)
{
	return SetSlot(Slot, RTAreaBorderSlots::RequestFor(Slot, Area));
}

bool FRTAreaBorderPresenter::ClearSlot(const ERTAreaBorderSlot Slot)
{
	const int32 Index = AreaBorderPresenterIndex(Slot);
	if (Index == INDEX_NONE || !Slots[Index].IsSet())
	{
		return false;
	}
	Slots[Index].Reset();
	Recompose();
	return true;
}

void FRTAreaBorderPresenter::SetShowEveryCell(const bool bShow)
{
	if (bShowEveryCell == bShow)
	{
		return;
	}
	bShowEveryCell = bShow;
	Recompose();
}

void FRTAreaBorderPresenter::Repose()
{
	if (!PoseOf)
	{
		return;
	}
	if (URTAreaBorderComponent* Family = Behind.Get())
	{
		Family->Show(BehindInstances, PoseOf);
	}
	if (URTAreaBorderComponent* Family = Front.Get())
	{
		Family->Show(FrontInstances, PoseOf);
	}
}

void FRTAreaBorderPresenter::Recompose()
{
	// Nell'ordine degli slot, saltando i vuoti: e' l'ordine che spareggia la contesa a parita' di priorita', quindi deve
	// essere lo stesso a ogni giro.
	TArray<FRTAreaBorderRequest> Requests;
	for (const TOptional<FRTAreaBorderRequest>& Slot : Slots)
	{
		if (Slot.IsSet())
		{
			Requests.Add(Slot.GetValue());
		}
	}

	BehindInstances.Reset();
	FrontInstances.Reset();
	for (const FRTAreaBorderInstance& Instance : URTAreaBorderComposer::Compose(Requests, bShowEveryCell))
	{
		(Instance.bFront ? FrontInstances : BehindInstances).Add(Instance);
	}
	Repose();
}
