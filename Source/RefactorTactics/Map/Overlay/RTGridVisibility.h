#pragma once

#include "CoreMinimal.h"

/**
 * La griglia di norma e' spenta sulle celle che la squadra vede adesso (#4192): l'anello di ogni cella (`CellBorders`)
 * resta sul terreno ricordato, dove e' la pianta, e torna ovunque finche' un tasto e' tenuto.
 *
 * Il giudizio e' una funzione sola, pura e senza mondo. L'attore la chiama da UN solo scrittore, a ogni momento in cui
 * il canale 3 di un'istanza dell'anello cambia (`ARTHexMapActor::WriteBorderRingMask`).
 *
 * Il canale 3 e' la trasparenza dell'istanza in `M_HexCell` (`Map/Actor/RTLayerPresentation.h`): 1 la nasconde, 0 la
 * mostra, in mezzo la dissolve col retino. Solo il canale 3 cambia: il colore dell'anello, la pianta di D-520 e il
 * codice di piano di D-508, non e' di questo file.
 */
namespace RTGridVisibility
{
	/**
	 * Il canale 3 dell'anello della griglia: 1 lo nasconde, 0 lo mostra.
	 *
	 * @param bVeiled        la cella e' stata giudicata dal velo di conoscenza. Una board mai velata (la modalita' Hex
	 *                       Map dell'Editor, molti test) non ha celle in vista o ricordate, e li' la griglia resta accesa.
	 * @param ObservedFactor quanto la cella e' osservata: 1 in vista, 0 ricordata, in mezzo durante la dissolvenza.
	 * @param bShowAll       il tasto che accende la griglia ovunque e' tenuto.
	 */
	inline float RingMaskFor(bool bVeiled, float ObservedFactor, bool bShowAll)
	{
		return (!bVeiled || bShowAll) ? 0.f : FMath::Clamp(ObservedFactor, 0.f, 1.f);
	}
}
