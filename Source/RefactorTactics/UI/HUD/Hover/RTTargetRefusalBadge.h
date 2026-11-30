#pragma once

#include "CoreMinimal.h"
#include "Combat/RTCombatLibrary.h" // ERTTargetRefusal

struct FRTHoverTargetView;

/**
 * **IL SEGNO DEL BERSAGLIO RIFIUTATO** -- `#3512`, fetta 3 di `#4191`.
 *
 * Accanto al cursore, quando l'azione armata rifiuterebbe il bersaglio sotto di lui, un cerchio barrato e una parola che dice perche'; per
 * il rifiuto di portata, in piu', una linea tratteggiata dall'origine di mira alla cella sotto il cursore. Fino a qui lo dicevano lo slot
 * armato della barra, che diventa `Invalid` ([D-459]), e dopo il click la riga di testo in basso.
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
	 * tace anche dove il click farebbe altro: dove accetterebbe (`bAccepted`: con la camera inclinata il corpo di un'unita' puo' coprire la
	 * cella rifiutata dietro di lui, e la board mostra l'area, che il segno non deve smentire) e col modificatore della camera tenuto
	 * (`bCameraGesture`: il sinistro e' un gesto della camera, non mira niente). In questi due casi lo slot resta `Invalid`.
	 *
	 * ⚠️ **Limite noto, scritto e non corretto**: il rifiuto e' giudicato sulla cella sotto il cursore, come quello dello slot. Col cursore
	 * sul busto di un nemico rifiutato il cui corpo copre un'altra cella, vuota, non compaiono ne' l'area (il click non accetterebbe) ne'
	 * il segno (la cella sotto il cursore non ha niente da rifiutare).
	 */
	REFACTORTACTICS_API bool ShowsFor(const FRTHoverTargetView& View);

	/** La parola del motivo, ASCII perche' si scrive sul Canvas; vuota se `Shows` e' falso. */
	REFACTORTACTICS_API FString Word(ERTTargetRefusal Refusal);

	/** Vero per il solo rifiuto di portata: la linea tratteggiata dall'origine di mira alla cella. */
	REFACTORTACTICS_API bool DrawsRangeLine(ERTTargetRefusal Refusal);

	/** Il colore del rifiuto: quello del testo in basso dopo un click rifiutato, che lo legge di qui. */
	REFACTORTACTICS_API FLinearColor Color();
}
