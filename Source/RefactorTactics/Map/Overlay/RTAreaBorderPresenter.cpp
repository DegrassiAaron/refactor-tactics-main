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

	/** Posa `Instances` sulla famiglia, se c'e' e se c'e' chi sa posare; solo allora la famiglia risulta posata. */
	void AreaBorderPresenterShow(const TWeakObjectPtr<URTAreaBorderComponent>& Family,
		const TArray<FRTAreaBorderInstance>& Instances, const FRTAreaBorderPoseFn& PoseOf, bool& bPosed)
	{
		URTAreaBorderComponent* Component = Family.Get();
		if (Component && PoseOf)
		{
			Component->Show(Instances, PoseOf);
			bPosed = true;
		}
	}

	/** Come `AreaBorderPresenterShow`, ma salta una famiglia che mostra gia' esattamente `NewInstances`. */
	void AreaBorderPresenterShowIfChanged(const TWeakObjectPtr<URTAreaBorderComponent>& Family,
		TArray<FRTAreaBorderInstance>& Current, TArray<FRTAreaBorderInstance>&& NewInstances,
		const FRTAreaBorderPoseFn& PoseOf, bool& bPosed)
	{
		if (bPosed && NewInstances == Current)
		{
			return;
		}
		Current = MoveTemp(NewInstances);
		AreaBorderPresenterShow(Family, Current, PoseOf, bPosed);
	}
}

void FRTAreaBorderPresenter::Bind(URTAreaBorderComponent* InBehind, URTAreaBorderComponent* InFront, FRTAreaBorderPoseFn InPoseOf)
{
	Behind = InBehind;
	Front = InFront;
	PoseOf = MoveTemp(InPoseOf);
	// Cio' che le famiglie mostrano ora non l'ha posato questo legame: il primo cambio, o il primo `Repose`, le riscrive.
	bBehindPosed = false;
	bFrontPosed = false;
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
	// Le istanze sono le stesse, le trasformate no: tutte e due, senza confronto.
	AreaBorderPresenterShow(Behind, BehindInstances, PoseOf, bBehindPosed);
	AreaBorderPresenterShow(Front, FrontInstances, PoseOf, bFrontPosed);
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

	TArray<FRTAreaBorderInstance> NewBehind;
	TArray<FRTAreaBorderInstance> NewFront;
	for (const FRTAreaBorderInstance& Instance : URTAreaBorderComposer::Compose(Requests, bShowEveryCell))
	{
		(Instance.bFront ? NewFront : NewBehind).Add(Instance);
	}
	AreaBorderPresenterShowIfChanged(Behind, BehindInstances, MoveTemp(NewBehind), PoseOf, bBehindPosed);
	AreaBorderPresenterShowIfChanged(Front, FrontInstances, MoveTemp(NewFront), PoseOf, bFrontPosed);
}
