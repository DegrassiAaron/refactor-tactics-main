#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Map/Overlay/RTAreaBorderTypes.h"
#include "RTAreaBorderComposer.generated.h"

/**
 * Dalle richieste di disegno alle ISTANZE per cella: e' il giudizio del disegno a bordo, e sta qui e non
 * nell'attore.
 *
 * Tre cose, in quest'ordine:
 *  1. **Un vincitore per cella e per strato.** Su una cella contesa nello stesso strato vince la richiesta con la
 *     `PriorityFor` piu' alta; a parita', quella che viene prima nell'array. Strati diversi non si contendono
 *     niente.
 *  2. **Il lato condiviso si disegna una volta.** Un lato del perimetro la cui cella di fronte e' vinta, nello
 *     stesso strato, da un'altra richiesta resta acceso solo se la richiesta della cella batte quella del vicino
 *     con lo stesso criterio: il confine fra due aree adiacenti e' di chi vince, non di tutte e due.
 *  3. **I modi** decidono le due maschere: `GlowMask` (lati luminosi) e `ThinMask` (lati sottili).
 *
 * Pura e headless: nessun Actor, nessuna mappa, nessuna lettura di unita'. Nessuna dipendenza dall'ordine di un
 * `TMap`/`TSet`: l'uscita e' ordinata per strato (`Base`, `Cells`, `Cursor`) e dentro lo strato per
 * `URTHexLibrary::StableLess`.
 */
UCLASS()
class REFACTORTACTICS_API URTAreaBorderComposer : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Le istanze da posare, una per cella e per strato. `bShowEveryCell` e' il tasto "mostra ogni cella": accende i
	 * lati sottili delle richieste in modo `Perimeter` (e di quelle con lati dati). Un'istanza con le due maschere
	 * a zero, per esempio una cella interna di un'area in modo `Perimeter` senza il tasto, non esce.
	 */
	static TArray<FRTAreaBorderInstance> Compose(const TArray<FRTAreaBorderRequest>& Requests, bool bShowEveryCell);
};
