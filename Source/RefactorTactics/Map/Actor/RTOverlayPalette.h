#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Map/Actor/RTOverlayArea.h"
#include "RTOverlayPalette.generated.h"

/**
 * **La sede unica** della grammatica visiva degli overlay semantici (OVL-01, #1941).
 *
 * 🔑 **Il difetto che questa classe chiude non e' «manca un overlay»: e' che i significati non avrebbero una
 * sede.** Senza di lei colore, scala concentrica e ordine di disegno starebbero dentro
 * `ARTHexMapActor::DrawPlanningPreview`, i primi due come letterali e il terzo come commento (#1941). Un ordine
 * scritto in un commento non e' un dato: nessuno lo puo' leggere, nessun test lo puo' verificare, e il prossimo
 * significato lo cambia spostando una riga. Qui e' `PriorityFor`.
 *
 * ⛔ **La palette di base e' quella di [D-368]**: la spec v0.2, ritoccata dove la spec non passa il proprio
 * gate. I significati venuti dopo portano accanto, in `ColorFor`, la decisione da cui vengono (dove la decisione
 * sceglie la famiglia di colore, il valore lo fissa il gate). Questa classe e' la sede dei valori, non la
 * decisione: ogni ritocco passa dal Decision Log.
 *
 * 🔴 **Il gate e' `RefactorTactics.AreaOverlay.PaletteIsDistinguishable`**, con la formula e la soglia di
 * `RefactorTactics.Hex.SurfaceColorsAreDistinguishable` (Manhattan RGB, `>= 60`): ogni significato contro gli
 * altri, contro le superfici e contro `URTHexLibrary::BlockedCellColor()`, senza esenzioni.
 *
 * ⚠️ **Stanno esattamente sulla soglia**, a `60`, `FriendlyFire` contro la superficie `Fire`, `PathTrace` contro
 * `Conductive` e `AttackOriginAim` contro `Ice`. La prima la dichiara [D-368] con la sua ragione — il fuoco amico
 * e' un AVVISO e deve restare arancione acceso, nella stessa regione cromatica della superficie. Un ritocco che
 * avvicini i due colori di una di queste coppie rompe il gate.
 */
UCLASS()
class REFACTORTACTICS_API URTOverlayPalette : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Il colore di un significato. **Non dipende da `Source`** (invariante di #1941): due unita' diverse con
	 * lo stesso `Meaning` producono lo stesso colore, e non c'e' un parametro con cui violarlo.
	 */
	UFUNCTION(BlueprintPure, Category = "Overlay|Palette")
	static FColor ColorFor(ERTOverlayMeaning Meaning);

	/**
	 * L'opacita' della certezza.
	 *
	 * ⚠️ **Dichiarata qui, non ancora disegnata da nessuno — e la ragione e' misurata.** Il renderer di oggi
	 * usa `DrawDebugLine`, che **ignora l'alpha**; la certezza a schermo passa oggi dal **tratteggio**
	 * (`RTHexMapActor.cpp`, origine confermata vs prevista). Il consumatore dell'alpha e' l'*area fill*
	 * aggregata, che e' scope di #1944. Sta qui perche' il modello di #1941 la richiede e perche'
	 * `CertaintyChangesOnlyOpacity` la possa verificare — non perche' qualcuno la disegni adesso.
	 */
	UFUNCTION(BlueprintPure, Category = "Overlay|Palette")
	static uint8 AlphaFor(ERTOverlayCertainty Certainty);

	/** Colore e opacita' insieme: l'RGB viene dal significato, l'alpha dalla certezza. Mai il contrario. */
	UFUNCTION(BlueprintPure, Category = "Overlay|Palette")
	static FColor ColorForArea(ERTOverlayMeaning Meaning, ERTOverlayCertainty Certainty);

	/**
	 * L'ordine di disegno, dal meno al piu' urgente. Era un commento; ora e' un dato, e a passi di dieci
	 * perche' un significato nuovo si possa infilare senza rinumerare gli altri.
	 */
	UFUNCTION(BlueprintPure, Category = "Overlay|Palette")
	static int32 PriorityFor(ERTOverlayMeaning Meaning);

	/**
	 * La scala concentrica del contorno a segmenti. Oggi la legge solo l'impronta dei colpi risolti in playback
	 * (`RTHexMapActor.cpp`, `DrawMeaning`): le aree di pianificazione non sono piu' contorni concentrici, e la sovrapposizione
	 * la risolvono gli strati, la contesa della cella e il lato condiviso (`Map/Overlay/`).
	 */
	UFUNCTION(BlueprintPure, Category = "Overlay|Palette")
	static float ScaleFor(ERTOverlayMeaning Meaning);

	/**
	 * Se il significato si vede attraverso le unita': sceglie la famiglia a istanze (davanti o dietro, `RTAreaBorderComposer`)
	 * e, per l'impronta in playback, `SDPG_Foreground` o `SDPG_World`.
	 *
	 * Serve ai significati che stanno su celle **occupabili**: da camera dall'alto il cilindro di chi sta
	 * sulla cella copre il contorno per intero. Non si applica a Movement e PathTrace, che per definizione
	 * stanno su celle vuote — metterli davanti li farebbe vedere attraverso il terreno.
	 *
	 * Per i tre stati della portata in hover (`SkillFree`, `SkillBlocked`, `SkillUnverdicted`) la tabella degli slot scavalca
	 * la risposta e li tiene dietro le unita' (vedi `RTAreaBorderSlots`), e per l'arco di vista la richiesta ne impone
	 * un'altra: questa funzione dice il default del significato, non sempre la profondita' finale.
	 */
	UFUNCTION(BlueprintPure, Category = "Overlay|Palette")
	static bool DrawsThroughUnits(ERTOverlayMeaning Meaning);

	/** Tutti i significati, per i test che devono coprirli senza che l'enum dichiari `TEnumRange`. */
	static TArray<ERTOverlayMeaning> AllMeanings();

	/** Tutte le certezze, stessa ragione. */
	static TArray<ERTOverlayCertainty> AllCertainties();
};
