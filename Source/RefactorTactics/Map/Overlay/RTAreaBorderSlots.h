#pragma once

#include "CoreMinimal.h"
#include "Map/Overlay/RTAreaBorderTypes.h"
#include "Map/Overlay/RTMovementFan.h"

struct FRTEnemyArcView;

/**
 * La tabella "slot -> come si disegna" del disegno a bordo (#4192, spec §5.1): per ogni significato di pianificazione, il
 * modo, lo strato e il tratteggio della sua area. Sta qui e non nell'attore perche' e' un giudizio, e un giudizio si
 * prova senza mondo.
 *
 * Non sceglie il colore, e la profondita' la prende dal significato dell'area (`URTOverlayPalette`) salvo le tre portate in
 * hover (vedi sotto); chi deve scavalcarli (l'arco di vista) li da' alla richiesta completa che passa a
 * `FRTAreaBorderPresenter::SetSlot`, e quella richiesta la costruisce `EnemyArcRequest`.
 */
namespace RTAreaBorderSlots
{
	/**
	 * La richiesta che disegna `Area` nello slot `Slot`: l'area cosi' com'e', piu' modo, strato e tratteggio della tabella.
	 *
	 * | Slot | Modo | Strato | Tratteggio |
	 * |---|---|---|---|
	 * | `ReachableSilent`, `Reachable`, `ReachableRun`, `OverBudget`, `Range`, `SkillFree`, `SkillBlocked` | `Perimeter` | `Base` | no |
	 * | `ReachableChained`, `ReachableChainedAlt`, `SkillUnverdicted`, `FocusNormal`, `FocusRun` | `Perimeter` | `Base` | si' |
	 * | `Hit`, `AllyHit`, `HoverHit`, `HoverAllyHit` | `PerimeterAndCells` | `Cells` | no |
	 * | `PathCells`, `SightBlock` | `EveryCell` | `Cells` | no |
	 * | `AttackOrigin` | `Perimeter` | `Cursor` | no |
	 * | `Hover` | `EveryCell` | `Cursor` | no |
	 * | `EnemyArc` | `Perimeter` | `Base` | no |
	 *
	 * `EnemyArc` esce senza lati: e' un tracciato solo quando chi lo imposta gli da' i suoi `Edges`. Nessuna richiesta
	 * della tabella porta un colore proprio. La profondita' e' propria (`FrontOverride = false`, dietro le unita') solo per
	 * `SkillFree`, `SkillBlocked` e `SkillUnverdicted`: oggi si disegnano alla profondita' del mondo, e la palette direbbe il
	 * contrario. `Count` non e' uno slot: esce la richiesta di default.
	 */
	REFACTORTACTICS_API FRTAreaBorderRequest RequestFor(ERTAreaBorderSlot Slot, const FRTOverlayArea& Area);

	/**
	 * L'area di UNA cella nel significato `Meaning`, o vuota se `bPresent` e' falso. L'origine dell'attacco e la cella che
	 * blocca il tiro l'attore le tiene come cella piu' flag e non come area: le passa da qui al suo slot, senza costruirsi
	 * un membro in piu'. Un'area vuota non disegna niente, quindi svuota lo slot.
	 */
	REFACTORTACTICS_API FRTOverlayArea SingleCellArea(ERTOverlayMeaning Meaning, bool bPresent, const FRTCellId& Cell);

	/**
	 * L'area che l'azione armata colpirebbe sul bersaglio sotto il cursore (#3512), nel significato `Meaning` (`Attack` per le
	 * colpite, `FriendlyFire` per le alleate): le celle date, `Predicted` se `bPredicted` e `Confirmed` altrimenti. Si copia e
	 * basta, come l'area del bersaglio dichiarato: le celle arrivano gia' calcolate. La certezza oggi non cambia il disegno.
	 */
	REFACTORTACTICS_API FRTOverlayArea HoverHitArea(ERTOverlayMeaning Meaning, const TArray<FRTCellId>& Cells, bool bPredicted);

	/**
	 * La richiesta dello slot `EnemyArc` per l'arco di UN nemico (#3762, #4192): un tracciato di linee, non un'area. I lati sono
	 * quelli dell'arco, nell'ordine in cui arrivano, e dopo di loro i sei lati della cella del nemico `OwnerCell`, nell'ordine
	 * dell'enum (`E`, `NE`, `NW`, `W`, `SW`, `SE`): e' il contorno che dice DI CHI e' l'arco ([D-521] (6)). Un lato che l'arco ha
	 * gia' sulla cella del nemico non si toglie: la composizione fa un OR per lato, e la cella resta una istanza sola.
	 *
	 * Il significato e' `Vision`, il colore quello dell'arco (`Arc.Color`, il rosso dei nemici relativo a chi guarda) e la
	 * profondita' e' sempre davanti alle unita', come vuole [D-521]; modo, strato e tratteggio sono quelli della riga
	 * `EnemyArc` della tabella. `Area.Cells` resta vuoto: un tracciato non contende celle.
	 *
	 * Solo cio' che l'arco gia' contiene: nessuna lettura di mappa o di unita', quindi la regola di privacy dell'arco (calcolato
	 * sul solo terreno che la squadra conosce) resta a monte, in `URTEnemyArcLibrary`.
	 */
	REFACTORTACTICS_API FRTAreaBorderRequest EnemyArcRequest(const FRTEnemyArcView& Arc, const FRTCellId& OwnerCell);

	/**
	 * Lo slot di una fascia del ventaglio (#4199): `Silent` -> `ReachableSilent`, `Move` -> `Reachable`, `Run` -> `ReachableRun`,
	 * `Chained` -> `ReachableChained`, `ChainedAlt` -> `ReachableChainedAlt`, `Unpaid` -> `OverBudget`. L'ordine degli slot segue
	 * quello delle fasce, ed e' cio' che da' alla fascia piu' interna il lato che due fasce si dividono. `Count` -> `Count`.
	 */
	REFACTORTACTICS_API ERTAreaBorderSlot SlotForBand(ERTMoveBand Band);

	/**
	 * Silent -> MovementSilent, Move -> Movement, Run -> MovementRun, Unpaid -> MovementOverBudget; i due Chained -> MovementRun,
	 * o Movement se `bChainedIsRun` e' falso.
	 */
	REFACTORTACTICS_API ERTOverlayMeaning MeaningForBand(ERTMoveBand Band, bool bChainedIsRun);

	/** Quante celle del ventaglio hanno il significato `Meaning` (`MeaningForBand`, con il `bChainedIsRun` del ventaglio). */
	REFACTORTACTICS_API int32 NumCellsWithMeaning(const FRTMovementFan& Fan, ERTOverlayMeaning Meaning);
}
