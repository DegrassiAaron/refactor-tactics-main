// I due materiali dei lati delle aree a bordo (#4192, D-635): accendono i lati scelti di un piano esagonale dai dati
// per istanza. Una ricetta sola con un parametro: `M_HexAreaBorder` ha il test di profondita', `M_HexAreaBorderFront`
// no e si vede attraverso le unita'. Costruiti da codice e salvati dal commandlet `RTBuildHexAreaBorderMaterial`, con
// la disciplina di `D-229`: la sorgente e' questo codice, gli asset sono il suo output.

#pragma once

#include "CoreMinimal.h"

class UMaterial;

namespace RTHexAreaBorderMaterial
{
	/** I pin del nodo Custom, nell'ordine in cui la ricetta li crea: la UV0 e i cinque dati per istanza. */
	extern const TCHAR* const PinUV;
	extern const TCHAR* const PinColor;
	extern const TCHAR* const PinGlowMask;
	extern const TCHAR* const PinThinMask;

	/** La descrizione del nodo Custom: e' il nome con cui il test lo ritrova nell'asset. */
	extern const TCHAR* const CustomDescription;

	/** L'uscita in piu' del nodo Custom, che va all'opacita': e' anche il nome della variabile nel codice. */
	extern const TCHAR* const OutputOpacity;

	// Le misure del disegno, in unita' della UV della mesh (`RTAreaBorderMesh`: circumraggio 1, apotema `cos 30`).
	// Sono valori di PARTENZA: li giudica l'autore su una tavola (#4192), e stanno qui per cambiarli in un posto solo.

	/** La riga piena di un lato luminoso, dal lato verso l'interno. */
	inline constexpr float GlowLineWidth = 0.07f;
	/** Fin dove arriva il bagliore di un lato luminoso, sempre misurato dal lato. */
	inline constexpr float GlowFadeWidth = 0.34f;
	/** L'opacita' del bagliore appena dentro la riga, da cui sfuma a zero. */
	inline constexpr float GlowPeakOpacity = 0.5f;
	/** La forma della sfumatura: `1` lineare, `2` quadratica (cala presto e lascia una coda lunga). */
	inline constexpr float GlowFadeExponent = 2.f;
	/** La riga di un lato sottile, senza bagliore. */
	inline constexpr float ThinLineWidth = 0.035f;
	/**
	 * In quanti tratti si divide un lato tratteggiato, accesi e spenti alternati. Dispari, cosi' il lato comincia e
	 * finisce con un tratto acceso: il disegno e' simmetrico, e due lati che si incontrano in un angolo si toccano.
	 */
	inline constexpr int32 DashSegments = 7;

	/** Quante espressioni ha il grafo: la UV, il colore, le due maschere e il nodo Custom. Una in piu' e' un orfano. */
	inline constexpr int32 ExpressionCount = 5;

	/**
	 * Le normali dei sei lati, nel piano, all'indice di LATO: `EdgeNormals()[URTHexLibrary::EdgeIndexForDirection(D)]`
	 * guarda dal centro della cella verso il punto medio del lato `D`.
	 *
	 * 🔑 **Calcolate dalla libreria, non scritte a mano**: la direzione del lato `i` e' `DirectionForEdgeIndex(i)`, la
	 * normale va dal centro (`AxialToWorld`) a `EdgeMidpointWorld` di quella direzione. Sono queste che `CustomCode`
	 * scrive come costanti nel nodo, ed e' questa funzione che il test legge.
	 */
	TArray<FVector2D> EdgeNormals();

	/** L'apotema nella UV della mesh: la distanza dal centro al punto medio di un lato, a circumraggio 1. */
	double Apothem();

	/**
	 * Il codice HLSL del nodo Custom: per ogni lato `i` la distanza `d = apotema - dot(uv, n_i)`, e da quella le righe.
	 * Lato luminoso (bit `i` della maschera dei lati luminosi): riga piena piu' bagliore verso l'interno; se la maschera
	 * porta `RTAreaBorder::DashedFlag`, la riga si spegne a tratti lungo il lato. Lato sottile (bit `i` dell'altra
	 * maschera): una riga sottile senza bagliore. L'uscita principale e' il colore, l'uscita in piu' l'opacita': il
	 * massimo dei termini, saturato.
	 */
	FString CustomCode();

	/**
	 * Ricostruisce il grafo su `Material`, svuotandolo prima: superficie, `Unlit`, `Translucent`, usabile sulle mesh
	 * istanziate, coi cinque dati per istanza di `RTAreaBorder`. `bFront` spegne il test di profondita': e' l'unica
	 * differenza fra i due materiali. Non salva. Falso se un nodo non nasce.
	 */
	bool BuildGraph(UMaterial* Material, bool bFront);

	/**
	 * Come sopra, ma col codice del nodo Custom dato: la ricetta e' la stessa in ogni altro punto (pin, uscite,
	 * collegamenti). Serve al controllo positivo della compilazione dello shader, che costruisce in memoria una
	 * copia col codice rotto. `BuildGraph(Material, bFront)` e' questa con `CustomCode()`: nessun asset cambia.
	 */
	bool BuildGraph(UMaterial* Material, bool bFront, const FString& NodeCode);

	/** Crea (o riusa) i due asset ai percorsi di `RTAreaBorder`, ne ricostruisce il grafo e li salva. Zero = riuscito. */
	int32 Build(bool bDryRun);
}
