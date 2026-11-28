#pragma once

#include "CoreMinimal.h"
#include "Map/Overlay/RTAreaBorderTypes.h"

/**
 * La tabella "slot -> come si disegna" del disegno a bordo (#4192, spec §5.1): per ogni significato di pianificazione, il
 * modo, lo strato e il tratteggio della sua area. Sta qui e non nell'attore perche' e' un giudizio, e un giudizio si
 * prova senza mondo.
 *
 * Non sceglie il colore, e la profondita' la prende dal significato dell'area (`URTOverlayPalette`) salvo le tre portate in
 * hover (vedi sotto); chi deve scavalcarli (l'arco di vista) passa da `FRTAreaBorderPresenter::SetSlot` con la richiesta
 * completa.
 */
namespace RTAreaBorderSlots
{
	/**
	 * La richiesta che disegna `Area` nello slot `Slot`: l'area cosi' com'e', piu' modo, strato e tratteggio della tabella.
	 *
	 * | Slot | Modo | Strato | Tratteggio |
	 * |---|---|---|---|
	 * | `Reachable`, `OverBudget`, `Range`, `SkillFree`, `SkillBlocked` | `Perimeter` | `Base` | no |
	 * | `SkillUnverdicted`, `FocusNormal`, `FocusRun` | `Perimeter` | `Base` | si' |
	 * | `Hit`, `AllyHit` | `PerimeterAndCells` | `Cells` | no |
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
}
