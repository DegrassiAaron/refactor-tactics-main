# Le tre fasce di movimento e l'etichetta del click (fetta 2 di #4191) — piano di esecuzione

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** con un'unità comandata selezionata e nessuna azione a bersaglio armata il ventaglio del movimento ha tre fasce annidate (gialla silenzioso, verde movimento, blu corsa), e un'etichetta accanto alla cella sotto il cursore dice ciò che il click farebbe e quanto costa ([#4199](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4199)).

**Architecture:** la fascia di una cella è una funzione pura del costo che il click pagherebbe e dei tetti dei profili, costruita accanto a chi oggi divide il ventaglio (`RTPlanningPreview::Refresh`). Il ventaglio diviso viaggia in una struttura sola (`FRTMovementFan`) fino all'attore della mappa, che la conserva e la passa al presentatore dei bordi; il presentatore scrive uno slot per fascia. L'etichetta è una vista pura che legge la fascia dal ventaglio disegnato e il profilo dalla stessa funzione che usa la validazione del piano; la disegna la scatola di testo dello sguardo, estratta dall'HUD. Nessun materiale e nessun asset cambia.

**Tech Stack:** Unreal Engine 5.8 (`D:\EpicGames\UE_5.8`), C++, Automation Test Framework, `tools/suite/esegui.py`, `node tools/radar/*.ts`, `python tools/architettura/mappa-cartelle.py`, il banco di resa `-run=RTAreaBorderPlates`.

**Spec:** [`docs/superpowers/specs/2026-11-27-pianificazione-aree-ed-effetto-design.md`](../specs/2026-11-27-pianificazione-aree-ed-effetto-design.md), §5.2, §2, §3 e §6. Decisione: `D-635`.

**Ramo e worktree:** `feat/4199-tre-fasce-movimento`, base `origin/main` dopo il merge della PR dei documenti. ⚠️ Il worktree è `.claude/worktrees/4192-aree-a-bordo`: il nome è quello della fetta 1 perché è la cartella di partenza della sessione, e ha già i binari compilati.

> **Revisione.** Un revisore indipendente ha letto la prima stesura contro il codice (2026-11-29). Ne vengono: l'uscita dal piano dei lati con pannello (potevano rivelare un pannello mai visto e avrebbero disegnato la riga sopra le unità: ha una issue sua, [#4200](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4200)); un bordo per ogni tratto in più, con due slot alternati; i tre test che accendono ogni significato, nominati; le righe dei fatti del banco; il click vero nel test dell'etichetta, su una mappa con una cella cara; la cella a costo 0; i due casi della scatola di testo; l'ordine dei task (prima il puro, poi la board).

## Struttura dei file

Regola d'autore del 2026-11-27: "struttura il codice in classi e directory, non creare classi con troppe righe". Le cartelle hanno un tetto di file (`python tools/architettura/mappa-cartelle.py --verifica`): `Map/Overlay` e `Map/Actor` hanno posto per un file ciascuna, `UI/HUD` per nessuno.

**Nuovi, runtime**

| File | Responsabilità |
|---|---|
| `Source/RefactorTactics/Map/Overlay/RTMovementFan.h` | solo header: `ERTMoveBand` e `FRTMovementFan`, il ventaglio diviso per fascia |
| `Source/RefactorTactics/Player/Overlay/RTMovementBands.h/.cpp` | pura: dal costo di una cella alla fascia; costruisce il ventaglio |
| `Source/RefactorTactics/UI/HUD/Hover/RTMoveClickLabel.h/.cpp` | pura la vista dell'etichetta; accanto, chi raccoglie gli ingressi dall'unità e dalla cella sotto il cursore |
| `Source/RefactorTactics/UI/HUD/Hover/RTHudTextBox.h/.cpp` | la scatola di testo accanto a una cella: compone le righe, misura, colloca, disegna |

**Nuovi, test:** `Source/RefactorTactics/Tests/Player/Overlay/RTMovementBandsTests.cpp` (puri) e `RTMovementFanPreviewTests.cpp` (col banco dell'unità); `Source/RefactorTactics/Tests/UI/HUD/Hover/RTMoveClickLabelTests.cpp` e `RTHudTextBoxTests.cpp`; `Source/RefactorTactics/Tests/UI/HUD/RTApPreviewBenchSupport.h`, il banco dell'unità che oggi sta nel namespace anonimo di `RTActionPointPreviewTests.cpp`. I test delle fasce negli slot, nel presentatore e nel compositore entrano nei file esistenti di `Tests/Map/Overlay/` se restano sotto le poche centinaia di righe, altrimenti in un file nuovo accanto.

**Modificati:** `Map/Actor/RTOverlayArea.h`, `Map/Actor/RTOverlayPalette.cpp` (due significati); `Map/Overlay/RTAreaBorderTypes.h`, `RTAreaBorderSlots.h/.cpp`, `RTAreaBorderPresenter.h/.cpp`; `Map/Actor/RTHexMapActor.h/.cpp`; `Player/Overlay/RTPlanningPreview.cpp`; `UI/HUD/RTHUD.cpp`; il banco in `Source/RefactorTacticsEditor/Private/Bench/Scenes/`; i test che fissano il ventaglio a due colori; i documenti (Task 7).

## Global Constraints

- **Nessuna regola cambia.** Costi, tetti, tratti, `Sneak` dichiarato, validazione del piano e ciò che il click fa restano quelli di oggi. Questa fetta cambia che cosa si vede.
- **Nessun ingresso nuovo.** Le fasce leggono solo i costi che il ventaglio già calcola e i tetti dei profili della propria unità. Nessuna lettura nuova di unità nemiche o di mappa.
- **Le quattro classi lunghe non crescono.** Misurate su `07555f66c` con `wc -l`: `Map/Actor/RTHexMapActor` 4943 (.cpp) + 2243 (.h) = 7186; `Player/RTPlayerController` 4905 + 1805 = 6710; `UI/HUD/RTHUD` 2107 + 1411 = 3518; `Turn/RTTurnManager.cpp` 9340. A fine lavoro la somma `.cpp` + `.h` di ciascuna non supera la base. Nessun file nuovo supera le poche centinaia di righe. Se un task non ci sta senza contorsioni, fermati e riporta: non togliere commenti che spiegano un perché per fare spazio.
- **Il giudizio è puro.** Fascia, ventaglio ed etichetta stanno in funzioni testabili senza mondo. L'attore, il presentatore e l'HUD posano.
- **I tetti si leggono dai profili, mai da costanti.** `URTMovementProfileLibrary::FindProfile(Id).ResolveMoveBudget(UnitMoveRange)`, `MoveBudgetForLegs`, `ExtraMoveLegsForCost`. Nessun `0.5` o `2` nel codice nuovo.
- **L'ordine degli slot è il disegno.** A parità di priorità di palette il compositore dà il lato condiviso allo slot che viene prima: l'ordine `ReachableSilent, Reachable, ReachableRun, ReachableChained, ReachableChainedAlt, OverBudget` fa vincere la fascia più interna.
- **I getter del modello restano.** `GetPreviewReachableCells`, `GetPreviewOverBudgetCells`, `IsPreviewReachableCell`, `IsPreviewOverBudgetCell`, `GetPreviewMoveCost`, `NumPreviewReachableCells` e `SetPreviewReachableCells` tengono firma e significato: "raggiungibile" è ogni cella del ventaglio, "pagata" è ogni fascia tranne `Unpaid`. Li leggono il controller, il banco e molti test.
- **Determinismo.** Nessuna uscita dipende dall'ordine di `TMap`/`TSet`: le liste di celle tengono l'ordine d'ingresso, che è `StableLess`.
- **Testo dell'HUD su Canvas:** `FString` in italiano senza lettere accentate né simboli fuori dall'ASCII, come le altre stringhe del Canvas (`RTHUD.cpp`).
- **Unity build.** Gli helper nei namespace anonimi dei test hanno nomi unici per file. Un test nuovo non ha un nome che sia prefisso di un altro.
- **Gate già rossi sulla base.** `python tools/architettura/mappa-cartelle.py --verifica` esce 1 per `Tests/Shared`: si confronta l'uscita con quella della base (`file da spostare: 0`, sopra il tetto la sola `Tests/Shared`), non il codice d'uscita.
- **Niente finestre di gioco e niente input simulato.** La resa si guarda col banco senza finestra. PIE resta `NOT RUN`.
- **Motore:** uno per macchina. Prima di compilare o lanciare test leggi la `CommandLine` dei processi `UnrealEditor%` (`Get-CimInstance Win32_Process -Filter "Name LIKE 'UnrealEditor%'" | Select ProcessId, Name, CommandLine`); se è in uso da un'altra sessione aspetta o dichiara `NOT RUN`.
  - Build: `D:\EpicGames\UE_5.8\Engine\Build\BatchFiles\Build.bat RefactorTacticsEditor Win64 Development -Project=D:\Repositories\refactor-tactics-main\.claude\worktrees\4192-aree-a-bordo\RefactorTactics.uproject -WaitMutex`, in PowerShell leggendo `$LASTEXITCODE`.
  - Test: `python tools/suite/esegui.py <filtro> --log <FILE nello scratchpad>`; l'esito si legge dal log. Un filtro con un solo test può dare un falso verde se il processo cade: usa filtri di famiglia.
- **Commit** `<type>(4199): <descrizione>`, percorsi espliciti in `git add`, riga finale `Co-Authored-By:` col modello che ha scritto il commit.

## Review Focus

1. **Movimento base minuscolo.** Un'unità il cui tetto di `Sneak` tronca a 0 non ha fascia gialla, nemmeno sulla propria cella, non cade, e l'etichetta non propone il silenzio (Task 1 e Task 4).
2. **Waypoint già posati.** La fascia è del costo intero, waypoint più passo: una cella accanto alla punta del percorso può essere blu (Task 3).
3. **Corsa negata** (`Unbalanced`). Nessuna fascia blu; i tratti in più sono verdi tratteggiati; l'etichetta dice "Movimento" (Task 1, 2 e 4).
4. **Dove il click non muove.** Sulla cella dell'unità o sulla cella finale del percorso (apre il verso), con uno scatto armato, a dock in sola lettura: nessuna etichetta (Task 4).
5. **Due tratti in più pagati.** Fra il secondo e il terzo tratto c'è un bordo: non si fondono in un'area sola (Task 1 e Task 2).

---

### Task 1: La fascia di una cella e il ventaglio diviso

**Files:**
- Create: `Source/RefactorTactics/Map/Overlay/RTMovementFan.h`
- Create: `Source/RefactorTactics/Player/Overlay/RTMovementBands.h`, `RTMovementBands.cpp`
- Test: `Source/RefactorTactics/Tests/Player/Overlay/RTMovementBandsTests.cpp`

**Interfaces:**
- Consumes: `URTMovementProfileLibrary::FindProfile`, `MoveBudgetForLegs`, `ExtraMoveLegsForCost`, `ReservedProfileForPlan` (`Ability/RTMovementProfileLibrary.h`); `FRTHexReachableCell { FRTCellId Cell; int32 Cost; }` (`Turn/Resolution/RTHexSim.h`).
- Produces, in `RTMovementFan.h` (nessuna dipendenza dalla palette):

```cpp
/**
 * La fascia di una cella del ventaglio, dalla piu' interna alla piu' esterna. `Chained` e `ChainedAlt` sono i tratti in
 * piu' oltre il primo, alternati (secondo, quarto... / terzo, quinto...): due tratti consecutivi non stanno mai nella
 * stessa fascia, cosi' fra loro c'e' un bordo.
 */
enum class ERTMoveBand : uint8 { Silent, Move, Run, Chained, ChainedAlt, Unpaid, Count };

struct FRTMovementFan
{
	/** Aggiunge una cella alla sua fascia; `Cost` e' il costo in Movement Point del percorso, `INDEX_NONE` se non si sa. */
	void Add(ERTMoveBand Band, const FRTCellId& Cell, int32 Cost = INDEX_NONE);
	const TArray<FRTCellId>& CellsOf(ERTMoveBand Band) const;
	/** Ogni fascia tranne `Unpaid`, nell'ordine d'ingresso. */
	const TArray<FRTCellId>& PaidCells() const;
	/** La fascia della cella, se il ventaglio la contiene. */
	TOptional<ERTMoveBand> BandOf(const FRTCellId& Cell) const;
	/** `INDEX_NONE` se la cella non ha un costo. */
	int32 CostOf(const FRTCellId& Cell) const;
	bool Contains(const FRTCellId& Cell) const;
	int32 Num() const;

	/** Falso con la corsa negata: i tratti in piu' sono movimento. */
	bool bChainedIsRun = true;
};
```

- Produces, in `RTMovementBands.h`:

```cpp
namespace RTMovementBands
{
	struct FRTMoveBandInputs
	{
		int32 UnitMoveRange = 0;        // ARTUnit::GetEffectiveMoveRange()
		FName DeclaredProfileId;        // FRTUnitPlan::PlannedMovementProfileId(): NAME_None o Sneak
		FName ReservedProfileId;        // ReservedProfileForPlan(MakePlanFor(unita')): NAME_None o Withdraw
		bool bRunDenied = false;        // HasStatus(TAG_Status_Unbalanced)
		int32 PaidBudget = INDEX_NONE;  // il budget in Movement Point dei tratti che il residuo paga; INDEX_NONE se nessuno
	};

	REFACTORTACTICS_API ERTMoveBand BandForCost(int32 Cost, const FRTMoveBandInputs& In);
	REFACTORTACTICS_API FRTMovementFan BuildFan(const TArray<FRTHexReachableCell>& Cells, int32 WaypointCost, const FRTMoveBandInputs& In);
	REFACTORTACTICS_API FRTMoveBandInputs InputsFor(const ARTUnit& Unit, int32 PaidBudget);
}
```

**La regola di `BandForCost`, in quest'ordine:**
1. `PaidBudget == INDEX_NONE` oppure `Cost > PaidBudget` → `Unpaid`.
2. `ReservedProfileId` non vuoto → `Move` (il ripiegamento è un movimento ordinario più corto: verde).
3. `DeclaredProfileId == ProfileSneak` → `Silent`.
4. Altrimenti sul costo, saltando una fascia il cui tetto è 0: `<=` tetto di `Sneak` → `Silent`; `<=` tetto di `Move` → `Move`; `<=` tetto nudo del primo tratto (`MoveBudgetForLegs(1, UnitMoveRange, NAME_None, NAME_None, bRunDenied)`) → `Run`; oltre, coi tratti in più `E = ExtraMoveLegsForCost(Cost, UnitMoveRange, NAME_None, NAME_None, bRunDenied)`: `E` dispari → `Chained`, `E` pari → `ChainedAlt`.

Il costo 0 (la cella da cui parte il movimento) segue la stessa regola: sta nella fascia più interna che esiste.

`BuildFan` chiama `BandForCost(WaypointCost + R.Cost, In)` per ogni cella, nell'ordine d'ingresso, registra il costo sommato e mette `bChainedIsRun = !In.bRunDenied`.

- [ ] **Step 1: scrivi i test che falliscono**, in `RTMovementBandsTests.cpp`, con gli ingressi costruiti a mano (`UnitMoveRange = 6`) e i tetti letti dalla libreria dei profili, non scritti nel test:

| Test | Che cosa asserisce |
|---|---|
| `RefactorTactics.MovementBands.CostsSplitAtTheProfileCeilings` | con `PaidBudget` = budget di tre tratti: il costo uguale al tetto di `Sneak` è `Silent` e quello +1 è `Move`; uguale al tetto di `Move` è `Move` e +1 è `Run`; uguale al tetto del primo tratto è `Run` e +1 è `Chained`; uguale al budget di due tratti è `Chained` e +1 è `ChainedAlt`; uguale a `PaidBudget` è `ChainedAlt` e +1 è `Unpaid` |
| `RefactorTactics.MovementBands.DeclaredSneakIsAllSilent` | `DeclaredProfileId = ProfileSneak`, `PaidBudget` = il suo tetto: ogni costo da 0 al tetto è `Silent` |
| `RefactorTactics.MovementBands.ReservedWithdrawIsAllMove` | `ReservedProfileId = ProfileWithdraw`: ogni costo pagato è `Move`, anche dove il costo starebbe nel tetto di `Sneak` |
| `RefactorTactics.MovementBands.RunDeniedHasNoRunBand` | `bRunDenied`: nessun costo dà `Run`; oltre il tetto di `Move` è `Chained` |
| `RefactorTactics.MovementBands.NothingPaidIsAllUnpaid` | `PaidBudget = INDEX_NONE`: ogni costo è `Unpaid` |
| `RefactorTactics.MovementBands.TinyRangeHasNoSilentBand` | `UnitMoveRange = 1`: il tetto di `Sneak` tronca a 0; il costo 0 e il costo 1 sono `Move`; nessun costo è `Silent` |
| `RefactorTactics.MovementBands.FanKeepsOrderAndCosts` | `BuildFan` su sei celle, una per fascia, con `WaypointCost = 2`: ogni cella nella sua fascia, `CostOf` è la somma, `BandOf` la ritrova, `PaidCells` tiene l'ordine d'ingresso e non contiene la cella `Unpaid`, `bChainedIsRun` è vero e diventa falso con `bRunDenied` |

- [ ] **Step 2:** compila. Atteso: non compila.
- [ ] **Step 3: implementa** i due header e il `.cpp`. `FRTMovementFan` tiene un array per fascia, l'array delle pagate e la mappa dei costi come membri privati dietro `Add`. `InputsFor` legge dall'unità i quattro ingressi con le stesse chiamate di `ARTUnit::MoveLegsForCost` (`Source/RefactorTactics/Unit/RTUnit.cpp`): non aggiungere metodi ad `ARTUnit`.
- [ ] **Step 4:** lancia `RefactorTactics.MovementBands`. Atteso: verde.
- [ ] **Step 5:** commit `feat(4199): la fascia di una cella e il ventaglio diviso`.

### Task 2: La board mostra un ventaglio per fascia

È il task più largo: i due significati, gli slot e il setter dell'attore devono entrare nello stesso commit, perché tre test accendono **ogni** significato della palette e diventano rossi appena un significato esiste senza un setter che lo accenda.

**Files:**
- Modify: `Source/RefactorTactics/Map/Actor/RTOverlayArea.h` (enum `ERTOverlayMeaning`), `Map/Actor/RTOverlayPalette.cpp` (`ColorFor`, `PriorityFor`, `ScaleFor`, `DrawsThroughUnits`, `AllMeanings`)
- Modify: `Source/RefactorTactics/Map/Overlay/RTAreaBorderTypes.h` (enum `ERTAreaBorderSlot`), `RTAreaBorderSlots.h/.cpp`, `RTAreaBorderPresenter.h/.cpp`
- Modify: `Source/RefactorTactics/Map/Actor/RTHexMapActor.h/.cpp`
- Test: `Source/RefactorTactics/Tests/Map/Actor/RTOverlayModelTests.cpp`, `RTHexMapActorTests.cpp`; `Tests/Map/Overlay/RTAreaBorderSlotsTests.cpp`, `RTAreaBorderPresenterTests.cpp`, `RTAreaBorderContestTests.cpp`, `Planning/RTAreaBorderPlanningStateTests.cpp`; `Tests/Turn/RTHexMatchIntegrationTests.cpp`

**Interfaces:**
- Consumes: `FRTMovementFan`, `ERTMoveBand` (Task 1).
- Produces:
  - `ERTOverlayMeaning::MovementSilent` e `MovementRun`, **in coda** all'enum. Colori `#FFD60A` (255, 214, 10) e `#1464FF` (20, 100, 255); priorità, scala e "attraverso le unità" uguali a `Movement`; tutti e due in `AllMeanings()`.
  - `ERTAreaBorderSlot` comincia con `ReachableSilent, Reachable, ReachableRun, ReachableChained, ReachableChainedAlt, OverBudget,` e prosegue come oggi.
  - `RTAreaBorderSlots::RequestFor`: `ReachableSilent` e `ReachableRun` come `Reachable` (perimetro, strato base, continuo); `ReachableChained` e `ReachableChainedAlt` uguali ma tratteggiati.
  - In `RTAreaBorderSlots`:

```cpp
REFACTORTACTICS_API ERTAreaBorderSlot SlotForBand(ERTMoveBand Band);
/** Silent -> MovementSilent, Move -> Movement, Run -> MovementRun, Unpaid -> MovementOverBudget; i due Chained -> MovementRun, o Movement se `bChainedIsRun` e' falso. */
REFACTORTACTICS_API ERTOverlayMeaning MeaningForBand(ERTMoveBand Band, bool bChainedIsRun);
REFACTORTACTICS_API int32 NumCellsWithMeaning(const FRTMovementFan& Fan, ERTOverlayMeaning Meaning);
```

  - `void FRTAreaBorderPresenter::SetMovementFan(const FRTMovementFan& Fan);` scrive i sei slot (area = celle della fascia, significato = `MeaningForBand`) e ricompone **una volta sola**, e solo se almeno uno slot è cambiato.
  - `void ARTHexMapActor::SetPreviewMovementFan(const FRTMovementFan& Fan);` e `const FRTMovementFan& GetPreviewMovementFan() const;`
  - `SetPreviewReachableCells(ReachableCells, OverBudgetCells, PathCosts)` resta, e costruisce un ventaglio con le raggiungibili in `Move` e le altre in `Unpaid`.

- [ ] **Step 1: scrivi i test che falliscono.**
  - `RTOverlayModelTests.cpp`, `RefactorTactics.AreaOverlay.MovementBandsHaveTheirColours`: i due colori sono quelli scritti sopra; la priorità dei due è quella di `Movement`; `DrawsThroughUnits` è falso per tutti e due. Adatta i tipi dei confronti a ciò che `ColorFor` torna davvero.
  - `RTAreaBorderSlotsTests.cpp`: quattro righe nuove nella tabella dell'oracolo, e `RefactorTactics.AreaBorder.Slots.EveryBandHasItsSlot` (le sei fasce danno sei slot distinti, in ordine crescente dall'interna all'esterna; `MeaningForBand` come nel commento, nei due valori di `bChainedIsRun`).
  - `RTAreaBorderContestTests.cpp`, `RefactorTactics.AreaBorder.Compose.TheInnerBandOwnsTheSharedSide`: cinque celle in fila, una per fascia da `Silent` a `ChainedAlt`: ogni lato fra due fasce è acceso sulla sola cella della fascia più interna, compreso quello fra `Chained` e `ChainedAlt`.
  - `RTAreaBorderPresenterTests.cpp`, `RefactorTactics.AreaBorder.Presenter.AFanIsComposedOnce`: un ventaglio con una cella per fascia posa sei istanze nella famiglia dietro con una sola riscrittura della famiglia (usa il modo con cui i test del presentatore già verificano "non ricompone"; se non c'è, conta le chiamate alla funzione di posa: sei, non una serie crescente); lo stesso ventaglio dato due volte non riscrive.
  - `Planning/RTAreaBorderPlanningStateTests.cpp`, `RefactorTactics.AreaBorder.Planning.TheFanReachesTheBoardBandByBand`: `SetPreviewMovementFan` con una cella per fascia: la famiglia dietro ha sei istanze, ciascuna col colore di `ColorFor(MeaningForBand(...))`, e le due dei tratti in più sono tratteggiate; `NumPlanningPreviewCells` risponde 1 per `MovementSilent`, 1 per `Movement`, 3 per `MovementRun`, 1 per `MovementOverBudget`; `IsPreviewReachableCell` è vero per tutte e sei, `IsPreviewOverBudgetCell` per la sola `Unpaid`, `GetPreviewReachableCells` ha le cinque pagate; `ClearPlanningPreview` lascia zero istanze di pianificazione e un ventaglio vuoto.
  - I tre test che accendono ogni significato, da estendere perché accendano anche i due nuovi con `SetPreviewMovementFan`: `RefactorTactics.HexMapActor.PlanningOracleSeesEachMeaningAlone` e `RefactorTactics.HexMapActor.ClearPlanningPreviewTurnsEveryMeaningOff` (`RTHexMapActorTests.cpp`), `RefactorTactics.HexMatch.PlanningOverlayEveryExitTurnsEveryMeaningOff` (`RTHexMatchIntegrationTests.cpp`).
- [ ] **Step 2:** compila. Atteso: non compila.
- [ ] **Step 3: implementa.** Nell'attore i tre membri `PreviewReachableArea`, `PreviewOverBudgetArea` e `PreviewMoveCosts` diventano un solo `FRTMovementFan PreviewFan`; i getter elencati nei Global Constraints tengono la firma e leggono dal ventaglio. `NumPlanningPreviewCells` usa `RTAreaBorderSlots::NumCellsWithMeaning` (per `Movement` in somma con le due aree del fuoco, come oggi). Il commento accanto al colore del cursore in `RTOverlayPalette.cpp` dice già che `#FFD60A` è stato liberato per il silenzioso: aggiornalo.
- [ ] **Step 4:** lancia `RefactorTactics.AreaOverlay`, `RefactorTactics.AreaBorder`, `RefactorTactics.HexMapActor`, `RefactorTactics.HexMap`, `RefactorTactics.Preview`, `RefactorTactics.HexMatch`. Atteso: verde, compresi `PaletteIsDistinguishable`, `PaletteCoversEveryMeaning` e `PriorityMatchesDrawOrder`. Se `PaletteIsDistinguishable` è rosso su uno dei due colori, non toccare la soglia: fermati e riporta la coppia e la distanza. Un test esistente che diventa rosso perché elencava gli slot per numero o contava le aree si corregge sul significato nuovo, senza allentare l'asserto.
- [ ] **Step 5:** `wc -l Source/RefactorTactics/Map/Actor/RTHexMapActor.cpp Source/RefactorTactics/Map/Actor/RTHexMapActor.h`: la somma non supera 7186. Annota i due numeri.
- [ ] **Step 6:** commit `feat(4199): due significati, uno slot per fascia, e il ventaglio viaggia in una struttura sola`.

### Task 3: L'anteprima divide il ventaglio in fasce

**Files:**
- Modify: `Source/RefactorTactics/Player/Overlay/RTPlanningPreview.cpp` (il blocco che oggi riempie `Reachable`, `OltreIlResiduo` e `CostiDelPercorso`, e la chiamata a `SetPreviewReachableCells`)
- Create: `Source/RefactorTactics/Tests/UI/HUD/RTApPreviewBenchSupport.h` (il banco `MakeApPreviewBench` e i suoi helper, spostati da `RTActionPointPreviewTests.cpp` in un namespace con nome; `RTActionPointPreviewTests.cpp` lo include)
- Test: `Source/RefactorTactics/Tests/Player/Overlay/RTMovementFanPreviewTests.cpp`
- Modify (solo se rossi): gli altri test che fissano il ventaglio a due colori

**Interfaces:**
- Consumes: `RTMovementBands::BuildFan`, `InputsFor` (Task 1); `ARTHexMapActor::SetPreviewMovementFan` (Task 2).
- Produces: dopo `RTPlanningPreview::Refresh` l'attore ha il ventaglio diviso; con un'azione a bersaglio armata (`bMira`) ha un ventaglio vuoto.

Il blocco diventa: `Fan = RTMovementBands::BuildFan(URTHexSimLibrary::ReachableCellsAfterPlan(DalMove, UnitId, Waypoints), CostoDeiWaypoint, RTMovementBands::InputsFor(*Unit, BudgetPagato))`, e più sotto `HexMap->SetPreviewMovementFan(bMira ? FRTMovementFan() : Fan)`. `Pagati`, `BudgetPagato`, `Tratti` e `CostoDeiWaypoint` si calcolano come oggi.

- [ ] **Step 1: scrivi i test**, in `RTMovementFanPreviewTests.cpp`, sul banco dell'unità (arena piatta di raggio 12, Gadget in `(0,0,0)`). I tetti si leggono dall'unità e dalla libreria dei profili, non si scrivono nel test.

| Test | Che cosa asserisce | Prima del cambio |
|---|---|---|
| `RefactorTactics.ScreenHud.FanHasThreeBandsByCost` | su una riga dritta dall'unità: l'ultima cella entro il tetto di `Sneak` è `Silent` e la successiva è `Move`; l'ultima entro il tetto di `Move` è `Move` e la successiva è `Run`; per ogni cella del ventaglio la fascia è `BandForCost` del suo `GetPreviewMoveCost` | rosso |
| `RefactorTactics.ScreenHud.ACostlyCellMovesTheBand` | con un sovrapprezzo di occupazione su una cella della riga (come `SetSurcharge` in `Tests/Map/RTHexOccupancyTests.cpp`), la cella che era l'ultima `Silent` della riga ora è `Move`. Controllo positivo nello stesso test: senza sovrapprezzo è `Silent` | rosso |
| `RefactorTactics.ScreenHud.WaypointsCountInTheBand` | posato un waypoint a costo pari al tetto di `Move`, una cella adiacente al waypoint è `Run` | rosso |
| `RefactorTactics.ScreenHud.TheSilentBandIsTheSneakFan` | l'insieme delle celle `Silent` senza dichiarazione è uguale all'insieme di tutte le celle del ventaglio dopo `SetPlannedMovementProfile(ProfileSneak)` e un nuovo rinfresco; in quel secondo ventaglio ogni cella è `Silent` | rosso |
| `RefactorTactics.ScreenHud.EachExtraLegHasItsBand` | con un residuo che paga tre tratti: una cella del secondo tratto è `Chained`, una del terzo è `ChainedAlt`, e la famiglia dietro ha un lato acceso fra le due | rosso |
| `RefactorTactics.ScreenHud.AReservedWithdrawShowsOnlyMove` | con `Action.Overwatch` nel piano (come lo arma `RefactorTactics.PlayerInput.ArmingAReserveDropsTheExtraLegs`) ogni cella del ventaglio è `Move` | già verde: guardia |
| `RefactorTactics.ScreenHud.AnArmedTargetHidesTheBands` | con un'azione a bersaglio armata il ventaglio dell'attore è vuoto e la famiglia dietro non ha istanze delle fasce | già verde: guardia |
| `RefactorTactics.ScreenHud.NoResidualMakesTheWholeFanUnpaid` | col residuo che non paga un tratto (come nel blocco a budget 0 di `FanPaysTheLegsTheResidualCovers`) ogni cella è `Unpaid` | già verde: guardia |

- [ ] **Step 2:** compila e lancia `RefactorTactics.ScreenHud`. Atteso: rossi i cinque segnati, verdi le tre guardie.
- [ ] **Step 3: implementa** il cambio in `RTPlanningPreview.cpp`.
- [ ] **Step 4:** lancia `RefactorTactics.ScreenHud`, `RefactorTactics.PlayerInput`, `RefactorTactics.Preview`, `RefactorTactics.HexMatch`, `RefactorTactics.HexMapActor`, `RefactorTactics.AreaBorder`, `RefactorTactics.HudViewModel`. Atteso: verde. Un test esistente che contava le celle `Movement` del ventaglio si riscrive sul significato nuovo (la somma dei significati pagati, o la fascia attesa): non si allenta e non si toglie.
- [ ] **Step 5:** `python tools/architettura/mappa-cartelle.py --verifica`: l'uscita è quella della base.
- [ ] **Step 6:** commit `feat(4199): l'anteprima divide il ventaglio in fasce`.

### Task 4: L'etichetta del click, la vista

**Files:**
- Create: `Source/RefactorTactics/UI/HUD/Hover/RTMoveClickLabel.h`, `RTMoveClickLabel.cpp`
- Test: `Source/RefactorTactics/Tests/UI/HUD/Hover/RTMoveClickLabelTests.cpp`

**Interfaces:**
- Consumes: `FRTMovementFan`, `ERTMoveBand`; `RTMovementBands::InputsFor`; `URTMovementProfileLibrary::ProfileForPlannedSteps`, `FindActionForProfile`; `ARTUnit::MoveLegsForCost`; `RTInputKeys::SneakHotkey()`; il glossario (`UI/Inspect/RTGlossary.h`) per il nome di uno stato; `ARTPlayerController::GetSelectedUnit`, `IsMoveCellUnderCursor`, `IsDockReadOnly`, `IsPlanningInputInert` (tutti pubblici); `ARTHexMapActor::GetHoveredCell`, `IsHoveredCellValid`, `GetPreviewMovementFan`.
- Produces:

```cpp
namespace RTMoveClickLabel
{
	struct FRTMoveClickLabelInputs
	{
		ERTMoveBand Band = ERTMoveBand::Move;  // dal ventaglio disegnato
		FName ProfileId;                       // ProfileForPlannedSteps(costo, ...).Id: cio' che il piano produrra'
		FRTActionDef ProfileAction;            // FindActionForProfile(ProfileId): effetti e reazione
		int32 Legs = 1;                        // ARTUnit::MoveLegsForCost(costo)
		int32 ActionPointsPerLeg = 0;          // il costo di Action.Move
		FString SneakKey;                      // il nome del tasto che dichiara Sneak
	};

	struct FRTMoveClickLabelView
	{
		ERTMoveBand Band = ERTMoveBand::Move;
		FName ProfileId;
		int32 ActionPoints = 0;
		TArray<FString> Lines;                 // vuoto = nessuna etichetta
	};

	REFACTORTACTICS_API FRTMoveClickLabelView Build(const FRTMoveClickLabelInputs& In);
	REFACTORTACTICS_API FRTMoveClickLabelInputs InputsFor(const ARTUnit& Unit, ERTMoveBand Band, int32 PathCost);
	/** Per la cella sotto il cursore: vuota se il click li' non muove o se la cella e' `Unpaid`. */
	REFACTORTACTICS_API FRTMoveClickLabelView ForHoveredCell(const ARTPlayerController& PC, const ARTHexMapActor& HexMap);
}
```

**Le righe, nell'ordine:**
1. `"<Nome>: <N> AP"`, con `N = Legs * ActionPointsPerLeg`; con più di un tratto `"<Nome>: <N> AP (<Legs> tratti)"`. Il nome viene dal profilo: `Move` "Movimento", `Sprint` "Corsa", `Sneak` "Silenzioso", `Withdraw` "Ripiegamento". Sono le parole del design ("silenzioso, movimento, corsa"); `ARTHUD::DescribeMovementProfile` ne usa altre per le righe degli slot e resta com'è.
2. Ciò che il profilo comporta, **letto da `ProfileAction`**: per ogni effetto di tipo stato `"<nome dello stato dal glossario> per <durata> turni"` ("turno" se la durata è 1), poi `"nessuna reazione"` se `bAllowsReaction` è falso; uniti da `", "`. Senza effetti e con la reazione permessa la riga non c'è.
3. Solo con `Band == Silent` e `ProfileId == ProfileMove`: `"In silenzio con <SneakKey>"`.

Nessuna riga con `Band == Unpaid` (lì parla già il motivo `OverBudget` in basso, [D-631](../../decisions/RT_PDR_00_Decision_Log.md)) e con un profilo che non è uno dei quattro nominati (`Still`: la cella da cui si parte).

`N` è il costo dell'intero movimento dopo il click. I pip della dock mostrano la spesa del piano dopo il gesto, e restano come sono.

- [ ] **Step 1: scrivi i test che falliscono**, in `RTMoveClickLabelTests.cpp`:

| Test | Che cosa asserisce |
|---|---|
| `RefactorTactics.MoveClickLabel.NamesTheProfileThePlanProduces` | sul banco dell'unità, con un sovrapprezzo di occupazione su una cella (passi e Movement Point non coincidono più), per ogni cella pagata del ventaglio: `InputsFor(...).ProfileId` è uguale al profilo dell'azione di movimento in `URTPlanValidationLibrary::MakePlanFor(unità)` **dopo il click vero** (`ARTPlayerController::HandleClickOnCellForTest`), e `ActionPoints` è la spesa del movimento in quel piano. Il piano si azzera fra una cella e l'altra. Devono comparire almeno `Move` e `Sprint`, altrimenti il test fallisce |
| `RefactorTactics.MoveClickLabel.TheRunSaysWhatItCostsFromTheData` | con `ProfileAction = FindActionForProfile(ProfileSprint)`: la seconda riga contiene il nome di glossario dello stato del primo effetto e la sua `StatusDuration` come numero, e "nessuna reazione". Con una copia dell'azione in cui la durata è 5 e la reazione è permessa, la riga dice 5 e non dice "nessuna reazione" |
| `RefactorTactics.MoveClickLabel.TheSilentBandRemindsTheKey` | `Band = Silent`, profilo `Move`, `SneakKey = "M"`: prima riga "Movimento: ...", ultima riga "In silenzio con M". Con profilo `Sneak` (dichiarato): prima riga "Silenzioso: ...", nessun promemoria |
| `RefactorTactics.MoveClickLabel.ExtraLegsAreCounted` | `Legs = 2`, 2 AP per tratto: la prima riga contiene "4 AP" e "(2 tratti)" |
| `RefactorTactics.MoveClickLabel.AnUnpaidCellHasNoLabel` | `Band = Unpaid`: nessuna riga. Profilo `Still`: nessuna riga |
| `RefactorTactics.MoveClickLabel.ATinyRangeNeverOffersSilence` | un'unità con movimento base 1: per ogni cella del ventaglio nessuna riga comincia con "In silenzio" |
| `RefactorTactics.MoveClickLabel.NoLabelWhereTheClickDoesNotMove` | `ForHoveredCell` torna una vista vuota con: nessuna unità selezionata; cursore fuori dal ventaglio; cursore sulla cella dell'unità; cursore sulla cella finale del percorso pianificato; uno scatto armato. Torna righe con il cursore su una cella pagata del ventaglio |

- [ ] **Step 2:** compila. Atteso: non compila.
- [ ] **Step 3: implementa.** `ForHoveredCell` usa le stesse guardie di `ARTPlayerController::HoveredMoveRefusal` (`Player/RTPlayerController.cpp`), legge fascia e costo da `HexMap.GetPreviewMovementFan()` e non aggiunge metodi al controller.
- [ ] **Step 4:** lancia `RefactorTactics.MoveClickLabel`. Atteso: verde.
- [ ] **Step 5:** `python tools/architettura/mappa-cartelle.py --verifica`: l'uscita è quella della base.
- [ ] **Step 6:** commit `feat(4199): l'etichetta del click dice profilo, costo e conseguenze`.

### Task 5: La scatola di testo accanto alla cella

**Files:**
- Create: `Source/RefactorTactics/UI/HUD/Hover/RTHudTextBox.h`, `RTHudTextBox.cpp`
- Modify: `Source/RefactorTactics/UI/HUD/RTHUD.cpp` (il blocco "LO SGUARDO" in `ARTHUD::DrawHUD`)
- Test: `Source/RefactorTactics/Tests/UI/HUD/Hover/RTHudTextBoxTests.cpp`

**Interfaces:**
- Consumes: `RTMoveClickLabel::ForHoveredCell` (Task 4); `RTHudLayout::GlancePlacement`, `SceneRectPixels`, `UiScaleFor`, `Bands`; `URTOverlayPalette::ColorFor`, `RTAreaBorderSlots::MeaningForBand`.
- Produces:

```cpp
struct FRTHudBoxLine { FString Text; FLinearColor Color = FLinearColor::White; };

namespace RTHudTextBox
{
	/** Le righe dell'etichetta del click in testa (la prima nel colore dato), poi quelle dello sguardo. */
	REFACTORTACTICS_API TArray<FRTHudBoxLine> Compose(const TArray<FString>& ClickLines, const FLinearColor& ClickColor, const TArray<FString>& GlanceLines);
	/** Vero se le righe dell'etichetta e quelle dello sguardo stanno nella stessa scatola: lo sguardo e' valido e riguarda la cella sotto il cursore. */
	REFACTORTACTICS_API bool SharesTheBox(bool bGlanceValid, const FRTCellId& GlanceCell, const FRTCellId& HoveredCell);
	/** Misura le righe, colloca la scatola con `GlancePlacement` dentro il rettangolo della scena e disegna. Senza righe non disegna. */
	REFACTORTACTICS_API void Draw(AHUD& Hud, const FIntPoint& ViewportPixels, const TArray<FRTHudBoxLine>& Lines, const FVector2D& Anchor, float Scale);
}
```

**Che cosa si vede.** Con il cursore su una cella pagata del ventaglio le righe dell'etichetta compaiono subito, senza il ritardo dello sguardo, la prima nel colore della fascia (`ColorFor(MeaningForBand(Band, bChainedIsRun))`). Tre casi:
1. **Lo sguardo non c'è ancora:** una scatola con le sole righe dell'etichetta, ancorata alla cella sotto il cursore.
2. **Lo sguardo è arrivato e riguarda la cella sotto il cursore** (cella o unità che ci sta sopra): una scatola sola, all'ancora che lo sguardo ha già (la testa dell'unità o la cella), con le righe dell'etichetta in testa.
3. **Lo sguardo è ancora quello di un'altra cella:** due scatole, ciascuna alla sua ancora; lo sguardo resta com'è.

- [ ] **Step 1: scrivi i test che falliscono**, in `RTHudTextBoxTests.cpp`: `RefactorTactics.HudTextBox.ClickLinesComeFirst` (due righe di click e due di sguardo: quattro righe in quell'ordine, la prima col colore dato, le altre bianche), `RefactorTactics.HudTextBox.NoLinesNoBox` (due liste vuote: nessuna riga), `RefactorTactics.HudTextBox.GlanceAloneIsUnchanged` (senza righe di click: le righe dello sguardo, bianche), `RefactorTactics.HudTextBox.TheBoxIsSharedOnlyOnTheSameCell` (i tre casi di `SharesTheBox`: sguardo non valido, stessa cella, altra cella).
- [ ] **Step 2:** compila. Atteso: non compila.
- [ ] **Step 3: implementa** `Compose`, `SharesTheBox` e `Draw`. `Draw` contiene ciò che oggi il blocco dello sguardo fa in linea: misura con `Hud.GetTextSize`, rettangolo con `Hud.DrawRect` (stesso nero al 72%), righe con `Hud.DrawText`, stessi margini.
- [ ] **Step 4: collega in `ARTHUD::DrawHUD`.** Il blocco dello sguardo calcola le righe dell'etichetta una volta, decide con `SharesTheBox`, compone e chiama `RTHudTextBox::Draw`. Le righe che misuravano e disegnavano in linea si tolgono.
- [ ] **Step 5:** lancia `RefactorTactics.HudTextBox`, `RefactorTactics.UI`, `RefactorTactics.HUD`, `RefactorTactics.ScreenHud`. Atteso: verde.
- [ ] **Step 6:** `python tools/hud-assets/color_metrics.py` (lo chiede `AGENTS.md` quando cambia `RTHUD.cpp`): l'uscita è quella della base. Poi `wc -l Source/RefactorTactics/UI/HUD/RTHUD.cpp Source/RefactorTactics/UI/HUD/RTHUD.h`: la somma non supera 3518. Annota i due numeri.
- [ ] **Step 7:** commit `feat(4199): l'etichetta del click sta nella scatola dello sguardo, in testa`.

### Task 6: Il banco mostra le fasce

**Files:**
- Modify: `Source/RefactorTacticsEditor/Private/Bench/Scenes/RTAreaBorderPlateScene.h`, `RTAreaBorderPlateApply.cpp`, `RTAreaBorderPlateCatalog.cpp` (o `RTAreaBorderPlateCatalogGame.cpp`, quello con meno righe), `RTAreaBorderPlateFacts.cpp`, `RTAreaBorderPlateText.cpp`

**Interfaces:**
- Consumes: `FRTMovementFan`, `ARTHexMapActor::SetPreviewMovementFan` e `GetPreviewMovementFan`, `RTAreaBorderSlots::MeaningForBand`.
- Produces: tre tavole nuove.

| Tavola | Scena |
|---|---|
| `M1` | le tre fasce annidate attorno a un'unità, più due anelli di tratto in più (blu tratteggiato, con un bordo fra i due) e un anello non pagato (rosso cupo); il cursore su una cella blu; un cilindro amico al centro e uno neutro a cavallo di un confine fra due fasce |
| `M2` | la stessa col tasto (tutti i bordi) |
| `M3` | `Sneak` dichiarato: la sola area gialla |

- [ ] **Step 1:** aggiungi alla scena le quattro liste (`ReachableSilent`, `ReachableRun`, `ReachableChained`, `ReachableChainedAlt`); `Apply` costruisce un `FRTMovementFan` dalle sei liste e chiama `SetPreviewMovementFan` quando una delle quattro nuove non è vuota, altrimenti resta sul setter di oggi.
- [ ] **Step 2: i fatti.** La riga "raggiungibili" oggi confronta le celle verdi della scena con `GetPreviewReachableCells()`, che ora sono tutte le pagate: deve leggere `GetPreviewMovementFan().CellsOf(ERTMoveBand::Move)`. Aggiungi una riga per `MovementSilent` e una per `MovementRun`; quella di `MovementRun` copre `Run` più i due tratti in più, altrimenti le loro istanze blu restano senza una riga che le spieghi e la tavola fallisce. Aggiungi il testo delle tavole.
- [ ] **Step 3:** compila, poi lancia il banco in una cartella dello scratchpad:
  `D:\EpicGames\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe <uproject> -run=RTAreaBorderPlates "-Out=<cartella assoluta>" -AllowCommandletRendering -unattended -nopause -nosplash -NoSound "-abslog=<log nello scratchpad>"`.
  Atteso: uscita 0, ogni tavola scritta, comprese `M1`, `M2`, `M3` e tutte quelle della fetta 1. Una tavola che fallisce nomina l'area e l'immagine: correggi la scena o riporta il difetto, non allentare il controllo dei pixel.
- [ ] **Step 4:** apri `M1` (a picco e obliqua) e descrivi nel rapporto ciò che si vede: i tre colori, su quale cella sta la riga fra due fasce, il tratteggio, il bordo fra i due tratti in più. Descrivi, non giudicare.
- [ ] **Step 5:** commit `feat(4199): il banco mostra le tre fasce, i tratti in piu' e lo Sneak dichiarato`.

### Task 7: Documenti e registro PIE

**Files:**
- Modify: `docs/technical/test-manuali-pie.md`, `docs/decisions/RT_PDR_00_Decision_Log.md` (riga `D-635`), `docs/technical/systems/progettazione-hud.md`, e ogni documento che descrive il ventaglio a due colori (cercali: `grep -rln "MovementOverBudget\|rosso cupo\|tratto successivo" docs/technical docs/decisions`)

- [ ] **Step 1: voce nuova** `PIE-MAP-FASCE-MOVIMENTO` nel registro, ⏳, con la domanda del design alla lettera: "le tre fasce si leggono come tre cose diverse? sai cosa ti costa la corsa prima di cliccare?". Preparazione: partita hex in Pianificazione dal clone principale, un'unità selezionata senza azione armata; da guardare le tre fasce, il cursore su una cella per fascia con la sua etichetta, `Sneak` dichiarato col tasto, un Overwatch armato, un waypoint posato. Controllo positivo: dichiarando `Sneak` resta la sola area gialla. Aggiorna i totali in testa al registro come li vogliono i suoi controlli.
- [ ] **Step 2: le voci che descrivono il ventaglio di oggi** (verde il pagato, rosso cupo il tratto successivo) si riscrivono sulla resa nuova; quelle già giudicate tornano ⏳ con l'esito precedente conservato, come ha fatto la fetta 1. Una passata sola su tutte le voci ✅ e 🟡: `grep -n "ventaglio" docs/technical/test-manuali-pie.md`. ⚠️ Una voce 🟡 o ❌ non deve citare #4199 come **prima** issue: al merge la issue si chiude e `doc-coherence` (A4) diventa rosso.
- [ ] **Step 3: riga `D-635`**: la frase di stato dice che la seconda fetta è in codice (#4199), che cosa porta, che la PIE non è eseguita, e elenca le letture prese in esecuzione: i due colori; il lessico dell'etichetta; l'etichetta dice il costo dell'intero movimento; i tratti in più verdi con la corsa negata; due slot alternati per i tratti in più (con quattro o più tratti il bordo fra il terzo e il quarto sta sulla cella esterna); l'etichetta nella scatola dello sguardo.
- [ ] **Step 4: `progettazione-hud.md`** descrive le tre fasce e l'etichetta dove oggi descrive il ventaglio e l'hover del movimento.
- [ ] **Step 5:** `node tools/radar/doc-links.ts --check`, `doc-tables.ts --check`, `doc-coherence.ts --check`, `issue-refs.ts --check`, `decision-ids.ts --check`. Atteso: uscita 0; se `doc-coherence` è rosso per un corpo di issue che dichiara ✅ una voce tornata ⏳, annota quale: si corregge al merge.
- [ ] **Step 6:** commit `docs(4199): registro PIE, D-635 e spec dell'HUD sulla resa a tre fasce`.

### Task 8: Suite intera, mutazioni, tavole

- [ ] **Step 1:** albero pulito, build da zero del target `RefactorTacticsEditor`. Atteso: `$LASTEXITCODE` 0.
- [ ] **Step 2:** `python tools/suite/esegui.py RefactorTactics --log <file>`. Atteso: rossi 0, completati uguali ai trovati, nessuna firma di processo caduto nel log. Ogni rosso si spiega o si corregge.
- [ ] **Step 3: mutazioni**, una alla volta, ciascuna con almeno un test rosso e poi ripristinata con `git stash push -u -m <etichetta>` e `git stash drop` dell'etichetta, mai con `git checkout -- <file>` su lavoro non committato:
  1. `BandForCost` confronta con `<` invece di `<=` al tetto di `Sneak`;
  2. `BandForCost` ignora `ReservedProfileId`;
  3. `BandForCost` mette ogni tratto in più in `Chained`;
  4. `BuildFan` non somma `WaypointCost`;
  5. l'ordine degli slot mette `Reachable` prima di `ReachableSilent`;
  6. `SetMovementFan` non scrive lo slot `ReachableRun`;
  7. l'etichetta legge il profilo dalla fascia invece che da `ProfileForPlannedSteps` (dentro il giallo direbbe "Silenzioso" senza dichiarazione);
  8. la riga delle conseguenze scrive la durata come costante.
- [ ] **Step 4:** il banco sulla testa definitiva, anche con `-GameLook` per `M1`; le tavole, i testi e i manifest in `docs/technical/evidence/4199/`, con una nota che dice che cosa sono, che cosa non provano (non sono la PIE; l'etichetta è HUD e il banco non la mostra) e le letture prese in esecuzione in attesa del giudizio dell'autore.
- [ ] **Step 5:** `wc -l` sulle quattro classi lunghe contro la base; `python tools/architettura/mappa-cartelle.py --verifica` e `python tools/hud-assets/color_metrics.py` contro la base; i controlli dei documenti del Task 7.
- [ ] **Step 6:** commit `test(4199): suite intera, mutazioni e tavole sulla testa definitiva`.
