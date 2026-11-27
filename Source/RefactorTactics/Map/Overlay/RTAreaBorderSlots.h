#pragma once

#include "CoreMinimal.h"
#include "Map/Overlay/RTAreaBorderTypes.h"

/**
 * La tabella "slot -> come si disegna" del disegno a bordo (#4192, spec §5.1): per ogni significato di pianificazione, il
 * modo, lo strato e il tratteggio della sua area. Sta qui e non nell'attore perche' e' un giudizio, e un giudizio si
 * prova senza mondo.
 *
 * Non sceglie ne' colore ne' profondita': quelli vengono dal significato dell'area (`URTOverlayPalette`), e chi deve
 * scavalcarli (l'arco di vista) passa da `FRTAreaBorderPresenter::SetSlot` con la richiesta completa.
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
	 * | `PathCells`, `AttackOrigin`, `SightBlock` | `EveryCell` | `Cells` | no |
	 * | `Hover` | `EveryCell` | `Cursor` | no |
	 * | `EnemyArc` | `Perimeter` | `Base` | no |
	 *
	 * `EnemyArc` esce senza lati: e' un tracciato solo quando chi lo imposta gli da' i suoi `Edges`. Nessuna richiesta
	 * della tabella porta un colore o una profondita' propri. `Count` non e' uno slot: esce la richiesta di default.
	 */
	REFACTORTACTICS_API FRTAreaBorderRequest RequestFor(ERTAreaBorderSlot Slot, const FRTOverlayArea& Area);
}
