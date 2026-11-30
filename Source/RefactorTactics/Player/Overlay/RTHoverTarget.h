#pragma once

#include "CoreMinimal.h"
#include "UObject/WeakObjectPtrTemplates.h"
#include "Map/RTCellId.h"
#include "Player/RTPointerInteraction.h" // ERTPointerContext, ERTPointerTargetKind
#include "Combat/RTCombatLibrary.h"      // ERTTargetRefusal
#include "Combat/RTHexCombatLibrary.h"   // FRTBlastPreview: le celle che il click colpirebbe

class ARTPlayerController;
class ARTUnit;
class UWorld;

/**
 * I fatti che servono a giudicare cio' che sta sotto il cursore per l'azione armata: il rifiuto che lo slot mostra ([D-459]) e se il
 * click poserebbe il bersaglio ([D-128], [D-635]). Li raccoglie `Gather`; `Decide` li legge senza mondo.
 *
 * ⚠️ **`Gather` si ferma al primo fatto che decide la risposta**, come faceva la funzione del controller da cui viene: i campi
 * dopo quel fatto restano al valore di default. Cosi' le letture del mondo (la mappa della squadra, il giro sulle unita', la
 * linea di vista) avvengono negli stessi casi di prima, e la barra delle azioni chiede questo giudizio a ogni tick. `Decide`
 * legge ogni campo solo dietro le stesse guardie.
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

	// ---- L'accettazione del click ([D-635]): ogni campo e' un'uscita della strada del click -----------------------------
	bool bDockReadOnly = false;               // ARTPlayerController::IsDockReadOnly(): `HandleClickOnUnit`, `HandleClickOnCell`
	bool bCameraGesture = false;              // `Ctrl` tenuto: in `OnSelect` il sinistro arma un gesto della camera, non mira
	bool bSelectedCommandable = false;        // la guardia d'autorita' in cima a `OnSelect`: la selezionata si comanda
	bool bTargetDeclared = false;             // il piano ha gia' un bersaglio per l'azione armata
	bool bPredictive = false;                 // Def.PredictiveTargeting: `HandleClickOnUnit` la manda alla cella dell'unita'
	bool bHasMap = false;                     // l'attore della mappa e la copia di squadra: senza, il click non mira
	// Il corpo che il raggio del click colpisce. ⛔ Solo un'unita' NOTA: un'ignota e' «nessuna unita'» ([D-225]).
	bool bHasTraceUnit = false;
	TWeakObjectPtr<const ARTUnit> TraceUnit;
	FRTCellId TraceCell;
	bool bTraceCommandable = false;           // il giocatore la comanda: `ResolveOutcome` risponde `Select`
	bool bTraceIsSelected = false;
	ERTTargetRefusal TraceUnitRefusal = ERTTargetRefusal::None;   // RefusalForKnownTarget sul suo corpo
	bool bTraceCellInMap = false;             // la predittiva: la sua cella e' in mappa...
	ERTTargetRefusal TraceCellRefusal = ERTTargetRefusal::None;   // ...e la porta della cella la accetta
};

/** Che cosa farebbe il click sotto il cursore, per l'azione armata. */
struct FRTHoverTargetView
{
	/** Il rifiuto che lo slot mostra ([D-459]), giudicato per cella: `None` se non c'e' niente da rifiutare. */
	ERTTargetRefusal Refusal = ERTTargetRefusal::None;
	/** Il click poserebbe il bersaglio. */
	bool bAccepted = false;
	/** L'azione armata ha gia' un bersaglio dichiarato. */
	bool bTargetDeclared = false;
	/** La barra e' in sola lettura: lo slot non mostra rifiuti, e nemmeno il segno. */
	bool bDockReadOnly = false;
	/** `Ctrl` e' tenuto: il click sarebbe un gesto della camera. Il rifiuto dello slot non cambia; chi disegna accanto al cursore tace. */
	bool bCameraGesture = false;
	/**
	 * Il cursore e' sul corpo di un'unita' che il click seleziona invece di mirare: una che il giocatore comanda, o la selezionata. Il
	 * rifiuto dello slot non cambia ([D-459]); chi disegna accanto al cursore tace.
	 */
	bool bClickSelectsUnit = false;
	/** Bersaglio a terra; altrimenti l'unita' in `TargetUnit`. */
	bool bTargetsCell = false;
	/** La cella mirata: quella sotto il cursore, o quella dell'unita' colpita dal raggio. */
	FRTCellId TargetCell;
	TWeakObjectPtr<const ARTUnit> TargetUnit;
	int32 AbilityIndex = INDEX_NONE;
	/** Da dove mira l'azione armata, e la cella sotto il cursore: servono al segno e alla sua linea. */
	FRTCellId AimOrigin;
	FRTCellId HoveredCell;
	bool bHoveredInMap = false;

