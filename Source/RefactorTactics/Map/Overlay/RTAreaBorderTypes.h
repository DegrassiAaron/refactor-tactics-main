#pragma once

#include "CoreMinimal.h"
#include "Map/RTCellId.h"

/**
 * Una cella di un'area e i suoi lati ACCESI, come maschera di bit.
 *
 * Il bit `i` della maschera e' il lato `URTHexLibrary::EdgeIndexForDirection(D)`: la numerazione GEOMETRICA dei
 * bordi (il lato `k` ha il punto medio a `60k` gradi), non il valore dell'enum `ERTHexDirection`. Le due
 * numerazioni coincidono solo su `E` e `W` (#712): chi costruisce o legge una maschera passa dal ponte, mai da un
 * `static_cast`.
 *
 * Tipo semplice e senza `USTRUCT`: lo scambiano solo funzioni C++ pure. Qui entrano, nei task successivi, anche i
 * tipi della richiesta, dell'istanza e dello strato.
 */
struct FRTAreaEdgeCell
{
	FRTCellId Cell;

	/** Lati accesi: bit `EdgeIndexForDirection(D)`. Sei bit significativi, `63` e' la cella con tutti i lati. */
	uint8 Mask = 0;
};
