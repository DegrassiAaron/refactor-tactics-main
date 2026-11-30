# Il costo in AP nella vista dello slot (fetta 1 di #4206) — piano di esecuzione

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** la vista di uno slot della barra porta il costo in Action Point della sua azione, per ogni produttore della vista, senza cambiare ciò che si vede ([#4207](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4207)).

**Architecture:** un campo in più in `FRTAbilityCooldownView`, scritto in un posto solo, `BuildCatalogActionRow`, dalla stessa colonna di catalogo che la simulazione somma nel piano (`FRTActionDef::ActionPointCost`). La barra dell'unità comandata e quella di un'unità osservata lo ricevono da lì; la barra senza unità lo aggiunge al suo elenco positivo dei campi. Nessun widget lo legge ancora: lo userà la fetta dello slot.

**Tech Stack:** Unreal Engine 5.8 (`D:\EpicGames\UE_5.8`), C++, Automation Test Framework, `tools/suite/esegui.py`, `node tools/radar/*.ts`, `python tools/architettura/mappa-cartelle.py`.

**Spec:** [`docs/superpowers/specs/2026-11-29-barra-a-tastiera-design.md`](../specs/2026-11-29-barra-a-tastiera-design.md), §5 e §7. Decisione: `D-640`. Spec dell'HUD: `docs/technical/systems/progettazione-hud.md` §19-bis.2 e §19-bis.5.

**Ramo e worktree:** `feat/4207-costo-ap-nella-vista`, base `origin/main` = `c1c392366`, worktree `.claude/worktrees/4207-costo-ap`.

**Esecuzione:** nella sessione, un task dopo l'altro; a fine ramo una revisione indipendente, prima del merge.

## Struttura dei file

| File | Che cosa cambia |
|---|---|
| `Source/RefactorTactics/UI/HUD/RTHudViewModel.h` | un campo in `FRTAbilityCooldownView`, accanto a `CooldownTurns` |
| `Source/RefactorTactics/UI/HUD/RTHudViewModel.cpp` | una riga in `BuildCatalogActionRow`, una in `BuildIdleBar` |
| `Source/RefactorTactics/Tests/UI/HUD/ActionBar/RTActionPointCostViewTests.cpp` | nuovo: i test della fetta |
| `docs/technical/systems/progettazione-hud.md` | §19-bis.2: dove sta il dato |
| `docs/superpowers/specs/2026-11-29-barra-a-tastiera-design.md` | stato, conferma delle fette, chiusura dell'anteprima |
| `docs/decisions/RT_PDR_00_Decision_Log.md` | annotazione in coda a `D-640` |

## Global Constraints

- **Nessuna regola cambia e niente cambia a schermo.** Nessun Blueprint, nessun widget, nessun asset.
- **Una fonte sola.** Il costo si legge da `Action->Def.ActionPointCost` con `FMath::Max(0, …)`, com'è in `ARTUnit::ActionPointsAfterArming` e in `URTPlanValidationLibrary::ActionPointsSpent`. Nessuna seconda tabella, nessuna costante di classe nel ViewModel.
- **Privacy** (`progettazione-hud.md` §19-bis.5, `D-533`). Il costo è catalogo, pubblico come il kit. `bOverBudget` è piano: lo scrive solo `BuildAbilityCooldowns` e così resta. `BuildPublicBar` e `BuildIdleBar` non leggono niente di nuovo dalla partita.
- **Costo 0.** `Action.Wait` costa 0 e per §19-bis.2 non avrà badge. Una posizione vuota ha il campo al default 0, e il vuoto si riconosce da `ActionId`, come per ogni altro campo della vista.
- **I test di oggi non si modificano.** `HudViewModel.*` e `ScreenHud.*` restano verdi così come sono. ➕ *Eccezione dopo la revisione finale:* `Privacy.ActionPointsLiveOnlyInTheCommandedView` rifiuta ogni campo che si chiami `ActionPoint` nella vista dello slot, e prende un'eccezione per nome esatto, `ActionPointCost`, che §19-bis.5 ammette e che `HudViewModel.CatalogActionPointCostIgnoresThePlan` prova per valore.
- **Unity build.** Gli helper nel namespace anonimo del file nuovo hanno nomi propri (`ApCost…`). Nessun test nuovo ha un nome che sia prefisso di un altro, o viceversa.
- **Cartelle.** `Tests/UI/HUD/ActionBar` ha posto per un file nuovo (`ls Source/RefactorTactics/Tests/UI/HUD/ActionBar | wc -l`, contro il tetto che lo strumento stampa). `python tools/architettura/mappa-cartelle.py --verifica` esce 1 già sulla base per `Tests/Shared`: si confronta l'uscita (`file da spostare: 0`, sopra il tetto la sola `Tests/Shared`), non il codice.
- **Motore:** uno per macchina. Prima di compilare o lanciare test: `Get-CimInstance Win32_Process -Filter "Name LIKE 'UnrealEditor%'" | Select ProcessId, Name, CommandLine`. Se è di un'altra sessione sullo stesso clone, o qualcuno misura dei tempi, si aspetta o si dichiara `NOT RUN`.
  - Build: `& 'D:\EpicGames\UE_5.8\Engine\Build\BatchFiles\Build.bat' RefactorTacticsEditor Win64 Development -Project="D:\Repositories\refactor-tactics-main\.claude\worktrees\4207-costo-ap\RefactorTactics.uproject" -WaitMutex`, in PowerShell, leggendo `$LASTEXITCODE` subito dopo.
  - Test: `python tools/suite/esegui.py <filtro> --log <FILE nello scratchpad> --timeout 15 -v`; l'esito si legge dal log, contando `Result={Success}` e `Result={Fail}`. Filtri di famiglia, mai un test solo.
- **Non toccare `Source/` mentre una build gira.**
- **Commit** `<type>(4207): <descrizione>`, percorsi espliciti in `git add`, riga finale `Co-Authored-By: Claude Fable 5.2 <noreply@anthropic.com>`.

## Review Focus

1. **Un'azione che riserva un profilo di movimento** (Overwatch, Withdraw). La spesa dopo l'armo sottrae i tratti che spariscono: il costo mostrato resta quello di catalogo, non la differenza di spesa. Il Task 1 confronta con la spesa da un piano vuoto, dove le due coincidono, e lo scrive nel commento del test.
2. **Barra di un nemico osservato con un piano che non paga.** La barra pubblica porta il costo e nessun `bOverBudget`, anche quando la barra della partita della stessa unità lo accende (Task 1, terzo test).
3. **Posizione di kit vuota.** Costo 0, `ActionId` vuoto, nessun crash (Task 1, primo test).
4. **Barra senza unità comandata.** Le Comuni portano il costo; i vuoti di Base e di Kit no (Task 1, secondo test).
5. **Costo negativo nel catalogo.** Il validatore del catalogo lo rifiuta già; la vista lo porta a 0 con `FMath::Max`, come la simulazione. Nessun test nuovo: lo fissa la stessa espressione.

---

### Task 1: il campo, i produttori, i test

**Files:**
- Modify: `Source/RefactorTactics/UI/HUD/RTHudViewModel.h` (dopo `CooldownTurns`, in `FRTAbilityCooldownView`)
- Modify: `Source/RefactorTactics/UI/HUD/RTHudViewModel.cpp` (`BuildCatalogActionRow`, `BuildIdleBar`)
- Create: `Source/RefactorTactics/Tests/UI/HUD/ActionBar/RTActionPointCostViewTests.cpp`

**Interfaces:**
- Produces: `int32 FRTAbilityCooldownView::ActionPointCost` (`UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")`, default `0`). Lo leggerà la fetta dello slot.

- [ ] **Step 1: il campo, senza nessuno che lo scriva.** Aggiungi `int32 ActionPointCost = 0;` con un commento che dice: da dove viene (`FRTActionDef::ActionPointCost`, mai negativo), che è un fatto di catalogo scritto da `BuildCatalogActionRow`, che non dice se il piano lo paga (`bOverBudget`), e che lo 0 di una posizione vuota non è un costo.

- [ ] **Step 2: i test, che devono nascere rossi.** File nuovo, sul modello di `RTIdleBarTests.cpp` (stessi include, `RTWorldFixtures::MakeWorld`/`DestroyWorld`, un helper `SpawnApCostUnit` con la stessa sequenza di `SpawnIdleBarUnit`).

  `RefactorTactics.HudViewModel.ActionSlotCarriesItsActionPointCost` — per ogni eroe di `URTHeroCatalogLibrary::GetHeroRoster()`, un'unità col piano vuoto:

  ```cpp
  const TArray<FRTAbilityCooldownView> Righe = URTHudViewModel::BuildAbilityCooldowns(Unit);
  for (int32 i = 0; i < Righe.Num(); ++i)
  {
      if (Righe[i].ActionId.IsNone()) { continue; }
      // L'oracolo e' il simulatore: da un piano vuoto, armare l'azione spende il suo costo.
      TestEqual(Dove, Righe[i].ActionPointCost, Unit->ActionPointsAfterArming(i, /*SpentNow=*/ 0));
      TestEqual(Dove, URTHudViewModel::BuildCatalogActionRow(Unit->GetAbility(i), i, NAME_None).ActionPointCost, Righe[i].ActionPointCost);
  }
  ```

  Più: `Action.Wait` costa `0` e `Action.Guard` costa `1` (i valori di `D-594`, scritti come numeri); fra tutte le righe del roster c'è almeno un costo `0`, almeno un `1` e almeno uno `>= 2` (anti-vacuità: un campo fermo a una costante cade). Poi si svuota l'ultima posizione di un'unità (`Unit->Abilities[Ultima] = nullptr`): la riga ha `ActionId` vuoto e costo `0`.

  `RefactorTactics.HudViewModel.IdleBarCommonsCarryTheirActionPointCost` — `BuildIdleBar({ Unit })`: ogni riga con `ActionId` porta lo stesso costo della riga con quello stesso `ActionId` in `BuildAbilityCooldowns(Unit)`; almeno una Comune costa più di 0 (premessa); ogni riga vuota costa `0`.

  `RefactorTactics.HudViewModel.PublicBarCarriesTheActionPointCostAndNoBudget` — un'unità della squadra 1 con `SetActionPointBudget(0)`. Premessa (controllo positivo): in `BuildAbilityCooldowns` almeno una riga ha `bOverBudget`. Poi, per ogni posizione di `BuildPublicBar`: stesso `ActionPointCost` della barra della partita, e `bOverBudget` falso. ➕ *Dopo la revisione finale:* la rilettura a budget `6` non provava niente ed è uscita; al suo posto c'è `HudViewModel.CatalogActionPointCostIgnoresThePlan`, con una principale e un percorso di due tratti nel piano.

- [ ] **Step 3: build e test, rossi per la ragione giusta.**
  Run: la build, poi `python tools/suite/esegui.py RefactorTactics.HudViewModel --log <scratchpad>/4207-rosso.log --timeout 15 -v`
  Expected: i test nuovi `Fail` su un confronto di valori (costo atteso contro `0`), non su un errore di compilazione né su una premessa; ogni altro test della famiglia `Success`.

- [ ] **Step 4: `BuildCatalogActionRow` scrive il costo.** Una riga, accanto a `CooldownTurns`: `View.ActionPointCost = FMath::Max(0, Action->Def.ActionPointCost);`

- [ ] **Step 5: `BuildIdleBar` lo copia.** Una riga nell'elenco positivo dei campi di `Spenta`, coi fatti di catalogo del tooltip: `Spenta.ActionPointCost = Riga.ActionPointCost;`

- [ ] **Step 6: build e test, verdi.**
  Run: come allo Step 3, log `4207-verde.log`
  Expected: i test nuovi `Success`, nessun `Fail` nella famiglia.

- [ ] **Step 7: commit.**
  ```bash
  git add Source/RefactorTactics/UI/HUD/RTHudViewModel.h Source/RefactorTactics/UI/HUD/RTHudViewModel.cpp Source/RefactorTactics/Tests/UI/HUD/ActionBar/RTActionPointCostViewTests.cpp
  git commit -m "feat(4207): il costo in AP nella vista dello slot"
  ```

### Task 2: mutazione, suite intera, cancelli

**Files:** nessuno in modo permanente.

- [ ] **Step 1: una mutazione per riga di produzione**, su un albero committato. (a) Togli la riga dello Step 4: devono cadere `ActionSlotCarriesItsActionPointCost` e `PublicBarCarriesTheActionPointCostAndNoBudget`. (b) Rimessa la (a), togli la riga dello Step 5: deve cadere `IdleBarCommonsCarryTheirActionPointCost`, e solo lui fra i test nuovi. Dopo ogni giro: `git diff --stat` vuoto prima di proseguire.
- [ ] **Step 2: suite intera** sul commit finale: `python tools/suite/esegui.py RefactorTactics --log <scratchpad>/4207-suite.log --timeout 45 -v`. Expected: nessun `Fail`; ogni rosso si confronta con la base e si spiega.
- [ ] **Step 3: cancelli.** `python tools/architettura/mappa-cartelle.py --verifica` (uscita uguale alla base); `node tools/radar/doc-links.ts --check`, `doc-tables.ts`, `doc-coherence.ts`, `decision-ids.ts`, `issue-refs.ts` dopo il Task 3.

### Task 3: documenti

**Files:** quelli della tabella in testa.

- [ ] **Step 1: `progettazione-hud.md` §19-bis.2.** Una frase: da #4207 il dato è in `FRTAbilityCooldownView::ActionPointCost`, scritto da `BuildCatalogActionRow`; lo portano anche la barra senza unità e la barra pubblica; nessun widget lo disegna ancora.
- [ ] **Step 2: il disegno.** Stato: fette confermate dall'autore il 2026-11-30, col testo che ha visto in Appendice A. §5 e §8: l'anteprima chiusa per iscritto. ⌫ *Qui il piano diceva che «un'azione armata è già contata nel piano»: è falso per le principali a bersaglio e per gli scatti, e l'ha trovato la revisione finale.* Lo slot armato e non ancora nel piano si riconosce dai dati di oggi; la sua spesa in anteprima no, e va alla fetta 5 (§5 e §8 del disegno).
- [ ] **Step 3: `D-640`.** Un'annotazione in coda allo Stato: fette confermate, fetta 1 in corso.
- [ ] **Step 4: commit** `docs(4207): …`, poi radar.

### Chiusura

- [ ] PR verso `main`, con la tabella dei cancelli (`PASS`/`FAIL`/`NOT RUN`/`N/A`) e i log citati.
- [ ] Revisione indipendente del ramo; correzioni; rimisura su un commit dichiarato.
- [ ] Merge, `git diff --stat <head> origin/main` vuoto, fast-forward del clone principale, worktree e ramo rimossi.
- [ ] Issue #4207: DoD spuntata e chiusa; epic #4206: la casella delle fette confermate e lo stato della fetta 1.
