# AGENTS.md — RefactorTactics

Contratto operativo condiviso per coding agent nel repository.

Obiettivo: modifiche **piccole, verificabili, coerenti con gli owner correnti e con la milestone attiva**.

> Numeri di test, SHA, issue aperte, checkpoint e altri dati volatili si misurano sul branch corrente. Non copiarli qui.
> ⚠️ **E non copiarli nemmeno in ciò che produci**: la regola vale per questo file *e* per referti, corpi di
> issue, commenti e PR. Vedi **§14**.

> 🔑 **Questo file è sintetizzato altrove, e le sintesi non si aggiornano da sole.** Chi corregge una
> sezione qui deve verificare se una di queste la duplica — oggi `feature-behavior`, `implement-feature`,
> `rt-editor-session` e `worktree-issue-runner`, ciascuna in `.claude/skills/<nome>/SKILL.md`:
>
> ```
> grep -rl "AGENTS\.md" .claude/
> ```
>
> ⚠️ **Il legame è nato in una sola direzione**: le sintesi nominavano questo file, questo file non
> nominava loro, e nessun comando poteva scoprirle da qui. È così che [#3022](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3022)
> corresse §*Build Editor* lasciando indietro §11 **nello stesso file**, e che
> [#3159](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3159) trovò una copia divergente
> da cinque giorni. ⛔ Il comando qui sopra rende il giro **possibile**, non automatico: non è un cancello,
> e nessuno lo esegue al posto tuo.

## 1. Progetto in 30 secondi

**RefactorTactics** è un tattico competitivo a turni simultanei in **Unreal Engine 5.8.1**.

- **v0.1:** 2v2 offline contro bot.
- **Standard:** 3v3 — D-256.
- **2v2:** Skirmish / vertical slice.
- **4v4+:** Operations / stress e scala.
- **Mappa:** grafo esagonale multilivello.
- **Coordinate:** `FRTCellId{X=q, Y=r, Layer}`.
- **Roster v0.1:** Gadget · Phase · Riktor · Wraith.
- **Ability system v0.1:** `UPrimaryDataAsset`.
- **GAS:** fuori scope v0.1.

Loop:

`Planning → Prep → Dash → Blast → Move → Cleanup`

Il Move normale resta l'ultima fase volontaria.

Azioni universali:

`Wait · Move · BasicAttack · Guard · Brace · Interact`

L'Overwatch non è più fra queste: è una reazione del kit dell'eroe, e chi non l'ha nel kit non può fare overwatch ([D-633](docs/decisions/RT_PDR_00_Decision_Log.md) (6)). ⏳ Non implementato: in codice `Action.Overwatch` è ancora universale ([#4195](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4195)).

Le difese universali sono due. La `Guard` è una skill che riduce i danni, e ogni eroe ha la sua: chi ne ha una propria usa quella, chi non ne ha usa la Guardia base, che è quella di oggi nel codice ([D-637](docs/decisions/RT_PDR_00_Decision_Log.md)). Il `Brace` resta com'è nel codice e prende il nome HOLD GROUND ([D-638](docs/decisions/RT_PDR_00_Decision_Log.md), che sostituisce «Ne resta una sola» di [D-636](docs/decisions/RT_PDR_00_Decision_Log.md)). Nessuna delle due è una reazione: hanno un esito fisso, e il Reaction Profile esce dal gioco. Nell'interfaccia si chiamano «Guard» e «Hold Ground»; l'identificatore `Action.Brace` non cambia. Una Guardia propria riduce in modo piatto, come quella base ([D-639](docs/decisions/RT_PDR_00_Decision_Log.md)). ⏳ Non implementato: in codice la `Guard` è una sola per tutti, il `Brace` arma ancora il Reaction Profile, e i comandi si chiamano ancora Guardia e Irrigidimento ([#4197](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4197)).

`Interact` resta universale, ma il comando esce dalla barra fissa: si dà col click sull'oggetto e con un tasto che compare solo accanto a qualcosa da azionare ([D-636](docs/decisions/RT_PDR_00_Decision_Log.md)). ⏳ Non implementato: in codice il tasto `X` è sempre nella barra ([#4196](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4196)).

## 2. Fonti da leggere

Non lavorare dalla memoria del progetto.

Quando pertinenti:

1. `docs/product/piano-canonico-mvp.md`
2. `docs/decisions/RT_PDR_00_Decision_Log.md`
3. ADR applicabili
4. `docs/DOC_CONFLICT_MATRIX.md`
5. `docs/OPEN_DECISIONS.md`
6. `docs/roadmap/roadmap-checkpoint.md`
7. `docs/roadmap/roadmap-v0.1.md`
8. issue/task corrente
9. spec owner
10. cataloghi applicabili
11. codice
12. test

### Non sono source of truth per default

- `docs/research/`
- `docs/archive/`
- PDF/export
- handoff
- audit
- vecchi snapshot
- conteggi copiati

Un `.pdf` è reference/export/audit artifact, non owner normativo: **D-009**.

Il vecchio `feature-registry.yaml`, shortlists e viste derivate sono stati rimossi con **D-181**. Non ricrearli implicitamente.

Se due fonti normative sono incompatibili:

**non scegliere per plausibilità.**

Individua l'owner, segnala la deriva e aggiorna conflict matrix/owner quando il task lo richiede.

## 3. Invarianti

1. **La simulazione decide, la presentazione mostra.**
2. Snapshot + regole/versione + seed + decisioni registrate devono poter riprodurre lo stesso risultato.
3. Ordinamenti competitivi sempre espliciti.
4. Non dipendere dall'ordine di `TMap`/`TSet`.
5. Non usare frame rate o arrivo dei pacchetti per decidere un esito.
6. Niente `DeltaTime`, `Delay`, timeline o callback di animazione nel resolver competitivo.
7. Posizione gameplay = `FRTCellId`.
8. World transform = presentazione.
9. Un solo substrato spaziale: niente seconda griglia quadrata.
10. Non creare un Actor per ogni cella/esagono.
11. Pathfinding, LOS, targeting e traiettorie sono servizi distinti.
12. C++ definisce cosa è possibile.
13. Data Asset/Blueprint configurano varianti e presentazione.
14. ID, costi, priorità, duration, reason code e formati serializzati competitivi sono espliciti/versionati.
15. Un'abilità ha un solo owner.
16. Niente `PairBonus`, `ComboAbility` o branch core `if HeroA && HeroB` per sinergie sistemiche.
17. Scenari, fazioni e Wiki non sono una seconda fonte di numeri competitivi.

## 4. Authority e privacy

Il client propone. L'autorità valida e applica.

- Il server può conoscere lo snapshot completo.
- Il client riceve solo informazioni autorizzate.
- Non replicare globalmente intenti privati per poi nasconderli in UI.
- Nessun planning avversario in `GameState`.
- Nessun planning avversario in `PlayerState`.
- Nessun planning avversario su Actor AlwaysRelevant.
- Nessun planning avversario nel log pubblico prima del momento autorizzato.
- UI e warning usano stato pubblico, Team Knowledge e intenti della propria squadra.
- Overwatch e reazioni non leggono intenti privati o trigger futuri.

## 5. Movimento e reazioni

Famiglie di movimento:

### Traversal

Percorre lo spazio.

`Move · Dash · Forced`

Produce una sequenza di celle attraversate.

Ogni cella può generare fatti:

- hazard;
- trigger;
- attraversamento bordo;
- occupazione;
- interazioni.

### Transfer

Cambia posizione senza percorrere celle intermedie.

L'owner gameplay corrente stabilisce quali azioni appartengono alla famiglia.

### Non confondere

`Reaction` è una causa, non una famiglia di movimento.

`Portal` è topologia del grafo.

### Pin

- Sprint = profilo Move.
- Sprint ≠ Dash.
- Overwatch è una reazione del kit, non universale ([D-633](docs/decisions/RT_PDR_00_Decision_Log.md) (6); ⏳ in codice ancora universale).
- Overwatch compete con l'azione offensiva principale.
- Delayed/Predictive Action viene scelta nel Planning.
- Fast Action continua una propria azione.
- Fast Reaction deriva da un trigger esterno.
- Modello live: `Opportunity → Commit`.
- Fast Reaction baseline: **3,0 s**.
- Timeout: **HOLD**.
- Thin slice Predictive v0.1: `Hero.Wraith.InterceptShot`.
- High Ground non dà automaticamente `+Damage` o `+VisionRange`.

## 6. Repository

| Percorso | Responsabilità |
|---|---|
| `Source/RefactorTactics/` | Runtime C++ e Automation Tests |
| `Source/RefactorTacticsEditor/` | Tooling Editor-only |
| `Plugins/RTDeveloperTools/` | Developer tooling |
| `Content/RT/` | Asset proprietari `/Game/RT/` |
| `Scenarios/` | Scenario Harness JSON |
| `Config/` | Config Unreal |
| `docs/` | Canone e documentazione |
| `tools/` | Validatori e generatori |

Mappa dettagliata:

`docs/technical/architecture/architettura-codice.md`

## 7. Asset Unreal

- Prefissi C++: `RT` / `URT`.
- Asset proprietari: `/Game/RT/`.
- Struttura Content: feature-first.
- Non modificare `.uasset`/`.umap` a mano.
- Non spostare asset Unreal da Explorer/filesystem.
- Usare Content Browser.
- Quando serve creare, modificare, analizzare o validare asset, mappe, Blueprint o stato Editor-only, usare preferibilmente l'Unreal/Epic MCP disponibile invece di manipolare i binari dal filesystem.
- Avviare Unreal Editor solo quando il task lo richiede realmente.
- Il workflow che avvia l'Editor ne possiede il lifecycle: al termine deve salvare solo le modifiche intenzionali, terminare eventuale PIE/scenario attivo e chiudere l'Editor.
- Su errore o validazione fallita, l'Editor aperto dal workflow va comunque chiuso dopo aver preservato log e diagnostica utili.
- Non lasciare istanze Editor aperte "per comodità" tra task indipendenti.
- Non chiudere o terminare un'istanza preesistente posseduta da un altro utente/processo salvo che il workflow attivo abbia una policy esplicita di ownership esclusiva.
- Dopo rename/spostamenti: Fix Up Redirectors.
- I binari Unreal non sono mergeabili.
- Un asset binario viene modificato da un solo lavoro per volta.
- Rispettare Binary Asset Lease e write-set.
- Non sovrascrivere lavoro non correlato.
- Il repository non usa Git LFS.
- Le eccezioni di asset tracciati seguono la policy corrente del repository.
- Non versionare `Binaries/`, `DerivedDataCache/`, `Intermediate/`, `Saved/`, `.vs/` o segreti.
- Non editare viste generate: modifica sorgente/generatore e rigenera.

Owner:

`docs/technical/tooling/convenzioni-contenuti-ue.md`

## 8. Protocollo di lavoro

### Prima

Annota:

**obiettivo · branch/HEAD · working tree · owner · assunzioni · write-set · approccio · rischi · test**

Preflight:

```bash
git status
git branch --show-current
git fetch --prune origin
git rev-parse HEAD
git rev-parse origin/main
```

Poi:

- cerca prima di creare;
- verifica i path reali;
- verifica le API UE 5.8.1;
- riusa classi/helper/spec/test esistenti;
- non espandere lo scope;
- evita refactor collaterali;
- controlla riferimenti prima di cancellare o spostare.

### Durante

- Mantieni piccolo il write-set.
- Non creare una seconda source of truth.
- Non fare search/replace ciechi sugli Stable ID.
- Per formati serializzati prevedi migrazione/compatibilità quando richiesta.
- Una feature presentation-only non modifica stato competitivo senza requisito esplicito.
- Se un gate non è stato eseguito: **NOT RUN**.

### Dopo

Riporta:

**risultato · file · decisioni · build/test · verifiche manuali · NOT RUN · limiti · prossimo passo**

Non dichiarare:

- completo;
- production ready;
- sicuro;
- deterministico;
- verificato;

senza evidenza.

### Un work order esterno

Un kit, brief, mandato o «roadmap» che arriva da fuori è un **ingresso**, non un owner.

Entra il **contenuto**: candidate tecniche, difetti nominati, domande aperte.

Non entra il **preambolo di processo**. Ricognizione, anti-duplicazione, priorità, label, milestone e
formato del report sono già scritti qui e in [`CLAUDE.md`](CLAUDE.md). Un kit che li riscrive non li
sostituisce, e non li emenda.

Se il kit e il contratto divergono, vince il contratto.

Prima di eseguirlo:

- misura le sue premesse: decadono in ore, e la più vistosa è spesso già chiusa;
- cerca l'owner di ogni voce prima di crearne una;
- non assegnare `D-nnn`, `Enn` o altri contatori condivisi dal kit;
- non creare le milestone, le label o le epic che nomina senza verificare la tassonomia esistente.

Un kit senza sha e senza data non porta una misura: porta un'opinione datata ignoto.

Dopo:

- il referto va in `docs/roadmap/plans/`, e cita lo sha su cui ha misurato;
- ciò che il kit chiedeva e non è stato fatto si dichiara, col motivo;
- il kit stesso non si versiona: è una consegna effimera, e il referto è l'unico posto in cui resta
  citabile.

## 9. Build e test

Non esiste CI automatica per scelta corrente.

Non introdurre CI, package manager o nuovi build step senza una decisione esplicita.

### Suite Unreal

Con Unreal Editor chiuso:

```bash
python tools/suite/esegui.py RefactorTactics            # tutta
python tools/suite/esegui.py RefactorTactics.HexSim     # un gruppo
```

🔑 **Si usa lo strumento e non l'invocazione a mano, e la ragione è nel suo stesso docstring**: `esegui.py`
*«attende sul LOG, non sull'uscita del processo»*, perché la fine di una suite si legge dai conteggi e un
processo appeso non esce mai ([#3048](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3048),
[#3049](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3049)). Termina l'albero quando il log
dichiara finito e il processo resta vivo, e lo **dichiara nel referto** invece di nasconderlo. Dichiara in
cima, e non esce con `0`, anche quando i DLL sono più vecchi dei sorgenti sul disco: una suite verde su una
build che non è quella dell'albero non è un verde ([#2656](https://github.com/DegrassiAaron/refactor-tactics-main/issues/2656)).

⚠️ **Un conteggio letto da un log ancora in scrittura non è una misura, ed è il difetto che lo strumento
toglie.** `grep -c 'Test Completed'` risponde `0` tanto su una run morta quanto su una che sta caricando i
moduli: le due cose si distinguono **solo** dalla riga di uscita (`**** TEST COMPLETE`), e chi legge lo zero
prima di quella riga conclude il falso. Chi invoca a mano deve fare da sé questo controllo.

Se devi invocare a mano lo stesso — un filtro che lo strumento non prevede, una diagnosi:

```powershell
& "<engine>/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" "<repo>/RefactorTactics.uproject" `
    "-ExecCmds=Automation RunTests RefactorTactics;Quit" `
    -unattended -nopause -nosplash -nullrhi "-abslog=<scratchpad della sessione>/<nome-parlante>.log"
```

⚠️ **Il Live Coding di una run così lo spegne `-unattended`** ([#3522](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3522)):
un processo `-unattended` non lo avvia (`FLiveCodingModule::StartupModule`), salvo un `-LiveCoding` esplicito.
⌫ *Fino a [#3536](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3536) la riga portava anche `-NoLiveCoding`*: in UE 5.8.1 è un'opzione di UBT
(`TargetRules.bWithLiveCoding`), e l'Editor non la legge. Ci stava perché i gate di `tools/mutation/` la
cercavano per decidere se terminare una console orfana ([`D-400`](docs/decisions/RT_PDR_00_Decision_Log.md)). [`D-469`](docs/decisions/RT_PDR_00_Decision_Log.md) ha superato quella
voce, e il flag non ha più lettori, nemmeno in `tools/suite/esegui.py`.

⛔ **`-abslog` e non `-log`, e non è una preferenza di percorso.** §11 punto 3 dichiara che è *«l'unica
dichiarazione di possesso che sopravvive senza script: il processo stesso … se il processo non c'è, la
dichiarazione non c'è»*. Un `-log=suite.log` relativo produce un processo **non attribuibile**: chi guarda
le `CommandLine` per decidere se aspettare non sa di chi sia, e il protocollo che ha sostituito il lease
smette di funzionare per tutti. ⌫ **Questo blocco insegnava `-log=suite.log` fino al 2026-09-25**, cioè
contraddiceva §11 nella riga che si copia-incolla — e ci sono cascate almeno due sessioni.

🔑 **Il `;` separa i comandi, il `+` separa i filtri** dentro `RunTests`: `RunTests A+B` ne trova due. Un
`+Quit` renderebbe `Quit` un terzo filtro che non corrisponde a niente, il comando non verrebbe **mai**
eseguito, e il processo non uscirebbe — mentre i test girano lo stesso, quindi nulla lo segnala.

#### Quali famiglie girare quando tocchi il **resolver del movimento**

⛔ **Questa riga esiste perché la sua assenza ha lasciato passare un difetto su trunk.** Chi ha toccato il
resolver per [#2984](https://github.com/DegrassiAaron/refactor-tactics-main/issues/2984) ha girato sette
famiglie — `HexSim` · `Movement` · `Bot` · `Match` · `HexBot` · `Combat` · `Scenario` — **tutte verdi**, e
il difetto c'era: due unità finivano il turno sulla stessa cella
([#3012](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3012), chiuso da [`D-398`]). Mancava
la famiglia che pinna proprio quell'invariante.

```text
RefactorTactics.HexSim+RefactorTactics.HexMatch+RefactorTactics.HexOccupancy+RefactorTactics.Movement+RefactorTactics.HexMove+RefactorTactics.ForcedMovement+RefactorTactics.Scenario
```

🔑 **`HexMatch` e `HexOccupancy` sono le due che rispondono a *«due unità possono stare sulla stessa
cella?»***, cioè all'invariante di [`D-289`] e di `CLAUDE.md` §11. Le altre rispondono a *«il movimento
produce il percorso giusto?»*, che è una domanda diversa e che nel caso di `#3012` era verde.

⚠️ **Non è un elenco chiuso, ed è una mappa di partenza, non un cancello.** Le famiglie si contano col
comando, non a memoria:

```bash
grep -rhoE '"RefactorTactics\.[A-Za-z]+\.' Source/ --include=*.cpp | sort -u
```

Se tocchi anche reazioni, conoscenza o presentazione, aggiungi le loro — `Reactions`, `Knowledge`,
`Overwatch`, `Veil` — invece di fidarti di questa riga.

Una misura è valida soltanto se osserva lo stesso:

- `HEAD`;
- working tree;
- binario;
- stato del motore;

dall'inizio alla fine.

Se cambiano:

**NON VALIDA**.

Non equivale a verde.

⚠️ **Questa verifica ora è tua.** Fino al 2026-09-08 la faceva `rt-suite.ps1`, che fotografava `HEAD`, l'hash dell'albero e il binario prima e dopo la run, e dichiarava `NON VALIDA` una misura attraversata da un cambiamento. Lo script è stato rimosso; l'invariante no. Prima di registrare un esito, confronta con ciò che valeva alla partenza:

```powershell
git rev-parse HEAD
git diff HEAD                                          # il CONTENUTO dei modificati
git ls-files -o --exclude-standard | Get-FileHash      # e degli untracked
```

🔴 **`git status --porcelain` non basta, ed è il tranello.** Elenca lettere di stato e percorsi: due modifiche *diverse* dello stesso file danno la riga identica ` M pippo.cpp`. Se stai misurando con l'albero già sporco — un gate di mutazione lo è sempre — il porcelain è cieco proprio al caso a cui sei più esposto: un'altra sessione che riscrive un file che risultava già modificato.

🔴 **E per lo stesso motivo gli untracked si HASHANO, non si elencano.** `git ls-files --others` dà i percorsi: se il contenuto di un file non tracciato cambia durante la run — uno scenario di prova, una fixture generata — l'elenco è identico prima e dopo. È lo stesso tranello un livello più in basso, ed è la ragione per cui `tools/mutation/misura.py` hasha ciascun file invece di fidarsi dei nomi.

Misurato con due file di prova: riscrivendone uno da capo, l'elenco dei percorsi resta `a.txt, b.txt` e gli hash cambiano. ⚠️ Niente `-z` nella pipeline: separa i nomi con NUL, che PowerShell passa a `Get-FileHash` come **un unico percorso** inesistente — zero hash prodotti, e il comando che dovrebbe smascherare il tranello ci cade dentro.

⚠️ Il binario resta fuori da tutti e tre: `Binaries/` è gitignorato, quindi un `Build.bat` di un altro checkout non muove né `HEAD` né l'albero. Va confrontato a parte — mtime e dimensione dei DLL dell'editor, come fa `misura.istantanea()`.

🔴 **E non basta che il binario resti fermo: deve anche CONTENERE l'albero** ([#2656](https://github.com/DegrassiAaron/refactor-tactics-main/issues/2656)). I comandi sopra e `istantanea()` provano che nulla si è mosso *durante* la run, non che i DLL siano stati costruiti dai sorgenti che stai misurando: con la build fallita la suite parte sul binario di un'ora fa e un esito verde riguarda codice che non è il tuo. Misurato il 2026-09-07: 55 minuti fra DLL e sorgenti, referto `VALIDA`, due volte di fila. Lo strumento lo controlla: `misura.binari_stantii()` confronta, **modulo per modulo**, il sorgente compilato più recente sotto `Source/` con `Binaries/Win64/UnrealEditor-<modulo>.dll`, con un margine di 1 s, come UBT sui prerequisiti delle sue azioni. Un modulo è `Source/<modulo>/<modulo>.Build.cs`: se non ne riconosce nessuno solleva e lo strumento rifiuta, ma un modulo annidato o con un `.Build.cs` di nome diverso, accanto a uno riconosciuto, resta invisibile.

- **I gate** (`esegui_suite()`) rispondono `NON VALIDA` con la categoria `build` — distinta da `albero`, «i binari sono cambiati durante la run» — **prima** di lanciare il motore.
- **`esegui.py`** non blocca, perché una run su una build vecchia può essere voluta: scrive l'avviso **in cima** al referto e non esce con `0`. Lo stesso se il controllo non ha potuto girare.
- **A mano**: build e suite nello stesso comando, con la build uscita `0`.

⚠️ **È un confronto fra mtime, non fra contenuti, e rileva meno di quanto «il binario contiene l'albero» promette.** Vede un sorgente modificato *dopo* il DLL, che è il caso della build fallita. **Non lo vede** se un sorgente è stato cancellato o rinominato (un `git checkout` verso un branch che non ha un file che il DLL contiene), se l'mtime del DLL si muove senza che sia riscritto (aprire l'Editor lo sposta), se un sorgente cambia *mentre* la build gira, se un file è ripristinato da una copia che ne conserva l'mtime vecchio, se la build riesce per il modulo runtime e fallisce per l'Editor, né se cambia in modo semantico solo un `*.Build.cs` o un `*.Target.cs` e la build fallisce. Quei casi sono stati osservati lavorando [#3121](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3121), [#3509](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3509) e [#3563](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3563): sono le issue dove sono comparsi, non dove sono documentati. **E segnala uno stantio che nessuna build risolve** per un header che nessuna unità di compilazione include, o per un file in una cartella di un'altra piattaforma che UBT esclude (`Linux`, `Mac`, `Android`, `IOS`; `Source/` oggi non ne ha). `*.Build.cs` e `*.Target.cs` non contano di proposito: non sono prerequisiti delle azioni di UBT, e un edit di solo commento li renderebbe più nuovi del DLL per sempre. Un `git checkout` che ripristina file identici chiede una build in più: costa una build, non un verde sbagliato. Restano fuori i moduli dei plugin (`Plugins/*/Source`, per esempio `RTDeveloperTools`), che `DLL_GLOB` non osserva.

Il motore è **uno solo per macchina**: due run in parallelo, o una build lanciata sotto una suite altrui, si distruggono le misure a vicenda. Non c'è più un lease che lo impedisca — accordati prima.

> 🔑 **Cosa si calpesta davvero, misurato il 2026-09-09.** La riga qui sopra è la cautela giusta, ma è più
> larga del fatto — e la differenza conta, perché su questa macchina convivono più cloni
> (`refactor-tactics-main`, `-dev`, `-designer`, più i worktree) e più sessioni che compilano e misurano a
> rotazione.
>
> **Non si calpestano**: una build in un clone e una suite in un altro. `Binaries/` è **per clone** — ogni
> checkout e ogni worktree ha il proprio `Binaries/Win64/UnrealEditor-RefactorTactics.dll` — quindi una
> build non riscrive il modulo che un'altra suite ha caricato, e `-WaitMutex` serializza le invocazioni di
> UBT.
>
> ⚠️ **E regge per una condizione dichiarata, non per fortuna**: il motore è una **installed build**
> (`D:/EpicGames/UE_5.8/Engine/Build/InstalledBuild.txt` esiste), quindi UBT tratta i moduli Engine come
> read-only e un target di progetto non può riscriverli. Misurato: `UnrealEditor.exe` e
> `UnrealEditor-Engine.dll` erano del **2026-07-31** dopo due build di progetto dello stesso giorno.
>
> 🔴 **Si calpestano ancora**, e queste restano vere:
> * due run nello **stesso** clone o worktree — stesso `Binaries/`;
> * un Editor aperto sullo stesso clone: tiene il DLL, e la build fallisce o gli cambia il modulo sotto;
> * **qualunque cosa tocchi l'Engine** — se `InstalledBuild.txt` sparisce, o si compila un target Engine,
>   l'argomento qui sopra decade **per intero**;
> * le misure di **performance**: la contesa di CPU/GPU cambia i tempi anche quando la correttezza tiene.
>   Per un gate di pacing, «il motore è libero» resta un prerequisito.
>
> Come si verifica, prima di dichiarare una misura valida contro una run altrui:
>
> ```powershell
> Get-CimInstance Win32_Process -Filter "Name LIKE 'UnrealEditor%'" | Select ProcessId, CommandLine
> Test-Path "D:/EpicGames/UE_5.8/Engine/Build/InstalledBuild.txt"      # installed build?
> Get-Item "<clone-altrui>/Binaries/Win64/UnrealEditor-RefactorTactics.dll" | Select Length, LastWriteTime
> ```
>
> ⛔ **La `CommandLine` non è un dettaglio**: dice **quale clone** sta girando, ed è l'unica cosa che
> distingue «una suite altrui» da «la mia». Un conteggio di processi non lo dice.

⛔ **Questa misura assolve una domanda sola, e va detto quale.** Dice che una build in un clone non
corrompe il **risultato** di una suite in un altro — `Binaries/` è per clone, l'Engine è una installed
build. Non dice niente sui **tempi**: UBT con l'esecutore locale satura i core per un minuto e mezzo, e
non ha un processo `UnrealEditor` — quindi una sonda che conti i motori dichiara pulita una finestra che
non lo è.

🔑 **Il criterio non è «cosa non si calpesta», è «quale domanda stai misurando».**

* misuri un **esito** (questo test è verde o rosso)? Una build altrui non lo cambia.
* misuri un **tempo** — pacing, performance, un tasso di intermittenza? Il motore libero è un
  prerequisito, e «libero» include le build.
* dichiari un **verde come gate**? Vale §11: mai in finestra sporca.
* misuri l'**assenza** di un rosso? Il verso del bias è uno solo: la contesa aggiunge fallimenti, non ne
  toglie. Zero rossi in finestra contesa è un risultato *più* forte, e si tiene dichiarando cosa era
  misurato e cosa attestato da un'altra sessione.

⚠️ **Il criterio è per domanda e non per elenco di risorse, e la ragione è misurata.** Il 2026-09-20 due
sessioni ci sono cascate nella stessa mezz'ora, da lati opposti, e la riga che le ha tratte in inganno è
quella qui sopra — vera, e più stretta di come si legge.

* una l'ha letta come un **permesso**: aveva dichiarato che sarebbe rimasta fuori dal motore mentre
  un'altra misurava un tasso di intermittenza, e venti minuti dopo ha lanciato `Build.bat` per raccogliere
  errori di compilazione. Un tasso di flakiness vive nei tempi come una misura di pacing;
* l'altra l'ha usata per decidere **cosa sorvegliare**: la sonda che marcava `FINESTRA SPORCA` guardava i
  processi `UnrealEditor`, cioè esattamente l'insieme che il blocco qui sopra nomina. Una build non ne ha
  uno, e la sonda ha dichiarato pulita una finestra che non lo era.

🔑 Il punto cieco l'ha trovato una riga di log d'avvio — *«Build.bat is already running, waiting for
existing script to terminate…»* — non lo strumento che esisteva per vederlo. Un elenco di risorse più
lungo avrebbe coperto quel caso e non il prossimo: la **domanda** copre anche ciò che non è ancora
successo. Il giro completo, coi PID e gli orari, sta in
[#3226](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3226).

Dopo una lunga attesa, ricompila prima di registrare il risultato: il DLL presente sul disco potrebbe provenire da un altro commit.

Prima del merge verifica che il gate appartenga al commit che stai mergiando.

### Build Editor

Con Unreal Editor chiuso:

```powershell
& "<engine>/Engine/Build/BatchFiles/Build.bat" RefactorTacticsEditor Win64 Development `
    -Project="<repo>/RefactorTactics.uproject" -WaitMutex
```

`-Project` col percorso **virgolettato** e `-WaitMutex` non sono opzionali: senza il secondo, due build concorrenti si sovrascrivono gli oggetti intermedi.

> ⌫ **Questa riga diceva** *«Ricompilare mentre un altro checkout ha una suite in corso rende `NON VALIDA` la sua misura, per l'invariante binario qui sopra — [#2529](https://github.com/DegrassiAaron/refactor-tactics-main/issues/2529)»*. **È la stessa premessa che §9 e §11 dichiarano falsa dal 2026-09-09** e che era già stata corretta là: `Binaries/` è **per clone**, quindi una build non riscrive il modulo che la suite di un altro checkout ha caricato. La correzione non era arrivata fin qui, e applicata alla lettera bloccava lavoro che poteva procedere.

Cosa vale, e dove sta la misura:

- **build in un clone + suite in un altro**: non si calpestano — §9, col ragionamento e i comandi;
- **stesso clone**, qualunque combinazione: si calpestano, ed è una coda;
- **misura di performance** in qualunque clone: aspetta, perché la contesa di CPU falsa i tempi;
- **target Engine**: aspetta e avvisa, perché decade l'argomento di §9.

🔴 **E c'è un caso che nessuna delle due sezioni copriva: un Editor INTERATTIVO blocca `Build.bat` su tutti i cloni.** Live Coding è chiavato sul percorso dell'**eseguibile** di target, non sul `.uproject`. Misurato il 2026-09-11: con `UnrealEditor.exe` aperto sul clone principale per una seduta di authoring, una build in un **worktree diverso** è fallita dopo 35s con

```
Unable to build while Live Coding is active. Exit the editor and game,
or press Ctrl+Alt+F11 if iterating on code in the editor or game
Result: Failed (OtherCompilationError)
```

⚠️ **La distinzione non è fra cloni, è fra Editor interattivo e run headless.** Una suite non blocca nessuno, per due ragioni: parte con `-unattended`, e un processo `-unattended` non avvia il Live Coding (`FLiveCodingModule::StartupModule`), salvo un `-LiveCoding` esplicito; e anche se lo avviasse, il suo mutex prende il nome di `UnrealEditor-Cmd.exe`, mentre UBT, per il target Editor, interroga quello di `UnrealEditor.exe`. Un Editor interattivo invece lo avvia e blocca tutti. ∴ **per una seduta di authoring asset passa `-LiveCoding=false`** — l'MCP non ne ha bisogno, Live Coding serve a ricompilare C++ senza riavviare — e gli altri possono continuare a compilare.

⚠️ **`-LiveCoding=false` spegne l'avvio automatico, non il Live Coding.** Premere *Compile* o `Ctrl+Alt+F11` lo avvia lo stesso, e da lì il lock resta fino alla chiusura dell'Editor (`StopLiveCoding` rilascia il mutex, non lo chiude).

⌫ **Fino al 2026-10-07 qui si prescriveva `-NoLiveCoding`, e non spegneva niente** ([#3522](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3522)). È un'opzione di **UBT** (`TargetRules.bWithLiveCoding`, che compila il target senza Live Coding), e l'Editor non la legge: nei log scritti dal 2026-09-20, ogni Editor interattivo aperto con quel flag e arrivato all'avvio dei moduli ha scritto *«Starting LiveCoding»*. Chi lo passava per non bloccare gli altri li bloccava lo stesso. La riga che il motore legge è `-LiveCoding=false`, misurato lo stesso giorno su tre avvii di `UnrealEditor-Cmd` senza `-unattended`. Senza flag e con `-NoLiveCoding` il log dice *«Starting LiveCoding»*; con `-LiveCoding=false` non c'è nessuna riga `LogLiveCoding`. ✅ **Misurato su `UnrealEditor.exe` interattivo il 2026-10-07** (seduta `U67`, log della sessione con `-abslog`): avviato con `-LiveCoding=false`, il log non contiene **nessuna** riga `LogLiveCoding` e nessun `LiveCodingConsole` è partito.

Chi trova una build rifiutata così non cerchi il proprio clone: cerchi l'Editor, con

```powershell
Get-CimInstance Win32_Process -Filter "Name LIKE 'UnrealEditor%'" | Select ProcessId, Name, CommandLine
```

⛔ **E non lo chiuda da fuori**: chi authora asset ha lavoro non salvato in memoria, e un Editor chiuso dall'esterno lo porta via — vedi §11 *«Prendere il motore, senza un lease»*.

#### E se la build non può aspettare: la leva del builder

`-LiveCoding=false` qui sopra è la leva di chi **apre** l'Editor. Ma chi resta bloccato è chi **compila**, e sull'Editor di un'altra sessione non può fare niente — non può chiuderlo (⛔ qui sopra) e non può passargli un flag a posteriori. La sua leva è `-NoHotReloadFromIDE`, su `Build.bat`:

```powershell
& "<engine>/Engine/Build/BatchFiles/Build.bat" RefactorTacticsEditor Win64 Development `
    -Project="<repo>/RefactorTactics.uproject" -WaitMutex -NoHotReloadFromIDE
```

⛔ **Non «forza» la build, e non tocca il mutex.** In `Engine/Source/Programs/UnrealBuildTool/`, `Configuration/BuildConfiguration.cs` dichiara `[CommandLine("-NoHotReloadFromIDE", Value = "false")]` su `bAllowHotReloadFromIDE` (default `true`), e in `System/HotReload.cs` la guardia di `CheckForLiveCodingSessionActive` è `if (bAllowHotReloadFromIDE && … && IsLiveCodingSessionActive(…)) throw`. ∴ il flag manda la guardia **in corto prima** che il mutex venga interrogato: non vince una gara, non partecipa.

🔑 **Perché serva sapere com'è fatta la chiave.** In `IsLiveCodingSessionActive` il nome del mutex è `Global\LiveCoding_` **+ il percorso completo dell'eseguibile di target** (`Makefile.ExecutableFile.FullName`, con `/`, `\` e `:` sostituiti da `+`). Il `.uproject` **non entra nella chiave**: collide chi risolve allo **stesso binario**, non chi sta sulla stessa macchina. Per un target Editor di progetto contro una installed build quel binario è condiviso da tutti i checkout, e lo dice la build stessa in coda all'output:

```
Output binary: <engine>\Engine\Binaries\Win64\UnrealEditor.exe
```

∴ è la stessa frase della precondizione `InstalledBuild.txt` di §9, non una cautela in più.

**Le tre precondizioni, e da dove discendono.** Il commento di `IsLiveCodingSessionActive` dichiara lo scopo del check: impedire di modificare object file **prima che siano stati caricati** da una sessione viva. Da lì seguono, invece di essere asserite:

- ⛔ **nessun Editor sul *proprio* clone** — ha caricato le DLL di *questo* `Binaries/`, ed è esattamente ciò che la build riscriverebbe;
- ⛔ **target di *progetto*, non Engine** — un target Engine scrive in `Engine/Binaries/`, che è condiviso ed è ciò che l'Editor altrui ha caricato;
- ⛔ **`Engine/Build/InstalledBuild.txt` presente** — è la garanzia che un target di progetto non possa riscrivere moduli Engine.

Quando l'Editor che tiene il mutex sta in un **altro** clone, i suoi object file sono altri — `Binaries/` è per clone — quindi riscrivere i propri non lo disturba.

🔑 **Chi ti BLOCCA e chi DANNEGGERESTI non hanno lo stesso ambito, e le due frasi qui sopra non si contraddicono.** Ti blocca un Editor in **qualunque** clone, perché il mutex è chiavato sull'eseguibile del motore. Danneggeresti solo un Editor sul **tuo** clone, perché è l'unico che ha caricato le DLL di *questo* `Binaries/`. ∴ la leva è sicura precisamente nel caso in cui serve: quando chi blocca sta altrove.

🔴 **E quando la leva è SBAGLIATA: Editor vivo di un'altra sessione.** Lì si **aspetta** (§11), e usare il flag è precisamente l'uso che quel check esiste per impedire. La leva serve quando il mutex è tenuto da un processo che **non lo rilascerà**, non quando è tenuto da qualcuno che sta lavorando.

⚠️ **L'Editor *zombie* è un terzo caso, ed è l'unico che il nome «orfano» descriveva davvero**: un `UnrealEditor.exe` morto male il cui mutex sopravvive. ⌫ *Fino a [`D-469`](docs/decisions/RT_PDR_00_Decision_Log.md) qui si distingueva anche un `LiveCodingConsole` orfano*, convinti che tenesse il lock: misurato il 2026-10-07, non lo tiene, e muore da sola con l'ultimo processo del suo gruppo. 🔑 **I gate di `tools/mutation/` riconoscono lo zombie e si fermano**, invece di attendere mezz'ora ([`D-472`](docs/decisions/RT_PDR_00_Decision_Log.md)). Lo zombie è un processo con **un thread solo**, **uscito oppure con al massimo 1 MB**: `misura.stato_del_detentore()` guarda `ThreadCount` e `WorkingSetSize` di `Win32_Process`, e se `Get-Process -Id` trova ancora il processo ([`D-476`](docs/decisions/RT_PDR_00_Decision_Log.md)). Ciascuno dei due rami basta, e decide coi propri dati. Non usano la leva: resta un gesto umano.

⛔ **Quelli che seguono sono ANCORE, non soglie.** Due quadri zombie (2026-08-24 e 2026-10-07) e **un** quadro di Editor vivo (2026-09-11): osservazioni, non una distribuzione. Un valore intermedio — un Editor uscito ma ancora con molti thread, per dire — non è mai stato osservato, quindi questa tabella non lo classifica male: **non può classificarlo**. ⚠️ Lo zombie del 2026-10-07 è un Editor a metà chiusura, ma non è un valore intermedio: ha un thread solo, come quello del 2026-08-24. Chi ne incontra uno è fuori dai dati, e deve saperlo invece di arrotondare all'ancora più vicina.

I campi che **discriminano**:

| Campo | Zombie (2026-08-24) | Zombie (2026-10-07, pid 56772) | Editor vivo (2026-09-11) |
|---|---|---|---|
| `Threads.Count` | `1` | `1` | `93` |
| `MainWindowHandle` | `0`, titolo vuoto | `0`, titolo vuoto | non nullo |
| `Get-Process -Id` | non misurato | **non lo trova**, e `HasExited` vale `True` | lo trova: è in esecuzione |

E quelli che **non** discriminano, elencati perché altrimenti qualcuno li userà come conferma:

- ⌫ `WorkingSet64` **da solo non distingue lo zombie**. Fino a [`D-473`](docs/decisions/RT_PDR_00_Decision_Log.md) stava fra i campi che discriminano, e da [`D-476`](docs/decisions/RT_PDR_00_Decision_Log.md) è uno dei due rami: con un thread solo, al massimo 1 MB basta a dire zombie, ma uno zombie può averne GB. I valori misurati: ~`0,2 MB` nello zombie del 2026-08-24, ~`3,6 GB` nell'Editor vivo. Lo zombie del 2026-10-07 aveva un thread e 0,9 GB di working set, sceso da 4,8 GB, con 5,4 GB di commit e 3319 handle aperti, più di un'ora e mezza dopo l'avvio. Uno del 2026-09-02, ucciso durante una seduta PIE, aveva 4,27 GB e teneva il mutex e il lock sul `.dll`. La memoria scende col tempo, e dice solo da quanto il processo è morto;
- `CPU` **alto è contesto, non criterio**: dice che quel processo *era stato* un Editor vero (`72 h` accumulate nel quadro zombie), non che adesso sia morto;
- ⛔ `Responding` **è rumore**: valeva `True` nello zombie, e per un processo senza finestra non significa niente. Non conferma nulla, e va letto come se non ci fosse.

⛔ **Provenienza, perché questa parte non è riverificabile come il resto della sezione**: i quadri del 2026-08-24 e del 2026-09-11 sono stati misurati da `refactor-tactics-dev`, con controprova su Editor vivo; **i log non sono stati conservati**, quindi i numeri sono riportati e non allegati. Il quadro del 2026-10-07 è in [#3564](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3564), con le sonde e le loro risposte.

⛔ **E non è scritto qui che il flag sia l'*unica* uscita da uno zombie**: nessuno ha mai provato a terminare il processo, quindi è una misura da fare e non un'affermazione da citare. ⚠️ Di conseguenza non c'è nemmeno un ripiego per *«il flag non è bastato»*: scriverne uno nominerebbe la stessa domanda aperta una seconda volta, e la seconda si leggerebbe come una risposta. 🔑 **Quello che si può dire — ed è deduzione dalla struttura dei due casi, non misura — è che lì va rifatta la *diagnosi*, non cambiato il rimedio**: i due rimedi sono opposti, quindi «il flag non ha funzionato» è più probabilmente una classificazione sbagliata che un limite del flag.

### Tooling locale

Controlla sempre il contenuto corrente di `tools/`.

Controlli noti:

```powershell
node tools/radar/generate.ts --check
node tools/radar/wiki-alt.ts --wiki-root <clone> --check
node tools/radar/doc-links.ts --check
node tools/radar/catalog-code.ts
node tools/radar/doc-tables.ts --check
node tools/radar/doc-coherence.ts --check                 # le asserzioni A1-A5 del gate di release G14.
                                                          # G14 si esegue con DUE comandi: questo e doc-links.ts
node tools/radar/issue-refs.ts --check
node tools/radar/scenario-notes.ts --check
node tools/radar/decision-ids.ts --check                  # un numero D- rivendicato due volte,
                                                          # in albero E fra ref. Legge la rete
                                                          # (`ls-remote`) per scartare i rami
                                                          # gia' cancellati; senza, lo dichiara
node tools/asset-refs/check.ts
node tools/asset-provenance/check.ts
node tools/mcp/check.ts --check                          # solo dove il ponte MCP e' acceso
python tools/architettura/misure-strutturali.py --check   # solo se la PR tocca un file di ARTTurnManager
                                                          # (Turn/RTTurnManager*, o chi ne definisce metodi)
python tools/architettura/mappa-cartelle.py --verifica    # se la PR aggiunge o sposta file in Source/: al massimo
                                                          # 15 file C++ per cartella (#4061)
python tools/commenti/righe-di-storia.py                  # se la PR aggiunge commenti al C++ di produzione
                                                          # (Source/ o un plugin): exit 1 = una riga di
                                                          # storia nuova (§15, D-641 (3)); exit 2 = errore
python tools/commenti/codice-identico.py                  # se la PR pulisce commenti (#4216): exit 1 = il
                                                          # codice senza commenti non e' identico, o un file
                                                          # di produzione aggiunto o tolto; exit 2 = errore
python tools/bot-competence/check.py --check              # lo schema, i suoi `consumers`, il roster,
                                                          # Scenarios/, o QUALUNQUE rinomina di un nome
                                                          # Automation citato: e' una lettura offline,
                                                          # nel dubbio si lancia
python tools/hud-assets/color_metrics.py                  # se la PR tocca UI/HUD/RTHUD.cpp, le tabelle di
                                                          # colore di tools/hud-assets/, o un token di
                                                          # progettazione-hud.md §32 o di
                                                          # 02-color-system.md §2. Il referto LEGGE due
                                                          # righe di RTHUD.cpp per forma (#3626) e le
                                                          # tabelle dei due documenti (#3627).
                                                          # Exit 1 = un criterio violato, o una tabella
                                                          # del generatore diversa dal suo documento;
                                                          # exit 2 = una delle tre fonti non si legge piu'

cd tools/radar
node --test

cd ../asset-provenance
node --test

cd ../mcp
node --test
```

Ogni tool dichiara nel docstring **cosa non copre**.

✅ **Le prove che questi gate sanno fallire** — obbligatorie da [D-188](docs/decisions/RT_PDR_00_Decision_Log.md),
perche' un gate **nasce verde** e senza una mutazione il suo verde non distingue «ho guardato» da
«non ho guardato»:

```powershell
python tools/architettura/misure-strutturali.py --autotest   # coi numeri veri dell'audit di agosto;
                                                             # quanti casi lo dice il comando
python tools/architettura/mappa-cartelle.py --autotest       # alberi sintetici: verdi e mutazioni che
                                                             # devono uscire 1 (D-606)
python tools/commenti/righe-di-storia.py --autotest          # un repository sintetico: le forme, i test
                                                             # esclusi, le righe gia' nella base, il comando
python tools/commenti/codice-identico.py --autotest          # commenti riscritti e tolti passano; un valore,
                                                             # una stringa, una riga o un file in piu' no
python tools/bot-competence/check.py --autotest              # le funzioni pure. Quanti casi lo dice lui
python -m unittest discover -s tools/hud-assets -p "*_test.py"   # la lettura di RTHUD.cpp: la forma attuale
                                                             # si legge, quella vecchia e una inventata no.
                                                             # ⚠️ La classe `IlSorgenteVeroSiLegge` legge
                                                             # l'albero VERO: cade anche quando cambia
                                                             # RTHUD.cpp, non solo quando cambia il gate
```

⚠️ Si lanciano quando si **tocca il gate**, non a ogni PR: provano la decisione del gate, non l'albero.
Gli altri controlli di `tools/radar/` hanno la stessa prova nel gemello `.test.ts`, che gira con
`node --test`, che sta qui sopra.


⛔ `tools/mcp/check.ts` confronta l'endpoint che `.mcp.json` **dichiara** con la porta che i settings
**configurano**, e nient'altro. Un verde significa **«i due file concordano»**, mai «il ponte risponde»:
che il server sia vivo lo dice `Invoke-WebRequest http://127.0.0.1:<porta>/mcp` — `405` su GET e' un
endpoint sano che rifiuta GET — e la diagnosi completa di un ponte muto sta in
[`brief-mcp-developer-bridge.md`](docs/technical/tooling/brief-mcp-developer-bridge.md) §9.2.
⚠️ Ed e' rosso **solo dove `bAutoStartServer` e' acceso**: il bridge e' uno per macchina, e su un
checkout che non lo ospita una porta diversa non verra' mai aperta.

⛔ `tools/asset-provenance/check.ts` verifica che ogni asset abbia una **riga** nel registro di
provenienza ([`docs/technical/asset-licenze.md`](docs/technical/asset-licenze.md)), non che la licenza
sia rispettata. Un verde significa **«registrato»**, mai «consentito»: nessun controllo automatico puo'
leggere un EULA. Guarda due popolazioni — cio' che e' versionato sotto `Content/` e `tools/`, e cio' che
i package versionati **referenziano** senza che il repository lo contenga — perche' la prima da sola
sarebbe cieca sui ~15,8 GB di pack che stanno fuori dal repository per scelta.

⛔ `tools/mutation/costanti-combattimento.py` **non e' fra i controlli noti**, e di proposito. Modifica un sorgente e occupa il motore per **un build completo piu' una suite intera per ogni costante**, piu' una baseline: con le 11 di `RTCombatLibrary.h` sono **ore**, e le direzioni di mutazione da misurare sono **due** (`+3` e `-3` danno risposte diverse — vedi il docstring). Mentre gira, ogni altra misura in parallelo e' NON VALIDA. Si lancia per rispondere alla domanda che `#2118` ha posto — *quali costanti si possono cambiare senza che niente diventi rosso* — non a ogni PR.

⚠️ E se non stampa `AUDIT COMPLETO`, **ricostruire prima di qualunque altra misura**: un'interruzione lascia mutato anche il binario, che è la metà che il confronto su `HEAD` e albero non vede.

⚠️ `scenario-notes.ts` confronta i numeri citati nella **prosa** di uno scenario con ciò che il file
stesso asserisce — è la deriva che `#1904` ha misurato propagarsi nei documenti a valle, e che `#2049`
ha ripulito. **Ordina, non decide**: ogni riga segnalata va letta, e un verde non è una prova di
assenza. Le tre cose che non vede sono nel suo docstring.

Un verde dimostra soltanto ciò che quel tool misura.

### Editor / PIE tramite MCP

Quando il comportamento modificato è osservabile o verificabile in Unreal Editor e l'ambiente lo consente, usare l'Unreal/Epic MCP per eseguire la verifica più piccola e pertinente.

Usi tipici:

- avvio del progetto/editor quando necessario;
- apertura e ispezione di mappe e asset;
- creazione/modifica di asset supportati dal MCP;
- verifica Blueprint/editor-facing;
- PIE e scenari quando aggiungono evidenza rispetto ai soli Automation Test;
- raccolta di log/evidenze;
- chiusura dell'Editor al termine.

PIE non sostituisce build, Automation Test o Scenario Harness quando questi sono richiesti.

Se PIE/MCP non può essere eseguito per limiti dell'ambiente o per ownership concorrente, riportare `NOT RUN` con il motivo invece di simulare il risultato.

> 🔴 **`write_graph_dsl` NON è il gemello di `read_graph_dsl`: il giro non torna, e la differenza si paga
> in silenzio.** Misurato il 2026-09-09 su `WBP_RT_TeamRoster`.
>
> `read_graph_dsl` serializza i **pin dinamici** — quelli che un nodo guadagna dopo che una sua input è
> stata assegnata, come il `Card` che `CreateWidget` espone quando `Class` punta a un widget con variabili
> *expose on spawn*. `write_graph_dsl` quegli stessi pin li **rifiuta**:
>
> ```
> UserInterface|CreateWidget received 3 positional arg(s) but has 2 data input pin(s).
>   Available: ['Class', 'OwningPlayer']
> ```
>
> e la forma a keyword non aiuta: `Unknown input pin "Card"`.
>
> ⛔ **Quindi non si rilegge un grafo e lo si riscrive per "aggiungere un ramo".** Il risultato compila,
> nessuno strumento protesta, e i pin dinamici che c'erano prima **spariscono** — nel caso misurato,
> ogni carta del roster sarebbe nata vuota, con un rosso che nessun test esistente produce.
>
> **Come si fa invece**: scrivere col DSL la struttura **senza** quei pin, poi ricablarli con
> `connect_pins`, e **verificare uno per uno** con `get_node_infos` che l'origine sia quella giusta —
> `find_nodes` restituisce i nodi in ordine di creazione, non di semantica, e due `CreateWidget` scambiati
> danno carte con i dati dell'altra squadra senza che nulla fallisca.
>
> ⚠️ Vale per **ogni** nodo con pin dipendenti da una classe: `CreateWidget`, `SpawnActor`, i cast, le
> chiamate a funzioni con parametri wildcard. Prima di riscrivere un grafo, chiediti se qualche pin di
> quel grafo esiste solo perché un'altra input è già assegnata.

Per ogni uso Editor/MCP:

1. verificare se l'Editor serve davvero;
2. verificare ownership/processi concorrenti;
3. avviare o connettersi tramite tooling supportato;
4. eseguire il test/asset operation più piccolo utile;
5. salvare solo le modifiche intenzionali;
6. fermare PIE/scenari;
7. chiudere l'Editor avviato dal workflow;
8. confermare che il processo sia terminato.

### Authoring e acceptance

Non sono la stessa apertura, e la seconda non vale dentro la prima.

**Authoring**: creare o modificare `.uasset`, `.umap`, Data Asset, Blueprint, montage, posa in mappa. Può
precedere l'implementazione — un asset è spesso un prerequisito, non una verifica.

**Acceptance**: giudicare la feature sul risultato consolidato.

Se la sessione ha scritto asset binari, il giudizio non vale nel processo che li ha scritti:

**salva → chiudi l'Editor → *(build/suite se il write-set tocca `Source/`)* → riapri → giudica**

Il build sta nella catena solo quando il work item ha toccato codice: per un write-set di soli asset non
cambia ciò che si sta giudicando, e costa un'ora.

La riapertura è parte dell'oracolo quando si verifica persistenza, serializzazione, riferimenti, startup
map, layout, errori di load, inizializzazione da zero, asset registry o cook. Fuori da questi casi non
serve, e chiedere un restart che nessuna di queste domande richiede costa un'apertura per niente.

Una nuova apertura si giustifica solo se cambia una **precondizione**: asset da salvare, restart pulito
richiesto, processo o configurazione incompatibili. Cambiare mappa, fermare e riavviare PIE, o eseguire un
altro scenario **non** lo sono: si fanno nella stessa apertura. Quali sedute condividano un allestimento è
già dichiarato in `docs/roadmap/editor-sessions.yaml`, campo `shares_setup_with`.

Il verdetto va scritto dove il suo owner lo cerca:

- una voce `PIE-*` in `docs/technical/test-manuali-pie.md`, quando il comportamento è **in gioco**;
- la **issue owner**, quando la verifica sta nell'editor prima del Play;
- un **artifact** versionato, quando la seduta produce un file.

L'assenza in uno dei tre non è un buco se un altro porta il verdetto. Se non lo porta nessuno: `NOT RUN`
con il motivo.

⛔ La scelta non è libera: se la verifica **ha** una voce `PIE-*`, il verdetto va nel registro, che ne
resta l'owner — una issue non lo sostituisce.

### `issue-refs.ts` — l'unico che guarda fuori dal repository

Confronta i percorsi e i comandi citati dalle **issue aperte** con l'albero: chiude il difetto che
`doc-links.ts` dichiara di non coprire, cioè i riferimenti scritti in prosa dove nessun link li rende
verificabili.

Tre cose da sapere prima di usarlo:

- **Segnala il cancellato, non l'assente.** Un percorso mai esistito è un deliverable e non è un
  difetto; uno rimosso è un riferimento morto. La distinzione toglie ~114 falsi positivi.
- **Serve la storia completa.** Su un clone shallow dichiara `NOT RUN` invece di un verde: senza
  `git log --diff-filter=D` nessun percorso risulta rimosso.
- **Senza rete dichiara `NOT RUN` ed esce 0.** Non blocca chi lavora offline e non finge un verde.

Una issue il cui *oggetto* è la rimozione si esenta dal proprio corpo, **col motivo obbligatorio**:

```html
<!-- issue-refs: ignora — perché questa issue cita di proposito percorsi rimossi -->
```

Il gate stampa le esenzioni a ogni esecuzione.

⚠️ **Si lancia a mano, come gli altri radar** — vedi §9: *«non introdurre CI senza una decisione
esplicita»*. Il difetto che chiude però non nasce da un commit, **nasce dal tempo che passa** fra la
rimozione di un percorso e la issue che nessuno riapre.

Fino al 2026-09-08 lo eseguiva `rt-suite.ps1` come promemoria dopo un verdetto `VALIDA`. Rimosso lo
script, si lancia a mano come gli altri radar:

🔴 **Non concorre al verdetto della suite, ed è una scelta, non una svista.** Legge GitHub, che cambia
mentre la suite gira: in una run da quaranta minuti può passare all'avvio e fallire alla fine. Farlo
entrare nelle invarianti di §9 renderebbe `NON VALIDA` una misura sana per una issue che ha modificato
qualcun altro — cioè il difetto che l'invariante esiste per impedire. Stampa, e l'esito resta quello
dei test.

Gli output generati dei radar non si editano a mano.

## 10. Definition of Done

Quando applicabile:

- Game compila.
- Editor compila.
- Test mirati passano.
- Regressione pertinente passa.
- La misura è valida.
- Determinismo preservato.
- Authority preservata.
- Privacy preservata.
- TurnLog/reason code spiegano l'esito.
- Owner documentale aggiornato.
- Nessun secret introdotto.
- Nessun output locale indesiderato.
- PIE verificato quando richiesto.
- Packaged verificato quando richiesto.
- Per modifiche editor-facing/asset-facing, MCP/Editor usato quando disponibile e pertinente.
- Nessun Unreal Editor avviato dal workflow resta aperto a fine task.

## 11. Lavoro parallelo

Il repository viene modificato da più sessioni.

Non assumere stabili:

- `HEAD`;
- `origin/main`;
- working tree;
- DLL;
- issue;
- ID condivisi.

Un worktree separato non elimina il mutex globale Unreal/Live Coding.

Prima del merge rimisura.

> ⚠️ **Dal 2026-09-08 nessuno script fa rispettare ciò che segue.** I ruoli operativi, il lease del motore e i guard di `scripts/` sono stati rimossi ([`D-346`](docs/decisions/RT_PDR_00_Decision_Log.md), [`D-347`](docs/decisions/RT_PDR_00_Decision_Log.md)). I vincoli fisici che li avevano motivati **non sono spariti con loro**: Unreal resta uno per macchina, un worktree resta privo dei file gitignorati, due sessioni nella stessa directory restano sullo stesso `HEAD`. Quello che prima veniva rifiutato ora riesce — e produce il danno che il rifiuto evitava.

> 🧹 **Pulizia locale, una volta per macchina.** L'installer scriveva in `.vscode/` — che è gitignorato, quindi nessun commit lo tocca — task e marker del sistema rimosso: `tasks.json` invoca `rt-terminal.ps1`, `rt-workspace.ps1` e `rt-lease.ps1`, e accanto restano `rt-engine-mode.txt` e `rt-workspace-id.txt`. Gli script non esistono più: ogni task «RT: …» fallisce con un file-not-found, e i due marker non li legge nessuno. Vanno rimossi a mano nei checkout dove l'installer era passato — l'installer che li generava è stato rimosso con il resto e non li ripulisce.

### Cosa isola una directory, e cosa no

| Configurazione | Isola | Non isola |
|---|---|---|
| Più sessioni nella **stessa directory** | niente | working tree, index e `HEAD` sono condivisi: il parallelismo è apparente |
| Sessioni in **directory separate** | working tree, index, `HEAD` | Unreal, Live Coding, DDC, CPU e disco: le risorse di macchina restano una sola |

Da cui due conseguenze:

- nella stessa directory `git add -A`, `git commit -am`, `reset`, `restore`, `clean`, `switch` e `pull --rebase` ingoiano il lavoro di chi condivide l'albero;
- in directory separate due misure Unreal non diventano parallele: diventano una coda, e se partono insieme si invalidano a vicenda.

`git status` non risponde alla domanda «questo file è mio».

### Il motore è una risorsa di macchina

Unreal è **uno** e lo condividono tutti i checkout. Da cui:

- un Editor aperto e una suite sullo **stesso** clone non convivono;
- prima di occupare il motore — Editor, PIE, build, commandlet, suite — **accertati di cosa stia già girando**. Il lease che lo diceva prima non c'è più ([`D-347`](docs/decisions/RT_PDR_00_Decision_Log.md)).

> ⌫ **Fino al 2026-09-09 questa lista diceva anche** *«una build lanciata sotto la suite di un altro checkout rende `NON VALIDA` quella misura, riscrivendo il binario che l'invariante osserva»*. **La premessa è falsa**, e la correzione vale perché applicata alla lettera bloccava lavoro che poteva procedere: `Binaries/` è **per clone**, quindi una build non riscrive il binario che un'altra suite ha caricato. La misura completa — cosa si calpesta e cosa no, con i comandi per verificarlo — è in **§9**. ⚠️ Ciò che resta vero è il **resto** della frase in altri casi: stesso clone, Editor che tiene il DLL, qualunque cosa tocchi l'Engine, e ogni misura di **performance**.

### Prendere il motore, senza un lease

`D-347` ha spostato la disciplina dagli script a chi lavora, e non l'ha sostituita con niente. Questo è il niente, reso esplicito — nessuno script, nessun file di lock, nessun processo da ricordare di spegnere.

**1 · Allocazione: una sessione, un clone.** È la sola forma di parallelismo che regge alla misura di §9: due sessioni in due cloni compilano senza calpestarsi, perché i moduli sono per clone e l'Engine è una *installed build*. Due sessioni nello **stesso** clone non sono parallele, sono in coda — e sul working tree non sono nemmeno in coda, sono sovrapposte.

**2 · Prima di prendere: leggi chi c'è, e da dove.**

```powershell
Get-CimInstance Win32_Process -Filter "Name LIKE 'UnrealEditor%'" |
    Select ProcessId, ParentProcessId, Name, CommandLine
```

⛔ **Un conteggio di processi non serve a niente.** La `CommandLine` porta il `.uproject`, quindi **quale clone**; `UnrealEditor.exe` contro `UnrealEditor-Cmd.exe` dice se è un Editor interattivo o una run headless; e `-abslog` dice **quale sessione**. Sono le tre cose che decidono se aspettare.

⌫ **`LiveCodingConsole` era nel filtro fino a [`D-469`](docs/decisions/RT_PDR_00_Decision_Log.md), e non c'è più.** Si credeva che tenesse lo stesso lock di compilazione e sopravvivesse all'Editor che l'aveva aperta ([#2392](https://github.com/DegrassiAaron/refactor-tactics-main/issues/2392)). Misurato il 2026-10-07: il lock che UBT interroga è un mutex che ogni `UnrealEditor.exe` crea nel proprio processo, e una console col padre morto non impedisce a nessuna build di passare; muore da sola con l'ultimo processo del suo gruppo. Una build rifiutata con *«Unable to build while Live Coding is active»* ha dietro un `UnrealEditor.exe`, vivo o zombie (§*Build Editor*), ed è quello che il filtro qui sopra trova. `misura.build()` lo nomina quando il rifiuto arriva.

**3 · Quando prendi, rendi il tuo processo leggibile.** Ogni run headless passa `-abslog` dentro la propria directory di scratchpad di sessione:

```
-abslog=<scratchpad della sessione>/<nome-parlante>.log
```

🔑 **È l'unica «dichiarazione di possesso» che sopravvive senza script: il processo stesso.** Non va creato, non va ripulito, non può restare stantio dopo un crash — se il processo non c'è, la dichiarazione non c'è. Un file di lock avrebbe tutti e tre i difetti.

**4 · Quando aspettare, e quando no.**

| Cosa gira | Tu vuoi | |
|---|---|---|
| build o suite in un **altro** clone | build o suite | **non aspettare** — §9 |
| misura di **performance** in qualunque clone | qualsiasi cosa sul motore | **aspetta**: la contesa di CPU falsa i tempi |
| qualsiasi cosa nel **tuo** clone | qualsiasi cosa | **aspetta**: stesso `Binaries/` |
| Editor interattivo in **qualunque** clone | build | **aspetta**: Live Coding è chiavato sul percorso dell'**eseguibile** di target, non sul `.uproject` — vedi §*Build Editor*. ⚠️ Diceva *«sul **tuo** clone — tiene il DLL»* fino al 2026-09-16: sbagliava **sede** e **meccanismo**, e contraddiceva §*Build Editor* nello stesso documento |
| `LiveCodingConsole`, col padre vivo o orfana | build in qualunque clone | **non decide niente**, e non si termina ([`D-469`](docs/decisions/RT_PDR_00_Decision_Log.md)): non tiene il lock. Se la build è rifiutata, il detentore è un `UnrealEditor.exe` — vivo, ed è la riga dell'Editor interattivo; zombie, ed è §*Build Editor*. ⌫ *Fino al 2026-10-07 qui c'erano due righe*: col padre vivo «aspetta», orfana «si termina» ([`D-400`](docs/decisions/RT_PDR_00_Decision_Log.md)). Entrambe poggiavano sulla stessa premessa falsa |
| qualsiasi cosa | build di un target **Engine** | **aspetta**, e avvisa: decade l'argomento di §9 |

**5 · Se non puoi aspettare, non misurare comunque.** Si dichiara `NOT RUN` con il motivo — *«motore occupato da `<clone>`»* — invece di produrre un verde in finestra sporca. Un `NOT RUN` onesto costa un giro; una misura invalida costa la fiducia in tutte le altre.

### Authoring asset: appartiene al clone principale

Una chiamata che crea, modifica, rinomina, sposta, cancella, importa o salva un asset Unreal via MCP appartiene al **clone principale**, quello che ospita il bridge.

La ragione è tecnica e silenziosa: un worktree non ha i file **gitignorati**, quindi i riferimenti duri di un asset vi leggono `None`, e salvarlo li **azzera** — senza errore, e ce ne si accorge dopo. Il bridge MCP è inoltre uno solo: usarlo da un altro checkout muta gli asset del principale mentre si legge il `git status` del proprio.

Preparazione, ispezione e query read-only non hanno questo vincolo.

### Coordinamento

Le sessioni si coordinano su **artefatti**, non su copie locali né sul contesto di una conversazione:

- il **branch** e il **parent branch** reali;
- gli **SHA**: il commit ereditato in ingresso e quello prodotto in uscita;
- gli **handoff persistiti** su file.

Un handoff che vive solo in chat non esiste per chi viene dopo, e un'evidenza descritta a parole non è riverificabile.

### Chi ripara non firma

Non è una regola di ruolo — i ruoli non esistono più — ma di indipendenza della misura:

- chi ha scritto una correzione non ne emette da solo il verdetto sui sistemi che quella correzione tocca;
- un difetto trovato durante una verifica torna a chi possiede il codice, con la sua evidenza, e si rimisura su un commit successivo.

Vale anche quando la stessa persona fa entrambe le cose: ciò che cambia non è chi digita, è che la misura avvenga **dopo** e su un artefatto dichiarato.

## 12. Git

Branch focalizzati:

- `feat/`
- `fix/`
- `refactor/`
- `docs/`
- `test/`

Usare Conventional Commits.

Controllare sempre:

```bash
git status
git diff
```

prima del commit.

Non confondere:

**file modificato**

con

**file verificato**.

### Chiudere una issue

`fix(605)` **non chiude** la issue 605.

GitHub lo legge come uno **scope Conventional Commits**, non come un riferimento. La forma che chiude e' una
parola chiave seguita da `#N`:

```
Closes #605
```

Le parole riconosciute sono `close`/`closes`/`closed`, `fix`/`fixes`/`fixed`,
`resolve`/`resolves`/`resolved`. `fix(605)` non e' nessuna di queste: manca il `#`, e la parentesi ne fa
uno scope.

#### 🔴 **`Chiude #N` NON chiude, e questa lingua e' la nostra**

Le parole qui sopra sono **inglesi e basta**. Un corpo che dice `Chiude #871.` porta un riferimento
perfettamente leggibile per un umano e **nessuna parola chiave** per GitHub: la issue resta aperta, e il
merge non lo segnala.

⚠️ **E' la forma di casa, non un caso isolato.** Misurato il 2026-09-21 sulle **60** PR mergiate piu'
recenti: **25** portano `Chiude #N` e nessuna parola chiave inglese.

```bash
gh pr list --state merged --limit 60 --json number,body   | python -c "import sys,json,re; d=json.load(sys.stdin); print(sum(1 for p in d if re.search(r'(?i)chiude\s*\**\s*\[?#\d+', p.get('body') or '') and not re.search(r'(?i)(clos(e|es|ed)|fix(es|ed)?|resolv(e|es|ed))\s+#\d+', p.get('body') or '')))"
```

Quelle issue **si chiudono a mano**, dall'autore, pochi secondi dopo il merge — nella `timeline` si
riconoscono da `commit_id: null`. Finche' qualcuno lo fa, funziona; **quando salta, non se ne accorge
nessuno**: e' esattamente cio' che e' successo a
[#871](https://github.com/DegrassiAaron/refactor-tactics-main/issues/871), rimasta aperta **37 giorni** con
il lavoro finito su `main`, il commit che diceva `Chiude #871.` e la PR [#930](https://github.com/DegrassiAaron/refactor-tactics-main/pull/930)
che lo ripeteva in grassetto.

∴ **si scrive la riga inglese, in aggiunta al testo italiano**, e si mette in cima:

```
Closes #871
```

⛔ **Questa riga esiste perche' la sua assenza ha prodotto una diagnosi sbagliata, non solo una issue
aperta.** Chi ha chiuso #871 il 2026-09-21 ha attribuito il difetto alla regola qui sopra — *«il commit
diceva `fix(editor)` invece di `fixes #871`»* — e l'ha pubblicato in un commit e in un corpo di PR prima che
una review lo verificasse. La causa vera era un'altra, e la regola citata **non copriva questo caso**: `fix(605)`
e' uno scope **numerico** scambiato per un riferimento *in assenza di altri riferimenti*; qui il riferimento
c'era, ed era in italiano.

➕ **Era gia' stato trovato, e mai recepito**: `docs/research/handoff/spec-panel-td-handoff-2026-08-30.md`
lo raccomanda come `m-05` dal 2026-08-30 — *«Aggiungere a §15: il corpo della PR contiene una riga `Closes #N`
in inglese, in aggiunta al testo italiano»*. Fra quella raccomandazione e questa riga sono passate tre
settimane, ed e' la ragione per cui un rilievo di panel che nessuno applica vale quanto non averlo scritto.

**Dove va**: nel **corpo della PR**, in cima. Non nel messaggio di commit.

Il corpo della PR e' il canale che GitHub processa al merge, ed e' l'unico che un agente controlla davvero:
`gh pr create --body-file` scrive li'.

⛔ **`.github/pull_request_template.md` non basta.** Il template si applica solo alle PR aperte
dall'interfaccia web: `gh pr create` con `--body` o `--body-file` lo **sostituisce**, e non avvisa. Chi apre
PR da riga di comando — cioe' ogni agente — deve scrivere la riga a mano.

⚠️ **Se la base della PR non e' il branch di default, `Closes` non chiude niente al merge.** La issue si
chiudera' solo quando quel branch arrivera' su `main`. Una PR verso un branch padre intermedio chiude la
propria issue **a mano**, oppure lo dichiara.

**Perche' questa sezione esiste.** Misurato il 2026-09-02: **57** issue aperte avevano almeno un commit
`fix()`/`feat()` mergiato su `main`, e nessuna si era chiusa da sola. Fra queste, `#1473`, `#605`, `#75` e
`#61` avevano il lavoro **finito**: la loro correzione era su `main` da giorni o settimane, e restavano
aperte perche' il messaggio diceva `fix(1473)` invece di `fixes #1473`.

⚠️ **Non e' un difetto di disciplina, ed e' per questo che vale una regola scritta**: `fix(605)` *sembra* un
riferimento. Il triage completo e' nel commento di chiusura di
[`#1473`](https://github.com/DegrassiAaron/refactor-tactics-main/issues/1473).

### ID condivisi

`D-nnn`, Epic `Enn` e altri contatori non si assegnano dalla memoria.

Prima di assegnare o mergiare:

1. `git fetch --prune origin`
2. controlla `main`;
3. controlla ref remoti;
4. controlla PR;
5. controlla issue;
6. riverifica immediatamente prima del merge.

Un branch remoto può rivendicare un ID anche senza PR aperta.

In caso di collisione correggi i riferimenti puntuali.

Non fare search/replace globale.

## 13. Lingua

Documentazione e comunicazione:

**italiano**.

Codice, identificatori e API:

**inglese**.

Tutoring C++/UE su richiesta, non come default.

## 14. Numeri nei documenti che produci

La nota in testa a questo file dice di non copiare qui i dati volatili. **Vale identica per ciò che
scrivi**: referto, corpo di issue, commento, corpo di PR, riga di roadmap.

**Un totale che cambia da solo non si scrive.** Quante issue di una famiglia sono aperte, quanti asset
stanno in una cartella, quante milestone esistono, quanti file ha una directory.

Non c'è un gate che rimisuri un numero in prosa. Nessuno lo vede invecchiare, e chi legge lo tratta come
corrente perché sta accanto a fatti che lo sono. Il caso di riferimento è
[`docs/roadmap/plans/README.md`](docs/roadmap/plans/README.md): la sua tabella di conteggi è ferma a una
vecchia misura mentre la cartella è cresciuta di un ordine di grandezza — il generatore è uscito con
`D-181`/`D-182`, e da allora la deriva non la segnala nessuno.

Tre forme, in ordine di preferenza:

1. **Il nome invece del numero.** Se segue un'enumerazione, il numerale è ridondante *e* fragile:
   «tutti i `CP 47.x` (#954 … #959, #1015)» batte «tutti e sette i checkpoint». I nomi non scadono.
2. **`xx` / `yy`, col modo di contarli accanto**, quando il conteggio *è* l'informazione:
   «(`xx` aperte — si contano con `gh api repos/.../milestones`)». ⚠️ Dichiara la convenzione una volta in
   testa al documento, o `xx` si legge come un dato mancante.
3. **Lascia il numero** quando non cambia da solo — e sono tre casi soli:
   - gli **esiti del passaggio che stai scrivendo** (`epic create: 0`);
   - i **conteggi storici citati da una decisione** (`D-242` centralizzò *quattro* filtri di privacy);
   - gli **zero misurati che *sono* il difetto**: `grep -ci eventlog → 0` è un fatto, non un totale.

⛔ **Non è licenza di essere vaghi.** Un fatto misurato resta misurato, con file, riga e comando. Cade il
*totale*, non l'evidenza — e un difetto espresso come conteggio (*«un solo lettore non-test»*) è evidenza.

⚠️ **Se la correzione arriva dopo la pubblicazione, vale su tutti gli artefatti dello stesso giro**: corpi
delle issue, **titolo** se contiene un conteggio, corpo della PR, e i commenti già postati
(`gh api -X PATCH repos/.../issues/comments/<id> -F body=@file`). Lasciarne uno rende la convenzione una
preferenza invece che una regola.

ℹ️ Il precedente meccanico esiste già per un caso: `scenario-notes.ts` confronta i numeri citati nella
**prosa** di uno scenario con ciò che il file dichiara. Per la prosa di documenti e issue quel gate non
c'è — ed è la ragione per cui questa sezione è una regola invece di un controllo.

## 15. Codice che scrivi

Due regole di [`D-641`](docs/decisions/RT_PDR_00_Decision_Log.md), scelte dall'autore il 2026-12-26. Il testo
che l'autore ha scelto è citato alla lettera; ciò che lo completa è una **lettura dell'assistente**, e lo dice.
Domande e risposte sono nel [referto](docs/roadmap/plans/rilievi-di-codice-piano-2026-12-26.md), Appendice A.

### La gameplay nuova va in funzioni libere fuori da `ARTTurnManager`

La regola scelta: *«la gameplay nuova va in funzioni libere fuori dalla classe»*.

- `python tools/architettura/misure-strutturali.py --check` resta un **avviso** (§9): se esce 1, la PR incolla il
  delta e dice perché. Non c'è un tetto fisso.
- Una passata **esistente** del Blast esce dalla classe *«solo quando una issue tocca già quella passata, una alla
  volta, con golden e TurnLog identici»*. La continuazione del Move non è decisa.
- Lettura dell'assistente: la funzione va dove §8 la manda, cioè in una libreria del dominio che esiste già (per
  esempio `URTCombatLibrary`, le cui funzioni statiche contano come libere), e in una cartella nuova solo se non
  c'è; `ARTTurnManager` guadagna al massimo la chiamata.

### Un commento dice l'invariante, non la cronaca

La regola scelta: *«Un commento dice l'invariante, il perché e il rimando alla decisione; la storia va in commit,
PR e Decision Log. Un controllo blocca le nuove righe di storia; […]»*, più una pulizia di massa del codice di oggi.
La parte omessa, «il vecchio si pulisce solo quando si tocca quella funzione», è quella che la pulizia sostituisce.

- Il controllo è `python tools/commenti/righe-di-storia.py` ([#4215](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4215)), nell'elenco di §9. Legge le
  righe di commento che la PR aggiunge al codice di produzione, ed esce 1 su una riga di storia. Una riga il cui
  commento è identico a quello di una riga di produzione della base, anche in un altro file, non conta: i limiti di
  questo confronto sono nel docstring del controllo.
- La pulizia è stata [#4216](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4216), finita il 2026-12-27: una PR per cartella, col meccanismo che l'autore ha
  confermato in quella issue il 2026-12-27, e con la storia senza glifo compresa. Ogni PR prova che il codice è
  identico tolti i commenti, `python tools/commenti/codice-identico.py`, e porta a zero le forme della cartella,
  `python tools/commenti/righe-di-storia.py --inventario <cartella>`. La storia senza glifo nessun comando la misura:
  la PR dice che cosa ha letto. Con la pulizia finita, la domanda di [`D-641`](docs/decisions/RT_PDR_00_Decision_Log.md)
  (7b) — se una PR pulisca la storia nelle funzioni che tocca — cade col suo termine, «fino a #4216» (lettura
  dell'assistente). Le forme che l'inventario conosce non ci sono più; la storia senza glifo che la pulizia non ha
  trovato nessun controllo la ferma, né nuova né vecchia.
- Le forme che il controllo ferma le ha scelte l'autore il 2026-12-27 in #4215, fra due opzioni: *«⏱️, ⌫, e «fino
  a/al/ad/alla» seguito da una issue (#N), una decisione (D-N), una data o un CP. Più righe ferme, nessun falso
  positivo nel mese misurato.»* Lettura dell'assistente: la formattazione fra «fino a» e il riferimento (un backtick,
  una parentesi, un asterisco) non conta, e *«Fino a `#3508`»* vi rientra. Una durata di gioco come *«vale fino al
  lock-in successivo»* non ha un riferimento, e il controllo non la ferma. Le altre forme di storia, come *«Questa
  riga diceva…»* senza glifo o *«fino al merge di [#641]»*, il controllo non le vede, e la regola vale anche per loro.
