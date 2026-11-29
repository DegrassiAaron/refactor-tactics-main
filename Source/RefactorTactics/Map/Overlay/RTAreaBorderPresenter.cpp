#include "Map/Overlay/RTAreaBorderPresenter.h"

#include "Map/Overlay/RTAreaBorderComponent.h"
#include "Map/Overlay/RTAreaBorderComposer.h"
#include "Map/Overlay/RTAreaBorderSlots.h"
#include "Map/Overlay/RTMovementFan.h"

namespace
{
	/** L'indice dello slot nella tabella, o `INDEX_NONE` per `Count` e per un valore fuori dall'enum. */
	int32 AreaBorderPresenterIndex(const ERTAreaBorderSlot Slot)
	{
		const int32 Index = static_cast<int32>(Slot);
		return Index < static_cast<int32>(ERTAreaBorderSlot::Count) ? Index : INDEX_NONE;
	}

	/** Mette `Request` nello slot; `true` se cambia quello che c'era. Non ricompone: lo fa chi chiama, una volta. */
	bool AreaBorderPresenterStore(TOptional<FRTAreaBorderRequest>& Stored, const FRTAreaBorderRequest& Request)
	{
		if (Stored.IsSet() && Stored.GetValue() == Request)
		{
			return false;
		}
		Stored = Request;
		return true;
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
	if (Index == INDEX_NONE || !AreaBorderPresenterStore(Slots[Index], Request))
	{
		return false;
	}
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

bool FRTAreaBorderPresenter::SetMovementFan(const FRTMovementFan& Fan)
{
	// Le sei richieste prima, la composizione dopo: lo slot di ogni fascia e il suo significato li dice la tabella, qui si posa.
	bool bChanged = false;
	for (int32 Index = 0; Index < static_cast<int32>(ERTMoveBand::Count); ++Index)
	{
		const ERTMoveBand Band = static_cast<ERTMoveBand>(Index);
		const ERTAreaBorderSlot Slot = RTAreaBorderSlots::SlotForBand(Band);
		const int32 SlotIndex = AreaBorderPresenterIndex(Slot);
		if (SlotIndex == INDEX_NONE)
		{
			continue;
		}
		FRTOverlayArea Area;
		Area.Cells = Fan.CellsOf(Band);
		Area.Meaning = RTAreaBorderSlots::MeaningForBand(Band, Fan.bChainedIsRun);
		bChanged |= AreaBorderPresenterStore(Slots[SlotIndex], RTAreaBorderSlots::RequestFor(Slot, Area));
	}
	if (bChanged)
	{
		Recompose();
	}
	return bChanged;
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
