#pragma once

#include "CoreMinimal.h"
#include "Ability/RTActionDef.h"           // FRTActionDef: effetti e reazione del profilo
#include "Map/Overlay/RTMovementFan.h"     // ERTMoveBand

class ARTHexMapActor;
class ARTPlayerController;
class ARTUnit;

/**
 * **L'ETICHETTA DEL CLICK** -- `#4199`, fetta 2 di `#4191`.
 *
 * Accanto alla cella sotto il cursore, che cosa farebbe un click: il profilo con cui l'unita' si muoverebbe e quanti AP costerebbe
 * l'intero movimento, che cosa quel profilo comporta (gli stati che applica, la reazione negata), e nella fascia silenziosa il tasto che
 * dichiara `Sneak`.
 *
 * Il giudizio e' PURO (`Build`): ingressi per valore, nessun mondo. Chi raccoglie gli ingressi (`InputsFor`, `ForHoveredCell`) legge le
 * stesse funzioni del gioco: il profilo e' quello che la validazione del piano produrra' (`ProfileForPlannedSteps`, come in
 * `URTPlanValidationLibrary::MakePlanFor`), i tratti quelli di `ARTUnit::MoveLegsForCost`, il prezzo di un tratto la voce `Action.Move`.
 * La fascia del ventaglio serve solo al promemoria del tasto: il profilo non si deduce dal colore della cella.
 *
 * Il testo e' ASCII: si disegna sul Canvas dell'HUD, come le altre stringhe di `RTHUD.cpp`.
 */
namespace RTMoveClickLabel
{
	struct FRTMoveClickLabelInputs
	{
		ERTMoveBand Band = ERTMoveBand::Move;  // dal ventaglio disegnato
		FName ProfileId;                       // ProfileForPlannedSteps(costo, ...).Id: cio' che il piano produrra'
		FRTActionDef ProfileAction;            // FindActionForProfile(ProfileId), o Action.Move come in MakePlanFor: effetti e reazione
		int32 Legs = 1;                        // ARTUnit::MoveLegsForCost(costo)
		int32 ActionPointsPerLeg = 0;          // il costo di Action.Move
		FString SneakKey;                      // il nome del tasto che dichiara Sneak
	};

	struct FRTMoveClickLabelView
	{
		ERTMoveBand Band = ERTMoveBand::Move;
		FName ProfileId;
		int32 ActionPoints = 0;                // 0 senza etichetta
		TArray<FString> Lines;                 // vuoto = nessuna etichetta
	};

	/**
	 * Le righe, nell'ordine:
	 *
	 * 1. `"<Nome>: <N> AP"`, `N = Legs * ActionPointsPerLeg`, il costo dell'intero movimento dopo il click; con piu' di un tratto
	 *    `"<Nome>: <N> AP (<Legs> tratti)"`. Il nome e' del profilo: `Move` "Movimento", `Sprint` "Corsa", `Sneak` "Silenzioso",
	 *    `Withdraw` "Ripiegamento";
	 * 2. cio' che il profilo comporta, letto da `ProfileAction`: per ogni effetto di stato `"<nome> per <durata> turni"` ("turno" con
	 *    durata 1, il nome solo con una durata non positiva; il nome dal glossario, o l'ultimo segmento del tag se il glossario non lo
	 *    conosce; un effetto col tag non valido non si dice), poi `"nessuna reazione"` se la reazione e' negata, uniti da `", "`; senza
	 *    niente da dire la riga non c'e';
	 * 3. solo nella fascia `Silent` col profilo `Move`: `"In silenzio con <SneakKey>"`.
	 *
	 * Nessuna riga nella fascia `Unpaid` (li' parla il motivo `OverBudget`, [D-631]) ne' con un profilo che non e' uno dei quattro
	 * (`Still`: la cella da cui si parte).
	 */
	REFACTORTACTICS_API FRTMoveClickLabelView Build(const FRTMoveClickLabelInputs& In);

	/** Gli ingressi per una cella di quella fascia e di quel costo in Movement Point, letti dall'unita' come li legge il suo piano. */
	REFACTORTACTICS_API FRTMoveClickLabelInputs InputsFor(const ARTUnit& Unit, ERTMoveBand Band, int32 PathCost);

	/**
	 * Per la cella sotto il cursore: vuota se il click li' non muove o se la cella e' `Unpaid`. Le guardie sono quelle di
	 * `ARTPlayerController::HoveredMoveRefusal`; fascia e costo si leggono dal ventaglio che la mappa disegna.
	 */
	REFACTORTACTICS_API FRTMoveClickLabelView ForHoveredCell(const ARTPlayerController& PC, const ARTHexMapActor& HexMap);
}
