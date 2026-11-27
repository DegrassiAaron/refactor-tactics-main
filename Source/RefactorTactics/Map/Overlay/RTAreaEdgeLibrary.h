#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Map/Overlay/RTAreaBorderTypes.h"
#include "Perception/Veil/RTVisibilityBorder.h"
#include "RTAreaEdgeLibrary.generated.h"

/**
 * Dai LATI ESPOSTI di un'area alle MASCHERE per cella, che e' cio' che il disegno a bordo consuma.
 *
 * Non riscrive la regola "un lato e' acceso se il vicino sullo stesso piano non sta nell'insieme": esiste gia'
 * ed e' testata in `URTVisibilityBorderLibrary::ExposedEdges`. Questa libreria la riusa e ne cambia solo la
 * forma, da "un elemento per lato" a "una voce per cella".
 *
 * Non conosce la mappa. Il bordo della mappa e' un vuoto come un altro, quindi una cella sul margine ha acceso
 * anche il lato verso l'esterno: e' il comportamento voluto per un'area, e coincide con quello di
 * `ExposedEdges`. Chi vuole spegnerlo filtra prima, non qui.
 *
 * Pura e headless, e nessuna dipendenza dall'ordine di un `TMap`/`TSet`: le uscite sono ordinate con
 * `URTHexLibrary::StableLess`.
 */
UCLASS()
class REFACTORTACTICS_API URTAreaEdgeLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Il bit del lato `Direction` in una maschera: `1 << EdgeIndexForDirection(Direction)`. L'unica sede di questa
	 * conversione: chi costruisce o legge una maschera non scrive lo shift a mano, e non usa mai il valore
	 * dell'enum al posto dell'indice del lato (#712).
	 */
	static uint8 EdgeBit(ERTHexDirection Direction);

	/**
	 * I lati dati uno per uno (cella, direzione), raggruppati per cella: il bit `EdgeIndexForDirection(D)` di
	 * ogni lato. Una voce per cella che compare, in ordine `StableLess`; lo stesso lato ripetuto non cambia
	 * niente.
	 */
	static TArray<FRTAreaEdgeCell> MasksFromExposedEdges(const TArray<FRTExposedEdge>& Edges);

	/**
	 * Una voce per cella DISTINTA dell'area, in ordine `StableLess`: le maschere di `ExposedEdges(Cells)`.
	 * Le celle interne, che non espongono nessun lato, restano nell'uscita con maschera `0`: e' la lista delle
	 * celle dell'area, non solo di quelle sul perimetro. I doppioni dell'ingresso non cambiano l'uscita.
	 */
	static TArray<FRTAreaEdgeCell> PerimeterMasks(const TArray<FRTCellId>& Cells);
};
