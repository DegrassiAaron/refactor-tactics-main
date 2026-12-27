# Rilievi di codice: soluzioni e piano del 2026-12-26

> `REFERTO` · **Decisione**: [`D-641`](../../decisions/RT_PDR_00_Decision_Log.md) · **Issue**: [#4197](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4197), [#4195](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4195), [#1818](https://github.com/DegrassiAaron/refactor-tactics-main/issues/1818), [#4191](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4191)
> Misure su `origin/main` = `042d33549`. Il lavoro è dell'assistente, con agenti di sola lettura: due panel di esperti sulle soluzioni, un verificatore avversario sulla loro sintesi, un panel critico sul piano (Wiegers, Adzic, Crispin, Fowler, Nygard). Ogni affermazione che decide la forma del piano è stata riverificata sul codice. Nessuna build, nessuna suite, nessuna PIE. La copia di lettura è una Claude Doc privata dell'autore; la sede canonica è questo file.

## 1. Che cosa c'era da risolvere

La review del 2026-12-25 ha trovato sei rilievi nel codice. L'autore ha chiesto soluzioni, poi un piano, poi ha
scelto le decisioni che il piano lasciava aperte (Appendice A).

1. **Lo stato canonico vive sugli Actor.** `Health`, `Shield`, `TemporaryShield`, gli stati, il marchio, i cooldown e
   il budget di AP stanno su `ARTUnit`. Le proiezioni senza puntatori hanno ciascuna il proprio codice di costruzione: `FRTHexSimUnit`, `FRTUnitCombatState`, `FRTUnitStateDigest`, `FRTBotUnitFacts`, `FRTScenarioUnit`.
   La fase Blast vive dentro `ARTTurnManager`.
2. **La classe più grande continua a crescere.** `python tools/architettura/misure-strutturali.py --base 90ed0578d`
   dà, dal 2026-11-11 a `042d33549`, righe di codice di tutti i file della classe da 8039 a 8667 e metodi definiti
   da 177 a 183. Il gate `--check` le sorveglia già, ma una PR alla volta, e per disegno «ordina, non decide».
3. **Due sospensioni a metà fase.** Il Brace nel Blast (`Ctx.bSuspended` in `RTTurnManager_Blast.cpp`) e l'Overwatch
   nel Move (`ERTMovementAdvanceResult::Suspended`). Una finestra si apre solo con un delegato legato, un'unità non
   bot e nessuna decisione registrata: `RecordedDecisions.Num()` distingue la partita dalla ri-simulazione.
4. **I commenti.** Quasi una riga non vuota su due, nel codice di produzione, è commento (§6). Molti spiegano il
   determinismo e servono; molti raccontano la storia del codice.
5. **La rete non esiste.** È lavoro di E40 ([#773](https://github.com/DegrassiAaron/refactor-tactics-main/issues/773), v0.5).
6. **Sintomi minori.** `Turn/` include un header di `UI/` (`UI/Feed/RTActivationLine.h`); i membri `*ForTest`
   stanno nell'header dell'autorità; molti test costruiscono Actor per provare una regola.

## 2. Le soluzioni

| Rilievo | Soluzione | Primo passo misurabile |
| --- | --- | --- |
| 1. Stato sugli Actor | `FRTUnitState`, un valore senza puntatori che `ARTUnit` cattura e riapplica. Il digest dell'hash ne diventa una proiezione, con una sola costruzione (`D-084`). Mappa e geometria passano come parametro. | Nasce con la fetta 4 di [#4191](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4191), insieme al suo primo consumatore. `FindInWorld` e `GetHexContext` del TurnManager smettono di leggere il mondo. |
| 2. La classe cresce | Regola «sprout»: la gameplay nuova va in funzioni libere fuori dalla classe (`D-641` (4)); la sede la decide `AGENTS.md` §8, il riuso. Il gate resta un avviso. | La regola in `AGENTS.md` §15 e nel template delle PR; la classe scende con le estrazioni, misurate con `--base`. |
| 3. Sospensioni | Prima #4197 e #4195. Poi una modalità di esecuzione esplicita al posto di `RecordedDecisions.Num()`: il decisore `ReactionDecider` esiste già. Nel Move la richiesta di decisione diventa un valore restituito. | Lo stesso scenario Overwatch in partita e in ri-simulazione dà lo stesso TurnLog; una chiave mancante nella traccia ferma la risoluzione. |
| 4. Commenti | Un commento dice l'invariante, il perché e il rimando alla decisione; la storia va in commit, PR e Decision Log (`D-641` (3)). Poi una pulizia di massa, col meccanismo di #4216 (lettura (5d)). | Nessuna nuova riga di storia nel diff, contata in Python. |
| 5. Rete | Nessuna rete prima di E40. Un test di messaggi autosufficienti estende il percorso di riflessione di `Tests/Core/RTServerOnlyGuardTests.cpp`, sui tipi che il server consegna a un client (passo D, con la premessa corretta). `Health` e `Shield` privati arrivano con E40. | Il test è verde e il suo controllo positivo è rosso. |
| 6. Sintomi minori | `RTActivationLine.h` passa in `Turn/Playback/`: gli header di Turn smettono di includere UI (resta l'include di `UI/HUD/RTHudViewModel.h` in `Turn/Playback/RTPlaybackDirector.cpp`). I membri `*ForTest` muoiono con le estrazioni. | `grep -rn '#include "UI/' Source/RefactorTactics/Turn --include=*.h` non trova righe. |

Da non fare: un'estrazione in blocco; un `URTTurnResolver` come `UObject` (`docs/product/piano-canonico-mvp.md`
ne descrive uno mai esistito: `STALE ROADMAP`); coroutine per la sospensione; proprietà replicate prima di E40.

### Premesse corrette lungo la strada

Gli esperti avevano proposto di **creare** tre cose che esistono già, e le hanno trovate solo i revisori:

- un decisore delle reazioni: è `FRTReactionDeciderSignature ReactionDecider`, in `RTTurnManager.h`;
- un manifest di parità: il corpus golden confronta già un `HashTurnLog` per turno (`Tests/Golden/<id>/turn-NN.rttl`);
- un hash per turno: c'è `FRTReplayManifest::OrderedHashPerTurn`.

Il panel sul piano ha trovato una regola violata: i golden si rigenerano **nello stesso commit** della regola che li
cambia (`Tests/Turn/Log/RTGoldenCorpusTests.cpp`, in testa al file), non in un commit separato.

## 3. Il piano

### Regole per ogni passo

- **Una PR per passo**, da un worktree, verso `main`. La PR riporta `python tools/architettura/misure-strutturali.py --base <merge-base>` e l'esito di `--check`.
- **Un passo di refactor non cambia il gioco**: corpus golden e digest di stato restano identici byte per byte.
- **Un passo che cambia il gioco rigenera il golden nello stesso commit della regola**, con `rt.Test.RegenerateGolden 1`. La PR elenca i `.rttl` cambiati e separa quelli cambiati per altri motivi.
- **Chi scrive il passo non firma il verdetto** su determinismo e replay: una sessione diversa esegue `Replay.Verifier.ResimulationIsDeterministic` e il corpus golden sul merge commit, e riporta lo SHA nella issue.
- **Un cambio di gioco a metà sequenza** obbliga i passi aperti a fare rebase e a rimisurare.
- **Unreal è uno per macchina** (`AGENTS.md` §11).
- **Nelle issue niente conteggi in prosa** (`AGENTS.md` §14).

### Il percorso critico

Ogni passo parte quando il precedente è in `main`.

1. **#4197: il profilo di reazione esce** (rilievo 3). Decisione già presa (`D-639`), cambia il gioco. Si spezza in
   tre PR e solo la prima sta sul percorso critico: **1a** il profilo esce e la finestra del Brace sparisce
   (`Scenarios/Spec/Brace/ProfileChangesResponse.json` esce dall'indice nello stesso commit); **1b** i nomi Guard e
   Hold Ground nella UI; **1c** la Guardia di ciascun eroe. Accettazione di 1a, oltre a quelle di #4197:
   `grep -n bSuspended Source/RefactorTactics/Turn/Resolution/RTBlastContext.h` non trova righe;
   `git grep -l -E 'ReactionProfile|Profile\.(Sidestep|Grounding|Glance)|BraceExecutableResponses' -- Source Scenarios`
   non trova file; `--base` riporta il calo di righe e metodi di `ARTTurnManager`.
2. **#4195: l'Overwatch nelle reazioni del kit.** Decisione già presa (`D-633` (6)). Cambia il gioco e tocca la
   sospensione del Move che il passo 4 riscrive: per questo viene prima del golden esteso.
3. **Golden esteso con il digest di stato** ([#4217](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4217)). Il corpus affianca al `HashTurnLog` di ogni turno un digest dello stato
   delle unità, e allarga la copertura partendo dagli scenari di `Scenario.EveryShippedScenarioRuns`. Ogni
   `UPROPERTY` di `ARTUnit` porta una categoria (canonico, configurazione, piano, presentazione): il digest legge le
   canoniche, una proprietà senza categoria fa rosso. Prima di allargare si misura il tempo della suite: ogni voce
   del corpus costa due esecuzioni. *Non verificato*: che i metadati `meta=` si leggano nel contesto della suite.
   Accettazione: due registrazioni sullo stesso commit danno file identici; un elenco di scenari vuoto fa rosso;
   una `UPROPERTY` di prova senza categoria fa rosso; una mutazione che aggiunge +1 a `Health` in una passata del
   Blast fa rosso il corpus e il messaggio nomina scenario, turno e campo.
4. **Modalità di esecuzione esplicita** ([#4218](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4218), rilievo 3). Un enum con due valori, partita e ri-simulazione, sostituisce
   `RecordedDecisions.Num()` nei punti che restano dopo #4197. In ri-simulazione una chiave mancante nella traccia
   ferma la risoluzione con un errore (oggi cade sul decisore corrente senza dirlo). Ogni test che sospende ha un
   watchdog con un numero di tick scritto. Accettazione: `Overwatch.DecisionIsReplayable` e
   `Replay.Verifier.ResimulationIsDeterministic` verdi; golden e digest identici; la stessa traccia in
   ri-simulazione, senza delegato, non apre finestre e dà lo stesso `HashTurnLog` della partita.
5. **Mappa e geometria come parametro** ([#4219](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4219), rilievo 1). Il TurnManager riceve all'avvio la copia di lavoro della mappa e
   la sua geometria, da `ARTGameMode` e dall'harness. Oggi `GetHexContext` fa `ARTHexMapActor::FindInWorld` con
   valori neutri di ripiego, e la simulazione lo legge. Accettazione:
   `grep -n 'ARTHexMapActor::FindInWorld' Source/RefactorTactics/Turn/RTTurnManager*.cpp` non trova righe; senza mappa
   la risoluzione si ferma con un errore atteso dal test; golden e digest identici.
6. **Misura del costo del what-if.** È il primo passo scritto nel design della fetta 4
   ([`2026-11-27-pianificazione-aree-ed-effetto-design.md`](../../superpowers/specs/2026-11-27-pianificazione-aree-ed-effetto-design.md),
   §5.4): un giro di what-if di un turno in mondo isolato (opzione A, `URTScenarioRunner`). Sceglie fra l'opzione A
   e la B.
7. **`FRTUnitState`, solo con l'opzione A** (rilievo 1). Un valore senza puntatori in `Turn/State/`, con
   `ARTUnit::CaptureState()` e `ApplyState()`. `BuildUnitDigests` diventa «cattura, poi proietta» e resta l'unica
   costruzione del digest. Accettazione: cattura, applicazione su un attore nuovo e seconda cattura danno lo stesso
   valore su ogni scenario del corpus; golden, digest e `StateHash` identici.
8. **Il mondo del what-if.** Si compone dallo stato filtrato per la vista della squadra e da `PlanningMapFor`: i
   nemici sono fermi, senza azioni né reazioni (design, §5.4; `D-635` (5)), e nessuna finestra si apre. Accettazione:
   `StateHash`, golden, TurnLog e replay della partita identici prima e dopo un giro di what-if (design, §5.4).
9. **Le passate del Blast come funzioni su dati** (rilievi 1, 2, 3), con `D-641` (1): una passata per issue reale,
   solo quando quella issue la tocca già. Le chiavi passano da `ARTUnit*` a indice. La continuazione del Move, che
   diventerebbe un valore restituito, non è coperta da `D-641` (1): si chiede all'autore quando una issue la tocca. Accettazione di ogni estrazione: golden e digest identici; un test senza mondo
   pinna la regola estratta; `--base` mostra il calo; nessuna dipendenza nuova verso `ARTGameMode` o UI.

### Passi indipendenti

- **A. Regola «sprout»** (rilievo 2, `D-641` (4)): `AGENTS.md` §15 e il template delle PR, in questa stessa PR.
- **B. Commenti** (rilievo 4, `D-641` (3)), tre pezzi: la regola (`AGENTS.md` §15, in questa PR); un controllo
  ([#4215](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4215)) Python sulle righe aggiunte del diff, che cerca `⏱️` e `[Ff]ino al (#\d+|\d{4}-\d{2}-\d{2})` (una riga di storia
  aggiunta fa uscire 1, «vale fino al lock-in successivo» in `Unit/RTUnit.h` fa uscire 0); la pulizia di massa ([#4216](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4216)),
  col meccanismo proposto in `D-641` (5d), confermato dall'autore in #4216 il 2026-12-27.
  ✅ **Il controllo è fatto**: `python tools/commenti/righe-di-storia.py`, con lo schema che l'autore ha scelto il
  2026-12-27 in #4215, più largo di questo: aggiunge `⌫` e «fino a» seguito da una issue, una decisione, una data o un
  `CP`. Che la formattazione in mezzo (backtick, parentesi, asterisco) non conti è una lettura, dichiarata in
  `AGENTS.md` §15. ✅ **La pulizia è fatta**, una PR per cartella da #4226 a #4246: l'inventario risponde 0 su `Source` e su `Plugins`, e la quota di §6 è scesa dal 48,5% al 47,8%. Ogni PR prova il
  codice identico con `python tools/commenti/codice-identico.py`; ciò che resta si misura con
  `python tools/commenti/righe-di-storia.py --inventario`.
- **C. Turn senza include di UI** ([#4213](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4213), rilievo 6). `FRTActivationLine` è una struct C++ semplice: l'header passa da
  `UI/Feed/` a `Turn/Playback/`. L'inoltro `GetActivationLines` resta. Accettazione: il `grep` della tabella non
  trova righe; `python tools/architettura/mappa-cartelle.py --verifica` non peggiora; la build compila.
  ✅ **Fatto** con [#4222](https://github.com/DegrassiAaron/refactor-tactics-main/pull/4222) (merge `25e4f967d`). Resta l'include di `UI/HUD/RTHudViewModel.h` in
  `Turn/Playback/RTPlaybackDirector.cpp`, che il criterio sugli header non vede.
- **D. Messaggi autosufficienti** ([#4214](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4214), rilievo 5). Nei tipi che il server consegna a un client nessuna
  proprietà è un puntatore a oggetto: l'elenco porta `FRTReactionWindowView` e `FRTReactionWindowOptionView`.
  `FRTUnitPlan` è il controllo positivo, perché le sue `Entries` sono `FRTPlanEntry`, che porta
  `TObjectPtr<ARTUnit> AttackTarget`. Accettazione: verde; il controllo positivo fa rosso se il cammino non lo
  trova; un elenco vuoto fa rosso. ✅ **Fatto** con [#4223](https://github.com/DegrassiAaron/refactor-tactics-main/pull/4223) (merge `7f816c55b`).
  - ⚠️ **Premessa corretta dalla misura.** Questo passo diceva *«L'elenco parte da `FRTLockedPlan`; `FRTUnitPlan`
    è escluso per nome»*. Le due cose si contraddicono: `FRTLockedPlan` contiene un `FRTUnitPlan` nel campo
    `Plan`, e il test lo trova in `RTLockedPlan.Plan.Entries[].AttackTarget`. `FRTLockedPlan` è `RTServerOnly` e
    non lascia il server, quindi non sta nell'elenco. Il messaggio con cui un client proporrà il proprio piano lo
    definisce E40: il fatto è annotato in [#773](https://github.com/DegrassiAaron/refactor-tactics-main/issues/773).
- **E. Il checksum vede marchio e durate residue** ([#4212](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4212), `D-641` (2)). `BuildUnitDigests` aggiunge `MarkedByTeam` e i
  turni che restano a ogni stato; l'hash mescola ogni durata insieme al nome del suo stato. Rigenera il golden nello stesso commit;
  conviene farlo prima del passo 3. Accettazione: due stati che differiscono solo per il marchio, o solo per la
  durata residua di uno stato, danno checksum diversi; `Replay.Verifier.ResimulationIsDeterministic` verde.
  ✅ **Fatto** con [#4221](https://github.com/DegrassiAaron/refactor-tactics-main/pull/4221) (merge `96f432ac1`). Il golden non si è rigenerato: confronta i TurnLog e
  non lo `StateHash`. ⏳ Resta aperta in #4212 la rimisura del determinismo sul merge commit da una sessione diversa.

**Rimandato a E40**: `Health` e `Shield` privati dietro accessor. Sono `BlueprintReadOnly`: servono
`AllowPrivateAccess`, come per `TemporaryShield`, e la compilazione di tutti i Blueprint nel clone principale.

## 4. Le decisioni

Le scelte dell'autore sono registrate in [`D-641`](../../decisions/RT_PDR_00_Decision_Log.md). Una domanda che il
piano presentava come aperta, che cosa assume il what-if davanti a un Overwatch nemico, non è stata posta: il design
della fetta 4, §5.4, dice già «I nemici sono fermi. Niente azioni, niente reazioni armate, niente Guardia», che
`D-635` (5) registra come «a nemici fermi». Due punti del piano non sono stati chiesti e restano dell'assistente:
il riallineamento di `piano-canonico-mvp.md` (`STALE ROADMAP`) e un accesso per i test fuori dall'header
dell'autorità al posto dei membri `*ForTest`.

## 5. Che cosa non è stato verificato

- Niente è stato compilato né eseguito: ogni gate del piano è NOT RUN.
- La leggibilità dei metadati `meta=` nel contesto della suite (passo 3).
- Il costo del what-if (passo 6): il piano dipende da quella misura per i passi 7 e 8.
- La review del 2026-12-25 diceva «44%» per la quota di commenti, con un metodo che non ha lasciato scritto; la
  misura di §6 dà un valore diverso, e vale quella col comando.

## 6. Misure

La quota di commenti e le righe di storia, su `042d33549`, si misurano così (righe non vuote dei `.h` e `.cpp` di
`Source/RefactorTactics`, cartelle `Tests` escluse; è commento una riga che comincia con `//`, `/*`, `*` o `*/`):

```python
import pathlib, re
tot = com = storia = 0
pat = re.compile(r'[Ff]ino al (#\d+|\d{4}-\d{2}-\d{2})')
for p in pathlib.Path('Source/RefactorTactics').rglob('*'):
    if p.suffix not in ('.h', '.cpp') or 'Tests' in p.parts:
        continue
    for line in p.read_text(encoding='utf-8', errors='replace').splitlines():
        s = line.strip()
        if not s:
            continue
        tot += 1
        if s.startswith(('//', '/*', '*', '*/')):
            com += 1
            storia += ('\u23f1' in s) or bool(pat.search(s))
print(tot, com, f'{com / tot:.1%}', storia)
```

Su `042d33549` stampava una quota del 48,5%. Il `grep` di Git Bash non vede `⏱️`, che è un glifo di quattro byte:
la misura va fatta in Python.

## Appendice A. Il testo che l'autore ha visto, alla lettera

Estratto dalla trascrizione della sessione. «(Consigliato)» è l'etichetta dell'assistente. Le domande sono arrivate
dopo la richiesta dell'autore «non ho capito, aiutami a decidere», in risposta al piano.

**Domanda 1** (titolo: «Resolver»). Resolver del Blast. Il codice che decide chi colpisce chi nel Blast vive dentro ARTTurnManager, la classe più grande. La issue #1818 dice «non toccare i resolver», perché sono il cuore competitivo; il piano hotspot invece permette di spostarli fuori solo dentro una issue che li deve comunque cambiare. Quando una issue deve cambiare una passata del Blast, posso spostarla fuori dal TurnManager come funzione su dati, purché il corpus golden resti identico?

- **Sì, dentro issue reali (Consigliato)**: Solo quando una issue tocca già quella passata, una alla volta, con golden e TurnLog identici. La classe smette di crescere proprio dove cresce.
- **Decido dopo la misura**: Rimando a dopo il passo 6 (costo del what-if): serve solo al passo 9, l'ultimo. Nel frattempo i resolver restano dove sono.
- **No, restano lì**: #1818 toglie dal TurnManager solo i compiti di contorno. Il what-if usa comunque il mondo isolato, come il design già prevede.

Risposta dell'autore: **Sì, dentro issue reali (Consigliato)**

**Domanda 2** (titolo: «Checksum»). Checksum di fine partita. Il checksum che il replay e il corpus golden usano per dire «due partite sono finite uguali» non vede due cose che restano da un turno all'altro: chi ha marcato un'unità, e quanti turni mancano alla fine di uno stato. Due partite che finiscono diverse solo per questo hanno lo stesso checksum. Che cosa faccio?

- **Aggiungerle (Consigliato)**: Come D-333 ha fatto per i cooldown: una issue piccola, il golden si rigenera nello stesso commit. Il checksum vede tutto lo stato che resta fra i turni.
- **Lasciarle fuori, scritto**: Le annoto come limite noto nell'header del checksum, come già succede per la scadenza di terreni e strutture.

Risposta dell'autore: **Aggiungerle (Consigliato)**

**Domanda 3** (titolo: «Commenti»). Commenti nel codice. Il 44% delle righe di produzione è commento: molti spiegano il determinismo e servono, molti raccontano la storia («fino al #4189 qui c'era…», righe con ⏱️). Che regola vuoi?

- **Niente cronaca nel nuovo (Consigliato)**: Un commento dice l'invariante, il perché e il rimando alla decisione; la storia va in commit, PR e Decision Log. Un controllo blocca le nuove righe di storia; il vecchio si pulisce solo quando si tocca quella funzione.
- **Regola più pulizia di massa**: Come sopra, più una passata su tutto il codice. Sconsigliata: rischia di cancellare conoscenza che non è altrove.
- **Nessuna regola**: I commenti restano come sono, e la quota continua a salire.

Risposta dell'autore: **Regola più pulizia di massa**

**Domanda 4** (titolo: «Tetto»). Tetto alla classe ARTTurnManager. Oggi il gate misure-strutturali.py --check esce con 1 quando una PR fa crescere la classe, ma per scelta è un avviso: «dichiaralo nella PR», non un blocco. Così dal 2026-11-11 la classe ha preso +628 righe di codice una PR alla volta. Lo trasformo in un blocco con un tetto fisso?

- **No, resta un avviso (Consigliato)**: Aggiungo solo la regola «sprout»: la gameplay nuova va in funzioni libere fuori dalla classe. Un file con il tetto andrebbe in conflitto fra sessioni parallele.
- **Sì, un tetto che blocca**: Un tetto versionato: oltre, la PR non passa finché non lo alzi con una riga motivata nel diff.

Risposta dell'autore: **No, resta un avviso (Consigliato)**
