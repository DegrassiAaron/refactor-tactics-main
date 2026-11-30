#pragma once

#include "CoreMinimal.h"
#include "Map/RTCellId.h"
#include "Player/RTPointerInteraction.h" // ERTPointerContext, ERTPointerTargetKind
#include "Combat/RTCombatLibrary.h"      // ERTTargetRefusal

class ARTPlayerController;
class ARTUnit;

/**
 * I fatti che servono a giudicare cio' che sta sotto il cursore per l'azione armata. Li raccoglie `Gather`; sono di questo
 * modulo, e il Task 4 ne aggiunge altri.
 *
 * ⚠️ **`Gather` si ferma al primo fatto che decide la risposta**, come faceva la funzione del controller da cui viene: i campi
 * dopo quel fatto restano al valore di default. Cosi' le letture del mondo (la mappa della squadra, il giro sulle unita', la
 * linea di vista) avvengono negli stessi casi di prima, e la barra delle azioni chiede questo giudizio a ogni tick.
 */
struct FRTHoverTargetFacts
{
	bool bInputInert = false;                 // ARTPlayerController::IsPlanningInputInert()
	ERTPointerContext Context = ERTPointerContext::IdleSelection;
	ERTPointerTargetKind Kind = ERTPointerTargetKind::None;
	bool bHasUnit = false;                    // c'e' un'unita' selezionata
	bool bHasAbility = false;                 // ha un'azione armata
	bool bChargeOrFastMove = false;           // carica lineare o movimento rapido: li giudica un altro percorso
	bool bHoveredInMap = false;               // c'e' una mappa, la cella sotto il cursore e' valida e le appartiene
	FRTCellId HoveredCell;
	FRTCellId AimOrigin;                      // ARTUnit::AimOriginFor(fase dell'azione)
	int32 AbilityIndex = INDEX_NONE;
	// Per lo slot ([D-459]), per cella: la prima unita' viva e NOTA sulla cella, diversa da quella selezionata.
	bool bKnownUnitOnCell = false;
	ERTTargetRefusal KnownUnitRefusal = ERTTargetRefusal::None;   // RefusalForKnownTarget su quella unita'
	ERTTargetRefusal CellRefusal = ERTTargetRefusal::None;        // DescribeCellTargetRefusal(...).Refusal
};

/** Che cosa farebbe il click. In questo task porta il solo rifiuto; il Task 4 aggiunge il resto. */
struct FRTHoverTargetView
{
	/** Il rifiuto che lo slot mostra ([D-459]), giudicato per cella: `None` se non c'e' niente da rifiutare. */
	ERTTargetRefusal Refusal = ERTTargetRefusal::None;
};

/**
 * **IL GIUDIZIO SU CIO' CHE STA SOTTO IL CURSORE, PER L'AZIONE ARMATA** (`#3512`, fetta 3).
 *
 * Stava in `ARTPlayerController::RefusalUnderPointerForArmed`, che ora lo delega: la domanda e il suo contratto restano
 * scritti li'. Qui e' diviso in due: `Gather` legge il mondo e riempie i fatti, `Decide` e' puro — niente mondo, niente
 * unita', niente controller — e ha i suoi test con fatti scritti a mano (`RTHoverTargetTests.cpp`).
 *
 * ⛔ **Privacy ([D-225])**: un'unita' con `IsKnownToObserver()` falso non entra mai nei fatti. Un nemico ignoto e una cella
 * vuota danno gli stessi fatti, quindi la stessa risposta.
 */
namespace RTHoverTarget
{
	/** `TraceUnit` e' l'unita' che il raggio del click colpirebbe; in questo task non si legge. */
	REFACTORTACTICS_API FRTHoverTargetFacts Gather(const ARTPlayerController& PC, const ARTUnit* TraceUnit = nullptr);

	/**
	 * La regola del rifiuto, uscita per uscita: `None` se l'input e' inerte, se il contesto non e' `Targeting`, senza unita',
	 * senza azione, o se la cella non e' in mappa; per il bersaglio unita' `None` con una carica o un movimento rapido,
	 * `KnownUnitRefusal` se c'e' un'unita' nota sulla cella, altrimenti `None`; per il bersaglio cella `CellRefusal`; per ogni
	 * altro tipo `None`.
	 */
	REFACTORTACTICS_API FRTHoverTargetView Decide(const FRTHoverTargetFacts& Facts);
}
