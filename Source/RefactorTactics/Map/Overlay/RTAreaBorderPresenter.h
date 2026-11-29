#pragma once

#include "CoreMinimal.h"
#include "Map/Overlay/RTAreaBorderTypes.h"
#include "UObject/WeakObjectPtrTemplates.h"

class URTAreaBorderComponent;
struct FRTMovementFan;

/**
 * Chi tiene le richieste del disegno a bordo (#4192): una per slot (`ERTAreaBorderSlot`). Quando una cambia ricompone
 * tutto (`URTAreaBorderComposer::Compose`, nell'ordine degli slot) e posa: le istanze col `bFront` nella famiglia
 * davanti, le altre in quella dietro.
 *
 * Classe C++ semplice, tenuta per valore dall'attore. Non tiene in vita le famiglie (le tengono le `UPROPERTY`
 * dell'attore): le guarda con un puntatore debole, e una famiglia sparita si salta.
 *
 * Funziona anche slegato: prima di `Bind` le richieste si tengono e la composizione si fa, ma non si posa niente. La
 * posa arriva al primo `Repose` (o al primo cambio) dopo `Bind`.
 *
 * Niente ricalcolo a ogni frame: una richiesta uguale a quella che c'e' non ricompone, e dopo una ricomposizione si
 * riscrive solo la famiglia la cui lista e' cambiata. Il cursore che cambia cella (davanti) non ricarica le
 * raggiungibili (dietro), che possono essere centinaia di istanze.
 */
class REFACTORTACTICS_API FRTAreaBorderPresenter
{
public:
	/** Le due famiglie e chi sa posare una cella. Non posa: lo fa il `Repose` che segue. */
	void Bind(URTAreaBorderComponent* InBehind, URTAreaBorderComponent* InFront, FRTAreaBorderPoseFn InPoseOf);

	/** `true` se la richiesta dello slot e' cambiata; in quel caso ricompone e posa. `Count` non e' uno slot: `false`. */
	bool SetSlot(ERTAreaBorderSlot Slot, const FRTAreaBorderRequest& Request);

	/** `SetSlot` con la richiesta che `RTAreaBorderSlots::RequestFor` da' per `Area` in quello slot. */
	bool SetSlotArea(ERTAreaBorderSlot Slot, const FRTOverlayArea& Area);

	/** `true` se lo slot aveva una richiesta; in quel caso ricompone e posa. */
	bool ClearSlot(ERTAreaBorderSlot Slot);

	/**
	 * Il ventaglio di movimento diviso per fasce (#4199): scrive lo slot di ogni fascia (`RTAreaBorderSlots::SlotForBand`, dal
	 * silenzioso a quella che il residuo non paga), con l'area delle celle della fascia nel significato `MeaningForBand`, e ricompone
	 * UNA volta sola, e solo se almeno uno e' cambiato. Un `SetSlotArea` per fascia ricomporrebbe e riscriverebbe la famiglia a ogni
	 * fascia. `true` se almeno uno slot e' cambiato, come `SetSlot`: e' cio' che rende osservabile la guardia.
	 */
	bool SetMovementFan(const FRTMovementFan& Fan);

	/** Il tasto "mostra ogni cella": ricompone solo se cambia. */
	void SetShowEveryCell(bool bShow);

	/** Stesse istanze, trasformate nuove: dopo che la board si e' ricostruita o ha cambiato quota. Riposa tutte e due. */
	void Repose();

private:
	void Recompose();

	TOptional<FRTAreaBorderRequest> Slots[static_cast<int32>(ERTAreaBorderSlot::Count)];
	bool bShowEveryCell = false;

	/** L'ultima composizione, gia' divisa per famiglia: e' cio' che `Repose` riposa. */
	TArray<FRTAreaBorderInstance> BehindInstances;
	TArray<FRTAreaBorderInstance> FrontInstances;

	/** La famiglia mostra gia' la sua lista, posata da questo legame: solo allora una lista uguale si puo' saltare. */
	bool bBehindPosed = false;
	bool bFrontPosed = false;

	TWeakObjectPtr<URTAreaBorderComponent> Behind;
	TWeakObjectPtr<URTAreaBorderComponent> Front;
	FRTAreaBorderPoseFn PoseOf;
};
