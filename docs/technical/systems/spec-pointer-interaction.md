# Spec — Pointer Interaction Contract (CP 11.8): Hover · LMB · RMB

> **Owner documentale** del contratto del puntatore. `CURRENT` · normativo.
> Checkpoint **CP 11.8** ([#705](https://github.com/DegrassiAaron/refactor-tactics-main/issues/705)),
> epic **E11** ([#25](https://github.com/DegrassiAaron/refactor-tactics-main/issues/25)) —
> [`roadmap-v0.1.md`](../../roadmap/roadmap-v0.1.md) §5 → E11.
> Feature: `RT-FEAT-UI-POINTER-INTERACTION` in `feature-registry.yaml` —
> **lo stato vive lì**, non in questo file.

Questo documento fissa **prima del codice** una sola tabella:

```text
oggetto sotto il puntatore × contesto corrente × Hover | LMB | RMB  →  esito
```

Non aggiunge regole di gioco. Il mouse non è un secondo ruleset: input e HUD **propongono** operazioni;
legalità, percorso, bersagli, interazioni e commit restano decisi dai servizi già autorevoli
(§3). Chi legge questo file deve poter prevedere cosa fa un click **senza aprire**
`RTPlayerController.cpp`.

---

## 1. Perché esiste, e cosa NON è

L'interazione col puntatore esiste già ed è **cresciuta per accumulo**: ogni checkpoint che aveva bisogno
di un click ne ha aggiunto un ramo dentro `OnSelect`. Il risultato non è rotto, ma non è dichiarato da
nessuna parte — e una regola che vive solo in una cascata di `if` non è verificabile, è archeologia.

**Non è** un redesign: la grande maggioranza delle voci di questa matrice descrive ciò che il codice fa già.
Il valore è renderle **enunciabili e testabili**, e rendere visibili le **cinque** che oggi non reggono (§6).

*(La stesura del 2026-08-12 diceva «nove decisioni su dieci» e «le tre che non reggono». La revisione del
2026-08-13 ne ha misurate altre due — §6.4 e §6.5 — e una di esse, [D-128](../../decisions/RT_PDR_00_Decision_Log.md),
**cambia** deliberatamente un comportamento invece di descriverlo. La frase «nove su dieci» è stata tolta e
non corretta con un altro numero: era una stima, e sostituirne una con un'altra non la rende una misura.)*

**Fuori perimetro** — nessuna di queste voci è oggetto di CP 11.8:

- redesign della camera (pan/zoom/rotate/focus restano come sono);
- input dell'**Editor Mode** (`ARTHexMapActor` in editor sceglie il layer da `ActiveLayer`, non dalla quota
  colpita: è un percorso diverso e resta suo);
- gamepad completo e CommonUI — resta però vincolante il requisito già scritto in
  [`progettazione-hud.md`](progettazione-hud.md) §47-bis.2: *percorso tastiera e controller equivalente a
  quello del mouse* per ogni Decision Window;
- logica di targeting o pathfinding **dentro** la UI;
- nuove regole di Door / Cover / Objective.

> ↩️ **Eredità.** [`spec-hover-cella.md`](spec-hover-cella.md) è `HISTORICAL` (substrato quadrato, superato da
> [ADR-0002](../../decisions/adr-0002-griglia-esagonale.md)). La domanda che poneva — *cosa succede sotto il
> cursore* — non era stata riassegnata a nessun owner dal pivot esagonale: **la riprende questo file**.

---

## 2. Stato misurato — 2026-08-12, commit `ee0da4b3`

Il contratto parte da ciò che esiste, non da un foglio bianco.

| Fatto | Evidenza |
|---|---|
| `LMB` → `SelectAction` | `RTPlayerController.cpp:231` |
| `RMB` → `UndoAction`, **insieme a** `BackSpace` | `RTPlayerController.cpp:246-247` |
| Hover: `PlayerTick` → `GetHitResultUnderCursor` → `SetHoveredCell`, **solo presentazione** | `RTPlayerController.cpp:298-321` |
| La cella dell'hover viene dalla **quota** del punto colpito (il ponte evidenzia la cella del ponte) | `RTPlayerController.cpp:312-314` |
| `OnSelect` decide con una **cascata di `if` sul tipo di Actor colpito** | `RTPlayerController.cpp:395-447` |
| La decisione è separata dal raycast: `HandleClickOnCell` / `HandleClickOnUnit` sono verificabili headless | `RTPlayerController.h:116,123` |
| Guardia di autorità: si pianifica solo per le proprie unità | `URTCombatLibrary::CanPlayerControlUnit`, `RTPlayerController.cpp:401,421` |
| La modalità di targeting **non è uno stato del controller**: è `SelectedAbilityIndex` **sull'unità** | `RTPlayerController.cpp:504,606` |
| Il controller **non conosce la fase**: l'unica lettura è in `OnRestart`, e serve al fine partita | `ARTPlayerController::OnRestart` — `GetPhase() == ERTMatchPhase::MatchEnded` |
| Il Canvas HUD **non registra alcuna hitbox** (`AddHitBox` non compare in `Source/`) | `RTHUD.cpp` — assenza verificata |
| ~~`bShowMouseCursor = true`; nessun `SetInputMode` esplicito~~ — ➕ **dal 2026-10-12 la partita dichiara il proprio modo di input** ([#2989](https://github.com/DegrassiAaron/refactor-tactics-main/issues/2989), decisione d'autore): `GameAndUI`, con la stessa chiamata del frontend. Prima lo ereditava: `FInputModeGameAndUI` scrive sul viewport (`CaptureDuringMouseDown`) e il viewport sopravvive al cambio di mappa, quindi una partita aperta dal frontend e una aperta sulla mappa — default del progetto `CapturePermanently_IncludingInitialMouseDown` — avevano due modi diversi. Misurato: aperta dal frontend, un click sul dock arma ([`evidence/hud/dock-click-dal-frontend-2026-10-07.log`](../evidence/hud/dock-click-dal-frontend-2026-10-07.log)). Non misurato: la partita aperta sulla mappa dopo la dichiarazione, e i tasti dopo un click — li guarda `PIE-V01-DOCKCLICK` | `RTInputMode::ApplyGameAndUI` in `Player/RTInputMode.h` · `ARTPlayerController::BeginPlay` · `ARTFrontendGameMode::ConfigureMenuInput` |

### 2.1 Due assenze misurate il 2026-08-13, commit `3cec1d57`

Le righe qui sopra descrivono ciò che il puntatore **fa**. Queste due descrivono ciò che **non può fare**, e
non erano nella misura del 2026-08-12.

| Fatto | Evidenza |
|---|---|
| ~~**Non esiste uno stato «nessuna abilità armata».** `SelectedAbilityIndex` nasce a `0` e nessuno lo riporta a un valore non valido: le sole scritture sono `ARTUnit::SelectAbility`, chiamata dagli hotkey, e l'harness~~ — ✅ **superata**, vedi il riquadro sotto la tabella | `RTUnit.h:170` · `ARTUnit::SelectAbility` (`RTUnit.cpp:525-531`) · `RTPlayerController.cpp:785` · `RTScenarioSession.cpp:473` |
| **Tre campi di piano sono consumati dal resolver e non hanno produttore nel gioco.** `PlannedAttackCell`/`bAttackTargetsCell`, `PlannedCoverEdge`/`bHasPlannedCoverEdge`, `PlannedFacing`/`bDeclaresPlannedFacing` sono letti dal `TurnManager`, ma le sole assegnazioni fuori dai test stanno nello Scenario Harness | letture: `RTTurnManager.cpp:2036-2045,2329-2333,3239-3241,4972-4980` · scritture: `RTScenarioSession.cpp:666-675` — **nessuna** in `Player/` o `UI/` |

> ## ✅ La prima riga è superata — misurato il 2026-09-15 su `main` @ `b0d7de96`
>
> **Il neutro esiste, ed è rappresentabile.** `ARTUnit::SelectedAbilityIndex` nasce a `INDEX_NONE`
> (`Source/RefactorTactics/Unit/RTUnit.h:281`) e `ARTUnit::SelectAbility` accetta `INDEX_NONE` come
> **disarmo dichiarato** (`RTUnit.cpp:1747-1756`: *«senza di esso non esisterebbe un modo di tornare allo
> stato neutro di [D-128], e `RMB` non potrebbe uscire da un targeting»*). Il canale che lo produce in
> partita è `ARTPlayerController::SelectAbilityForCurrent`, che dichiara `INDEX_NONE` un ingresso legittimo
> col proprio ramo di uscita.
>
> ⚠️ **La conseguenza va letta fino in fondo**: il contesto `Planning` della tabella di §4 — *«unità propria
> selezionata, nessuna abilità armata»* — **non è più** «ciò che CP 11.8 deve costruire». È lo stato di
> riposo di ogni unità appena selezionata, e [D-128] è implementabile perché il neutro in cui il click
> ispeziona adesso c'è.
>
> ⛔ **Il riquadro non cancella la riga**: resta barrata come misura d'origine, per la stessa disciplina con
> cui è trattata la seconda.

La seconda riga si verifica in un comando, e conviene rifarla invece di crederci:

```sh
grep -rn "PlannedAttackCell *=\|bAttackTargetsCell *=\|PlannedCoverEdge *=\|bHasPlannedCoverEdge *=\|PlannedFacing *=\|bDeclaresPlannedFacing *=" Source/ \
  | grep -v "RTScenarioSession\|RTTurnManager\|RTUnit.h\|Tests/"
```

> ⌫ **Dal `#2884` questo comando non stampa più il controller** (annotato il 2026-11-12, #4088): le assegnazioni dei
> campi vivono in `ARTUnit` (`DeclareAttackOnCell`, `DeclarePlannedCoverEdge`, `DeclarePlannedFacing`). Il produttore
> si cerca con `grep -rn "DeclareAttackOnCell(\|DeclarePlannedCoverEdge(\|DeclarePlannedFacing(" Source/ | grep -v Tests/`.

~~Oggi non stampa nulla.~~ ✅ **Superata il 2026-08-13 sera.** Il comando stampa ora otto righe in
`Player/RTPlayerController.cpp` — `HandleTargetCell`, `HandleTargetEdge`, `HandleFacingSector`. Le due
assenze di questa sezione **non descrivono più il codice**, e la tabella qui sopra resta come misura
d'origine, non come stato.

### 2.2 Stato dopo la prima consegna — 2026-08-13 sera

| Delta | Stato |
|---|---|
| 1. Nessuno stato esplicito | ✅ **chiuso** — `ARTPlayerController::GetPointerContext()`, derivato e non memorizzato |
| 2. Nessuna consapevolezza di fase nell'input | 🟡 **parziale dal 2026-09-06** ([#2518](https://github.com/DegrassiAaron/refactor-tactics-main/issues/2518) + [#2555](https://github.com/DegrassiAaron/refactor-tactics-main/issues/2555)) — il **produttore** esce da `ARTTurnManager::IsResolving()` **e, dal 2026-10-20 ([#3837](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3837)), da `IsResolutionSuspended()`**: una risoluzione sospesa su una finestra senza playback e' risoluzione in corso, e `Inspect` e' consentito perche' `OnResolvePlaybackFinished` ricalcola l'anteprima a risoluzione finita. **Coperti**: `SelectUnit`, `HandleClickOnUnit`, `HandleClickOnCell`, e il cancello `OnSelect`. ⛔ **SCOPERTI, e vanno nominati invece che nascosti sotto una spunta**: `HandleTargetCell`, `HandleTargetEdge`, `SelectAbilityForCurrent`, `BeginFacingDeclaration` — tutti scrivono il piano e nessuno consulta il contesto. 🔴 **Questa riga e' stata dichiarata chiusa TRE volte, e tre volte non lo era**: la prima su un ramo irraggiungibile (`Phase` non lascia mai `Planning`), la seconda con due ingressi su tre ancora ciechi, la terza con tre su almeno sette. ⚠️ **Ogni volta il difetto e' stato trovato da una code review, mai da chi scriveva** — ed e' la ragione per cui questa volta la riga porta l'elenco degli scoperti: cosi' il prossimo `✅` costa una misura invece di una convinzione |
| 3. Nessuna precedenza HUD → mondo | ⏳ **aperto** — dipende dai widget UMG di [#613](https://github.com/DegrassiAaron/refactor-tactics-main/issues/613): senza hitbox non c'è nulla che consumi il puntatore |
| 4. Nessuno stato neutro | ✅ **chiuso** — [D-128](../../decisions/RT_PDR_00_Decision_Log.md): `SelectedAbilityIndex` nasce a `INDEX_NONE` |
| 5. Nessun produttore UI | ✅ **chiuso** — i tre produttori esistono e sono coperti |

> ⚠️ **`ReactionWindow` esiste nell'enum e nessuno lo produce.** È ordinato correttamente in
> `URTPointerLibrary::ResolveBack` — e testati lì — ma `GetPointerContext()` non lo restituisce mai: la
> finestra di reazione è **E14**. È deliberato, e la ragione è quella di §2.1: un flag
> che nessuno scrive sarebbe un campo senza produttore, cioè il difetto che questo checkpoint ha appena
> finito di documentare. Quando quegli owner arrivano, aggiungono il proprio ramo in `GetPointerContext()`.
>
> 🔁 **Corretto il 2026-09-02 (#705): `Modal` ORA HA UN PRODUTTORE.**
> `ARTPlayerController::GetPointerContext` lo restituisce (`RTPlayerController.cpp:1959`),
> dal menu di pausa di CP 46.6 — quindi il modale non aspetta piu' #613. La riga precedente
> nominava **entrambi** i valori come non prodotti, ed era vera alla stesura: per `ReactionWindow`
> lo e' ancora (solo `ResolveBack` e un test lo nominano), per `Modal` no.
> ⚠️ **La misura che distingue le due cose** e' se `GetPointerContext` lo RESTITUISCE, non se il
> simbolo compare: `Modal` appare anche in `ResolveBack` e in un confronto, che non sono produttori.

> ⚠️ **La legalità del facing dichiarato in Planning è una PREVISIONE, non il verdetto.** `HandleFacingSector`
> valida su `PlannedPath` con stile `Budget`/`None`; il resolver rivalida a fine Move su
> `MovementStyleThisTurn` e `WalkedThisTurn`, cioè su quel che è successo davvero. Un percorso interrotto fa
> cadere la dichiarazione con `DeclarationRejected`, ed è corretto: la UI propone, il servizio decide (§3).

---

## 3. Chi decide cosa — la regola di autorità

Il puntatore produce **al massimo** un *target logico*. Non produce mai un verdetto.

```text
raycast  →  target logico (FRTCellId | UnitId | StableObjectId)
                 ↓
         contesto corrente (§4)
                 ↓
         richiesta di operazione
                 ↓
    servizio autorevole  →  esito + reason code
```

I servizi autorevoli esistono già e **non si duplicano**:

| Domanda | Chi risponde |
|---|---|
| la cella è nella mappa? | `URTHexMapAsset::ContainsCell` |
| è raggiungibile, e con che percorso? | `URTHexPathLibrary` · `URTHexSimLibrary::ReachableCells` |
| chi la occupa? | `URTHexOccupancyLibrary` |
| è visibile / rilevata? | `URTHexVisionLibrary` |
| la copertura vale su quel lato? | `URTHexCoverLibrary` |
| quali celle colpisce l'azione? | `URTHexCombatLibrary::HexHitCells` |
| la porta si può aprire, e da chi? | `URTHexDoorLibrary` |
| questo giocatore comanda questa unità? | `URTCombatLibrary::CanPlayerControlUnit` |
| l'azione è legale adesso? | snapshot del `ARTTurnManager` |

**Regola vincolante**: se una risposta serve al puntatore e non è in questa tabella, si aggiunge un
consumatore del servizio — mai un calcolo nel controller o nel widget.

---

## 4. I contesti

Il controller acquisisce uno **stato esplicito**. Non è una fase del turno: è il modo corrente
dell'interazione, e vale insieme alla fase.

| Contesto | Quando | Chi lo termina |
|---|---|---|
| `IdleSelection` | Planning, **nessuna unità selezionata** | selezione di un'unità |
| `Planning` | Planning, unità propria selezionata, **nessuna abilità armata** | scelta abilità o `LockIn` |
| `Pathing` | Planning, si stanno posando waypoint di movimento | `RMB`/`BackSpace` fino a svuotare, o `LockIn` |
| `Targeting` | Planning, un'abilità è **armata esplicitamente** e attende bersaglio | conferma, `RMB`, o cambio abilità |
| `Facing` | Planning, si dichiara la rotazione finale | conferma di un settore, `RMB`, o `LockIn` |
| `ResolutionPlayback` | dal primo segmento risolto al `Cleanup` | fine risoluzione |
| `ReactionWindow` | una `DecisionWindow` è aperta (E14) | commit o timeout → `HOLD` |
| `Modal` | tooltip bloccante / dialogo / conferma | chiusura del modale |

> ⚠️ **`Targeting` e `Pathing` sono contesti distinti anche se oggi convivono** in `OnSelect`: un click su
> cella significa *waypoint* nel primo e *bersaglio a terra* nel secondo. È esattamente la voce che il DoD
> chiama «`LMB` non deve avere due significati concorrenti nello stesso stato»: qui non ce l'ha, perché gli
> stati sono due.

> ~~🔴 **`Planning` non è rappresentabile oggi**, ed è la voce 4 di §2.1: `SelectedAbilityIndex` nasce a `0` e
> nessuno lo riporta a un valore non valido, quindi un'abilità è **sempre** armata e il contesto neutro non
> esiste. La riga della tabella dice «nessuna abilità armata» perché è ciò che CP 11.8 deve costruire, non
> ciò che si misura. Senza quello stato, [D-128](../../decisions/RT_PDR_00_Decision_Log.md) non è implementabile:
> non c'è un «neutro» in cui il click possa ispezionare.~~
>
> ✅ **Superata — misurato il 2026-09-15 su `main` @ `b0d7de96`** (riquadro di §2.1). `SelectedAbilityIndex`
> nasce a `INDEX_NONE` e il disarmo è un ingresso dichiarato: `Planning` **è** lo stato di riposo, e
> [D-128](../../decisions/RT_PDR_00_Decision_Log.md) ha il neutro in cui il click ispeziona.

### `Targeting` ha un `TargetKind`

`Targeting` non è un contesto solo. **L'azione armata dichiara che forma di bersaglio accetta**, e da quella
dipende sia cosa vince sotto il cursore (§4.1) sia quale campo di piano viene scritto:

| `TargetKind` | Bersaglio | Campo prodotto | Stato |
|---|---|---|---|
| `Unit` | un'unità legale | `PlannedAttackTarget` | ✅ `RTPlayerController.cpp:540` |
| `Cell` | una cella, anche occupata, anche vuota | `PlannedAttackCell` + `bAttackTargetsCell` | ⛔ nessun produttore — [#737](https://github.com/DegrassiAaron/refactor-tactics-main/issues/737) |
| `Edge` | uno dei sei bordi di una cella | `PlannedCoverEdge` + `bHasPlannedCoverEdge` | ⛔ nessun produttore — [#737](https://github.com/DegrassiAaron/refactor-tactics-main/issues/737) |
| `Object` | l'oggetto logico intero (`DoorId`, arco, objective) | interazione, §5.1 | ⛔ risolve la mesh, non l'oggetto |

Il `TargetKind` **non è una modalità che il giocatore sceglie**: la dichiara l'azione. Armare `Hero.Riktor.Reconfigure`
apre `Targeting`/`Edge`; armare un AoE apre `Targeting`/`Cell`. Il giocatore sceglie l'azione, e la forma del
bersaglio segue — così l'affordance è decisa prima del click, che è l'invariante di questo documento.

`Facing` è un contesto separato e **non** un quarto `TargetKind`: non dichiara un bersaglio, dichiara come
finisce girata la propria unità. Il suo produttore manca per la stessa ragione degli altri due, ed è la riga
ancora aperta di [#291](https://github.com/DegrassiAaron/refactor-tactics-main/issues/291).

### Precedenza degli input

```text
Modal / ReactionWindow  >  HUD  >  world tactical hit
```

Regola: un input consumato da un livello **non** raggiunge quello sotto. Il click su HUD non deve
attraversare fino alla cella (§6.3).

### 4.1 La mesh non governa la UX

Quella precedenza dice quale **livello** vince. Non dice nulla su cosa vince *dentro* il mondo, e lì il
raycast da solo dà la risposta sbagliata: restituisce **ciò che sta più vicino alla camera**, che è una
proprietà della geometria di collisione, non del significato.

> Il raycast produce **candidati**. Quale candidato diventa il target lo decide il contesto.

| Contesto | Ordine di precedenza sotto il cursore |
|---|---|
| `IdleSelection` / `Planning` | unità controllabile → altra unità nota → oggetto logico / objective → ghost proprio → bordo → cella |
| `Pathing` | unità controllabile → **cella** → tutto il resto è annotazione |
| `Targeting` / `Unit` | unità legale → unità illegale (con reason) → nulla |
| `Targeting` / `Cell` | **cella** → tutto il resto è annotazione |
| `Targeting` / `Edge` | bordo legale → bordo illegale (con reason) → nulla |
| `Targeting` / `Object` | oggetto logico legale → oggetto illegale (con reason) → nulla |
| `Facing` | settore di rotazione → tutto il resto |
| `ReactionWindow` | opzione dichiarata dall'opportunity → il mondo è sola lettura |

Tre conseguenze che oggi non valgono, e che sono le più facili da sbagliare implementando:

1. **Una porta non deve impedire di indicare la cella oltre la porta.** In `Pathing` la mesh della porta è
   un'annotazione: vince la cella. Se quel percorso non si può fare lo rifiuta la topologia, con un reason —
   non il fatto che un collider stava davanti.
2. **Un'unità sopra una cella non deve impedire di bersagliare quella cella.** In `Targeting`/`Cell` vince la
   cella *sotto* l'unità. È il caso che rende un'area utilizzabile: si centra un AoE su chi lo occupa.
3. **Un ghost non è mai un bersaglio di gioco.** È un fuoco della UI. Dove un ghost copre qualcosa,
   vince ciò che sta sotto.

Un oggetto composto da più mesh — una porta a due segmenti, un ponte ad archi — risolve all'**oggetto logico
intero**, non al pezzo colpito. In v0.1 non si introduce un `MapElementId` generico: `FRTCellId`, il bordo,
`DoorId` e l'arco esistono già e bastano. L'identità stabile e il grafo di interazione restano di E23
([#324](https://github.com/DegrassiAaron/refactor-tactics-main/issues/324)).

### Lo sguardo è un'annotazione (`#3747`, [D-513](../../decisions/RT_PDR_00_Decision_Log.md))

Sotto il cursore, dopo un ritardo (`ARTPlayerController::GlanceDelaySeconds`, 0,3 s), lo sguardo **descrive** ciò
che c'è: non cambia il bersaglio del click né l'esito dell'hover. L'ordine è uno solo, in ogni contesto
(`URTPointerLibrary::ResolveGlanceTarget`): unità → porta o obiettivo della cella → cella. Ghost e bordi **non**
producono sguardo in questa fetta: `bGhost` e `bHasEdge` di `FRTPointerCandidates` non hanno ancora un
produttore fuori dai test. Il ritardo riparte quando cambia il bersaglio o il cursore esce dalla scena.

Inerte in `Modal`, `ReactionWindow` e `Facing`, e in sessione non presidiata, dove nessuno comanda (`URTPointerLibrary::ShouldShowGlance`).
⚠️ `GetPointerContext` non produce ancora `ReactionWindow` (vedi il suo commento): l'inerzia lì è provata solo
sulla funzione pura.

🔒 **Privacy.** Un'unità si descrive solo con una voce `Live` nella vista di conoscenza; altrimenti lo sguardo cade
sulla **cella**, che parla solo se è in `VisibleCells` adesso. Un nemico non osservato dà quindi la stessa uscita
di una cella vuota, e una cella esplorata ma non in vista la stessa di una mai vista
(`URTGlanceLibrary::ResolveGlance`, `RefactorTactics.UI.Glance*`).

---

## 4.9 «Settore» nomina tre cose, e due sono la stessa

> Aggiunta con **#1615**, e viene **prima** dell'implementazione: senza questa sezione il difetto non è un
> bug, è un HOLD silenzioso di comprensione a ogni lettura futura di una firma che contiene `Sector`.

Nel repository la parola compare in tre punti, con due cardinalità:

| Nome | Card. | La domanda a cui risponde | Dove |
|---|---|---|---|
| `ERTHexDirection` | **6** | *dove si va, dove si guarda* — direzioni tattiche del grafo | `Map/RTCellId.h` |
| settore di **occupancy** | **12** | *quanta geometria solida invade il settore k* | `RT_OccupancySectorCount` |
| settore di **puntamento** | **12** | *in quale settore k cade questo punto* | `URTHexLibrary::PointingSectorAt` |

🔑 **I due a dodici non sono due tassonomie: sono lo stesso partizionamento, con due consumatori.** La
geometria la fissa `URTHexOccupancyLibrary::SectorBoundaryPoints`, e il suo header la definisce come figura
e non come numero — *«il settore `k` è il triangolo `(centro, P[k], P[k+1])`, e i dodici triangoli pavimentano
l'esagono esattamente»*, con `P[k]` a `-30 + 30k` gradi.

L'occupancy chiede *quanto* di quel triangolo è invaso; il puntamento chiede *in quale* triangolo cade un
punto. Due domande, una geometria.

⛔ **Ne segue il vincolo di implementazione**: chi scrive un consumatore nuovo **eredita** la convenzione e
non la ridichiara. Un `-30 + 30k` riscritto a mano è l'errore che [`#553`](../../../..) ha già pagato per
un'intera seduta, e il modo di impedirlo non è un commento ma un test che àncora il consumatore nuovo a
`SectorBoundaryPoints` — non a un letterale.

### Il ponte verso le sei direzioni è già deciso

`D-243` lo fissa, e non va ridedotto:

```text
SectorIndex (0..11)  →  EdgeIndex = SectorIndex / 2  →  URTHexLibrary::DirectionForEdgeIndex  →  ERTHexDirection
```

∴ **i dodici settori non aggiungono direzioni.** L'adiacenza del grafo resta a sei, `ERTHexDirection` non si
tocca, e un settore di puntamento che dichiarasse una settima direzione starebbe contraddicendo `D-243` —
non estendendolo.

⚠️ **E la derivazione è a senso unico.** Da un settore si ricava una direzione; da una direzione **non** si
ricava un settore, perché due settori ne condividono una. Chi cerca l'inverso sta cercando un'informazione
che il puntamento ha e la direzione ha già buttato.

## 5. La matrice

Esiti ammessi — l'elenco è **chiuso**:

| Esito | Significato |
|---|---|
| `NoOp` | nulla accade, nemmeno visivamente |
| `Inspect` | mostra informazione già pubblica, non cambia stato |
| `Select` | cambia il soggetto delle operazioni successive |
| `Preview` | mostra un esito **non** committato, marcato `Previsto` o `Incerto` |
| `Confirm` | registra un'intenzione nel piano (revocabile fino a `LockIn`) |
| `Cancel` | rimuove l'ultima intenzione o esce dal contesto |
| `OpenContext` | apre un elenco esplicito di operazioni |
| `Blocked(reason)` | rifiuto **con reason code**, mai silenzio |

### 5.1 Mondo

| Oggetto | Contesto | Hover | LMB | RMB |
|---|---|---|---|---|
| `EmptyWorld` (nessun hit) | tutti | `NoOp` — hover pulito | `NoOp` | `Cancel` del contesto corrente |
| `Cell` | `IdleSelection` | `Inspect` highlight | `NoOp` | `NoOp` |
| `Cell` | `Planning` / `Pathing` | `Preview` percorso e costo | `Confirm` waypoint · `Blocked(reason)` se irraggiungibile | `Cancel` ultimo waypoint |
| `Cell` | `Targeting` / `Cell` | `Preview` celle colpite e alleati in area · ✅ **le celle colpite hanno un produttore dal 2026-11-30** ([#3512](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3512), [D-635](../../decisions/RT_PDR_00_Decision_Log.md), terza fetta): se e solo se il click poserebbe il bersaglio ([D-128](../../decisions/RT_PDR_00_Decision_Log.md)), la board mostra le celle che l'azione colpirebbe e quelle degli alleati, dalla stessa derivazione dell'anteprima dopo il click; dove il click rifiuterebbe, nessuna cella e, accanto alla cella sotto il cursore, il segno di divieto con la parola del motivo, con la regola dello slot `Invalid` ([D-459](../../decisions/RT_PDR_00_Decision_Log.md)); a bersaglio già dichiarato, né l'una né l'altro. Sono letture dell'assistente, in attesa dell'autore, il silenzio a bersaglio dichiarato, il silenzio del segno dove il click accetterebbe anche con lo slot `Invalid` e quello sul corpo di una propria unità che il click seleziona: le letture (1), (7) e (12) della riga [D-635](../../decisions/RT_PDR_00_Decision_Log.md). ⚠️ `IMPLEMENTATION DRIFT`: **l'hover eredita una deriva dichiarata del click.** Il contratto è §4.1, conseguenza 2, ribadita da [D-513](../../decisions/RT_PDR_00_Decision_Log.md) (1): in `Targeting` / `Cell` vince la cella sotto l'unità. Il codice ne devia, e la deviazione è dichiarata in `ARTPlayerController::HandleClickOnUnit` e in §6.5, pinnata da `PlayerInput.AnAreaOnAUnitMeshStillAimsTheUnit`: un'area cliccata sulla mesh di un'unità che il giocatore non comanda mira l'unità e non la sua cella (il Blast la mira poi sulla cella congelata al lock-in, [D-419](../../decisions/RT_PDR_00_Decision_Log.md)); una propria unità comandabile, sulla mesh, si seleziona (§6.5). Governa il contratto, e il codice è una deriva dichiarata; l'hover di questa fetta segue il click ([D-128](../../decisions/RT_PDR_00_Decision_Log.md)) e quindi la eredita. La decisione che serve: se un'area mirata sul corpo di un'unità bersagli la cella sotto di lei o l'unità. Il commento del codice la chiama «un'altra decisione». Il contratto è di [#705](https://github.com/DegrassiAaron/refactor-tactics-main/issues/705) ([D-513](../../decisions/RT_PDR_00_Decision_Log.md), l'intestazione di questa spec); questa deriva, un'area cliccata sulla mesh di un'unità che mira l'unità, a #705 non è stata segnalata al 2026-11-30, né nel corpo né nei commenti; la decisione è dell'autore | `Confirm` bersaglio a terra — **anche se occupata** (§4.1) | `Cancel` → torna a `Planning` |
| `Cell` | `Targeting` / `Unit` | **senza bersaglio dichiarato** `Inspect` contesto — come annunciare il rifiuto è aperto in [#705](https://github.com/DegrassiAaron/refactor-tactics-main/issues/705) · **dichiarato il bersaglio** come `Cell` in `Planning` / `Pathing` ([D-128](../../decisions/RT_PDR_00_Decision_Log.md): l'hover annuncia ciò che il click esegue) | **senza bersaglio dichiarato** `Blocked(reason)` — «l'azione vuole un'unità»: niente waypoint, niente verso, l'azione resta armata · **dichiarato il bersaglio** movimento: il waypoint, e sulla cella finale il selettore del verso ([D-466](../../decisions/RT_PDR_00_Decision_Log.md) punto 3) | `Cancel` |
| `FriendlyUnit` | `IdleSelection` / `Planning` | `Inspect` | `Select` | `NoOp` |
| `FriendlyUnit` | `Targeting` / `Unit` | `Preview` con alleato marcato in area | `Confirm` **solo** se l'azione ammette bersagli alleati, altrimenti `Blocked` | `Cancel` |
| `EnemyUnit` **rilevata** | `IdleSelection` / `Planning` | `Inspect` pubblico | `Inspect` — **non pianifica** ([D-128](../../decisions/RT_PDR_00_Decision_Log.md)) · con una **carica armata** vedi la riga sotto | `Cancel` |
| `EnemyUnit` **rilevata** | `Planning` / `Pathing` **con una carica armata e pronta** ([D-516](../../decisions/RT_PDR_00_Decision_Log.md), [#3736](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3736)) | ✅ **Annuncia la carica** ([D-528](../../decisions/RT_PDR_00_Decision_Log.md), [D-128](../../decisions/RT_PDR_00_Decision_Log.md), attuata da [#3769](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3769)): sul nemico noto che la carica armata punta l'hover disegna l'anteprima di ciò che il click pianifica — la stessa dell'intento, più tenue — e **non** mostra il suo arco. Se il click rifiuterebbe non disegna niente, e neppure l'arco. Un nemico non osservato resta un nulla ([D-225](../../decisions/RT_PDR_00_Decision_Log.md)), e il nemico su cui la carica è già pianificata torna un'ispezione. ⏱️ *Fino a [D-528] mostrava l'annotazione pubblica di un'ispezione* | `Confirm` carica su di lui, come cliccando la sua cella: sulla retta libera e in portata si pianifica; **sulla retta e oltre la portata** si pianifica con l'avviso e il tratto rosso, se la retta fino a lui è libera dal terreno e dai lati; con la retta bloccata (una cella, un terreno che nega la corsa, un bordo con copertura alta o una porta chiusa), o su un altro piano è **rifiutata**, e il nemico **non** si ispeziona. ✅ [D-528](../../decisions/RT_PDR_00_Decision_Log.md), attuata da [#3769](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3769): con un altro nemico noto in mezzo, in portata come oltre, si pianifica sul bersaglio cliccato, con l'anteprima ferma davanti al primo nemico noto e l'avviso «Colpirà A, non B» ⏱️ *(oltre la portata era rifiutato)*; un secondo click sullo stesso nemico, con la carica già pianificata, lo ispeziona e non apre il selettore del verso. Una carica in ricarica non si arma ([D-531](../../decisions/RT_PDR_00_Decision_Log.md)): non c'è una carica armata, e il nemico si ispeziona. ✅ «In linea» è la retta libera fra i centri ([D-523](../../decisions/RT_PDR_00_Decision_Log.md), attuata da [#3793](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3793)): vale per tutti gli stili lineari e i lati contano ([D-524](../../decisions/RT_PDR_00_Decision_Log.md)). Una cella fuori dalle sei direzioni non è più «non in linea»; ⏱️ *il rifiuto fuori asse era la regola di [D-516](../../decisions/RT_PDR_00_Decision_Log.md) (2), emendata*. Il motivo del rifiuto resta nel log (`UE_LOG` del ramo della carica): mostrarlo a schermo è un seguito a parte | `Cancel` |
| `EnemyUnit` **rilevata** | `Targeting` / `Unit` | `Preview` dell'attacco: portata, copertura sul lato, esito atteso · ✅ **le celle colpite hanno un produttore dal 2026-11-30** ([#3512](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3512), [D-635](../../decisions/RT_PDR_00_Decision_Log.md), terza fetta): col cursore sul **corpo** del nemico, se il click lo bersaglierebbe, la board mostra le celle che l'azione colpirebbe; dove il click lo rifiuterebbe, accanto alla cella sotto il cursore il segno di divieto con la parola del motivo, giudicato sulla cella come lo stato `Invalid` dello slot ([D-459](../../decisions/RT_PDR_00_Decision_Log.md)); a bersaglio già dichiarato, né l'una né l'altro. Sono letture dell'assistente, in attesa dell'autore, il corpo invece di tutto l'esagono, il silenzio a bersaglio dichiarato e il silenzio del segno dove il click accetterebbe: le letture (2), (1) e (7) della riga [D-635](../../decisions/RT_PDR_00_Decision_Log.md). ⏳ L'«esito atteso» resta della fetta successiva di D-635, l'effetto sul bersaglio (disegno §5.4) | `Confirm` attacco/carica · `Blocked(reason)` se illegale | `Cancel` → `Planning` |
| `EnemyUnit` **non rilevata** | tutti | `NoOp` — §6.1 | `NoOp` · in `Targeting` / `Unit`, **in entrambi i rami**, come una `Cell` vuota: stesso esito e stessa frase ([D-466](../../decisions/RT_PDR_00_Decision_Log.md) punto 2). Negli altri contesti vedi la nota di §6.1 | `NoOp` |
| `CoverEdge` | `Planning` / `Targeting` / `Cell` | `Inspect` lato e valore | `NoOp` (non è un bersaglio in questi contesti) | `NoOp` |
| `CoverEdge` | `Targeting` / `Edge` | `Preview` del bordo dichiarato e della relazione difensiva | `Confirm` cella + direzione | `Cancel` → `Planning` |
| `FacingSector` | `Facing` | `Preview` del settore: pieno se legale, barrato con reason se no | `Confirm` rotazione dichiarata | `Cancel` → `Planning` |
| `Door` | `Planning` | `Inspect` stato e *chi può aprirla* — sull'oggetto **intero**, non sul segmento colpito | `OpenContext` se i verbi sono più d'uno · `Confirm` se ce n'è uno solo legale · `Blocked(reason)` | `Cancel` |
| `Door` | `Pathing` | `Inspect` stato e blocco | **`NoOp` sulla porta**: vince la cella (§4.1) | come `Cell` |
| `Bridge` / `Transition` | `Planning` / `Pathing` | `Preview` transizione di livello | `Confirm` waypoint sulla cella del **ponte** (quota, non pianta) | `Cancel` |
| `Hazard` / `Surface` | tutti | `Inspect` effetto dichiarato | come `Cell` nello stesso contesto (§4.1: non ruba mai il bersaglio) | come `Cell` |
| `Objective` | `Planning` | `Inspect` stato di contesa | `OpenContext` se i verbi sono più d'uno · `Confirm` se ce n'è uno solo legale · `Blocked` | `Cancel` |
| `InteractionObject` | `Planning` | `Inspect` | `OpenContext` se i verbi sono più d'uno · `Confirm` se ce n'è uno solo legale · `Blocked` | `Cancel` |
| `OwnGhost` | `Planning` / `Pathing` / `Targeting` | `Inspect` fase e origine | `Select` della fase (scrubbing, CP 11.6) | `Cancel` di quella fase |
| `AllyIntentGhost` | tutti | `Inspect` **sola lettura** | `Inspect` — mai `Confirm` — §6.2 | `NoOp` |

> ➕ **[`D-516`](../../decisions/RT_PDR_00_Decision_Log.md) (2026-10-14, [#3736](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3736)): con una carica armata il nemico si conferma, e la carica resta fuori da `Targeting`.** Le uscite erano tre: portare la carica armata in `Targeting` verso i nemici, far conoscere la carica a `ResolveOutcome`, oppure togliere il gesto di #145. L'autore ha scelto che il click pianifichi la carica, quindi la terza è esclusa. Fra le prime due ha deciso il codice: in `Targeting` il click su una **cella** passa da `ResolveTarget`, e la destinazione della carica smetterebbe di essere un click su una cella come gli altri. Per questo `ResolveOutcome` riceve `bArmedChargeTargetsUnit`, e solo la riga del nemico rilevato cambia. Il velo decide prima: un nemico non rilevato resta `NoOp`, carica o no.

### 5.2 HUD

| Oggetto | Contesto | Hover | LMB | RMB |
|---|---|---|---|---|
| `HUDActionSlot` | `Planning` | `Inspect` tooltip: costo, cooldown, portata | `Select` abilità → contesto `Targeting` | `Cancel` se l'abilità è quella attiva |
| `HUDUnit` / `TeamRoster` | `IdleSelection` / `Planning` | `Inspect` | `Select` unità (equivale al click nel mondo) | `NoOp` |
| `HUDReady` (`LockIn`) | `Planning` | `Inspect` cosa manca al lock | `Confirm` ready | `Cancel` ready se non ancora risolto |
| `HUDCombatLog` / `Tooltip` | tutti | `Inspect` | `Inspect` — nessun effetto di gioco | `NoOp` |

In **ogni** riga di questa tabella il puntatore è **sopra l'HUD**: l'input è consumato e non raggiunge il
mondo, qualunque cosa ci sia sotto.

### 5.3 Contesti che sovrascrivono tutto

| Contesto | Hover | LMB | RMB |
|---|---|---|---|
| `ResolutionPlayback` | `Inspect` e camera consentiti | `Inspect` ✅ (attuato da [#3748](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3748): un'unità non comandabile e **osservata**; un nemico che il velo nasconde dà `NoOp`, come il terreno vuoto; la propria unità resta `Blocked` per il puntatore) — ogni input che cambierebbe il piano è `Blocked(reason)` | `NoOp` ⏱️ *per la scheda fissata il tasto destro chiude, passo `Inspector` del Back* |
| `ReactionWindow` | `Inspect` delle **sole** risposte sanificate dell'opportunity | `Confirm` di una risposta legale; nient'altro è raggiungibile | `Cancel` → equivale a non scegliere, quindi `HOLD` al timeout |
| `Modal` | `Inspect` | `Confirm` del modale | `Cancel` del modale |

> ➕ **[`D-468`](../../decisions/RT_PDR_00_Decision_Log.md) (2026-10-07, [#3510](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3510)): la riga di `ResolutionPlayback` vale anche per la tastiera e per i pulsanti della barra.** Armo e disarmo — tasti, generiche, slot del dock —, `Sneak` e `Invio`/`Conferma` sono `Blocked`, con la causa nel log. Restano `Inspect` il piano attivo (`PageUp`/`PageDown`) e la camera. Il Back era già conforme: qui `ResolveBack` non tocca il piano.

> ➕ **2026-11-28 ([#4192](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4192), [D-635](../../decisions/RT_PDR_00_Decision_Log.md)): il tasto che mostra tutti i bordi (`Maiusc` sinistro tenuto) non cambia il piano e non passa dal blocco dell'input di gioco.** Vale quindi anche in `ResolutionPlayback`, accanto al piano attivo e alla camera: è solo presentazione locale, e il rilascio non deve mai restare bloccato, o i bordi resterebbero accesi. A schermo non visto: `PIE-MAP-AREE-BORDO`.

> Durante `ReactionWindow` il targeting normale **non si riapre**: le opzioni sono quelle che
> l'opportunity dichiara, e sono già sanificate ([ADR-0004](../../decisions/adr-0004-finestre-di-reazione.md)).

### La scheda fissata (`#3748`)

`LMB` su un'unità non comandata e osservata, in `IdleSelection`, `Planning`, `Pathing`, `Facing` e `ResolutionPlayback`, la **fissa**:
`ARTPlayerController::PinInspection` scrive soggetto e pin insieme. `RMB` è il passo `Inspector` del Back e azzera
**entrambi** (prima azzerava il solo flag). La scheda segue la conoscenza, non l'attore: se l'unità non ha più una voce
`Live` nella vista, o è caduta, l'HUD la rilascia (`ReleaseInspectionUnlessLive`).

⚠️ `Pathing`: `ResolveOutcome` risponde `Inspect` per un'unità non comandabile, mentre §4.1 mette la cella prima di ogni
unità non comandabile. È `IMPLEMENTATION DRIFT`, segnalato a #705 e non risolto da #3748. Nel conto alla rovescia di
Unready il tasto destro è Unready e non arriva alla scheda.

### 5.4 `OpenContext`: la forma minima

`OpenContext` è l'unico degli otto esiti che nessuna riga usava prima di questa revisione, e serviva:
un elemento con **più verbi** non si risolve con un click che ne sceglie uno di nascosto. Il puntatore apre
un elenco esplicito, e ogni voce porta con sé la ragione per cui è o non è disponibile.

```text
D1 — PORTA LABORATORIO
Stato: CHIUSA

[ APRI ]          disponibile
[ FORZA ]         MissingCapability
[ OVERRIDE ]      Blocked
```

Hover su un verbo mostra **cosa cambierebbe** senza applicarlo. I reason code passano dallo stesso filtro
di §6.1 prima di raggiungere il widget: un motivo che rivela stato privato viene degradato, non mostrato.
I verbi e i requisiti restano di [`../../gameplay/spec-interazioni-mappa-cp101.md`](../../gameplay/spec-interazioni-mappa-cp101.md)
([#74](https://github.com/DegrassiAaron/refactor-tactics-main/issues/74)): qui si dichiara solo che il
puntatore li **elenca** invece di sceglierli.

### 5.5 `RMB` è un Back, e l'ordine è totale

`Cancel` compare in molte righe di §5.1, e finché resta una colonna della tabella non dice cosa succede
quando due cose sarebbero annullabili insieme. `RMB` applica **la prima voce valida** di questo elenco, e
l'elenco è ordinato:

```text
1. ReactionWindow aperta   -> fallback esplicito, se l'opportunity ne dichiara uno
2. Modal aperto            -> chiudi il modale
3. Inspector pinnato       -> chiudi l'inspector
4. Facing (selettore)      -> chiudi il selettore del verso, senza toccare il piano
5. Verso dichiarato        -> cancella il verso e riapri il movimento (D-367, D-462)
6. Targeting               -> annulla la dichiarazione, torna a Planning
7. Pathing con waypoint    -> rimuovi l'ultimo waypoint
8. Pathing senza waypoint  -> torna a Planning
9. PhaseFocus pinnato      -> PhaseFocus = Auto
10. altrimenti             -> NoOp
```

Due regole che l'ordine da solo non dice:

- **`RMB` non deseleziona mai implicitamente l'unità.** Uscire da un targeting non deve costare la selezione:
  è l'errore che costringe a ricliccare la propria unità dopo ogni ripensamento.
- **`RMB` non tocca un piano già in `LockIn`.** Il Back agisce sulla dichiarazione in corso, non su ciò che
  è stato consegnato.
- **Il verso chiude il movimento** ([D-367](../../decisions/RT_PDR_00_Decision_Log.md), [D-462](../../decisions/RT_PDR_00_Decision_Log.md), [#291](https://github.com/DegrassiAaron/refactor-tactics-main/issues/291)).
  Il verso si sceglie col **secondo click sull'esagono finale**, sul lato puntato (`HandleFacingClick`); da fermo,
  un click sulla propria cella apre prima i sei triangoli. Con un verso dichiarato un click su un'altra cella non
  aggiunge waypoint, e la voce 5 lo toglie per prima. Un click sulla destinazione senza un lato — al centro, sul segno
  del waypoint — **apre la scelta del verso** e non duplica il waypoint ([D-463](../../decisions/RT_PDR_00_Decision_Log.md)).
  🔑 **Col selettore aperto ogni click è una direzione**, verso il lato puntato o verso l'esagono cliccato anche fuori
  dalla cella finale: il movimento resta chiuso finché non si sceglie un verso o la voce 4 non chiude il selettore.
  Fa eccezione un click su un'altra unità comandabile, che resta una selezione. Un lato illegale lascia aperto il
  selettore, e l'hover gira la mesh verso il lato legale sotto il cursore senza toccare il piano.
  Qualunque modifica al percorso — waypoint tolto o restituito,
  troncamento di una riserva o dello `Sneak` — cancella il verso. ⌫ *Il tasto `T` e il ciclo sono usciti dal gioco.*
  ⚠️ **L'ordine e' statico, e lo si dichiara**: il verso si toglie prima di un'azione armata anche quando l'azione e'
  stata armata dopo. Il Back che «disfa l'ultimo gesto» chiederebbe una pila di gesti, che non esiste; e armare chiude
  il selettore, quindi i due gesti non si sovrappongono.
- **«Annulla la dichiarazione» vuol dire anche il piano, se la dichiarazione l'ha già scritto**
  ([D-461](../../decisions/RT_PDR_00_Decision_Log.md), [#3501](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3501)).
  Quando l'azione armata è **la stessa** già nel piano, la voce 6 la disarma: la toglie dalla selezione e dal
  piano, rilascia il tetto di movimento che imponeva, e restituisce i waypoint troncati ([D-444](../../decisions/RT_PDR_00_Decision_Log.md)). Succede a
  un supporto su se stessi, che entra nel piano all'armamento, e a un attacco col bersaglio già dichiarato.
  Se dopo l'azione sono stati posati waypoint, il Back toglie **prima quelli**, uno per volta: disfa l'ultimo
  gesto, e l'azione si disarma al Back in cui non ne restano.
  ⛔ Un targeting **senza** bersaglio esce e basta: un'altra azione già pianificata resta. E un Back che chiude un
  `Facing` non tocca il piano.
- **Una REAZIONE armata si toglie dal piano, dal secondo click sullo slot e dal Back**
  ([D-555](../../decisions/RT_PDR_00_Decision_Log.md), [D-557](../../decisions/RT_PDR_00_Decision_Log.md),
  [#3896](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3896), [#3927](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3927)).
  La toglie dalla selezione **e** dal piano, con la condizione dichiarata che le apparteneva, e la timeline smette di
  disegnarla armata. Il Back (voce 6) segue la stessa regola delle altre azioni: toglie **prima i waypoint posati dopo
  l'armo**, uno per volta, e disarma la reazione al Back in cui non ne restano. Una reazione non riserva il movimento,
  ma dopo averla armata si possono posare waypoint: per un'azione senza bersaglio il click sulla mappa ricade sul waypoint.
  🔑 **Solo se è LEI lo slot che si disarma**, e allora escono solo la reazione e la sua condizione: l'azione principale
  già pianificata, il suo tetto di movimento e i waypoint troncati restano, perché `Reaction` ha il proprio slot e il
  proprio campo. Vale nei due ordini (reazione prima della principale e dopo) e per entrambe le porte.

`BackSpace` segue lo stesso elenco (è già legato a `UndoAction`, `RTPlayerController.cpp:246-247`). `Esc`
pure, con la sola eccezione della `ReactionWindow`: lì non chiude, perché non scegliere è già `HOLD`.

### 5.6 `PhaseFocus` non è un contesto

La voce 9 dell'elenco nomina uno stato che **non** appartiene a §4, e la distinzione conta:

`PhaseFocus ∈ {Auto, Prep, Dash, Blast, Move}` è l'asse dello **scrubbing** — quale fase del proprio piano si
sta guardando. È ortogonale al contesto del puntatore: si può ispezionare la fase `Blast` mentre si posano
waypoint. Non è una quinta fase del turno, non è una modalità di input, e non cambia cosa fa `LMB`.

Owner: [`brief-planning-visuale.md`](brief-planning-visuale.md) e CP 11.6
([#173](https://github.com/DegrassiAaron/refactor-tactics-main/issues/173)). Qui compare per una ragione
sola: è l'ultimo livello che `RMB` smonta prima di diventare `NoOp`, e senza dichiararlo l'elenco di §5.5
sarebbe incompleto.

---

## 6. Le regole che oggi non reggono

**Cinque** voci della matrice **non** descrivono il codice attuale. Sono il lavoro di CP 11.8.

*(Erano tre alla stesura del 2026-08-12. Le due aggiunte il 2026-08-13 — §6.4 e §6.5 — vengono dalla misura
di §2.1 e non da un cambio di scopo: erano già vere, e nessuno le aveva contate.)*

### 6.1 Privacy — un nemico non rilevato non può diventare bersaglio dell'hover

`PlayerTick` fa `GetHitResultUnderCursor` e non filtra per rilevamento; `OnSelect` distingue le unità per
`TeamId`, non per livello di percezione. Finché **E13** non decide, l'unità avversaria è visibile perché è
un Actor nel mondo — e un tooltip su di essa rivelerebbe stato privato.

**Regola**: il resolver di hit **filtra** con `URTHexVisionLibrary` prima di produrre un target. Un nemico
non rilevato si comporta come `EmptyWorld`: nessun highlight, nessun tooltip, nessun bersaglio.
Nessun hover, warning, ghost o Decision Window usa mai intenti avversari privati: i warning si costruiscono
su stato **pubblico** più intenti della **propria** squadra.

> ⚠️ **`CONTRACT CONFLICT`, registrato il 2026-10-06 con [D-466](../../decisions/RT_PDR_00_Decision_Log.md).**
> «Si comporta come `EmptyWorld`» non è ciò che fa il codice, e non è ciò che la privacy chiede dove una cella
> vuota risponde con un esito. Un nemico velato non è pickabile (`ARTUnit::RefreshComponentVisibility` ne spegne
> la collisione, `RefactorTactics.Veil.HiddenEnemyIsNotPickable`), quindi il click cade sulla cella su cui sta;
> `RefactorTactics.Pointer.VeiledUnitIsIndistinguishableFromEmptyGround` asserisce la stessa parità sul solo esito
> del router. D-466 punto 2 decide il **click** in `Targeting` / `Unit`: come la cella vuota, in entrambi i rami.
> Nella riga `EnemyUnit` non rilevata di §5.1 restano diversi da quelli di una `Cell` l'Hover in ogni contesto,
> l'RMB fuori da `IdleSelection`, e il click in `Planning` / `Pathing` (`NoOp` contro il waypoint) e in
> `Targeting` / `Cell` (`NoOp` contro il bersaglio a terra): la lettura che la privacy impone è «come la cella su
> cui sta», ma la correzione di quelle celle chiede una decisione propria. ⏱️ *Il paragrafo qui sopra descrive il
> codice del 2026-08-12: oggi `DispatchUnitClick` passa al router anche l'osservazione, e la collisione di
> un'unità velata è spenta.*
>
> ➕ *2026-11-30 ([#3512](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3512)): in `Targeting` l'area sotto il cursore e il segno del rifiuto trattano un nemico velato come la cella su cui sta, campo per campo (`RefactorTactics.HoverTarget.AnUnknownEnemyIsAnEmptyCell`): per loro l'Hover non è diverso da quello di una `Cell`.*

### 6.2 Il ghost di un alleato è sola lettura

Non esiste oggi, perché la Ghost Timeline (CP 11.5/11.6) non ha ancora un view model. La regola va fissata
**adesso** perché è più facile scriverla che toglierla dopo: un `AllyIntentGhost` si ispeziona e non si
modifica da chi non ne è owner, salvo comandi di coordinazione **esplicitamente previsti** — che in v0.1
non esistono.

### 6.3 L'HUD deve consumare il puntatore

Oggi il Canvas HUD non registra hitbox (`AddHitBox` non compare in `Source/`), quindi **ogni** click passa
al mondo. Con lo Screen HUD di CP 11.7 (`#613`) i widget UMG intercetteranno l'input da soli, e il problema
diventa il suo opposto: garantire che l'input consumato **non** raggiunga anche il mondo. La precedenza di
§4 va resa esplicita e coperta da test, non lasciata al comportamento di default di Slate.

### 6.4 ✅ Chiusa — un'abilità era sempre armata, quindi non esisteva un neutro

`SelectedAbilityIndex` nasce a `0` (`RTUnit.h:170`) e le sole scritture lo portano su un altro indice valido
(`ARTUnit::SelectAbility`, chiamata dagli hotkey `1`–`4`). Non c'è alcun percorso che lo riporti a
`INDEX_NONE`. Conseguenza diretta, e verificabile in PIE: **cliccare un nemico pianifica sempre qualcosa** —
lo slot `0` di quell'eroe — e il giocatore non l'ha armato, l'ha trovato armato.

È il motivo per cui l'incoerenza che questo documento portava nella propria §5.1 era reale: l'hover su un
nemico diceva `Inspect`, il click faceva `Confirm`. [D-128](../../decisions/RT_PDR_00_Decision_Log.md) la chiude
scegliendo il lato dell'affordance — in `Planning` il click **ispeziona**, e per bersagliare bisogna armare.

✅ **Consegnata il 2026-08-13 sera.** `SelectedAbilityIndex` nasce a `INDEX_NONE`, `ARTUnit::SelectAbility`
accetta `INDEX_NONE` per disarmare, e `RMB` ci torna dal livello `Declaration` di §5.5. Coperta da
`PlayerInput.NeutralEnemyClickDoesNotPlan`, che porta **nello stesso test** la controprova del percorso
rapido: armata l'azione, lo stesso click pianifica. Senza quella metà il test passerebbe anche con un
controller che non sa più bersagliare nulla.

⚠️ Lo stato neutro è **portante in tre punti**, e la verifica di mutazione lo mostra: riportare il default a
`0` fa cadere tre test, non uno — il click neutro, la dichiarazione di facing e l'ordine del Back.

### 6.5 ✅ Chiusa — tre dichiarazioni che il resolver sapeva eseguire e il giocatore non sapeva chiedere

Bersaglio a cella, bordo di copertura e rotazione dichiarata avevano regole, consumo nel `TurnManager` e
test, e nessun produttore nel gioco (§2.1): tre pezzi di gameplay già pagati, inerti in partita e verdi
negli scenari.

✅ **Consegnati il 2026-08-13 sera** ([#737](https://github.com/DegrassiAaron/refactor-tactics-main/issues/737)):

| Modo | Produttore | Copertura |
|---|---|---|
| `Targeting`/`Cell` | `ARTPlayerController::HandleTargetCell` | `PlayerInput.TargetCellProducesPlannedAttackCell` |
| `Targeting`/`Edge` | `ARTPlayerController::HandleTargetEdge` | `PlayerInput.TargetEdgeProducesPlannedCoverEdge` |
| `Facing` | `ARTPlayerController::HandleFacingSector` | `PlayerInput.FacingSectorProducesPlannedFacing` · `PlayerInput.IllegalFacingIsRejectedNotCorrected` |

Il `TargetKind` è **derivato dal catalogo** (`URTPointerLibrary::TargetKindForAction`), non un campo nuovo:
`StructureOp != None` → `Edge`, `PredictiveTargeting != None` → `Cell`, `Shape == Area` → `Cell`, altrimenti
`Unit`. Aggiungere un campo al dato avrebbe creato una seconda fonte di verità accanto a quelle che lo dicevano già.

> ⚠️ **La riga della predittiva è arrivata dopo, con [#4088](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4088)
> (2026-11-12).** Fino ad allora `Hero.Ivrin.InterceptShot`, `Shape::Single`, chiedeva un'unità: il click sulla
> cella diventava un waypoint, quello sul nemico un bersaglio-unità che il turno non arma. Misurato da
> `Predictive.PlayerLocksTheCellItClicks` e `Predictive.PlayerClickOnAUnitLocksItsCell`. Con una predittiva armata,
> anche il click sulla mesh di un'unità che il giocatore non comanda va alla sua cella (§4.1, conseguenza 2); una
> propria la seleziona, come per le aree. ⚠️ Le aree restano com'erano: sulla mesh di un'unità mirano l'unità, ed è una
> deriva dalla conseguenza 2 dichiarata in `HandleClickOnUnit` e pinnata da `PlayerInput.AnAreaOnAUnitMeshStillAimsTheUnit`. ➕ *2026-11-30: l'area sotto il cursore di [#3512](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3512) segue il click ([D-128](../../decisions/RT_PDR_00_Decision_Log.md)) e quindi eredita questa deriva: lo dice la riga `Cell` / `Targeting` / `Cell` di §5.1.*

> ✅ **E l'asimmetria delle capability si è chiusa da sé.** `RTScenarioSession.cpp` dichiarava
> `PredictiveAction` disponibile con la motivazione *«un canale che il gioco ha già»*, **falsa** alla misura
> della mattina. Ora il canale esiste, il verde di quei quattro scenari dice qualcosa di vero sul giocatore,
> e il commento è stato riscritto con la storia intera invece che con la sola conclusione.
>
> ⚠️ **Non per la predittiva, misurato il 2026-11-12 ([#4088](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4088))**: `InterceptShot` chiedeva un'unità, e il giocatore non
> arrivava a `HandleTargetCell`. Per lei il verde di `PredictiveAction` dice il vero sul giocatore solo da #4088
> (`Predictive.PlayerLocksTheCellItClicks`).
>
> ✅ **E `DeclaredRotation` è entrata fra le capability la sera stessa**, con la chiave `facing` in
> `FRTScenarioIntent` e i due scenari che dimostrano la rotazione dichiarata sul percorso reale
> (`Spec.Facing.IllegalDeclaredRotationIsRejected` e `Spec.Facing.StationaryDeclaredRotationApplies`).
> Era l'ultima delle tre asimmetrie storiche di quell'elenco: non ne resta nessuna aperta.
>
> 🔴 **Un buco trovato misurando, non supponendo**: togliendo la capability i due scenari passano a
> `BLOCKED` e la suite resta **verde**. `RefactorTactics.Scenario.DeclaredRotationScenariosPass` pinna
> l'esito a `Pass` — la stessa disciplina di #601 per la reazione. Quando una capability atterra, l'ancora
> va scritta **nello stesso commit**.

### 6.6 ⛔ Aperta — il giocatore non può cambiare unità dalla tastiera, e l'ordine di dichiarazione non è nella matrice

> Issue: [#3145](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3145).

Misurato il **2026-09-15** su `main` @ `b0d7de96`, da uno spec panel sull'atto del giocatore.

> 🔄 **2026-10-10 — il punto (1) qui sotto è superato, e resta scritto come misura di allora.**
> - Il ciclo esiste dal 2026-09-15 ([D-421](../../decisions/RT_PDR_00_Decision_Log.md), `ARTPlayerController::CycleSelection`). Lo ancora `PlayerInput.SelectionCycleVisitsOwnUnitsInStableOrder`, che fino al 2026-10-10 si chiamava `TabCyclesOwnUnitsInStableOrder`.
> - Dal 2026-10-10 il tasto è **`N`**, perché `Tab` apre la vista strategica ([D-488](../../decisions/RT_PDR_00_Decision_Log.md) (3), [#1774](https://github.com/DegrassiAaron/refactor-tactics-main/issues/1774)). Le due sedi sono `ARTPlayerController::CycleSelectionHotkey` e `StrategicViewHotkey`, pinnate sul contesto reale da `PlayerInput.StrategicViewIsOnTabAndSelectionCycleOnN`.
> - Dove sotto si legge `TAB` come tasto del ciclo, oggi vale `N`.
> - Resta aperto il punto (2), l'arco `Targeting → Pathing`, con il resto di [#3145](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3145).

**(1) Nessun ciclo di selezione.** `git grep -n "EKeys::Tab" -- Source/` non stampa nulla: la sola via per
cambiare unità è cliccarla nel mondo (`SelectAction`) o nel roster HUD (§5.2). ⚠️ **Non è una comodità
mancante**: [`progettazione-hud.md`](progettazione-hud.md) §47-bis.2 chiede *percorso tastiera e controller
equivalente a quello del mouse* per ogni Decision Window, e la selezione dell'unità è il primo gesto di
ognuna. La forma proposta, che resta da decidere:

```text
TAB        la propria unità successiva fra quelle VIVE e che non hanno DICHIARATO il piano
ordine     id stabile — mai l'ordine di iterazione degli Actor
armato     lo stato di targeting dell'unità lasciata è CONSERVATO
Enter      dichiara (e ritratta) «ho deciso le mosse di questa unità»
```

> ✅ **Il filtro ha un soggetto dal 2026-09-15**, e prima non ce l'aveva. La stesura di questa voce diceva
> «non ancora in lock-in», ma il lock-in è del **turno** (`ARTTurnManager::LockInAndResolve`) e `ARTUnit` non
> portava alcuno stato di dichiarazione conclusa. Decisione d'autore: lo stato è **dichiarato**, non derivato
> dai campi `Planned*` — `ARTUnit::bTurnPlanDeclared`, implementato in
> [#3149](https://github.com/DegrassiAaron/refactor-tactics-main/pull/3149).
>
> 🔑 **Il caso che ha deciso**: un'unità che ha scelto di **non fare niente** è conclusa quanto le altre, e
> nessuna formula sui campi la distingue da una che non è stata ancora guardata.
>
> ⛔ **`Enter` non è `SpaceBar`**: quello chiude il turno per tutti, questo chiude la dichiarazione di una
> unità e non risolve niente. La matrice di §5.5 non cambia.

🔴 **L'ordine stabile è un requisito, non uno stile**: un ciclo che dipendesse dall'iterazione degli Actor
renderebbe non riproducibile un input di planning — la disciplina per cui `FRTActionInstance` porta un
`SourceUnitId` intero e non un pointer.

⚠️ **E «conserva l'armato» ha un prezzo che va pagato nello stesso lavoro**: un'unità può restare in
`Targeting` mentre il giocatore ne guarda un'altra, e quello stato riemerge al commit. L'HUD deve dire
**quali unità hanno una dichiarazione incompleta** prima del lock-in, o `TAB` diventa un modo silenzioso di
perdere un turno.

**(2) La matrice non dice in che ORDINE si dichiara.** §5.1 dice cosa fa un click in ciascun contesto, ma
non che dopo aver confermato un bersaglio si **torna a poter posare waypoint**: l'arco
`Targeting → Pathing` non compare in §4, e oggi `HandleClickOnCell` esce dal ramo `Targeting` con un
`return` (`RTPlayerController.cpp:1917-1930`). L'arco proposto:

| Da | Input | A | Effetto |
|---|---|---|---|
| `Targeting` | `LMB` su bersaglio legale | `Pathing` | bersaglio scritto; il movimento resta dichiarabile |

⛔ **Non tocca il `RMB`**: §5.5 resta parola per parola, e il movimento resta su `LMB` — la variante
«`RMB` = muovi qui» è stata esaminata il 2026-09-15 e **scartata**, perché `Esc` è già `PauseAction`
(`RTPlayerController.cpp:609`) e il targeting resterebbe senza uscita sul dispositivo in uso.

⚠️ **Ciò che succede ai waypoint quando il profilo cambia NON è di questa voce**: lo possiede
[#1410](https://github.com/DegrassiAaron/refactor-tactics-main/issues/1410) (*«il percorso già disegnato
deve reagire al cambio di profilo»*), ed è in review in
[#3124](https://github.com/DegrassiAaron/refactor-tactics-main/pull/3124), che ha scelto il **reset** con la
motivazione di [D-070] — il percorso si ridichiara.

---

## 7. Definition of Done

*(Spuntate il 2026-08-13 sera. Le caselle aperte portano **chi** le blocca: nessuna è aperta per mancanza di
tempo.)*

- [ ] La matrice §5 è completa e ogni combinazione rilevante produce uno degli otto esiti dell'elenco chiuso — ⏳ manca la parte HUD (§5.2) e `OpenContext`
- [ ] Le precedenze `Modal/Reaction UI > HUD > world tactical hit` sono esplicite nel codice, non implicite — ⏳ **#613**: senza hitbox UMG non c'è nulla che consumi il puntatore
- [x] Il resolver di hit restituisce un **target logico** (`FRTCellId` · `UnitId` · StableObjectId), mai una decisione di gameplay — `URTPointerLibrary::ResolveTarget`
- [x] Il `PlayerController` usa un **contesto esplicito** (§4); niente cascata di `if` sul tipo di Actor colpito — `GetPointerContext()`, derivato
- [x] Esiste uno stato **neutro**: entrando in Planning nessuna abilità è armata, e il click su un nemico ispeziona ([D-128](../../decisions/RT_PDR_00_Decision_Log.md), §6.4)
- [x] `Targeting` porta un `TargetKind` dichiarato dall'azione (§4), non una modalità che il giocatore sceglie a parte
- [x] La precedenza **intra-mondo** di §4.1 è esplicita: in `Pathing` la cella vince sulla mesh di porta/ponte/hazard, e in `Targeting`/`Cell` vince sull'unità che la occupa — ⚠️ *2026-11-30: il codice ne devia per un'area cliccata sulla mesh di un'unità, che mira l'unità: è la deriva dichiarata di §6.5, che §5.1 riprende per l'hover di [#3512](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3512)*
- [ ] Un oggetto multi-mesh (porta a segmenti, ponte ad archi) risolve all'**oggetto logico intero** — 🟡 il resolver ha il ramo `Object`, ma nessun produttore di candidati lo popola: serve il raycast di `OnSelect` che riconosca gli elementi logici (**#74** per le porte)
- [ ] Un elemento con **più verbi legali** produce `OpenContext`, non un `Confirm` che ne sceglie uno implicitamente — ⏳ **#74** (i verbi) + **#613** (il contenitore)
- [ ] Click-through HUD → mondo coperto da test — ⏳ **#613**
- [x] `RMB` segue l'**ordine totale** di §5.5, non deseleziona mai l'unità e non tocca un piano già `LockIn`
- [ ] Hover su nemico **non rilevato** non produce target né tooltip che riveli dato privato
- [ ] Hover e click su `AllyIntentGhost` non consentono modifica dell'intento alleato
- [ ] Door, Cover, Bridge e Objective risolvono l'**oggetto logico** e chiedono la legalità ai servizi di §3
- [ ] Durante `ResolutionPlayback` le sole scelte di gameplay possibili sono le Decision Boundary autorizzate da E14
- [ ] Ogni rifiuto porta un **reason code**: `Blocked` senza motivo è un difetto, non un esito — 🟡 i tre produttori nuovi lo dicono (`UE_LOG` con la ragione); i rami preesistenti di `OnSelect` no, e il reason **a schermo** è **#613**
- [x] `PIE-V01-POINTER` registrata in [`test-manuali-pie.md`](../test-manuali-pie.md) — registrata; ⏳ **non ancora eseguita**

### Test automatici minimi

`RefactorTactics.PlayerInput.*`:

- `HUDConsumesPointerBeforeWorld`
- `HiddenEnemyCannotBecomeHoverTarget`
- `AllyGhostIsReadOnly`
- ~~`PlaybackRejectsPlanningInput`~~ — ✅ **esiste dal 2026-09-06** ([#2518](https://github.com/DegrassiAaron/refactor-tactics-main/issues/2518)), come `RefactorTactics.HexMatch.PlaybackRejectsPlanningInput`
- `ReactionWindowOwnsInputPriority`
- `LogicalMapObjectResolvedFromStableId`

⛔ **Nessuno dei CINQUE ancora barrati qui sopra esiste** (erano sei fino al 2026-09-06), ed e' scritto qui perche' il `✅` che segue riguarda **altri**
test e la vicinanza inganna. Restano il perimetro DA SCRIVERE — lo dice gia' il `⏳` in fondo alla sezione,
ma **dopo una tabella intera**, e chi legge in diagonale prende il `✅` per una spunta su questi.

⚠️ **Ognuno porta chi lo blocca, e non e' mancanza di tempo**: `HiddenEnemyCannotBecomeHoverTarget` e'
una **feature travestita da test** (l'hover non passa da nessun filtro di percezione, ed e' la privacy di
§6.1), e quattro attendono un owner: `#613`, CP 11.5/11.6, `E14`, `#74`.

✅ **`PlaybackRejectsPlanningInput` non e' piu' fra i mancanti** ([#2518](https://github.com/DegrassiAaron/refactor-tactics-main/issues/2518),
2026-09-06), come `RefactorTactics.HexMatch.PlaybackRejectsPlanningInput`. 🔑 **E la diagnosi scritta qui era
per meta' sbagliata**: diceva *«nessuno consuma `ResolutionPlayback` per rifiutare l'input»*, ed era vero ma
minore del vero — **nessuno lo produceva**, per il difetto registrato nella riga 2 della tabella di §2.2. La
feature che il test aspettava erano quindi DUE, e la piu' piccola stava a monte: far derivare il contesto da
`IsResolving()` invece che da una fase che non si muove.

⚠️ **Riparare il produttore NON ha «risvegliato» i consumatori, e dirlo sarebbe stato falso** (code review):
`ResolveBack` ha un chiamante di produzione (`ApplyBack`) e ora lo esercita davvero, ma `ResolveTarget` non ne
ha **nessuno** — solo dichiarazione, definizione e test — quindi resta codice morto anche adesso. Chi lo
collega e' un lavoro suo, non un effetto di questa correzione. ⛔ Scriverne uno adesso darebbe un
test **verde su un percorso che nessuno esercita**, che e' esattamente la classe di difetto gia' registrata
qui sopra.

➕ **`ResolveTarget` ha un chiamante di produzione dal 2026-09-12** ([#3063](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3063)): `ARTPlayerController::HandleClickOnCell` costruisce i candidati e gli chiede il bersaglio, e da li' il click del giocatore raggiunge `HandleTargetCell`. ⚠️ **È una fetta sola, dichiarata**: solo `Targeting`/`Cell` cambia strada, ogni altro contesto ricade sul waypoint come prima. Restano a [#705](https://github.com/DegrassiAaron/refactor-tactics-main/issues/705) la precedenza `Modal/Reaction > HUD > mondo`, il click-through HUD, il ramo `Object` e i reason a schermo — e con essi la voce *«contesto esplicito»* della sua DoD, che resta **parzialmente** eseguita.

✅ **Due di quegli otto ora esistono** — [#1766](https://github.com/DegrassiAaron/refactor-tactics-main/issues/1766),
2026-09-01, scritti perche' erano i soli che si posassero su comportamento **gia' esistente**:

- `HoverNeverCommits` — costruisce uno stato deciso (selezione, waypoint, bersaglio, facing dichiarato),
  muove l'hover su celle che sarebbero candidati plausibili per ciascuno, e pretende che nulla si muova.
  Verifica di mutazione: `SetHoveredCell` che azzera il bersaglio di ogni unita' lo fa cadere, e **solo lui**;
- `RightClickCancelsPreviewOnly` — il passo indietro smonta **un livello per volta** e a mani vuote non fa
  niente. Verifica di mutazione: un `Pathing` che esce dal contesto invece di togliere un waypoint lo fa
  cadere insieme agli altri due test del tasto destro, perche' quella regola ha **tre** guardiani da
  angolazioni diverse.

✅ **I dieci qui sotto sono un elenco DIVERSO, e questi esistono davvero** — scritti il 2026-08-13 sera,
ognuno per una regola nuova, tutti verdi e tutti passati per la verifica di mutazione:

| Test | Regola |
|---|---|
| `NeutralEnemyClickDoesNotPlan` | D-128, §6.4 — e nello stesso test la **controprova**: armata l'azione, lo stesso click pianifica |
| `PathingCellWinsOverDoorMesh` | §4.1 conseguenza 1, con la controprova che in `Planning` la stessa porta è invece l'oggetto giusto |
| `TargetCellIgnoresOccupyingUnit` | §4.1 conseguenza 2, con la controprova su `TargetKind::Unit` |
| `GhostIsNeverAGameplayTarget` | §4.1 conseguenza 3 |
| `RightClickBackFollowsTotalOrder` | §5.5 — tutti i livelli montati insieme, si verifica che cada il più prioritario |
| `RightClickNeverDeselects` | §5.5 — la regola che si nota solo usando il gioco |
| `TargetCellProducesPlannedAttackCell` | §6.5 — il produttore, più il rifiuto fuori portata che **non** distrugge il piano precedente |
| `TargetEdgeProducesPlannedCoverEdge` | §6.5 — il produttore |
| `FacingSectorProducesPlannedFacing` | §6.5 — il produttore |
| `IllegalFacingIsRejectedNotCorrected` | §6.5 — **nessuna correzione silenziosa**; la direzione illegale si **cerca** interrogando `LegalFacings`, non si hardcoda |

> ⚠️ **`ArmedAbilityThenEnemyClickPlans` non esiste come test a sé**, ed è deliberato: vive come seconda metà
> di `NeutralEnemyClickDoesNotPlan`, dove condivide il setup e dice la cosa che conta — che il neutro **non**
> ha allungato il percorso rapido. Un nome in meno nell'elenco, la stessa proprietà verificata. È scritto qui
> perché un elenco di nomi attesi che non corrisponde alla suite è esattamente il difetto che il gate `G3` ha
> già pagato due volte.

⏳ **Restano da scrivere, e ognuno porta chi lo blocca**: gli otto originali qui sopra (HUD, privacy,
playback, `ReactionWindow`) più `MultiVerbElementOpensContext` (§5.4, dipende da **#74** e **#613**).

> ⚠️ Il campo `tests` di `RT-FEAT-UI-POINTER-INTERACTION` nel Feature Registry elenca ora **solo i dieci che
> esistono**: `validate` tratta un pattern senza corrispondenza come errore, non come avviso, e ha ragione.
> I nomi entrano nel registro quando entrano i test — mai prima.

> I test vivono sul percorso **headless**: `HandleClickOnCell` / `HandleClickOnUnit` sono già separate dal
> raycast proprio perché la decisione sia verificabile senza viewport (`RTPlayerController.h:110-123`). Il
> contesto di §4 va sullo stesso lato del confine.

### Scenari

`Visual.UI.SelectMoveCancel` · `Visual.UI.TargetEnemyConfirmCancel` · `Visual.UI.DoorHoverAndInteract` ·
`Visual.UI.AllyIntentInspectReadOnly` · `Visual.UI.ReactionWindowPreemptsWorldInput` ·
`Spec.Privacy.HiddenEnemyHoverNoLeak`

Sono `planned` nel Feature Registry: nessuno dei sei si può scrivere prima che il contesto esista, perché
l'oracolo è l'esito della matrice e oggi l'esito non è dichiarato in nessun formato leggibile da uno
scenario.

---

## 8. Dipendenze e file

**Dipende da**: `#77` (CP 11.1, contenuto HUD) · `#613` (CP 11.7, Screen HUD e view model).
**Consumer**: `#172` (CP 11.5, ghost e facing) · `#173` (CP 11.6, `PhaseFocus` di §5.6) ·
`#291` (produttore dell'input di rotazione) · `#737` (i tre produttori di §6.5) ·
`#74` (CP 10.1, i verbi che `OpenContext` elenca in §5.4).
**Vincolato da**: E13 per §6.1 · E14 per `ReactionWindow` · E23 (`#324`) per l'identità stabile degli
oggetti multi-mesh di §4.1.

File coinvolti: `Player/RTPlayerController.*` · eventuale `Player/RTPointerInteraction*` ·
view model e UMG di CP 11.7 · servizi `Map/`, `Pathfinding/` esistenti · `ScenarioHarness/` ·
questo documento.

## 9. Rapporto con gli altri documenti

- [`progettazione-hud.md`](progettazione-hud.md) — **cosa mostra** l'HUD (§4.1 Screen, §4.2 Tactical Overlay,
  §18 Target/Hover Inspector). Questo file dice **cosa fa il puntatore**: i due non si sovrappongono.
- [`brief-planning-visuale.md`](brief-planning-visuale.md) — ghost e timeline, consumer di §5.1.
- [ADR-0004](../../decisions/adr-0004-finestre-di-reazione.md) — la `ReactionWindow` di §5.3.
- [`spec-hover-cella.md`](spec-hover-cella.md) — `HISTORICAL`, provenienza dell'hover (§1).
- [`scenario-map.md`](../tooling/scenario-map.md) — classe dei sei scenari di §7.
- [`../../gameplay/spec-interazioni-mappa-cp101.md`](../../gameplay/spec-interazioni-mappa-cp101.md) — i **verbi**
  che `OpenContext` elenca (§5.4). Il puntatore li mostra; non li definisce e non ne giudica i requisiti.

### Provenienza della revisione 2026-08-13

Due sorgenti proponevano un secondo owner per questa stessa superficie, a un percorso diverso e con una
nomenclatura parallela (`PointerMode`, `RefactorTactics.UI.Mouse.*`, `PIE-V01-MOUSE-INTERACTION`). Non sono
stati adottati come documenti: **una superficie ha un owner**, e questo file lo era già dal 2026-08-12. È
stato recepito il loro contenuto — §2.1, §4.1, §5.4, §5.5, §5.6, §6.4, §6.5 e le otto righe nuove della
matrice — dentro la nomenclatura che il repository usa già.

Gli originali sono in [`../../archive/src/design`](../../archive/src/design/) per provenienza:
`2026-08-13-mouse-world-ui-interaction.md` e `2026-08-13-mouse-interaction-integration-plan.md`. Servono a
ricostruire *da dove* nasce una regola, non a deciderla.
