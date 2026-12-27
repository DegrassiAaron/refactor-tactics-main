#pragma once

#include "CoreMinimal.h"
#include "Combat/RTCombatLibrary.h" // ERTTargetRefusal

struct FRTHoverTargetView;

/**
 * **IL SEGNO DEL BERSAGLIO RIFIUTATO** -- `#3512`, fetta 3 di `#4191`.
 *
 * Accanto al cursore, quando l'azione armata rifiuterebbe il bersaglio sotto di lui, un cerchio barrato e una parola che dice perche'; per
 * il rifiuto di portata, in piu', una linea tratteggiata dall'origine di mira alla cella sotto il cursore. Lo dicono anche lo slot
 * armato della barra, che diventa `Invalid` ([D-459]), e dopo il click la riga di testo in basso (`ARTHUD::RefusalText`).
 *
 * Le regole stanno qui e sono pure. Chi disegna e' `RTHoverBox::Draw` (la parola e la linea) con `RTHudTextBox::Draw` (il segno), e legge
 * la sola vista che l'arbitro ha posato (`ARTPlayerController::GetHoverTargetView`): nessun giudizio rifatto, nessun raggio, nessuna unita'.
 * ⛔ Privacy ([D-225]): quella vista e' la stessa per un nemico ignoto e per una cella vuota, quindi lo e' anche il segno.
 */
namespace RTTargetRefusalBadge
{
	/** Vero per i rifiuti che lo slot mostra come `Invalid` ([D-459]): tutti tranne `None` e `Nothing`. Lo chiama anche la dock. */
	REFACTORTACTICS_API bool Shows(ERTTargetRefusal Refusal);

	/**
	 * Il segno accanto al cursore: un rifiuto che si mostra (`Shows`), a barra non in sola lettura, a bersaglio non ancora dichiarato. E
	 * tace anche dove il click farebbe altro, e in questi tre casi lo slot resta `Invalid`:
	 * - dove accetterebbe (`bAccepted`), cosi' non smentisce l'area. Il rifiuto e' giudicato sulla cella sotto il cursore e l'accettazione
	 *   sul corpo che il raggio colpisce: sul piano attivo la cella sotto il cursore e' quella del corpo (`ResolveCellUnderCursor`), e i
	 *   due giudizi sono sulla stessa cella; il rifiuto e l'accettazione stanno insieme solo per un corpo su un altro piano, che il click
	 *   bersaglia mentre la cella sotto il cursore viene dal piano attivo;
	 * - col modificatore della camera tenuto (`bCameraGesture`: il sinistro e' un gesto della camera, non mira niente);
	 * - sul corpo di un'unita' che il click seleziona invece di mirare (`bClickSelectsUnit`: una propria che si comanda, o la selezionata).
	 *
	 * ⚠️ **Limite noto, scritto e non corretto**, della stessa causa: col cursore sul corpo di un nemico rifiutato che sta su un piano
	 * diverso da quello attivo, mentre la cella del piano attivo sotto il cursore non ha niente da rifiutare, non compaiono ne' l'area (il
	 * click rifiuta il corpo) ne' il segno (la cella sotto il cursore non rifiuta). Sul piano attivo il segno sul corpo di un nemico
	 * rifiutato compare.
	 */
	REFACTORTACTICS_API bool ShowsFor(const FRTHoverTargetView& View);

	/** La parola del motivo, ASCII perche' si scrive sul Canvas; vuota se `Shows` e' falso. */
	REFACTORTACTICS_API FString Word(ERTTargetRefusal Refusal);

	/** Vero per il solo rifiuto di portata: la linea tratteggiata dall'origine di mira alla cella. */
	REFACTORTACTICS_API bool DrawsRangeLine(ERTTargetRefusal Refusal);

	/** Il colore del rifiuto: quello del testo in basso dopo un click rifiutato, che lo legge di qui. */
	REFACTORTACTICS_API FLinearColor Color();
}