	/** L'area sotto il cursore si mostra: il click accetterebbe e il bersaglio non e' ancora dichiarato. */
	bool ShowsArea() const { return bAccepted && !bTargetDeclared; }
	/** Tutti i campi: e' l'uguaglianza con cui si prova che un nemico ignoto e una cella vuota danno la stessa vista. */
	REFACTORTACTICS_API bool operator==(const FRTHoverTargetView& Other) const;
};

/**
 * **IL GIUDIZIO SU CIO' CHE STA SOTTO IL CURSORE, PER L'AZIONE ARMATA** (`#3512`, fetta 3).
 *
 * Il rifiuto stava in `ARTPlayerController::RefusalUnderPointerForArmed`, che ora lo delega: la domanda e il suo contratto restano
 * scritti li'. Qui e' diviso in due: `Gather` legge il mondo e riempie i fatti, `Decide` e' puro — niente mondo, niente unita',
 * niente controller — e ha i suoi test con fatti scritti a mano (`RTHoverTargetTests.cpp`).
 *
 * 🔑 **[D-128]: l'hover annuncia cio' che il click esegue.** L'accettazione segue la strada del click uscita per uscita — `OnSelect`
 * prova il corpo colpito dal raggio (`DispatchUnitClick`, `HandleClickOnUnit`) e solo se quel ramo non consuma il click passa alla
 * cella (`HandleClickOnCell`, `HandleTargetCell`) — e i test sul banco la confrontano coi gestori del click veri.
 *
 * ⛔ **Privacy ([D-225])**: un'unita' con `IsKnownToObserver()` falso non entra mai nei fatti. Un nemico ignoto e una cella
 * vuota danno gli stessi fatti, quindi la stessa vista, campo per campo.
 */
namespace RTHoverTarget
{
	/**
	 * `TraceUnit` e' l'unita' sul cui corpo sta il cursore, cioe' quella che il raggio del click colpirebbe; `nullptr` per il
	 * pavimento. Senza raggio (`RefusalUnderPointerForArmed`) il giudizio e' quello del cursore sul pavimento.
	 */
	REFACTORTACTICS_API FRTHoverTargetFacts Gather(const ARTPlayerController& PC, const ARTUnit* TraceUnit = nullptr);

	/**
	 * La regola del rifiuto, uscita per uscita: `None` se l'input e' inerte, se il contesto non e' `Targeting`, senza unita',
	 * senza azione, o se la cella non e' in mappa; per il bersaglio unita' `None` con una carica o un movimento rapido,
	 * `KnownUnitRefusal` se c'e' un'unita' nota sulla cella, altrimenti `None`; per il bersaglio cella `CellRefusal`; per ogni
	 * altro tipo `None`.
	 *
	 * La regola dell'accettazione, sulla strada del click: mai con l'input inerte, fuori da `Targeting`, senza unita' o azione,
	 * col modificatore della camera tenuto (`bCameraGesture`), con una carica o un movimento rapido, con la barra in sola lettura,
	 * con una selezionata che non si comanda, senza mappa. Il modificatore non cambia il rifiuto dello slot. Poi
	 * il corpo, se il raggio ne colpisce uno: `ResolveOutcome` deve dire `Confirm` e l'unita' non dev'essere la selezionata; una
	 * predittiva vale la regola della cella sulla cella dell'unita', a terra; ogni altra azione vale `TraceUnitRefusal == None`, e
	 * il bersaglio e' l'unita'. Senza corpo, il pavimento: un'azione a cella, la cella in mappa e `CellRefusal == None`. In `Targeting` la
	 * vista dice anche se il corpo sotto il raggio e' un'unita' che il click seleziona invece di mirare (`bClickSelectsUnit`).
	 */
	REFACTORTACTICS_API FRTHoverTargetView Decide(const FRTHoverTargetFacts& Facts);

	/** L'unita' che il raggio del click colpirebbe adesso: lo stesso raggio di `OnSelect`. */
	REFACTORTACTICS_API const ARTUnit* TraceUnitUnderCursor(const ARTPlayerController& PC);

	/**
	 * `Decide(Gather(PC, TraceUnitUnderCursor(PC)))`. Fa un raggio: si chiama una volta per tick, dall'arbitro. Fuori da `Targeting` o
	 * con l'input inerte risponde la vista di default senza raggio ne' raccolta: e' quella che `Decide` darebbe.
	 */
	REFACTORTACTICS_API FRTHoverTargetView Judge(const ARTPlayerController& PC);

	/** Le celle che l'azione armata colpirebbe sul bersaglio della vista; vuota se `ShowsArea()` e' falso. */
	REFACTORTACTICS_API FRTBlastPreview BlastFor(const UWorld* World, const ARTUnit& Unit, const FRTHoverTargetView& View);

	/**
	 * L'area e' una previsione e non una certezza: il bersaglio e' un'unita', che puo' spostarsi, o l'origine viene da uno scatto
	 * ancora da fare (`FRTBlastPreview::bOriginFromPlannedDash`). Ha senso per una vista che mostra l'area.
	 */
	REFACTORTACTICS_API bool IsPredicted(const FRTHoverTargetView& View, const FRTBlastPreview& Blast);
}
