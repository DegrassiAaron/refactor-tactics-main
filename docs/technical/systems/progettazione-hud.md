# RefactorTactics — Progettazione HUD

**Documento:** `progettazione-hud.md`  
**Stato:** consolidato iniziale per progettazione visuale e implementazione UMG  
**Target:** PC-first, 1920×1080 come riferimento primario  
**Engine:** Unreal Engine 5, patch bloccata dalla milestone corrente  
**Ambito:** HUD screen-space, componenti UI, stati adattivi, criteri per asset e handoff a Unreal

> 📄 **Input dichiarato dal 2026-11-08** ([D-591](../../decisions/RT_PDR_00_Decision_Log.md) (4)): la grammatica visiva del «Master Game Design Document»
> dell'autore ([`research/handoff/master-game-design-document-input-2026-11-08.md`](../../research/handoff/master-game-design-document-input-2026-11-08.md) §6:
> forme per fase, glifi per elemento, Syntax Ring, Wireframe Rule, cut-in, timeline a tracce, bussola sotto i piedi) è materiale di design per questo
> documento e per i riferimenti di E52.1, **non** una regola: le fasi sono cinque (non quattro), gli elementi sono i dodici di D-588 (non nove),
> i settori sono il righello di D-303. Dove il GDD diverge dal contratto, governa il contratto.
>
> ➕ **2026-11-13 — Action Point** ([D-613](../../decisions/RT_PDR_00_Decision_Log.md), [D-612](../../decisions/RT_PDR_00_Decision_Log.md)): i requisiti
> dell'HUD per il pool di AP di [ADR-0011](../../decisions/adr-0011-action-point.md) stanno in **§19-bis**. Le sezioni che descrivono una casella per
> fase (§8) o una reazione sola (§11) restano il comportamento in vigore finché E38 non consegna il resolver a lista, e rimandano a §19-bis; il
> costo nello slot (§7.1, §19-bis.2) si può costruire subito, perché `FRTActionDef::ActionPointCost` esiste già.
>
> 📄 **Input dal 2026-11-16** ([D-620](../../decisions/RT_PDR_00_Decision_Log.md) (8a), lettura dell'assistente): il documento «Architettura UI/UX nei
> Giochi Tattici a Turni» dell'autore ([`research/handoff/uiux-giochi-tattici-input-2026-11-16.md`](../../research/handoff/uiux-giochi-tattici-input-2026-11-16.md))
> porta idee di interfaccia che sono **proposte, non requisiti**: reset di una sola fase (§6.8), allerte sulle celle pericolose del percorso (§9, §15),
> aggancio alla copertura migliore contro i nemici visti (sulla `CoverSelection` di D-302), minaccia nemica al passaggio del mouse (§18, §24), laser di
> quota (§20), barra degli AP colorata per fase e prezzo di uno svantaggio mostrato prima del click (§19, §19-bis), icone in bianco e nero per famiglia
> di stato (§38), incastro dell'azione con quelle delle compagne sulla timeline in hover (§8.3), ping sullo spicchio (§23), testi ridimensionabili
> (§47-bis), gamepad e Steam Deck (fuori dal target PC-first dichiarato in testa). La tabella completa con le sedi è nel [referto](../../roadmap/plans/uiux-giochi-tattici-spec-panel-2026-11-16.md) §6.
> ⛔ **Tre idee valgono solo nella forma che rispetta la privacy** (`CLAUDE.md` §7): la minaccia in hover si calcola dalle **capacità note** del
> nemico (portata, kit), mai dal suo intento; il **suono** di un nemico si mostra da eventi risolti, mai dal suo piano (§26); le righe avversarie di
> una timeline si riempiono solo dopo la risoluzione (§8, §17).
> ✅ **Deciso, non proposta**: due compagne non possono scegliere la stessa cella finale, e il click è rifiutato con un motivo nuovo
> ([D-620](../../decisions/RT_PDR_00_Decision_Log.md) (5), [#4138](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4138)). Come mostrarlo è aperto: il lucchetto
> del documento è una proposta. **Non entrano**: il Combo Risk Meter (per ora), il Combo Snap, il Syntax Ring a tre segmenti, il Codex, il Combo Lab, i cinque
> archetipi di HUD e i moduli di debito universali dell'Overclock (D-620 (3)(4)).
>
> ➕ **2026-11-27 — la pianificazione sulla mappa** ([D-635](../../decisions/RT_PDR_00_Decision_Log.md), disegno [`2026-11-27-pianificazione-aree-ed-effetto-design.md`](../../superpowers/specs/2026-11-27-pianificazione-aree-ed-effetto-design.md), epic [#4191](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4191)): la mappa è pulita di norma e le aree sono un bordo luminoso; il bordo del singolo esagono compare a contesto o col tasto; il movimento ha tre fasce; con una skill attiva si vedono celle colpite ed effetto previsto; il tooltip sul nemico cambia righe; il ghost del piano è il personaggio semitrasparente con le icone. 
> ⏳ **Sono in codice le fette 1, 2 e 3.** La fetta 1 ([#4192](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4192), dal 2026-11-28: aree a bordo luminoso, griglia spenta di norma sulle celle in vista, cursore bianco, arco di vista come bordo, tasto `Maiusc`): §3 e §4.2 portano una nota datata che dice che cosa è cambiato e dove, senza riscrivere la sezione. La fetta 2 ([#4199](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4199), dal 2026-11-29: le tre fasce di movimento e l'etichetta del click): note datate in §4.2, §4.2.2, §18.0 e §19-bis.4. La fetta 3 ([#3512](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3512), dal 2026-11-30: le celle colpite sotto il cursore e il segno del bersaglio rifiutato): note datate in §4.2, §4.2.2 e §18.0. Il resto non è ancora in codice (l'effetto sul bersaglio, il tooltip sul nemico, il ghost del piano): le sezioni che lo toccano (§4.2.2 e §18 per lo sguardo, §9 per il ghost, §16 per la certezza) descrivono il comportamento in vigore e si aggiornano con la fetta che lo cambia. A schermo la resa non è stata vista, salvo una prima seduta breve dell'autore sulla fetta 3, il 2026-11-30, che ha giudicato le aree (§4.2): la domanda dell'autore è la voce `PIE-MAP-AREE-BORDO`, la domanda del disegno la voce `PIE-MAP-FASCE-MOVIMENTO`, quella di #3512 la voce `PIE-MAP-AREA-SOTTO-CURSORE`, di [`test-manuali-pie.md`](../test-manuali-pie.md).

---

## 1. Riferimento visuale ufficiale

La style guide visuale di riferimento è il file PNG presente nel repository:

**`docs/technical/img/UI-style-guide.png`**

Riferimento Markdown:

![RefactorTactics HUD Style Guide](../img/UI-style-guide.png)

La tavola di riferimento è una board da **1536×1024** e definisce il linguaggio grafico di base per:

- pannelli;
- pulsanti;
- action slot;
- frame ritratto;
- overlay di stato;
- barre risorsa;
- Ghost Timeline;
- reaction branch;
- delayed action branch;
- icone;
- warning;
- tactical marker.

### Regola di prevalenza visuale

Per la **presentazione grafica**, la style guide PNG è la fonte visiva primaria.

Le regole di gameplay, privacy, risoluzione, certezza e disponibilità dei dati restano invece governate dal codice e dalle specifiche di progetto.

La UI non deve mai inventare uno stato competitivo solo perché una variante grafica esiste nella style guide.

---

# 2. Obiettivo dell'HUD

L'HUD di RefactorTactics deve aiutare il giocatore a:

1. capire immediatamente in quale fase si trova;
2. sapere quale unità sta modificando o osservando;
3. costruire un piano senza perdere il contesto della scena 3D;
4. leggere intenti alleati autorizzati;
5. capire rischi, warning e dipendenze;
6. distinguere ciò che è confermato, previsto o incerto;
7. seguire la Resolution senza che l'animazione sembri decidere l'esito;
8. reagire rapidamente alle Fast Reaction;
9. comprendere perché un evento si è risolto in un certo modo;
10. restare leggibile anche quando entrano quota, cover, rumore, visibilità e ambiente.

L'HUD non deve diventare una plancia tattica permanente.

La superficie primaria di gioco resta il **mondo 3D isometrico / three-quarter**.

---

# 3. Principio spaziale fondamentale

La schermata normale deve essere progettata così:

- **la scena, fra le fasce:** la 3D si rende **solo** nel rettangolo che le fasce dell'HUD lasciano libero, circa 61%×63% a 16:9 (il 38% dello schermo) ([D-497](../../decisions/RT_PDR_00_Decision_Log.md), la fascia bassa emendata da [D-549](../../decisions/RT_PDR_00_Decision_Log.md));
- **le fasce attorno:** HUD screen-space, nessuna sovrapposizione con la scena;
- **world-space:** path, AoE, facing, ghost, cone, marker, cover e altri overlay contestuali.

> ⌫ *Fino al 2026-10-11 la prima voce era «**70–80% centrale:** viewport 3D libero», con la 3D a tutto schermo sotto l'HUD. [D-497](../../decisions/RT_PDR_00_Decision_Log.md) l'ha emendata e [#3661](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3661) l'ha attuata: le fasce sono la misura dei loro inquilini in unità Slate (`FRTHudBands`), e arrivare al 70% chiederebbe di ridisegnarli. A 21:9 la scena sale a circa il 45% dello schermo, a 16:10 scende a circa il 36%.

La griglia esagonale è un modello logico, non lo stile grafico dominante della schermata principale.

> ➕ **2026-11-28 — la griglia di norma non si vede sulle celle in vista** ([D-635](../../decisions/RT_PDR_00_Decision_Log.md), [#4192](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4192), disegno [§5.1](../../superpowers/specs/2026-11-27-pianificazione-aree-ed-effetto-design.md)). L'anello di ogni cella, che era sempre acceso ([#1758](https://github.com/DegrassiAaron/refactor-tactics-main/issues/1758)), è spento sulle celle che la squadra vede adesso. Resta sulle celle ricordate (la pianta di [D-520](../../decisions/RT_PDR_00_Decision_Log.md)) e resta com'era su una board senza velo (la modalità Hex Map dell'Editor). Tenendo premuto `Maiusc` sinistro compare ovunque, insieme al bordo sottile di ogni cella delle aree; il codice di piano sul bordo della cella ([D-508](../../decisions/RT_PDR_00_Decision_Log.md)) sulle celle in vista si vede solo col tasto. La sezione non cambia: la griglia restava un modello logico. A schermo non è stato visto: la voce è `PIE-MAP-AREE-BORDO` ([`test-manuali-pie.md`](../test-manuali-pie.md)).

## 3.1 Cosa NON deve occupare permanentemente il centro

Non collocare al centro:

- grossi pannelli;
- minimappa permanente;
- board tattica 2D;
- griglia esagonale decorativa;
- grandi cornici full-screen;
- liste verticali di log;
- schede personaggio estese;
- action queue classica;
- informazioni già leggibili nel mondo.

## 3.2 Vista strategica separata

La vista top-down prodotta durante le prime esplorazioni è utile, ~~ma va considerata una modalità secondaria~~:

**Strategic Overview / Tactical Overview**

Possibili usi:

- lettura generale del campo;
- comparazione intenti alleati;
- analisi multilivello;
- replay;
- spettatore;
- debug.

~~Non è la camera di gameplay standard.~~

> ⌫ *Le due frasi barrate sono superate:* [D-252](../../decisions/RT_PDR_00_Decision_Log.md) *la rende una conseguenza dello zoom e non una modalità, e D-488 la rende la vista isometrica in cui si pianifica.*
>
> 🔑 **2026-10-09 — [D-488](../../decisions/RT_PDR_00_Decision_Log.md): la vista strategica si aprirà con `Tab`** (⏳ non cablato: oggi `Tab` cicla la selezione).
> - **Come si apre.** `Tab` porta lo zoom alla soglia di [D-252](../../decisions/RT_PDR_00_Decision_Log.md) e
>   ritorno, quindi resta una conseguenza della distanza e non una terza modalità.
> - **Cosa cambia.** Al centro la 3D tattica diventa un'isometrica semplificata, quella delle tavole A–F di
>   [`hud-screens-2026-10`](../../research/design/hud/hud-screens-2026-10/SPECIFICA-ZONE.md).
> - **Cosa non cambia.** **L'HUD è lo stesso nelle due viste**: le zone di §6 valgono per entrambe, e in
>   Strategic si pianifica.
>
> Il «come» sta in [`spec-tactical-camera.md`](spec-tactical-camera.md) §5.

---

# 4. Architettura visuale dell'interfaccia

Il sistema visivo è diviso in quattro layer.

## 4.1 Screen HUD / UMG

Contiene:

- turno;
- fase;
- timer;
- objective;
- team roster;
- selected unit;
- HP / shield / risorse;
- action dock;
- Ghost Timeline;
- warning;
- combat log;
- conferma piano;
- playback controls;
- notifiche di sistema.

## 4.2 Tactical World Overlay

Contiene elementi proiettati o ancorati nel mondo 3D:

- cell hover;
- reachable cells;
- movement path;
- waypoint;
- destination;
- Dash trajectory;
- target line;
- AoE;
- friendly-fire cells;
- facing;
- legal facing alternatives;
- Overwatch cone;
- cover relation;
- hazard;
- Action Ghost;
- last contact;
- sound contact.

Questi elementi **non devono essere realizzati come grandi widget HUD statici**.

> ➕ **2026-11-28 — le aree sono un bordo luminoso, e il cursore è un bordo di cella** ([D-635](../../decisions/RT_PDR_00_Decision_Log.md), [#4192](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4192), disegno [§5.1](../../superpowers/specs/2026-11-27-pianificazione-aree-ed-effetto-design.md)). Nell'elenco qui sopra `reachable cells`, `AoE` e `friendly-fire cells` non sono più contorni per cella, e lo stesso vale per le aree che l'elenco non nomina e il codice disegna: le aree di movimento del nemico a fuoco, i tre stati della portata di una skill e l'arco di vista del nemico. Un'area è il suo **perimetro**, un bordo luminoso lungo i lati esterni, senza riempimento e senza i contorni delle celle interne, e il confine fra due aree adiacenti si disegna una volta sola. Le celle colpite e quelle alleate nell'area hanno in più il bordo sottile di ogni cella; lo stesso bordo sottile lo hanno le celle del percorso e quella che blocca il tiro, mentre la linea del percorso, la linea di mira e quella del tiro interrotto restano linee. L'origine dell'attacco è un esagono a sei lati luminosi, nello strato più alto. Il `cell hover` è un bordo di cella sottile **bianco** (era giallo, [D-368](../../decisions/RT_PDR_00_Decision_Log.md)). L'arco di vista del nemico, uno alla volta, è un bordo luminoso davanti alle unità, con la cella del nemico a sei lati luminosi (era una linea a spessore doppio). Colori e significati sono quelli di prima, tranne il cursore, e i tre stati della portata restano dietro le unità. **Tenendo premuto `Maiusc` sinistro compaiono tutti i bordi**: la griglia ovunque e il bordo sottile su ogni cella delle aree; al rilascio, o se l'azione viene annullata, spariscono. È solo presentazione locale. La sezione non si riscrive: dice che cosa è cambiato. A schermo la resa non è stata vista: la domanda dell'autore, *senza tasto, capisci dove finisce ogni area? col tasto, conti le celle?*, è la voce `PIE-MAP-AREE-BORDO` ([`test-manuali-pie.md`](../test-manuali-pie.md)).

> ➕ **2026-11-29 — il ventaglio del movimento ha tre fasce** ([D-635](../../decisions/RT_PDR_00_Decision_Log.md) (3) e (10), [#4199](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4199), disegno [§5.2](../../superpowers/specs/2026-11-27-pianificazione-aree-ed-effetto-design.md)). Con un'unità comandata selezionata e nessuna azione a bersaglio armata, le `reachable cells` dell'elenco qui sopra non sono più un'area sola: si dividono per il costo in Movement Point che il click pagherebbe, cioè i waypoint già posati più il passo fino alla cella. **Gialla** (silenzioso, significato `MovementSilent`, `#FFD60A`) fino al tetto di `Sneak`; **verde** (`Movement`) fino a quello di `Move`; **blu** (corsa, `MovementRun`, `#1464FF`) fino al tetto nudo del primo tratto, quello di `Sprint`; oltre, ogni tratto in più che gli Action Point restanti pagano è una fascia blu **tratteggiata**, con un bordo fra due tratti consecutivi; ciò che gli Action Point non pagano resta rosso cupo (`MovementOverBudget`, [D-627](../../decisions/RT_PDR_00_Decision_Log.md)). Ogni fascia è un perimetro, come le altre aree, e la linea fra due fasce si disegna una volta sola, dal lato della cella della fascia più interna. Con `Sneak` dichiarato si vede la sola area gialla, che è il suo tetto; con il `Withdraw` imposto da un Overwatch armato, la sola area del suo tetto, in verde; con la corsa negata (`Unbalanced`) non c'è la fascia blu e i tratti in più sono verdi tratteggiati; un'unità che non può muoversi tiene la propria cella nella fascia del movimento; con un'azione a bersaglio armata le fasce spariscono e prende il loro posto la portata, come prima. **La fascia gialla informa e non dichiara**: cliccarci senza `Sneak` dichiarato è un movimento normale ([D-425](../../decisions/RT_PDR_00_Decision_Log.md) invariata). Nessuna regola cambia: costi, tetti, tratti e validazione del piano sono quelli di prima. Il ventaglio diviso è `FRTMovementFan` (`Map/Overlay/RTMovementFan.h`), la fascia di un costo la decide `RTMovementBands` (`Player/Overlay/`); l'etichetta del click sta in §4.2.2. I due colori, i tratti in più oltre la corsa blu e tratteggiati, `Withdraw` in verde, i tratti in più verdi con la corsa negata, la cella dell'unità immobile e i due slot alternati dei tratti in più (con quattro o più tratti il bordo fra il terzo e il quarto sta sulla cella esterna) sono letture dell'assistente, elencate in D-635. La sezione non si riscrive: dice che cosa è cambiato. A schermo non è stata vista: la domanda del disegno, *le tre fasce si leggono come tre cose diverse? sai cosa ti costa la corsa prima di cliccare?*, è la voce `PIE-MAP-FASCE-MOVIMENTO` ([`test-manuali-pie.md`](../test-manuali-pie.md)).

> ➕ **2026-11-30 — le celle colpite si vedono sotto il cursore, prima del click** ([D-635](../../decisions/RT_PDR_00_Decision_Log.md) (4), [#3512](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3512), disegno [§5.3](../../superpowers/specs/2026-11-27-pianificazione-aree-ed-effetto-design.md)). Con un'azione a bersaglio armata e il bersaglio non ancora dichiarato, `AoE` e `friendly-fire cells` dell'elenco qui sopra compaiono anche sul bersaglio sotto il cursore, **se e solo se** il click lì dichiarerebbe quel bersaglio ([D-128](../../decisions/RT_PDR_00_Decision_Log.md): l'hover annuncia ciò che il click esegue). Sono le celle che dopo il click si vedrebbero colpite, nella stessa resa — perimetro luminoso e bordo sottile di ogni cella, nel colore dell'attacco e in quello del fuoco amico — e vengono dalle stesse funzioni (`URTHudViewModel::MakeBlastPreviewPlanForEntry`, `URTHexCombatLibrary::MakeBlastPreview`). Sono un'area propria della board (`ARTHexMapActor::SetPreviewHoverHit`, slot `HoverHit` e `HoverAllyHit`), che non scrive l'anteprima del bersaglio dichiarato: la scrive l'arbitro delle aree dalla vista di `RTHoverTarget` (`Player/Overlay/`), che giudica col raggio del click una volta per tick, e l'area si ricalcola solo quando cambia un ingresso dell'arbitro. Il bersaglio segue la strada del click: prima l'unità sul cui corpo sta il cursore, poi la cella; con un'azione a bersaglio unità, sul pavimento dell'esagono l'area non c'è. Solo celle colpite e alleate: l'origine e la linea di mira restano del bersaglio dichiarato. Dopo il click vale l'anteprima dichiarata, e passando su un altro bersaglio l'area sotto il cursore non compare. Un'anteprima dichiarata e un'area sotto il cursore possono stare insieme (un'azione già dichiarata, un'altra armata): sono disegnate uguali; su una cella condivisa con lo stesso significato la cella è della dichiarata, e una cella di fuoco amico di una delle due vince su una colpita. L'area porta la certezza (`Predicted` per un bersaglio unità o per un'origine da scatto pianificato, `RTHoverTarget::IsPredicted`), ma la composizione delle aree a bordo non la legge (lo dice il commento di `FRTAreaBorderRequest::operator==` in `Map/Overlay/RTAreaBorderTypes.h`): a schermo la distinzione non c'è. Dove il click rifiuterebbe non c'è nessuna cella, e parla il segno del rifiuto (§4.2.2). Nessuna regola cambia. Le letture dell'assistente sono elencate in D-635. ⚠️ **Limiti noti**: un bersaglio sul corpo di un'unità attraverso l'arbitro ha un test col corpo iniettato da un host di prova (`RefactorTactics.HoverArea.AUnitBodyTargetLightsItsAreaThroughTheArbiter`), e resta senza test il raggio vero del cursore, che non gira senza finestra; che l'area si spenga a fine partita non lo prova nessun test di cablaggio; e il limite di un nemico rifiutato su un altro piano, in §4.2.2. La sezione non si riscrive: dice che cosa è cambiato. Prima l'hanno vista le tavole `N1`, `N2` e `N3` del banco senza finestra, che non sono la PIE; poi, il 2026-11-30, l'autore ha fatto una prima seduta breve, in una finestra di gioco dal worktree del branch e non nella PIE dell'Editor, e delle aree ha detto «si le aree vengono prese correttamente» ([nota di evidenza](../evidence/3512/seduta-autore-2026-11-30.md)). La domanda di #3512 resta aperta nella voce `PIE-MAP-AREA-SOTTO-CURSORE` ([`test-manuali-pie.md`](../test-manuali-pie.md)).

### 4.2.1 Feedback di combattimento — il cambiamento, non lo stato

La sovrapposizione sopra l'unità (`URTUnitOverlayWidget`, [D-320](../../decisions/RT_PDR_00_Decision_Log.md) · [#2288](https://github.com/DegrassiAaron/refactor-tactics-main/issues/2288)) mostra **lo stato**: nome, vita,
scudo, stati temporanei. Il feedback di combattimento aggiunge il **cambiamento** sopra quello stesso canale
— [#2455](https://github.com/DegrassiAaron/refactor-tactics-main/issues/2455), epic [#2453](https://github.com/DegrassiAaron/refactor-tactics-main/issues/2453).

| Cosa | Dove | Quando |
|---|---|---|
| token di danno (`-17`) | `DamageTokenText`, dentro la sovrapposizione | quando il playback rivela un `Attack` |
| enfasi della barra HP | scala di render di `HealthBar` | insieme al token, **solo se c'è danno** |

🔴 **Il token vive dentro la sovrapposizione, ed è un requisito di privacy prima che di layout.** Il velo di
conoscenza spegne l'intero componente — `ARTHUD::UpdateObserverVeil` → `ARTUnit::SetKnownToObserver` →
`RefreshComponentVisibility` → `OverlayWidget->SetVisibility(bRender, false)` — quindi una cifra ospitata lì
eredita il filtro **per costruzione**. Un widget world-space separato non lo erediterebbe, e un numero sopra
un nemico mai osservato ne rivelerebbe insieme esistenza, posizione e stato ([D-223](../../decisions/RT_PDR_00_Decision_Log.md), `AGENTS.md` §4).
⚠️ E nessun test diventerebbe rosso.

⛔ **La presentazione non applica il danno e non lo deduce.** Il numero è `FRTResolvedEvent::Amount`, mai un
delta osservato sulla barra: dedurre un attacco guardando la vita scendere è uno dei quattro modi in cui
questo sistema fallirebbe in silenzio, elencati in [#2453](https://github.com/DegrassiAaron/refactor-tactics-main/issues/2453).

⚠️ **`Amount` è il danno NOMINALE, non gli HP persi.** Per un `Attack` vale `Hit.Power` — potenza
dell'intento **meno la sola copertura**; Deflect, Guard e Brace agiscono a valle, e lo scudo più a valle
ancora. Un colpo da 30 su un bersaglio in Brace con scudo mostra `-30` mentre la barra scende di meno: è la
convenzione fissata da [#2460](https://github.com/DegrassiAaron/refactor-tactics-main/issues/2460) per `HazardDamage`, tenuta uguale perché i due canali raccontino lo stesso
colpo con lo stesso numero.

🔑 **Il caso `Amount <= 0` ha un comportamento scelto**, non ereditato dal ramo `else` di un `if`. Un colpo
che toglie zero è comunque avvenuto — `URTHexCombatLibrary::CollectHexAttacks` lo dichiara e lo registra — e
si mostra con un'etichetta neutra, distinta dalla cifra. ⛔ La **causa** dello zero non si indovina: può
essere la copertura che assorbe tutto o un'azione senza effetto `Damage`, e l'evento non porta quale delle
due.

**Dove vive il giudizio.** `URTHudViewModel::BuildDamageToken` e `URTUnitOverlayWidget::FadeAlpha` sono
statiche e pure: un `UUserWidget` ha copertura headless zero ([D-320](../../decisions/RT_PDR_00_Decision_Log.md) punto 5), quindi ciò che decide sta
dove un test lo chiama senza costruire un widget. Il widget **posa** il risultato.

**Fuori perimetro in v0.1**: aggregazione dei colpi ravvicinati (v0.3, [#2453](https://github.com/DegrassiAaron/refactor-tactics-main/issues/2453)); il token per
`ERTResolvedEventType::HazardDamage`, che non ha un istante di playback in cui essere giocato — è [#2505](https://github.com/DegrassiAaron/refactor-tactics-main/issues/2505).

### Il fumetto della skill sopra l'unità (`#4025`, [D-582](../../decisions/RT_PDR_00_Decision_Log.md) (3))

Quando il playback mostra un'attivazione, sopra l'unità che la lancia compare per tre secondi il **nome della skill** in un fumetto da grido manga.
Spec: [`2026-11-08-fumetto-skill-design.md`](../../superpowers/specs/2026-11-08-fumetto-skill-design.md) (decisioni A1–A8, regole R1–R11); issue
[#4025](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4025). Solo presentazione: nessun campo entra in `MapState`, snapshot, TurnLog o `StateHash`.

🔴 **Vive dentro la sovrapposizione, come il token, quindi eredita il velo per costruzione.** `SkillCalloutRoot`, `SkillCalloutText` e `SkillCalloutOutline` sono
binding opzionali di `URTUnitOverlayWidget`: il velo che spegne l'intero componente spegne anche il fumetto. `ARTUnit::ShowSkillCallout` non rifà il giudizio —
nessun controllo sul velo, come `ShowDamageToken` — e a monte il playback non fa arrivare a `ShowActivation` un `AbilityActivated` con
`!SourceVerdict.AllowsTeam(ViewerTeamId)` (`ARTTurnManager::BeginPlayback` per Prep e Dash, `URTPlaybackLibrary::BuildBlastSequence` per il Blast). Un secondo
giudizio di visibilità sarebbe una seconda fonte di verità.

🔑 **Il tempo è quello del playback, non del frame: il token va a parete, il fumetto no.** Il widget non misura niente e `NativeTick` non lo tocca. L'orologio è
`ARTTurnManager::SkillCalloutClock`: `ShowActivation` lo dà come `StartAt`, e `ARTTurnManager::SyncSkillCalloutClocks` (da `TickPlayback`, coda della morte compresa)
gli porta il valore a ogni passo. ⚠️ **È un orologio del fumetto e non `PlaybackElapsedTotal`, per una ragione misurata** (review finale di `#4025`): avanza dello
stesso passo e si corregge dello stesso scarto, ma `ConcludeResolution` azzera `PlaybackElapsedTotal` anche alla ripresa dopo una finestra di reazione, e con quel
totale i fumetti accesi prima della finestra tornavano pieni e ingranditi. Il suo si azzera solo all'inizio del playback di un turno nuovo e alla fine vera.
Opacità e scala sono funzioni pure di `Now − StartAt` (`URTHudViewModel::SkillCalloutAlpha` e `SkillCalloutScale`: pop da 1,15 a 1, dissolvenza negli ultimi istanti),
per `SkillCalloutSeconds` (3,0; `0` lo spegne). Ne seguono tre cose:

- **si ferma** quando `TickPlayback` esce prima del sync: pausa del playback (`bPlaybackPaused`, per esempio `K` con `rt.Debug.PlaybackControls 1`) e playback
  trattenuto da una finestra di reazione (`bPlaybackHeldByWindow`); se la velocità del playback scende, dura di più a parete. ⚠️ `ESC` **non** è una pausa del
  playback: apre il menu, che non sospende niente (`RTFrontendNavigator.h`), quindi il fumetto continua, come il playback (`Ruling` della spec, sotto A8,
  revocabile dall'autore);
- **uno step di `Next Action`** lo fa avanzare dello scarto mostrato, perché il sync segue la correzione dello `Step`, che tocca i due orologi insieme;
- **sopravvive alla finestra**: dopo la risposta, se resta playback, il fumetto riprende dal punto in cui si era fermato
  (`RefactorTactics.Playback.SkillCallout.CalloutClockSurvivesTheReactionWindow`; a schermo `NOT RUN`, voce `PIE-HUD-FUMETTO` (i));
- **si taglia solo alla fine vera**: `FinishPlayback` chiama `ClearSkillCallout` **dopo** il ramo `IsResolutionSuspended()`, che è la fine di un *prefisso* su una
  finestra di reazione e non del turno. Il fumetto dell'attivazione nemica che ha aperto la finestra resta quindi visibile e fermo mentre il giocatore decide;
  passa di lì anche `SkipPlayback`. ⚠️ `ClearSkillCallout` chiude la vita e lascia il registro `ARTUnit::LastSkillCallout` (`LastSkillCalloutForTest`), leggibile senza widget.

**Chi grida lo decide `URTHudViewModel::ActionShouts`**, funzione pura sull'`ActionId` ([`D-604`](../../decisions/RT_PDR_00_Decision_Log.md), [#4059](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4059)):
gridano tutte le azioni che il playback mostra tranne `Action.Move`, `Action.Sprint`, `Action.Withdraw` e `Action.Interact`. Gridano quindi l'attacco base e le sue
varianti, le generiche, le coperture, i gadget e i moduli di reazione del loadout, e le skill del kit, comprese quelle che si muovono: il criterio è l'id, non la
base. Gridano anche **le reazioni che scattano**, nel loro momento ([`D-605`](../../decisions/RT_PDR_00_Decision_Log.md)): nel Blast subito dopo il colpo che le ha
innescate (`URTPlaybackLibrary::BuildBlastSequence` le mette nell'atto di quel colpo), il colpo dell'Overwatch nella fase Move quando il bersaglio arriva sulla cella
del colpo, la fuga dal pericolo in una fase Cleanup del playback, dopo il movimento. Le mostra `FRTPlaybackDirector::ShowReaction`, che scrive anche la loro riga
del Registro. ⌫ *Fino a #4059 gridava la sola skill di firma del kit: `BaseActionId` vuoto e azione né generica né d'equipaggiamento (`bIsGenericOrEquipment`,
calcolato con `FindCoreAction` e `FindEquipment`). L'equipaggiamento chiedeva la seconda domanda perché `MakeEquipmentAction` copia dal core una base vuota:
senza, il loadout di default faceva gridare «SPRINKLER» a Muiren (review finale di `#4025`, A7).* Il testo viene dal kit (`ARTUnit::KitDisplayNameFor`); se manca ripiega sull'ultimo segmento dell'id con
`bFromFallback`, e `ARTUnit::ShowSkillCallout` scrive un `Warning` che nomina l'id (R3).

**Un fumetto per unità.** Una seconda attivazione lo sostituisce e riparte da zero, come `PushDamageToken`; unità diverse ne hanno vivi insieme, senza coda né
de-sovrapposizione (A5), e la cadenza del playback non cambia. `ARTTurnManager::SkillCalloutUnits` tiene chi ne ha uno vivo.

**Vista strategica.** Il fumetto è collassato (`ARTUnit::SetStrategicPresentation` lo inoltra al widget); tornando alla vista ravvicinata entro i tre secondi ricompare per il
tempo che resta (seduta visiva del 2026-11-09, anche per un fumetto nato durante la vista strategica). ⚠️ **L'informazione che D-582 (3) vuole nel log a destra oggi non
c'è**: la riga `Attiva:` di `ShowActivation` va solo nel log del motore e in `RecentEvents` (`AddLogEvent`), `GetRecentEventsForTeam` non ha nessun chiamante nei
sorgenti non di test, e il Registro a destra si compone dal `TurnLog` tipizzato, dove il canale testuale non entra. Misurato nella stessa seduta: in vista strategica il
Registro mostra i colpi e nessuna attivazione. La spec (R8) dava quella riga per già presente: la premessa era falsa. Seguito:
[#4033](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4033).

**Layout.** `ARTUnit` porta la `DrawSize` dell'overlay a **220×228** (era 220×90): fumetto, token di danno e riga di stati insieme. Il pivot resta `(0.5, 1)` e un
`TopSpacer` in Fill nel `WBP_RT_UnitOverlay` impila il contenuto in basso: il fumetto **cresce verso l'alto** e non sposta nome e barra; una riga di stati in più spinge su
nome e fumetto. ⚠️ I 228 vengono dalla seduta visiva di `#4025`, a 1920×1080. **Misurato**: a 200, con fumetto, token e una riga di stati insieme, il blocco
nome-barra-stati scendeva di 18 px per ~0,9 s; a 228 il salto è 0 (rimisura a `5167ae133`). **Dedotto, non misurato**: il contenuto di ~218 px (200 + 18). La stima da
metriche dei font, ~190, era troppo bassa; a 1440p e a 4K non c'è misura. Anche la **larghezza** è un vincolo: `SkillCalloutRoot`
ha `MaxDesiredWidth` 190 perché il fumetto nasce a scala 1,15 e 190 × 1,15 = 218,5 ≤ 220; alzare quella scala oltre ~1,157 lo taglia ai lati al primo fotogramma del pop. Il
contorno prende il colore di squadra su `SkillCalloutOutline`, posato dal C++ in `SetOverlayView`: il ponte MCP non sa creare il getter di una variabile-widget nel grafo del
WBP, e un binding scritto lì resterebbe a mano.

## 4.2.2 Lo sguardo all'hover (`#3747`)

Un riquadro sul canvas dell'HUD (`RTHoverBox::Draw` in `UI/HUD/Hover/`, che `ARTHUD::DrawHUD` chiama; ⏱️ *fino al 2026-11-30 il blocco stava in linea in `DrawHUD`*), ancorato alla testa dell'unità (alla sua cella animata in playback) o al centro della cella sotto il
cursore e tenuto dentro il rettangolo della scena (`RTHudLayout::GlancePlacement`), mai sulle fasce. Righe
composte da `URTGlanceLibrary` (testo d'autore del glossario più dati): al massimo quattro righe logiche per un'unità, cinque per
una cella (poi mandate a capo a 48 caratteri: a video possono essere di più); se gli stati non entrano l'ultima riga dice quanti restano fuori. Il verso è spento in
`ResolutionPlayback` finché non è misurato.

Fuori da questa fetta (`DEFERRED`): la **scheda fissata** (F3, [#3748](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3748)),
che sarà un inquilino della colonna destra; i commenti che chiamano «fuga» il kit di un'avversaria aspettano la decisione
d'autore sul §9.3 della spec. La resa è provvisoria (riquadro semplice, non la pelle di `WBP_RT_UnitOverlay`).

> ➕ **2026-11-29 — il riquadro porta anche l'etichetta del click** ([D-635](../../decisions/RT_PDR_00_Decision_Log.md), [#4199](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4199), disegno [§5.2](../../superpowers/specs/2026-11-27-pianificazione-aree-ed-effetto-design.md)). Con un'unità comandata selezionata e nessuna azione a bersaglio armata, quando il cursore è su una cella dove un click muoverebbe l'unità e gli Action Point lo pagano, accanto alla cella compaiono **subito**, senza il ritardo dello sguardo, al più tre righe: `<Movimento, Corsa, Silenzioso o Ripiegamento>: <N> AP`, con `(<k> tratti)` quando i tratti sono più di uno, dove il profilo è quello che il piano avrà dopo il click e `N` il costo dell'intero movimento dopo il click, nel colore della fascia (§4.2); poi, letto dai dati dell'azione, che cosa il profilo comporta (per la corsa oggi `Esposto per 2 turni, nessuna reazione`); poi, solo nella fascia gialla senza `Sneak` dichiarato, `In silenzio con M`. Le righe stanno nel riquadro dello sguardo, con il suo fondo e la sua collocazione dentro la scena: quando lo sguardo compare sulla stessa cella, dopo il suo ritardo, il riquadro è uno solo, con l'etichetta in testa e le righe dello sguardo sotto. Su una cella che gli Action Point non pagano l'etichetta non c'è, e parla il motivo `OverBudget` come prima ([D-631](../../decisions/RT_PDR_00_Decision_Log.md)). Il testo è ASCII, come le altre stringhe del Canvas. Le righe le compone `RTMoveClickLabel` e il riquadro lo disegna `RTHudTextBox` (`UI/HUD/Hover/`). Le parole dell'etichetta, diverse da quelle delle righe degli slot, il costo dell'intero movimento invece della differenza e l'etichetta dentro il riquadro dello sguardo sono letture dell'assistente, elencate in D-635. Nessuno l'ha vista a schermo (il banco di resa non disegna l'HUD): la giudica `PIE-MAP-FASCE-MOVIMENTO` ([`test-manuali-pie.md`](../test-manuali-pie.md)).

> ➕ **2026-11-30 — il riquadro porta anche il segno del bersaglio rifiutato** ([D-635](../../decisions/RT_PDR_00_Decision_Log.md) (4), [#3512](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3512), disegno [§5.3](../../superpowers/specs/2026-11-27-pianificazione-aree-ed-effetto-design.md)). In `Targeting`, con il bersaglio non ancora dichiarato, dove il click rifiuterebbe ciò che sta sotto il cursore, accanto alla cella sotto il cursore compare **subito**, senza il ritardo dello sguardo, una riga sola: un cerchio barrato, disegnato a linee sul Canvas, e la parola del motivo — `Fuori portata`, `Tiro interrotto`, `Altro piano` o `Troppo vicino` — nel colore del testo che compare in basso dopo un click rifiutato. Per `Fuori portata`, in più, una linea tratteggiata dall'origine di mira alla cella sotto il cursore. La regola dei rifiuti mostrati è quella dello slot armato `Invalid` ([D-459](../../decisions/RT_PDR_00_Decision_Log.md), §7), ma il segno tace dove lo slot resta `Invalid`: a bersaglio dichiarato; dove il click accetterebbe (il corpo di un'unità su un piano diverso da quello attivo, che il click bersaglia mentre la cella sotto il cursore, del piano attivo, rifiuta: la board mostra l'area per il corpo); con `Ctrl` tenuto, quando il sinistro è un gesto della camera ([#1772](https://github.com/DegrassiAaron/refactor-tactics-main/issues/1772)); sul corpo di un'unità che il click seleziona invece di mirare, una propria che si comanda o la selezionata. Tace anche a barra in sola lettura, come lo slot. La riga sta nel riquadro dello sguardo: quando lo sguardo compare sulla stessa cella, il riquadro è uno solo con il segno in testa. L'etichetta del click sul movimento e il segno non stanno mai insieme: l'una vive in `Planning` e `Pathing`, l'altro in `Targeting`. Il testo è ASCII. Le regole stanno in `RTTargetRefusalBadge` (`UI/HUD/Hover/`), pure; il disegno in `RTHoverBox::Draw` e `RTHudTextBox::Draw`, che leggono la sola vista che l'arbitro ha posato (`ARTPlayerController::GetHoverTargetView`): nessun giudizio rifatto e nessuna unità letta, quindi un nemico che la squadra non conosce dà lo stesso segno di una cella vuota ([D-225](../../decisions/RT_PDR_00_Decision_Log.md)). Il colore del rifiuto ha ora un posto solo, `RTTargetRefusalBadge::Color()`, e il testo in basso lo legge da lì con lo stesso valore di prima. ⚠️ **Limiti noti, scritti e non corretti**: il rifiuto si giudica sulla cella sotto il cursore, come per lo slot, e il silenzio sul corpo di un'unità che il click seleziona vale per il corpo e non per l'esagono: con un'azione a bersaglio unità, sul pavimento dell'esagono di una propria unità rifiutata il segno compare anche se lì il click non bersaglia ([D-635](../../decisions/RT_PDR_00_Decision_Log.md) (12)); sul piano attivo è la cella dell'unità che il raggio colpisce (`ARTPlayerController::ResolveCellUnderCursor`), quindi sul corpo di un nemico rifiutato il segno compare, e il limite resta per un nemico rifiutato su un piano diverso da quello attivo: col cursore sul suo corpo, mentre la cella del piano attivo sotto il cursore non ha niente da rifiutare, non compaiono né l'area né il segno; la vista che il segno legge col cursore sul corpo di un'unità ha un test attraverso l'arbitro col corpo iniettato (`RefactorTactics.HoverArea.ABodyTheClickSelectsShowsNeitherAreaNorSign`), e resta senza test il raggio vero del cursore, che non gira senza finestra; che il segno si spenga a fine partita non lo prova nessun test di cablaggio. Le letture dell'assistente (il silenzio a bersaglio dichiarato, il segno a linee e non un'icona, il silenzio con `Ctrl` e dove il click accetterebbe, il silenzio sul corpo di un'unità che il click seleziona, il silenzio col puntatore su uno slot della barra o senza un'unità selezionata, il colore in un posto solo) sono elencate in D-635. **Non è stato giudicato a schermo**: il banco di resa non disegna l'HUD, l'autore nella prima seduta del 2026-11-30 ([nota di evidenza](../evidence/3512/seduta-autore-2026-11-30.md)) del segno non ha detto niente, e cerchio, barra, tratteggio e posizioni restano verificati solo leggendo il codice che li disegna. Lo giudica `PIE-MAP-AREA-SOTTO-CURSORE` ([`test-manuali-pie.md`](../test-manuali-pie.md)).

## 4.3 Decision Windows

Finestre temporanee per:

- Fast Action — scelta live come continuazione di una **propria** azione;
- Fast Reaction — scelta live provocata da un evento **esterno**;

  > Sono categorie **distinte** ([D-019](../../decisions/RT_PDR_00_Decision_Log.md)) sulla stessa
  > `DecisionWindow`, e nessuna delle due è una *Delayed Action* (che si decide in Planning e non apre
  > finestre). La v0.1 non definisce ancora una Fast Action concreta.

- Overwatch;
- future decision boundary.

Devono essere compatte, leggibili e rapide.

## 4.4 Information Overlay Modes

Modalità tattiche contestuali:

- Default;
- Movement;
- Threat;
- Visibility;
- Sound;
- Terrain.

`Default` deve restare la modalità più pulita e usata più spesso.

---

# 5. HUD adattivo per fase

RefactorTactics non ha sette HUD indipendenti.

Ha **un unico HUD adattivo** che cambia densità a seconda del compito cognitivo del giocatore.

Ordine concettuale:

`Planning → Prep → Dash → Blast → Move → Cleanup`

Una Reaction non è una quinta fase.

## 5.1 Densità informativa

| Stato | Densità UI | Priorità |
|---|---:|---|
| Planning | Alta | decisione, preview, azioni, warning |
| Prep | Media-bassa | setup e stato |
| Dash | Bassa | mondo e movimento speciale |
| Blast | Bassa | mondo, impatto, VFX, risultato |
| Fast Reaction | Media-alta temporanea | decisione immediata |
| Move | Bassa | posizione finale, facing, cover |
| Cleanup | Bassa | stato persistente e transizione |

---

# 6. Layout base — Planning HUD

## 6.1 Top center

Mostra:

- numero turno;
- fase corrente;
- timer;
- stato del planning;
- progressione logica compatta.

Esempio:

`TURN 04 · PLANNING · 00:21`

> 🔑 **2026-10-09 — [D-479](../../decisions/RT_PDR_00_Decision_Log.md): in Risoluzione l'header mostra la fase
> riprodotta.** Ha quattro celle fisse `PREP · DASH · BLAST · MOVE`. La cella attiva ha quadrato pieno, bordo e
> nome; le altre hanno un cerchio e il testo spento.
> ⚠️ La fase **non** è `FRTMatchHeaderView::Phase`, che è la fase logica e può essere più avanti di ciò che la
> scena mostra: la cella attiva legge un campo proprio della vista. `Cleanup` non ha cella. Da [`D-605`](../../decisions/RT_PDR_00_Decision_Log.md)
> (3) il playback lo riproduce quando una sua reazione, la fuga dal pericolo, è visibile a chi guarda, e in quella fase
> nessuna cella si accende: una quinta cella vuole l'asset `WBP_RT_TurnHeader` e un colore di fase che la palette non ha
> (limite dichiarato della [spec di #4059](../../superpowers/specs/2026-11-11-fumetto-azioni-e-reazioni-design.md) §4).
> ⌫ *Allora: «perché il playback non lo riproduce mai».*
>
> **E a destra di turno, fase e timer, l'obiettivo** ([D-481](../../decisions/RT_PDR_00_Decision_Log.md), §6.3).
> Riferimento visivo: le tavole A–F di
> [`hud-screens-2026-10`](../../research/design/hud/hud-screens-2026-10/SPECIFICA-ZONE.md).

## 6.2 Top left — Team roster

Compatto.

Ogni membro può mostrare:

- portrait frame;
- nome;
- HP;
- shield, se presente;
- status essenziali;
- Editing / Ready / Locked quando supportato;
- Reaction Armed, se legalmente noto.

Il roster non deve trasformarsi in tre enormi character card.

> ⚠️ **2026-10-09 — [D-478](../../decisions/RT_PDR_00_Decision_Log.md): in v0.1 Editing / Ready / Locked non si
> costruiscono.** Con un solo comandante per squadra non c'è un altro umano da riflettere.
> *Reaction Armed* diventa un chip `REAZ.`, solo per le unità comandate della propria squadra, e conta anche
> l'`Overwatch`. Il dato **non** va in `FRTUnitCardView`, che per contratto non porta piani: si legge dal piano
> dell'unità comandata (`FRTUnitSlotsView`).
>
> ✅ **Implementato con [#3618](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3618) (2026-10-10).** Il dato è `FRTUnitSlotsView::bReactionArmed`, e la
> domanda la decide `URTCatalogLibrary::ArmsReaction`: lo slot `Reaction`, oppure l'`Overwatch`. Il `Brace` resta
> fuori. La card lo chiede a `URTTeamRosterWidget::IsReactionArmed(HeroId)`, che costruisce gli slot solo per
> un'alleata **comandata**, cioè con la stessa squadra, lo stesso gruppo di controllo e non del bot
> (`CanPlayerControlUnitInGroup`). ⚠️ Le altre letture della reazione armata contano il solo slot `Reaction`:
> la timeline, la dock e `FRTIntentView::ReactionName`.
>
> ⚖️ **Decisione d'autore del 2026-10-11 ([#3628](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3628)): restano sullo slot, perché la loro domanda è
> un'altra.** Ognuna lo dice nel codice.
> - **La timeline** chiede se c'è una voce di Prep per l'azione dello slot `Reaction`. L'Overwatch come principale ha
>   già la sua voce di Prep: contarlo la disegnerebbe due volte. E il dato `FRTReactionPreview`, che oggi nessuno
>   disegna, porrebbe la guardia a fine scatto, mentre l'Overwatch si arma da prima dello scatto.
> - **L'intento** stampa «(reazione: … ?)» accanto al nome dell'azione. Per l'Overwatch il nome uscirebbe due volte.
> - **La dock** colora lo slot `Reaction`. L'Overwatch occupa lo slot principale.
>
> Il chip `REAZ.` resta l'unico canale che dice «reazione armata» per qualunque slot.

> 🔑 **In sessione non presidiata le squadre sono due, in due liste** (`#2744`). Quando nessuno comanda —
> autobattle, `ARTTurnManager::IsUnattendedSession()` — il roster risponde a *«chi sta giocando questa
> partita»* invece che a *«chi comando io»*, e mostra anche l'altra squadra. Restano **due liste distinte**:
> `FRTUnitCardView` porta `bIsAlly` e non `TeamId`, quindi in un elenco fuso metà delle carte direbbe
> «alleata» a chi non comanda nessuno.
>
> ⛔ **In sessione presidiata non cambia nulla**: la seconda lista è vuota per costruzione, non per una
> guardia scritta a parte.

## 6.3 Objective — senza una cella propria

> ⚠️ **2026-10-04 — [D-456](../../decisions/RT_PDR_00_Decision_Log.md): `TopRight` ospita `CONFIRM PLAN` ·
> `UNDO`** (§6.8), che lasciano la fascia bassa alla barra dei comandi. L'Objective perde la cella che questa
> sezione gli assegnava sulla carta. Era vuota, e il punteggio vive già in `WBP_RT_TurnHeader`, in `TopCenter`.
> ~~⛔ **Dove vada il resto di questa lista non è deciso**: è un seguito di
> [#613](https://github.com/DegrassiAaron/refactor-tactics-main/issues/613).~~
> ✅ **Deciso il 2026-10-09 — [D-481](../../decisions/RT_PDR_00_Decision_Log.md):** l'Objective sta in
> `TopCenter`, nell'header, a destra di turno, fase e timer. Ha nome, punteggio con la soglia e stato
> (`CONTESO` con un'icona). Nome, stato, countdown e cambio recente non hanno ancora un dato
> ([#2281](https://github.com/DegrassiAaron/refactor-tactics-main/issues/2281)).

Compatto ma sempre leggibile.

Può mostrare:

- nome obiettivo;
- punteggio;
- stato;
- progresso;
- contestato;
- countdown;
- cambio recente.

### Cosa è atterrato — `CP 10.2`, `#75`

⏱️ *Misurato il 2026-09-02.* Il **punteggio** e la **soglia** hanno raggiunto il codice; il resto di questa
lista resta progetto.

| Voce | Dove | Stato |
|---|---|---|
| Punteggio per squadra | `FRTMatchHeaderView::Team0Score` · `Team1Score` | ✅ nel ViewModel, misurato da `HudViewModel.ObjectiveProgressReachesTheHud` |
| Soglia di vittoria | `FRTMatchHeaderView::ScoreToWin`, dal **formato** | ✅ stessa disciplina di `RoundLimit`: `0` = via per obiettivo **disattivata**, non «si vince a zero» |
| Riga disegnata | ~~`ARTHUD::ComposeMatchStatusLine`, barra di stato: `Obiettivo 2-1 (a 3)`~~ `ObjectiveBox` · `ObjectiveScoreText` · `ObjectiveThresholdText` dell'header UMG (`2–1`, `(a 3)`, [D-481](../../decisions/RT_PDR_00_Decision_Log.md)) | ✅ a schermo dall'header; `ComposeMatchStatusLine`, che non era disegnata, è stata ritirata con [D-539](../../decisions/RT_PDR_00_Decision_Log.md) |
| Nome · stato · contestato · countdown · cambio recente | — | ⏳ progetto |

> 🔴 **Rimisurato il 2026-09-15 su `6144b5d0`: il punteggio dell'obiettivo non raggiunge più lo schermo.**
> Quella cella diceva ~~«✅ in Canvas, dietro `rt.HUD.CanvasPanels`»~~, e nessuna delle due metà regge più:
> la CVar è uscita con la §A di [#1936](https://github.com/DegrassiAaron/refactor-tactics-main/issues/1936)
> (`34b7a496`, 2026-09-07) insieme ai pannelli screen-space che la consumavano, e la barra di stato con lei.
>
> ```bash
> grep -rn "TAutoConsoleVariable.*CanvasPanels" Source/ | wc -l          # → 0
> grep -rn "ComposeMatchStatusLine" Source/ --include=*.cpp |
>   grep -v "/Tests/" |
>   grep -vE "ARTHUD::ComposeMatchStatusLine\(" |
>   grep -vE "^\S+:[0-9]+:\s*(//|\*)"                              # → nessun risultato
> ```
>
> ⚠️ **Con controllo di calibrazione**, senza il quale un filtro rotto direbbe «zero» a tutto: lo stesso
> comando su `ComposeAbilityLine` trova il suo chiamante vivo — `RTScreenHudWidgets.cpp:525`.
>
> ~~⛔ **Non è codice morto.** `ComposeMatchStatusLine` è pura e coperta dai suoi test: ciò che manca è il
> consumatore in UMG, ed è il difetto che possiede
> [#2764](https://github.com/DegrassiAaron/refactor-tactics-main/issues/2764). Finché non arriva, le quattro
> **reticenze** della barra — niente `/0`, countdown solo in Pianificazione, obiettivo solo se la mappa ne
> dichiara uno — restano verificate headless e invisibili in partita.~~ *(superato: vedi sotto e [D-539](../../decisions/RT_PDR_00_Decision_Log.md))*

> ✅ **Aggiornata il 2026-10-25 ([D-538](../../decisions/RT_PDR_00_Decision_Log.md)): il punteggio raggiunge lo schermo, per un'altra strada.** Lo rende l'header UMG (`ObjectiveBox`, `ObjectiveScoreText`, `ObjectiveThresholdText`, [D-481](../../decisions/RT_PDR_00_Decision_Log.md)), con le reticenze che `RefreshLook` applica da sé: il limite del round solo se il formato lo dichiara, l'obiettivo solo se la mappa ne ha uno, il timer vuoto senza orologio. Le pinnano `ScreenHud.RoundLimitComesFromTheFormat` e `ScreenHud.TurnHeaderLookFollowsTheBoard`. **`ComposeMatchStatusLine` è stata ritirata con [D-539](../../decisions/RT_PDR_00_Decision_Log.md)**: a non avere consumatore era la riga composta, non le regole, e ognuna delle sue regole ha oggi la sua sede viva e il suo test (la tabella è in [D-539](../../decisions/RT_PDR_00_Decision_Log.md)).

⚠️ **La riga si mostra solo se la mappa dichiara un obiettivo.** Su una mappa che non ne ha, `0-0` non
sarebbe una parità: sarebbe un punteggio inventato per una gara che non si sta correndo. È la stessa
reticenza del resolver, che non scrive la voce di TurnLog senza `HasObjectiveCell()` — e che
`Objectives.SilentWithoutObjectiveCell` misura già.

⚠️ **Interi a entrambe le estremità.** Il tipo non è una scelta di presentazione: un `float` renderebbe il
numero mostrato dipendente dall'ordine delle somme, e la vista smetterebbe di poter dire *la stessa cosa*
che dice il TurnLog invece di una cosa simile. È la metà della riga di DoD di CP 10.2 che chiedeva il
progresso «nell'HUD **e** nel TurnLog»: fino a `#75` solo la seconda era vera, e `GetTeamScore` aveva per
lettori lo Scenario Harness e l'hash di stato, nessun widget.

## 6.4 Middle left — Selected Unit

> ⌫ *Fino al 2026-10-04 il titolo diceva «Lower left».* Il pannello vive in `MiddleLeft` dal rimontaggio a
> otto zone del 2026-09-12 ([`guida-screen-hud-umg.md`](../runbooks/guida-screen-hud-umg.md) §3), e con
> [D-456](../../decisions/RT_PDR_00_Decision_Log.md) la cella in basso a sinistra non esiste più: è parte della
> fascia della barra dei comandi (§6.7).
>
> ➕ **2026-11-29, [D-640](../../decisions/RT_PDR_00_Decision_Log.md)**: l'autore ha scelto che la scheda dell'unità in comando scenda nella fascia bassa, nel pannello di sinistra della barra a tastiera. ⏳ Non in codice: fino alla fetta del pannello dell'epic [#4206](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4206) vale questa sezione. Dove vanno gli avvisi di piano e i chip è aperto.

Per l'unità selezionata:

- ritratto;
- nome;
- ruolo;
- HP;
- shield;
- risorsa specifica;
- status;
- buff / debuff temporanei;
- eventualmente costo o stato dell'azione selezionata.

Non è un character sheet RPG.

## 6.5 Right side — Team Intent

> ⏳ **`FUTURE` dal 2026-10-09 — [D-478](../../decisions/RT_PDR_00_Decision_Log.md).** In v0.1 il giocatore
> comanda entrambi gli alleati, quindi non c'è un intento altrui da mostrare. La sezione resta come progetto, e
> nelle tavole A–F il pannello è una linguetta chiusa.

Pannello compatto e collassabile.

Per un alleato può mostrare:

- unità;
- destinazione;
- azione;
- target;
- facing;
- label tattica;
- Editing / Ready / Locked.

Il dettaglio completo compare solo su hover, click o focus.

## 6.6 Top center — Ghost Timeline

> ⚠️ **2026-10-04 — [D-456](../../decisions/RT_PDR_00_Decision_Log.md) punto 5: la timeline sale in `TopCenter`**,
> accanto a turno, fase e timer che `WBP_RT_TurnHeader` mostra già. ⌫ *Fino a quel giorno questa sezione la
> collocava in basso al centro, accanto all'Action Dock.* La fascia bassa è ora della barra dei comandi (§6.7).
> Owner: [#172](https://github.com/DegrassiAaron/refactor-tactics-main/issues/172).
>
> 🔑 **2026-10-09 — [D-479](../../decisions/RT_PDR_00_Decision_Log.md) punto 4: la timeline legge il piano, non
> l'header**, ed è visibile solo in Pianificazione. In Risoluzione al suo posto compare la striscia dell'evento
> corrente (tavola D di [`hud-screens-2026-10`](../../research/design/hud/hud-screens-2026-10/SPECIFICA-ZONE.md)).

La timeline canonica è:

`PREP — DASH — BLAST — MOVE`

La timeline rappresenta lo stato/azione previsto per ciascuna macrofase, non una coda arbitraria.

Non deve mai sembrare:

`Attack → Move → Attack → Dash`

## 6.7 Bottom — Action Dock, su tutta la fascia

> ⚠️ **2026-10-04 — [D-456](../../decisions/RT_PDR_00_Decision_Log.md): la barra dei comandi occupa TUTTA la fascia
> bassa**, `(0.0, 0.8) → (1.0, 1.0)`. Le celle `BottomLeft`, `BottomCenter` e `BottomRight` diventano una zona
> sola, `ERTHudZone::Bottom` ([#3469](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3469)).
> Da sinistra a destra:
>
> - i **gruppi di lettura** Comuni · Base · Kit, letti dal campo `Group` della vista
>   ([D-455](../../decisions/RT_PDR_00_Decision_Log.md), [#3468](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3468))
>   e mai dedotti dalla posizione;
> - all'**estremità destra**, una **lettura** del profilo di movimento che il piano ha, da
>   `FRTUnitSlotsView::MovementProfileId`, col badge del tasto `M` di `Sneak`
>   ([#3470](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3470)).
>
> ⛔ Non è un selettore: il profilo si deriva dalla distanza ([D-425](../../decisions/RT_PDR_00_Decision_Log.md)).
> `CONFIRM PLAN` · `UNDO` salgono in `TopRight` (§6.8) e la Ghost Timeline in `TopCenter` (§6.6). La riga
> d'intestazione del mockup del 2026-10-04 non si costruisce: non entra nell'altezza della fascia senza
> scendere nel centro.

> ⚠️ **2026-08-12 — [D-025](../../decisions/RT_PDR_00_Decision_Log.md): le generiche sono sette, non quattro.**
> Questa sezione ne elencava `Move · Wait · Guard · Overwatch` e ometteva `BasicAttack`, `Brace` e
> `Interact`. L'elenco canonico è `Wait · Move · BasicAttack · Guard · Brace · Interact · Overwatch`.


> ⚠️ **2026-09-11 — [D-397](../../decisions/RT_PDR_00_Decision_Log.md): le corsie restano un aiuto alla lettura, e in v0.1 NON riordinano la lista.**
> Il numero sullo slot è ora un **binding letto** (`FRTAbilityCooldownView::HotkeyLabel`, da
> `ARTPlayerController::HotkeyLabelForKitIndex`) e non più la posizione visiva: mostrando ogni slot il proprio
> tasto, un raggruppamento non romperebbe l'identità dell'hotkey. Resta differito per un'altra ragione — **due
> di queste quattro corsie non hanno un produttore**:
>
> - **`Attack`** ce l'ha, ed è l'eroe: `MakeHeroBasicAttack` mette `BasicAttack` all'indice `[0]` del kit,
>   quindi è già nella dock col primo tasto. La corsia non aggiunge nulla, descrive dove l'azione già sta.
> - **`Movement` non ce l'ha, e non deve averne uno qui.** `Move` si pianifica cliccando le celle
>   (`HandleClickOnCell`): dargli uno slot aprirebbe un **secondo canale** verso lo stesso intento. `Sprint`
>   è a catalogo e nel kit di nessun eroe; i `Dash` sono abilità d'eroe di fase `FastMovement` e stanno già
>   nel kit. Il selettore di profilo è [#1410](https://github.com/DegrassiAaron/refactor-tactics-main/issues/1410),
>   che dipende da [#653](https://github.com/DegrassiAaron/refactor-tactics-main/issues/653) per l'entità.
>
> ⛔ Nessun pulsante di movimento nella dock prima di quelle due.
>
> ⏱️ **Rimisurato il 2026-10-04: #1410 e #653 sono chiuse, e la premessa del divieto è cambiata.**
> [D-425](../../decisions/RT_PDR_00_Decision_Log.md) ha sostituito il selettore con un profilo **derivato**:
> `Withdraw` lo impone la riserva, `Sneak` si dichiara col tasto `M`, `Move` e `Sprint` sono la banda della
> distanza. Quindi il movimento entra nella dock come **lettura**, non come pulsante
> ([D-456](../../decisions/RT_PDR_00_Decision_Log.md) punto 3). Il divieto di un secondo canale verso `Move`
> resta intero.
>
> 🔑 E l'ordine che `GetActions()` produce è
> **identità**, non layout: `PlannedAbilityIndex` è un indice in quella lista, e il widget non deve mai
> dedurre un indice dalla propria posizione — lo riceve in `FRTAbilityCooldownView::AbilityIndex`.
>
> ➕ **Una generica mostra la propria lettera** — `G` `B` `C` `X` `Z` di `GenericHotkeys()` — e non il numero
> della posizione di kit che occupa: la lettera è legata all'`ActionId`, il numero alla posizione, e la
> posizione cambia col kit dell'eroe. Entrambi i tasti armano; se ne mostra **uno solo**, quello stabile.

Separare visivamente:

### Universal Actions

Le **sette** generiche di D-025, leggibili in quattro corsie:

| Corsia | Azioni |
|---|---|
| Movement | `Move`, e i profili rapidi `Sprint` / `Dash` |
| Attack | `BasicAttack` |
| Defense | `Guard`, `Brace` |
| Context | `Interact`, `Wait`, `Overwatch` |

Le corsie sono un aiuto alla lettura, non quattro economie d'azione.

> ⏱️ **2026-10-04 — la barra legge per GRUPPO, non per corsia.** I gruppi Comuni · Base · Kit di
> [D-455](../../decisions/RT_PDR_00_Decision_Log.md) arrivano con un campo, `FRTAbilityCooldownView::Group`.
> Le quattro corsie di questa tabella restano una classificazione delle sole generiche, e nessun campo le porta.

Due avvertenze che il layout non deve tradire:

- **`Sprint` non è «Move più veloce».** Consuma **entrambi** gli slot e **nega la reazione** per il turno
  (`Action.Sprint`, catalogo v0.1 §2). Se sta accanto a `Move` e `Dash` senza distinzione, il giocatore lo
  sceglie credendo di spendere solo il movimento.
- ~~**`Overwatch` non è ancora nel catalogo generico**: arriva con **E14**. Lo slot va previsto, ma finché
  l'azione non atterra non deve risultare pianificabile.~~ ⏱️ *Rimisurato il 2026-10-04: è atterrata.*
  `URTCatalogLibrary::GetGenericActionIds()` la contiene, col tasto `C` di `GenericHotkeys()`.

### Hero Kit

- Ability 1
- Ability 2
- Ability 3
- Ability 4

Questa è una **classificazione UI**, non una doppia economia d'azione.

Il layout non deve far pensare:

> scegli una Universal Action + una Hero Ability.

`Ready` **non è un'azione** e non prende uno slot nella dock: è uno stato di coordinamento, e appartiene alla
famiglia di pulsanti di §6.8 insieme a `CONFIRM PLAN`.

## 6.8 Top right — Confirm · Undo

> ⚠️ **2026-10-04 — [D-456](../../decisions/RT_PDR_00_Decision_Log.md) punto 4: questa famiglia sale in `TopRight`.**
> ⌫ *Fino a quel giorno la sezione si intitolava «Bottom right».* La cella in basso a destra è parte della fascia
> della barra dei comandi (§6.7). Chiudere il turno è il tasto `Spazio` (`LockIn`), mentre `Invio` dichiara il
> piano della singola unità (`ToggleTurnPlanDeclared`, #3145): sono due gesti diversi. Owner: [#3471](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3471).
>
> ✅ **2026-10-05 — [D-458](../../decisions/RT_PDR_00_Decision_Log.md): `CONFIRM PLAN` è `Invio`, `UNDO` è
> l'intero Back del tasto destro**, che durante il countdown ritira il Ready. Il widget è
> `URTPlanCommitWidget`, che inoltra alle porte dei tasti (`TogglePlanDeclaration`, `UndoStep`); l'asset e il
> montaggio sono della seduta `U64`. ⛔ Il `LockIn` di `Spazio` non diventa un pulsante.

Azioni principali:

- `CONFIRM PLAN`
- `UNDO`
- stato piano;
- warning count;
- invalid state.

Per il flusso corrente offline/local usare `CONFIRM PLAN` / `LOCK IN`.

Non simulare un falso stato `TEAM READY 1/2` finché non è realmente supportato.

---

# 7. Action Dock

Ogni action slot deve poter rappresentare:

- Available;
- Hover;
- Selected;
- Planned;
- Cooldown;
- Unavailable;
- Invalid;
- Warning.

> ✅ **2026-10-05 — [D-459](../../decisions/RT_PDR_00_Decision_Log.md): `Invalid` e `Warning` sono stati dello
> slot.** `Invalid` = il gesto sarebbe **rifiutato** (l'azione armata col bersaglio puntato rifiutato, o la
> colpevole di un piano illegale); `Warning` = il piano è **accettato ma degradato** (il bersaglio, allo stato
> noto, prenderebbe il ripiego dall'origine del Blast). Il rifiuto resta di `ERTTargetRefusal`, e un bersaglio
> ignoto non accende nessuno dei due. Li restituisce `URTHudViewModel::ResolveSlotState`. Owner: [#3483](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3483).
>
> ✅ **2026-10-05 — [D-460](../../decisions/RT_PDR_00_Decision_Log.md): senza un'unità comandata la barra mostra la propria
> struttura** — le Comuni spente (`Unavailable`), la Base e il Kit come slot vuoti, tanti quanti il kit più lungo della
> propria squadra. Nessuno slot della struttura arma niente. Owner: [#3494](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3494).

Dalla style guide:

- gli **Universal Action Slot** usano una famiglia più neutra;
- gli **Hero Ability Slot** hanno maggiore caratterizzazione energetica;
- lo stato Selected usa enfasi calda;
- Reaction può usare accento viola;
- Electric usa accento cyan/elettrico;
- warning/invalid usano rosso/arancio.

## 7.1 Contenuto di uno slot

Layer separati:

1. background/frame;
2. icon;
3. shortcut;
4. resource cost;
5. cooldown;
6. state overlay;
7. warning;
8. planned marker.

Non incorporare testo o numeri statici nel PNG di base.

> ➕ **2026-11-13**: il layer 4 (costo) legge `FRTActionDef::ActionPointCost` ed è un badge scelto dal dato, mai disegnato nell'icona; la
> forma (tacche o numero) è aperta (`HUD-AP-2`): §19-bis.2.

---

# 8. Ghost Timeline

La Ghost Timeline è uno dei componenti identitari dell'HUD.

## 8.1 Fasi

- Prep
- Dash
- Blast
- Move

> ➕ **2026-11-13**: col pool di AP una fase contiene una **lista** di azioni della stessa unità ([D-584](../../decisions/RT_PDR_00_Decision_Log.md) (1)),
> ordinate per priorità e poi ~~per dichiarazione ([D-613](../../decisions/RT_PDR_00_Decision_Log.md) (3))~~ per l'ordine del motore, e la colonna `Cleanup` serve alle azioni di
> quella classe. La forma a pile è in §19-bis.7 e aspetta E38.
>
> ➕ **2026-11-14** ([D-615](../../decisions/RT_PDR_00_Decision_Log.md) (5)): la dichiarazione non decide mai la risoluzione. A pari priorità decide
> l'ordine del motore, id dell'azione e poi unità, e l'ordine di dichiarazione resta nel piano e nel TurnLog solo per mostrarlo. La parte barrata
> seguiva D-613 (3), che D-615 (5) ribalta.

## 8.2 Stati

- Empty;
- Populated;
- Selected;
- Inactive;
- Resolution/Completed.

## 8.3 Scrubbing

Se il giocatore seleziona `BLAST`:

- Blast Ghost diventa prominente;
- origine dell'attacco diventa prominente;
- target e AoE diventano prominenti;
- warning Blast diventano prominenti;
- altri ghost restano visibili ma attenuati.

La camera resta isometrica.

Non si passa a una mappa top-down.

---

# 9. Action Ghost

Un Action Ghost non è principalmente un marker 2D.

È idealmente:

- copia 3D semitrasparente del personaggio;
- posa significativa;
- posizione prevista;
- facing;
- orientamento arma;
- origine attacco;
- anchor tattico a terra.

Il marker 2D sotto i piedi è solo supporto.

## 9.1 Regola rendering

Il Ghost non calcola il risultato.

Consuma dati prodotti dallo stesso stato/snapshot/regole usate dal gameplay.

---

# 10. Facing

Facing è stato logico di gameplay e deve essere leggibile nella UI.

> ⚠️ **2026-08-08 — [D-020](../../decisions/RT_PDR_00_Decision_Log.md): il facing cambia più volte per round.**
> Un'azione con bersaglio orienta l'unità **prima di risolvere**, quindi non esiste «il facing dell'unità in
> questo turno»: esiste il facing **della fase**. La UI deve mostrare quello della fase selezionata durante lo
> scrubbing (§8.3), non un valore unico — e il facing **finale**, dopo il `Move`, è quello che l'unità porta
> nel round successivo. Timeline completa in
> [ADR-0005](../../decisions/adr-0005-orientamento.md) §2-bis.

Possibili usi:

- difesa;
- percezione;
- Overwatch;
- direzione frontale;
- cover interaction.

## 10.1 Selezione

La scelta va mostrata nel mondo, non con una combo box testuale.

### Stationary

Può mostrare fino a sei direzioni.

### Budget Move

Mostra le direzioni legali finali.

### Linear Dash / Charge / Leap

Facing derivato automaticamente dalla direzione; evitare input inutile.

## 10.2 Overwatch

Il cono di Overwatch deriva dal facing.

Non introdurre due controlli indipendenti:

- Facing = NE
- Overwatch Direction = E

Il cono ruota con il facing.

---

# 11. Reaction e Fast Reaction

Una Reaction è una diramazione, non una fase.

Visualmente:

`PREP — DASH — BLAST — MOVE`

`              └── ⚡ REACTION`

La style guide contiene un **Reaction Branch** dedicato.

> ➕ **2026-11-13**: le reazioni sono una **lista** ([D-592](../../decisions/RT_PDR_00_Decision_Log.md)), ciascuna con trigger, condizione e
> costo in AP propri: §19-bis.7.

## 11.1 Overwatch Fast Reaction

Prompt base:

`⚡ OVERWATCH`

`Wraith entered the controlled area`

`2.4 s`

`[ FIRE ] [ HOLD ]`

Regole UX:

- prompt compatto;
- countdown immediatamente visibile;
- pochissime opzioni;
- non coprire la scena;
- timeout = Hold;
- nessuna anticipazione di futuri trigger;
- nessun contatore tipo `Opportunity 1/3`;
- ogni opzione porta il **tasto** della sua posizione (`1`, `2`, `3`…), il **nome** e una **frase**
  ([D-491](../../decisions/RT_PDR_00_Decision_Log.md), [#3615](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3615)).
  Nome e frase stanno in `RTReactionResponseText`. La frase chiavata per risposta è generica; quella di un
  `FIRE` nomina il bersaglio — «Attacca Ivrin» — quando la vista ne porta il nome
  ([#3667](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3667), la parte «e bersaglio» di
  [#166](https://github.com/DegrassiAaron/refactor-tactics-main/issues/166));
- il **titolo** è «{reazione} — {unità che decide}», e il **sottotitolo** dice che cosa ha fatto scattare la
  finestra: «{unità} è entrato nell'area controllata» per l'Overwatch, «{unità} ti spinge» per il `Brace`
  ([#3667](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3667)). I nomi li scrive il turn manager
  nella vista, quando la costruisce: il widget non risolve nessun indice. ⚠️ Chi spinge si nomina solo se la
  squadra di chi decide lo rileva — con la conoscenza di squadra del Blast, la stessa che decide chi legge la
  riga del colpo ([D-223](../../decisions/RT_PDR_00_Decision_Log.md)); altrimenti «Un nemico ti spinge». A contatto è sempre rilevato — la
  consapevolezza ravvicinata copre ogni direzione entro due celle — quindi la frase neutra nasce solo da una
  spinta a distanza, come l'attacco base di Muiren alle spalle di chi si irrigidisce. Il sottotitolo sta nel `TextBlock`
  `SubtitleText` di `WBP_RT_FastDecision`, sotto il titolo.

## 11.2 Target simultanei

Se più target triggerano nello stesso micro-step:

- un solo prompt;
- scelte FIRE A / FIRE B / HOLD;
- niente prompt sequenziali artificiali.

---

# 11-bis. Decision Time Bank

> Aggiunta del **2026-08-09**. Il Time Bank è entrato in v0.1 come **CP 14.8**, e questo documento non lo
> conosceva. **Owner dei requisiti**: [`../../gameplay/spec-decision-time-bank.md`](../../gameplay/spec-decision-time-bank.md) §11 — qui c'è
> soltanto **come si presenta**, non che cosa deve fare. Nessun requisito si riscrive: se le due fonti
> divergono, prevale lo spec.

Il bank è una **riserva temporale per giocatore**, condivisa da tutte le Decision Window live della
Resolution. Chi risponde in fretta la conserva, chi consuma la finestra intera la spende.

Convive con il countdown della finestra, che resta l'informazione primaria:

`⚡ OVERWATCH`

`Wraith entered the controlled area`

`2.4 s          ▓▓▓▓▓▓▓░░░  18.6 s`

Il numero grande è la **finestra**, la barra è il **bank**. Non invertire la gerarchia: la decisione si prende
sul primo, il secondo è contesto.

## 11-bis.1 Tre trappole, in ordine di gravità

**1 · Il bank non accorcia le finestre contested.** Nel Reaction Clash il reveal è a **scadenza fissa**: la
finestra costa 3,0 s anche se entrambi lockano subito. Una UI che suggerisce «rispondi presto e il turno
scorre» mente proprio sulla classe di finestre più costosa. Lì il bank è pressione strategica, non pacing.

**2 · I numeri sono `PROPOSED FOR PLAYTEST`.** `InitialBankMs` (24 s in 2v2), `GraceMs` (1,0 s),
`ExhaustedGraceMs` (0,75 s) hanno criteri di promozione dichiarati e **non vanno pubblicati come definitivi**,
né qui né sulla Wiki. L'unico valore canonico è `MaxWindowMs`, che **è** `FastReactionDuration` = 3,0 s — e
non prende un secondo nome.

**3 · Il bank residuo è informazione del proprietario.** Non compare nel prompt dell'avversario, in nessuna
forma e in nessuna granularità: quantizzare un delta correlato al tempo di lock non chiude il canale, lo
attenua. Vale [D-021](../../decisions/RT_PDR_00_Decision_Log.md) e ADR-0004 §7-bis.

## 11-bis.2 Il requisito vincolante

Fra i sei requisiti dello spec **uno solo è vincolante per la UI**, ed è il primo:

> il fallback deve essere raggiungibile **entro la grace**: un tasto, nessuna conferma, nessuna animazione
> bloccante, percorso equivalente su mouse, tastiera e controller.

Con `GraceMs` a 1,0 s, un menu a due passi rende il fallback irraggiungibile e trasforma il bank in una tassa
sull'interfaccia invece che una decisione. Gli altri cinque requisiti — distinguere **free** da **drain**,
countdown sempre visibile, esaurimento comunicato con **forma o testo mai col solo colore** — sono già
coerenti con §15.1 e §47-bis.

Se il playtest mostra che le cifre peggiorano la lettura in tre secondi, si degrada la **presentazione** —
barra senza numeri — non il requisito.

---

# 12. Delayed Action

Delayed Action è concettualmente diversa dalla Fast Reaction.

### Semantica visuale

- `⚡` = decisione live/interattiva durante Resolution
- `⏱` = azione già precommittata nel Planning ma risolta più avanti

La style guide contiene un **Delayed Action Branch** separato.

Lo stato Delayed Action deve restare **future/experimental** finché la feature non viene formalmente aperta.

---

# 13. Planning vs Resolution

## 13.1 Planning HUD

Mostra più controllo:

- action dock;
- Ghost Timeline;
- selected unit;
- warning;
- ally intent;
- confirm plan;
- preview.

## 13.2 Resolution HUD

Collassa o nasconde:

- action editing;
- Confirm Plan;
- controlli di modifica;
- warning da planning non più rilevanti.

Promuove:

- fase corrente;
- evento corrente;
- combat log;
- outcome;
- `WHY?`;
- playback controls;
- reaction prompt, se necessario.

---

# 14. Combat Log ed Explainability

Il combat log deve essere:

- piccolo/collassato durante Planning;
- più visibile durante Resolution;
- guidato dal TurnLog autorevole;
- espandibile.

Esempio:

`Gadget → Arc Lance`  
`Wet Chain +6`  
`Wraith → 26 Damage`

## 14.1 WHY?

Esempio:

`26 DAMAGE  [WHY?]`

Espanso:

| Voce | Valore |
|---|---:|
| Base | 20 |
| Wet Chain | +6 |
| Cover | 0 |
| Final | 26 |

Il widget non deve ricalcolare la formula.

Mostra dati/reason code già prodotti dal sistema logico.

---

# 15. Warning System

Tre livelli:

## Info

Segnalazione utile ma non bloccante.

## Warning

Rischio significativo.

## Critical

Errore o condizione bloccante.

> 🔑 **2026-10-09 — [D-480](../../decisions/RT_PDR_00_Decision_Log.md): chi produce l'elenco, dove sta, che
> forma ha.**
> - **Chi lo produce.** L'elenco di piano lo riporta `URTHudViewModel` dalle fonti che esistono.
>   - **Warning** è un piano accettato ma degradato: `FRTUnitOverlayView::bFriendlyFire` e lo slot `Warning`.
>   - **Critical** è un piano che il validatore rifiuta: lo slot `Invalid` nella lettura del piano illegale
>     (`bPlanInvalid`, [D-459](../../decisions/RT_PDR_00_Decision_Log.md)).
>   - Il rifiuto del click sotto il puntatore (`bTargetRefused`) resta della dock e non entra nell'elenco.
>
>   L'avviso riporta, non decide.
> - **Dove sta.** In `MiddleLeft` sopra il pannello dell'unità, con un contatore accanto a `Conferma`; in
>   Risoluzione si nasconde.
> - **Che forma ha.** Info è un cerchio «i», Warning un triangolo «!», Critical un ottagono «✕»; il testo dice
>   cosa · perché · costo.
> - **Chi non lo vede.** Mai per un'unità ispezionata e non comandata.
>
> ✅ **Implementato con [#3622](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3622) (2026-10-10).**
> - **Il produttore** è `URTHudViewModel::BuildPlanWarnings`, che riporta tre fonti:
>   - `ValidatePlan` per il Critical, con il perché che nomina entrambe le azioni di un conflitto di slot;
>   - `bPlanDegraded` dello slot per il Warning del ripiego;
>   - l'anteprima per piano ([D-492](../../decisions/RT_PDR_00_Decision_Log.md)) per il Warning di fuoco amico, che
>     sta nell'elenco dell'**attaccante**.
> - **I due widget.** L'elenco lo espone `URTSelectedUnitPanelWidget::GetPlanWarnings()`. Il contatore lo espone
>   `URTPlanCommitWidget::GetPlanWarningCounts()`: un numero per livello, sommato su tutte le unità comandate
>   ([D-494](../../decisions/RT_PDR_00_Decision_Log.md)). Entrambi tacciono in Risoluzione.
> - **Info non ha ancora un produttore**: le categorie qui sotto entrano una alla volta, ciascuna con la sua
>   fonte e il suo test.

Possibili categorie:

- Friendly Fire;
- Collision;
- Invalid Target;
- Insufficient Resource;
- Uncertain Outcome;
- Hazard;
- Plan Changed;
- Path Invalidated;
- Missing Plan;
- Target May Move.

## 15.1 Regola

Non creare un “Christmas tree” di alert.

Una warning hierarchy corretta usa:

- icona;
- forma;
- pattern;
- testo;
- colore.

Non affidarsi solo al colore.

---

# 16. Certainty Grammar

Tre stati principali:

## Confirmed

- linea solida;
- marker solido;
- frame stabile;
- alta opacità.

## Predicted

- linea tratteggiata;
- marker vuoto/hollow;
- ghost translucido.

## Uncertain

- linea puntinata/fading;
- dissolvenza;
- `?`;
- area di incertezza.

## Su quali elementi la certezza può variare — la matrice ([D-177](../../decisions/RT_PDR_00_Decision_Log.md))

⚠️ **Le tre liste qui sopra assegnano uno stile a ciascun livello e presuppongono che ogni livello abbia
gli elementi su cui applicarlo. Non è vero**, ed è costato tre riscritture della resa prima che qualcuno lo
misurasse. Questa tabella è parte della grammatica quanto le liste: chi implementa la legge **prima**.

| elemento | condizione di disegno in `ARTHUD` | livelli su cui può comparire |
|---|---|---|
| **etichetta** | c'è un piano | **Confirmed · Predicted · Uncertain** |
| **linea al bersaglio** | `if (View.bHasTarget)` | **Predicted · Uncertain** |
| rotta | `Rotta.bShow` *(c)* | solo Uncertain |
| destinazione | `Rotta.bShow` *(c)* | solo Uncertain |
| waypoint | vedi nota *(b)* | quasi sempre Uncertain |
| preview scatto | `if (View.bDashing)` | solo Uncertain |

Da cui tre conseguenze operative:

1. **`Confirmed` non disegna nessuna linea** — non entra in nessuno dei tre `if` — quindi ogni stile di
   linea assegnato a quel livello è *inosservabile*. Lo distingue il **contenuto dell'etichetta**, che è
   l'unico elemento presente a tutti e tre i livelli: non nomina un bersaglio e non porta il `?`.
2. **L'unico confronto grafico reale è `Predicted` contro `Uncertain`**, sulla linea al bersaglio. È anche
   l'**87 %** dei casi (`Predicted` 51,1 % + `Uncertain` 36,1 %, misurati su 133 intenti in 76 scenari), e
   va portato dalla distinzione **tratteggiata ⟶ puntinata** che le liste già prevedono.
3. **Gli elementi mono-livello non si graduano.** Attenuare la rotta o la destinazione non distingue nulla —
   sono sempre incerte — e costa solo leggibilità.

⚠️ **Due casi limite, misurati sul codice e non dedotti**, che invalidano la lettura ingenua di due righe:

- *(a)* **`Confirmed` non significa «senza bersaglio».** Un'abilità ad area pianificata su una **cella**
  imposta `PlannedAttackCell` e lascia `PlannedAttackTarget` nullo, mentre `ARTHUD` calcola `bHasTarget`
  solo dal target-unità: quel piano è classificato `Confirmed` pur avendo un bersaglio. Oggi si rende come
  un `Guard`, e il DTO non porta la cella bersagliata.
- *(b)* **I waypoint stanno fuori dalla condizione della rotta**, e il piano può conservarli con la
  destinazione riportata sulla cella di partenza: possono quindi comparire su un intento *non* incerto.
- *(c)* ⌫ **La condizione si chiamava `if (View.bMoving)` e ora è `Rotta.bShow`**, dove `Rotta` viene da
  `ARTHUD::ComposePlannedRoute` ([#2184](https://github.com/DegrassiAaron/refactor-tactics-main/issues/2184)).
  La regola **non è cambiata** — `bShow` *è* `View.bMoving` — ma la decisione vive ora in una funzione pura
  con i suoi test (`RefactorTactics.HUD.Route*`), invece che dentro `DrawHUD`, che non ha copertura
  headless. Una matrice normativa che punta a un `if` scomparso insegna a cercarlo dove non c'è.

Nessuno dei due è chiuso: sono dichiarati qui perché la prossima resa li incontri prima di scrivere, invece
di scoprirli in review.

## 16.1 Separare i significati

Non usare il solo colore per codificare contemporaneamente:

- team ownership;
- certainty;
- phase;
- action type.

Usare insieme:

- forma;
- pattern;
- spessore;
- opacità;
- simbolo;
- colore.

La style guide contiene Tactical Marker separati:

- Confirmed;
- Predicted;
- Uncertain;
- Waypoint;
- Destination;
- Last Contact.

---

# 17. Team Planning e privacy

L'HUD può mostrare gli intenti della propria squadra.

Non deve mai progettare un flusso in cui:

1. il client riceve l'intento avversario;
2. il widget lo nasconde.

La privacy è architetturale.

La UI riceve solo dati autorizzati.

## 17.1 Team intent card

Può includere:

- character;
- destination;
- action;
- target;
- AoE;
- facing;
- reaction armed;
- label;
- freshness/state.

Default compatto, dettaglio on-demand.

## 17.2 «La UI riceve solo dati autorizzati» e' vero per meta' — [#1500]

⚠️ Le due righe qui sopra — *«La privacy e' architetturale. La UI riceve solo dati autorizzati»* — descrivono la porta, non il mondo. La porta esiste, funziona ed e' `FRTKnowledgeView`; **accanto ha un cancello di servizio spalancato**, e quattro siti di presentazione lo attraversano oggi: `UI/HUD/RTHUD.cpp:733`, `UI/HUD/RTHUD.cpp:854`, `UI/HUD/RTScreenHudWidgets.cpp:129` e `Debug/RTDebugConsole.cpp:152` chiamano `GetAllActorsOfClass(ARTUnit)` e tengono in mano l'attore intero. Un quinto lo fa con un gesto diverso, `TActorIterator<ARTUnit>`: `ARTCameraPawn::FrameOwnTeam` (`Camera/RTCameraPawn.cpp:154-158`). Un `ARTUnit` **non ha un «non c'e'»**: il velo nasconde i COMPONENTI, non l'actor (`Unit/RTUnit.cpp:540`), quindi un'unita' velata resta nel mondo alla sua posizione vera e risponde a chiunque ne tenga il puntatore. Chi raccoglie non ha aggirato un filtro — ha **saltato `ClassifyTarget`**, cioe' la funzione che decide se quel soggetto esista per lui.

La decisione che ne segue non vieta di raccogliere: **dichiara quale risposta un campo dell'unita' ha diritto di dare.** Un campo puo' restare leggibile da un grafo se e solo se l'Actor, rispondendo senza filtro, da' la stessa risposta che l'osservatore riceverebbe da una porta. Per l'**identita'** (`StableUnitId`, `TeamId`, `HeroId`, `HeroDisplayName`) la risposta e' identica: cio' che la porta decide e' se la voce esista, quindi la fuga e' nel SOGGETTO e non nel campo. Per la **cella** no, ed e' il fatto che tutti e cinque i canali hanno perso: su un contatto `Remembered` la porta consegna la cella dell'**ultimo contatto** e *«Mai la posizione vera»* (`Perception/RTKnowledgeView.h:48`), mentre `ARTUnit::Cell` consegna quella attuale. ∴ **`Cell`, `TeamId`, `HeroId` e gli altri fatti che la porta copre non si rileggono dall'attore in un widget: si ricevono da `FRTKnowledgeView`.**

⛔ **Due conseguenze che questa sezione deve dichiarare, perche' un widget scritto bene le incontra comunque.** *(a)* **La condizione non ha porta.** `FRTKnowledgeView` la rifiuta per decisione — *«Non porta la CONDIZIONE (HP, scudo). La squadra conosce l'identita', non lo stato»* (`RTKnowledgeView.h:53-55`) — e `URTHudViewModel::BuildUnitCard` **non e' il sostituto**: e' `BlueprintPure`, prende `const ARTUnit*` in firma e non contiene un solo controllo di conoscenza (`UI/HUD/RTHudViewModel.cpp:114-139`). Che gli HP nemici oggi non si vedano dipende dal CHIAMANTE — `ResolveObserverTeamIds` in sessione presidiata restituisce la sola squadra del giocatore (`:743-746`), quindi `GetOpposingRoster` (`UI/HUD/RTScreenHudWidgets.cpp:303`) e' vuota — non dalla porta. Finche' non esiste un `BuildUnitCard` che prenda un soggetto gia' filtrato, il roster con HP e scudo e' un debito nominato, non un confine chiuso. *(b)* **Non ogni lettore puo' passare dalla porta, e i motivi sono tre diversi**: `UpdateObserverVeil` **produce** la vista e scrive sugli Actor (`SetKnownToObserver`, `UpdateContactGhost`), cose che nessun DTO puo' consegnare; `GatherUnitsInWorld` scopre l'insieme degli osservatori dai `TeamId` in campo, e ricavarlo da una vista per-osservatore sarebbe circolare; `DrawHUD` e `rt.Debug.DrawIntent` passano gia' dalla porta dell'intento (`BuildAuthoritativeIntents` → `FilterForTeam`) e la loro raccolta e' pura tubatura.

🔑 **La regola operativa per chi aggiunge un widget**: se ti serve un fatto di un'unita' che non e' la tua, chiedilo a `FRTKnowledgeView` (identita' e posizione) o a `FRTIntentView` (piano); se il fatto e' la condizione, la porta va scritta prima — non aggirata. E ⚠️ **il gesto ovvio resta `GetAllActorsOfClass`, che e' anche il gesto sbagliato**: finche' non c'e' un `URTScreenHudWidgetBase` che offra le viste al posto degli attori, la sola difesa e' il gate `RefactorTactics.Unit.BlueprintSurfaceIsCensused`, che risponde alla domanda «il C++ OFFRE la porta?» e non alla domanda «qualcuno l'ha aperta?».

---

# 18. Target / Hover Inspector

Elemento contestuale utile.

Può mostrare, se autorizzato:

- nome;
- HP;
- shield;
- status visibili;
- cover;
- quota;
- facing pubblico;
- resistenze pubbliche;
- relazione con il target corrente.

Non deve diventare un pannello permanente.

## 18.0 Le due forme, e dove stanno (`#3747`, `#3748`)

Dal 2026-10 questo inspector ha **due forme**, e non vanno confuse:

* **Lo sguardo** (all'hover, `#3747`): poche righe ancorate al bersaglio, dopo un ritardo. Non è un pannello e non
  occupa una zona: vive sopra la mappa. Righe e ancoraggio sono in §4.2.2. Il ritardo è un dato
  (`ARTPlayerController::GlanceDelaySeconds`, 0,3 s al primo giro) e **non è ancora stato giudicato a schermo**: lo
  ritara `PIE-HUD-SGUARDO`. Dal 2026-11-29
  ([#4199](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4199)) lo stesso riquadro ospita anche
  l'etichetta del click sul movimento, che compare subito e sta in testa (§4.2.2).
  Dal 2026-11-30 ([#3512](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3512)), in `Targeting`, ospita anche il segno del bersaglio rifiutato con la parola del
  motivo, che compare subito e sta in testa (§4.2.2).
* **La scheda** (al click, `#3748`): il pannello fissato nella zona `MiddleRight`. Il dettaglio è in §18.1.

Hanno in comune la regola che le rende un'affordance e non un canale: leggono il velo e la vista di conoscenza, e un
nemico non osservato risponde **come una cella vuota** (stessa uscita, carattere per carattere); di una cella si legge
qualcosa solo se la squadra la vede adesso.

⛔ **Nessuna delle due decide**: lo sguardo non cambia l'esito dell'hover né il bersaglio del click. Non è una promessa
a parole: `Pointer.GlanceDoesNotChangeTheHoverOutcomeNorTheClickTarget` misura, su una board con selezione, ispezione
fissata e hover già in corso, che lo sguardo acceso in ogni contesto lascia invariati cella evidenziata, unità
ispezionata, pin, selezione e piano, e che un click riceve lo stesso trattamento con e senza lo sguardo aperto. Il ramo
che legge l'unità sotto il cursore non è raggiungibile headless: lo copre soltanto `PIE-HUD-SGUARDO`.

---

## 18.1 La scheda dell'ispezione (`#3748`, F3)

Il pannello fissato dal click su un'unità non comandata e osservata, nella zona `MiddleRight`. È una **testata
compatta**: nome, PV e scudo, stati col nome e l'effetto del glossario, verso (spento in `ResolutionPlayback`, come la
targa) e **una sola riga** «Equipaggiamento: A · B · C» coi nomi dei pezzi. Col cursore su uno slot della barra dell'unità
fissata aggiunge i **dettagli di quella skill** (qui sotto); senza cursore chiude con una riga di invito, «Passa su una skill
della barra per i dettagli». ⌫ *Fino al 2026-10-31 mostrava ogni pezzo di equipaggiamento con le righe `+` e `-` e, se la
squadra aveva visto usare un'azione, la sezione «Ricariche (stima da cio' che hai visto)»: la stima sta ora nei dettagli
della skill ([D-562](../../decisions/RT_PDR_00_Decision_Log.md), punto (11)).* ⌫ *Fino al 2026-10-30 mostrava anche il **kit dal catalogo**, a righe di testo e con
la portata all'hover sulla riga*: ora il kit lo mostra la barra delle skill dell'unità cliccata, in sola lettura (qui
sotto, [D-562](../../decisions/RT_PDR_00_Decision_Log.md)). Kit ed equipaggiamento di un nemico osservato restano
**pubblici** (decisione d'autore del 2026-10-20); non entrano mai il piano, gli slot del turno, l'azione armata e le
ricariche vere. Una funzione sola, `ARTHUD::BuildInspectSubject`, legge l'attore; il compositore
(`URTInspectLibrary::Compose`) riceve solo valori, e non ha un campo per il kit, ma solo i dettagli di UNA posizione (`HoveredSkill`).

La scheda **segue la conoscenza**: senza una voce `Live` non c'è scheda (uscita identica a una cella vuota), e se il
soggetto esce di vista o cade si chiude. ➕ **E la fissazione è di un turno**: cade a ogni turno nuovo di pianificazione
(`ARTPlayerController::ReleaseInspectionForNewTurn`, agganciato a `OnTeamKnowledgeRefreshed` col confronto sul numero di turno;
[D-562](../../decisions/RT_PDR_00_Decision_Log.md), punto (11.3)). Scheda e barra tornano alla propria unità; non a metà turno, non in risoluzione o in
playback. Dopo la fine della partita resta sulla schermata dei risultati (dichiarato).

**Il pannello** (`URTInspectCardWidget`, `WBP_RT_InspectCard`, con la riga `WBP_RT_InspectLine`) sta in `MiddleRight`
insieme al registro: la zona ha un solo `NamedSlot Content`, che ora ospita un `Overlay` (`MiddleRightStack`) con il
registro sotto e la scheda sopra, entrambi con slot `Fill`. Una scheda fissata copre il registro, e chiusa lo lascia
com'era. Replica la cornice, il titolo e le righe del registro, e non allarga la colonna (`FRTHudBands::Right`).

* **Si nasconde senza chiudersi** in `ReactionWindow` e `Modal` (`URTInspectLibrary::ShouldShowCard`): il soggetto resta
  fissato e la scheda torna alla chiusura. Chiudono il tasto destro (passo `Inspector` del Back), la conoscenza e, dal
  2026-10-31, il turno nuovo.
* **Scorre, e il taglio non è muto**: le righe che non entrano (`MaxRighe`) si scorrono con la rotella, e la prima e
  l'ultima riga visibile dicono quante ne restano sopra e sotto (`URTInspectLibrary::VisibleWindow`). ⚠️ Non i dettagli di
  una skill sotto il cursore: lasciare lo slot li azzera, e non si arriva sul box con la rotella.
* **Consuma il tasto sinistro e la rotella, non il destro**: il click sul pannello non raggiunge la mappa e la rotella
  scorre la scheda; il destro resta del controller perché è quello che chiude, anche col cursore sopra. Sopra una
  fascia dell'HUD la rotella non zooma più il mondo (`FRTCameraGestures::Zoom`): vale per ogni fascia, non solo
  per la scheda.
* **Le righe della scheda sono testo e basta** (`URTInspectLineWidget`, `SelfHitTestInvisible`): non hanno hover né
  una posizione di kit. ⌫ *Fino al 2026-10-30 «passare sulla riga di una skill ne mostrava la portata»*: il produttore
  dell'hover di un'unità a fuoco è ora lo slot della barra (qui sotto), e l'ingresso dell'arbitro che lo ammette si
  chiama `bSkillHoverOfInspected` (era `bSkillHoverFromCard`).
* **Col cursore su uno slot della barra, i dettagli di quella skill** (`FRTInspectSkillDetail`, `FRTInspectSubject::HoveredSkill`;
  [D-562](../../decisions/RT_PDR_00_Decision_Log.md), punto (11)): il titolo; le righe del tooltip dello stesso slot, dalla stessa riga di catalogo
  (`BuildCatalogActionRow`, `BuildCatalogTooltip`: descrizione, fase, slot, portata, forma, ricarica di catalogo, danno); e, solo se
  la squadra ha visto usare l'azione e il catalogo le dà una ricarica, la riga «Stima da cio' che hai visto: …», mai un conto dei
  turni che restano; poi le righe `+` e `-` del pezzo che la riguarda (quello con `EquipmentId == ActionId` e, per l'attacco base,
  la variante d'arma). ➕ **L'ordine è quello del taglio**: la finestra taglia la coda (`MaxRighe`), e la stima è l'informazione che
  viene dall'osservazione mentre le righe dei pezzi sono catalogo, quindi se una riga deve cadere cadono i pezzi. ⌫ *La prima
  stesura metteva la stima dopo i pezzi*, e sulla scheda più lunga con due stati la riga tagliata era la stima
  (`UI.InspectCardKeepsTheEstimateInTheVisibleWindow`). Il widget legge l'hover del controller (`GetSkillHoverUnit()`, `GetSkillHoverIndex()`) a ogni `RefreshLook` e
  lo usa solo se l'unità dello slot è il soggetto della scheda, quindi un hover sulla barra della propria unità non lo cambia;
  ricompone subito al cambio e riporta la prima riga visibile a zero. Uno slot vuoto o un indice fuori kit non dà dettagli, e resta
  l'invito. ⛔ **I dettagli oltre `MaxRighe` non si scorrono**: lasciare lo slot azzera l'hover, quindi non c'è modo di portare il
  cursore sul box e girare la rotella (qui sotto, «Limiti dichiarati»).

### La barra delle skill di chi è a fuoco e non si comanda (`#3748`, [D-562](../../decisions/RT_PDR_00_Decision_Log.md))

Dopo il click che fissa la scheda di un'unità **che non si comanda**, l'Action Dock mostra le skill di *quell'unità*,
in **sola lettura**, finché non si riseleziona una propria unità (spec dell'ispettore §3 regole 7, 13 e 14). Il soggetto è
`ARTPlayerController::GetDockUnit()`, derivato da `IsDockReadOnly()`: l'unità fissata se è viva e non comandata,
altrimenti la selezione. **Quel predicato non è un cancello `Live`** (il suo header lo dice): il cancello lo applica il
dock a ogni lettura, con `URTScreenHudWidgetBase::GetDockUnit()` e `IsDockReadOnly()`, e senza una voce `Live` per il
soggetto la barra mostrata è la selezione. La barra non porta **né il piano, né le ricariche vere, né l'azione armata, né i
tasti**: le righe sono di `URTHudViewModel::BuildPublicBar`, dal solo catalogo, e ogni slot con un'azione si legge
«disponibile», cioè *niente stato*, non *pronta*. In sola lettura `GetArmedActionIndex()` vale `INDEX_NONE`, il
movimento è non autorizzato e nessuna riga porta il rifiuto sotto il puntatore.

* **Torna alla selezione** con `RMB` (passo `Inspector`), con un click su una propria unità — anche quella già
  selezionata —, con `N` quando la sola unità comandabile è la selezionata, e quando il soggetto cade o esce di vista
  (il dock applica il cancello `Live` a ogni lettura, mentre il controller dice «sola lettura»), e a ogni turno nuovo di
  pianificazione (la fissazione cade: [D-562](../../decisions/RT_PDR_00_Decision_Log.md), punto (11.3)). Un nemico non osservato non ha scheda **né barra**.
* **Il piano non si scrive**: `ARTPlayerController::IsPlanningWriteBlocked()` ferma ⌫ *la dichiarazione con `Invio`* (➕ dal
  2026-10-31 non più: vedi sotto), click su unità, armo da tasti, generiche e slot, `Sneak` e selettore del verso, e
  `WhyPlanningWriteIsBlocked()` nomina
  l'unità mostrata e il rimedio nel log. Il click su una cella tiene le due cause separate (`IsWorldReadOnly()` in cima,
  muto, e `IsDockReadOnly()` più sotto, dopo il ramo D-528 che ispeziona). Restano vivi selezione, ispezione, `RMB` e
  camera. Il rifiuto sta solo nel controller: lo slot confronta per chi è stato costruito con il soggetto della barra e
  non ne ha uno suo. ⌫ *`Conferma` è spento mentre la barra è in sola lettura (`Invio` resta bloccato dal controller).* ➕
  **`Conferma` e `Invio` funzionano sempre** ([D-562](../../decisions/RT_PDR_00_Decision_Log.md), punto (11.2)): dichiarare le mosse non scrive il piano, e la
  dichiarazione è della propria unità selezionata, che la barra non sposta. `ToggleTurnPlanDeclared` guarda solo il mondo in sola
  lettura, e `Conferma` è acceso quando c'è un'unità selezionata, come prima di #3748. Rischio noto: `Invio` è un toggle, e premuto
  mentre si guarda un nemico può ritrattare la dichiarazione della propria unità.
* **Passare su uno slot ne mostra la portata**, da `SetSkillHover` come per la barra propria. Per un nemico a fuoco
  l'origine è la cella della voce della vista, mai il piano (`FRTPlanningOverlayArbiter::GatherSkillHover`); funziona anche senza selezione, e
  non in `ResolutionPlayback`, dove le aree di pianificazione sono spente.

**Nessun `.uasset` nuovo**: il grafo di `WBP_RT_ActionDock` costruisce gli slot da `GetActionsInReadingOrder()` e
`SetAction`, e `GetArmedActionIndex()` accende lo slot, quindi la barra cambia da sola; lo si è letto dalle stringhe
dell'asset, non eseguito, e lo prova il giro in finestra (`PIE-HUD-SCHEDA`, criterio (i)).

⚠️ **Limiti dichiarati**: il grafo del dock calcola la riga di stato (`UpdateTargetPrompt`) dalla selezione, quindi con
la barra su un nemico può dire «Scegli un'azione» (non è un dato privato, ma invita a una scrittura che il controller
rifiuta); non c'è un'etichetta «sola lettura», e il segnale è l'assenza dei tasti. Il caso peggiore delle righe che vanno
a capo non è misurato: `TenantsFitTheirBands` accende una scheda piena di `MaxRighe` righe (una testata e i dettagli di una skill), ma una riga che va a capo non
risulta più alta in quella misura. Il costo di `BuildPublicBar` a ogni tick del dock, e che Slate consegni la rotella e il
tasto sinistro al pannello prima del gioco, non sono misurati. Il fatto resta di `PIE-HUD-SCHEDA`, che il verdetto
d'autore non ha ancora giudicato sull'interfaccia di adesso.

➕ (2026-10-31) **Tre limiti nuovi, dichiarati.** *I dettagli oltre `MaxRighe` non si scorrono*: `MaxRighe` vale 16, il default del
C++ (la stringa non compare nell'asset `WBP_RT_InspectCard`), e lasciare lo slot azzera l'hover. La scheda più lunga del roster,
col corredo di default, senza stati e senza stima, è di 14 righe (Muiren, l'attacco base con il pezzo d'arma; la misura è l'`AddInfo` di `UI.InspectCardShowsTheHoveredSkill`); ogni stato o la
stima ne aggiunge una. Il taglio è dichiarato («… e altre N righe»), ma il marcatore lascia intendere uno scorrimento che non
avviene; i rimedi sono dell'autore: alzare `MaxRighe` o un hover «appiccicoso». *Dopo la fine della partita la fissazione resta*
sulla schermata dei risultati, perché non arriva un turno nuovo. *Il criterio (m) di `PIE-HUD-SCHEDA`*, la fissazione che cade al
turno nuovo, non si prova nel banco `PieSeduta.SchedaBench`, dove il lock-in resta a `Ready 1/2`: `NOT RUN`.

---

# 18-bis. Interaction Inspector

> Aggiunta del **2026-08-09**, superficie UI di
> [`../../gameplay/spec-interazioni-mappa-cp101.md`](../../gameplay/spec-interazioni-mappa-cp101.md) (**CP 10.1**). Owner della regola: quello spec.
> Qui c'è solo la forma.

Quando il giocatore seleziona un elemento interattivo — porta, consolle, ponte, obiettivo — l'inspector
mostra **che cosa può chiedergli, e perché no**:

`D1 — Porta di laboratorio`

`Stato: chiusa`

`[ APRI ]`

`[ FORZA ]      richiede Force`

`[ SOVRASCRIVI ] non disponibile`

Tre corsie, non una lista piatta: **disponibile** · **disponibile a chi ha la capability** · **non
disponibile**. È la distinzione che rende leggibile una mappa in cui la stessa porta offre opzioni diverse a
unità diverse, e senza la quale il giocatore legge «bug» dove c'è «design».

## 18-bis.1 Il rifiuto è informazione, ma non deve perdere informazione

Il motivo si mostra sempre: un pulsante grigio senza spiegazione è un puzzle, non una scelta tattica. I reason
code disponibili sono quelli dello spec (`MissingCapability`, `WrongState`, `OutOfRange`, `NotOwner`,
`Blocked`, `Disabled`, `Destroyed`, `InsufficientResource`, `WrongPhase`).

Con un vincolo che vale più dell'elenco, ed è lo stesso di §17:

> **Nessun reason code può rivelare informazione che il Team Knowledge non possiede.**

Se un elemento è governato da una consolle che la squadra non ha osservato, il rifiuto dice `Blocked`, non
«controllato da S1». E il collegamento sorgente → bersaglio **non si replica al client per poi nasconderlo nel
widget**: nascondere il widget non è sicurezza, qui come nel planning.

## 18-bis.2 Che cosa non è

Non è il `Target / Hover Inspector` di §18, che descrive **unità**. Non è un pannello permanente: vale la
regola finale di §49 — compare sulla selezione e sparisce con essa.

E non elenca i **verbi come azioni**: un verbo non consuma uno slot suo, è il modo in cui un `Interact` già
speso si specializza. La Action Dock (§7) non cresce quando la mappa cresce.

---

# 19. Cost Preview

Durante la selezione di un'azione può mostrare:

- costo;
- risorsa prima;
- risorsa dopo;
- cooldown;
- charge consumata;
- requisito non soddisfatto.

Serve soprattutto per evitare errori di commit.

---

# 19-bis. Action Point

> ➕ **2026-11-13 — [D-613](../../decisions/RT_PDR_00_Decision_Log.md) e [D-612](../../decisions/RT_PDR_00_Decision_Log.md)**: i requisiti dell'HUD per il
> pool di Action Point di [ADR-0011](../../decisions/adr-0011-action-point.md) ([D-584](../../decisions/RT_PDR_00_Decision_Log.md),
> [D-592](../../decisions/RT_PDR_00_Decision_Log.md), [D-594](../../decisions/RT_PDR_00_Decision_Log.md)), con Riktor come eroe di prova. Motivazioni,
> rilievi del panel e casi limite stanno nel [referto](../../roadmap/plans/riktor-hud-ap-spec-panel-2026-11-13.md) §4. ✅ **2026-11-17, [#4150](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4150)**: budget, spesa e residuo dell'unità comandata, i pip e la privacy sul tipo sono implementati (19-bis.1 senza `Preview`, 19-bis.5); con [#4153](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4153) anche il rifiuto per budget della dock (19-bis.3, [D-625](../../decisions/RT_PDR_00_Decision_Log.md) (3)); con [#4155](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4155) l'anteprima del costo, `Preview` di 19-bis.1, e il costo del movimento di 19-bis.4 con la cella che il residuo non paga ([D-625](../../decisions/RT_PDR_00_Decision_Log.md) (2), colore [D-627](../../decisions/RT_PDR_00_Decision_Log.md)), per il percorso a un tratto di oggi; il resto no. ⌫ *Fino ad allora:* ⏳ **Nulla di questa sezione è
> implementato**: il codice HUD non legge nessun AP (`git grep -i -E "ActionPoint|OverBudget"` in `Source/RefactorTactics/UI` e
> `Source/RefactorTactics/Player` → 0, su `9560053a2`). Come nella colonna «Quando» di 19-bis.8: si possono costruire **subito** la somma e il
> residuo sul budget di oggi (19-bis.1, con `Budget` = 6), il costo nello slot (19-bis.2), l'anteprima del primo Move (19-bis.4) e la privacy
> (19-bis.5); il rifiuto per budget (19-bis.3) **quando `HUD-AP-1` è decisa**; la dock di Riktor (19-bis.6) **con il kit tradotto**; il budget per
> unità, la pila per fase, le reazioni a lista e le azioni ripetute (19-bis.7) **dopo E38**. Le questioni aperte sono `HUD-AP-1` e `HUD-AP-2` di
> [`OPEN_DECISIONS.md`](../../OPEN_DECISIONS.md).

## 19-bis.1 Budget, somma, residuo

Il view-model dell'unità comandata porta quattro numeri: `Budget`, il budget dell'unità per il turno (oggi la costante `ActionPointBudget` = 6;
con E38 un numero dell'unità, D-613 (1)); `Committed`, la somma dei costi del piano, letta da `URTPlanValidationLibrary::ActionPointsSpent`;
`Preview`, il costo del gesto in corso; `Residual`. Il widget non somma mai: legge. `Preview` e `Residual` sono il «risorsa prima / risorsa
dopo» del Cost Preview di §19.

Si mostrano come **pip**: una variante discreta della famiglia Resource di §37, un segmento per AP, perché gli AP sono interi piccoli e un
riempimento continuo li renderebbe una stima. Quattro stati: impegnato, anteprima, libero, sforato (in rosso, fuori dalla cornice). Dopo E38 un
budget diverso da 6 porta il tratto «modificato» e la causa nel tooltip, per esempio «+1: Magnetic Bastion, turno precedente».

## 19-bis.2 Il costo nello slot

Il costo è il **layer 4** di §7.1 e si legge da `FRTActionDef::ActionPointCost`, che esiste già: un badge di costo, e nessun badge per un costo 0
(`Wait`). Non si disegna nel PNG dell'icona. La forma del badge è aperta (`HUD-AP-2`). La grammatica delle icone dell'autore (cornice = fase,
glifo = elemento, tacche in alto a sinistra) è trascritta nel referto, Appendice B, perché il sorgente `skill.af` è locale e non versionato; le
sue tacche **sembrano** il costo, e se lo sono il badge è uno sprite a tacche scelto dal dato. Ogni Ultimate costa 3 in qualunque fase
(D-613 (4)); un segno proprio per il rango Ultimate è una proposta del panel, non decisa (`HUD-AP-2`).

➕ **Il dato** ([#4207](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4207), [D-640](../../decisions/RT_PDR_00_Decision_Log.md)): il costo è nella vista dello slot, `FRTAbilityCooldownView::ActionPointCost`, scritto da `BuildCatalogActionRow` e mai negativo. Lo portano anche la barra senza unità ([D-460](../../decisions/RT_PDR_00_Decision_Log.md)) e la barra di un'unità osservata (19-bis.5: il costo è catalogo, lo sforamento del budget no). Nessun widget lo disegna ancora: la forma del badge resta `HUD-AP-2`.

## 19-bis.3 Il rifiuto per budget

D-459 dà a `Invalid` due significati: **A**, il bersaglio sotto il puntatore sarebbe rifiutato (vocabolario `ERTTargetRefusal`); **B**, il
piano è illegale (`ValidatePlan`) e lo slot porta l'azione colpevole. Il budget aggiunge un caso che D-459 non copre: un'azione armata che il
piano non può pagare. **Proposta, da decidere** (`HUD-AP-1`; se accettata, emenderebbe D-459): lo slot armato prende `Invalid` col reason code che
`ValidatePlan(piano + armata)` restituisce, e gli slot già pianificati non cambiano stato; quale motivo vince quando anche il bersaglio è
rifiutato resta aperto. Nel validatore di oggi il budget precede lo slot (`OnCooldown` → `OverBudget` → `SlotOccupied`,
`RTPlanValidationLibrary.h:93-103`). Il canale B non ha un produttore per il budget: con D-613 (1) il budget del turno è noto prima di
pianificare, e un piano validato non cambia.
➕ **2026-11-14** ([D-615](../../decisions/RT_PDR_00_Decision_Log.md) (1)): al lock-in il server rifiuta il Ready di un piano `OverBudget`,
`OnCooldown` o con una seconda copia vietata da [D-614](../../decisions/RT_PDR_00_Decision_Log.md), e il piano si svuota. È l'autorità che fa del
budget una regola; come l'HUD lo mostri resta di `HUD-AP-1`. ⏳ Non implementata: entra con E38.
➕ **2026-11-17 — [D-625](../../decisions/RT_PDR_00_Decision_Log.md) (3)**: `HUD-AP-1` è decisa contro la proposta qui sopra. Un'abilità che il piano non può pagare **non si arma**: lo slot della dock si spegne come in cooldown, col motivo `OverBudget` nel tooltip, e si riaccende quando il residuo basta. D-459 resta intera: non c'è un terzo caso di `Invalid`, e la domanda su quale motivo vinca col bersaglio rifiutato non si pone. Il criterio di 19-bis.3 in 19-bis.8 cambia di conseguenza. ⏳ Non implementata.

## 19-bis.4 Il costo del movimento

Il movimento non è uno slot (D-425, D-456), ma costa AP: 2 per ogni profilo (D-584 (2), D-594). All'hover su una cella raggiungibile i pip
mostrano −2 e il residuo, letti dal validatore. La variazione per cella resta sui Movement Point (D-117): una riduzione di MP si vede come celle
non raggiungibili nell'anteprima del percorso, non come un rifiuto (`InsufficientMovementPoints` non ha produttore, D-190). Sono aperti
(`HUD-AP-1`) la resa di una cella raggiungibile in MP quando il residuo è minore di 2, e se un waypoint in più sia un secondo Move (la lettura di
D-613 (2), confermata da [D-614](../../decisions/RT_PDR_00_Decision_Log.md), rende Move ripetibile) o l'estensione del primo, il cui profilo
D-425 deriva dalla distanza. ➕ **2026-11-14** ([D-615](../../decisions/RT_PDR_00_Decision_Log.md) (5)): l'ordine di dichiarazione non decide mai
la risoluzione. Lettura dell'assistente in D-615, non decisione: due Move separati della stessa unità non avrebbero più un ordine fra loro, e
questo pesa sulla scelta fra un secondo Move e l'estensione del primo senza deciderla; la scelta resta aperta in `HUD-AP-1`.
➕ **2026-11-17 — [D-625](../../decisions/RT_PDR_00_Decision_Log.md) (1) (2)**: il percorso resta uno. Il primo tratto prende la banda di D-425 dalla distanza (Move, poi Sprint fino al suo tetto); oltre il tetto dello Sprint nasce un tratto concatenato, e ogni tratto oltre il primo costa altri 2 AP, nell'ordine della catena delle celle. Una cella raggiungibile in MP che il residuo non paga resta visibile col colore di rifiuto e il motivo `OverBudget` all'hover, e il click non pianifica. Lettura dell'assistente in D-625 (f): all'hover su una cella che allunga un percorso già pianificato i pip mostrano 0 finché la cella sta nel tratto pagato, −2 quando ne apre uno nuovo. ⌫ *Fino al 2026-11-18:* ⏳ Non implementata.
✅ **2026-11-18 — [#4155](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4155)**, per il percorso a un tratto di oggi: all'hover su una cella del ventaglio, senza un movimento nel piano, i pip mostrano il costo della voce Move (2) in `Preview`, e `Residual` è il residuo dopo il gesto; con un percorso già pianificato il waypoint lo allunga a costo 0. Il −2 di un tratto nuovo entra con CP 38.16 ([#4117](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4117)), perché oggi nessun waypoint lo apre. Quando il residuo non paga il Move, il ventaglio prende `MovementOverBudget` in rosso cupo `#8B1E3F` ([D-627](../../decisions/RT_PDR_00_Decision_Log.md)), l'hover su una sua cella scrive «Non si muove: …» dove l'HUD scrive il rifiuto di un bersaglio, e il click non posa il waypoint (`ARTUnit::CanAffordMoving`). Anche l'hover su uno slot della dock dà il suo `Preview`, il delta di `ActionPointsAfterArming`. Il gesto in corso lo dichiara il controller (`ARTPlayerController::ActionPointsAfterGestureNow`). ⏳ A schermo non giudicata: `PIE-HUD-AP-PREVIEW`.
✅ **2026-11-18 — fetta 38.16b di [#4117](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4117)**, i tratti ([D-625](../../decisions/RT_PDR_00_Decision_Log.md) (1), [D-628](../../decisions/RT_PDR_00_Decision_Log.md) (2) (3)): il ventaglio è verde fino ai tratti che il residuo paga e rosso cupo nel tratto successivo, e oltre non c'è niente; ogni cella sa il costo in Movement Point del percorso fino a lei. All'hover i pip mostrano 0 finché la cella sta nel tratto pagato e −2 per ogni tratto che apre (la lettura (f) di D-625), e una cella rosso cupo dà «Non si muove: …» come prima. Sotto `Sneak` o col `Withdraw` riservato il ventaglio si ferma al tetto, senza un tratto successivo ([D-626](../../decisions/RT_PDR_00_Decision_Log.md) (1)). ⏳ A schermo non giudicata: `PIE-HUD-AP-PREVIEW`, che da qui comprende i tratti.
➕ **2026-11-19 — [D-631](../../decisions/RT_PDR_00_Decision_Log.md)**, dopo la seduta pilotata di `PIE-HUD-AP-PREVIEW` ([evidenza](../evidence/4159/seduta-pilotata-2026-11-19.md)): «Non si muove: …» e i pip rossi sono la lettura del gesto del movimento, e compaiono solo quando nessuna azione è armata. In un piano pieno un'azione è sempre armata (con lei il contesto è `Targeting`, con uno scatto armato il waypoint è chiuso), e lì bastano il ventaglio rosso cupo e il click che non pianifica. Restringe D-625 (2). A schermo: `PIE-HUD-AP-PREVIEW` 🟡, giudicata sulle tavole.
➕ **2026-11-29 — [D-635](../../decisions/RT_PDR_00_Decision_Log.md) (3), seconda fetta ([#4199](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4199))**: il ventaglio pagato si divide in fasce per il costo del percorso — gialla fino al tetto di `Sneak`, verde fino a quello di `Move`, blu fino al tetto nudo del primo tratto, blu tratteggiato ogni tratto in più che il residuo paga, verde tratteggiato con la corsa negata —, e il rosso cupo di D-627 resta per ciò che il residuo non paga (§4.2). I pip non cambiano. All'hover su una cella che il click pagherebbe un'etichetta accanto alla cella dice il profilo e il costo dell'intero movimento dopo il click (§4.2.2), mentre i pip mostrano il `Preview` di sempre, cioè quanto il gesto aggiunge: su una cella del tratto già pagato di un percorso tracciato i pip dicono 0 e l'etichetta il totale. Sulle celle rosso cupo l'etichetta non c'è, e «Non si muove: …» e i pip rossi restano alle condizioni di D-631. Nessuna regola cambia. ⏳ Fasce ed etichetta a schermo non giudicate: `PIE-MAP-FASCE-MOVIMENTO`. I pip, che non cambiano, restano a `PIE-HUD-AP-PREVIEW` (🟡).

## 19-bis.5 Privacy

Le viste costruite per un'unità **non comandata** (la barra dell'osservato di §18.1, e ogni altra vista di un'unità che non si comanda) non
portano nessun campo del piano o del budget (`Budget`, `Committed`, `Preview`, `Residual`), in nessuna fase. La somma spesa rivelerebbe la
dimensione del piano, e un residuo dedotto dagli eventi sarebbe falso, perché le reazioni armate e non scattate hanno già speso. Il costo di
catalogo delle voci (19-bis.2) resta, perché il kit di un nemico osservato è pubblico (§18.1). Gli AP degli **alleati** stanno nella Team intent
card (§17.1), da `FRTIntentView` filtrata per squadra. La prova si fa sul **tipo** della vista, che non ha quei campi, non sul widget che li
nasconde (§17, §17.2).

## 19-bis.6 La dock provvisoria di Riktor

[D-612](../../decisions/RT_PDR_00_Decision_Log.md) (4): un attacco base, **sei** abilità, **due** reazioni e l'Overclock, più le cinque generiche che
hanno una lettera (`GenericHotkeys`, §6.7). Le sedici voci del kit di Riktor restano nel catalogo. Sono aperti chi sceglie quali voci occupano i
posti e quando (`KIT-2`), la struttura del kit (`KIT-1`), la skill di overclock di Riktor, che non esiste ancora (`KIT-3`), e la sede delle voci
che l'equipaggiamento concede (oggi `EquipLoadout`), che si ridisegna con D-612 (6). Lettura: i posti d'eroe sono dieci, quanti i tasti numerici di
oggi (`OnAbility1`…`OnAbility10`). Il gate `PlayerInput.EveryKitEntryIsReachable` misura le voci del kit contro i tasti, non le voci
d'equipaggiamento (E48).

## 19-bis.7 Che cosa aspetta E38

- **Budget per unità** (D-613 (1)): `Budget` letto dall'unità per il turno, e il tratto «modificato» dei pip.
- **Ghost Timeline a pile** (§8): ogni fase è una pila verticale, e le fasi restano l'asse orizzontale. Dentro la pila l'ordine è quello di
  risoluzione, cioè priorità del catalogo e poi ~~ordine di dichiarazione (D-613 (3))~~ ordine del motore, id dell'azione e poi unità
  (D-615 (5)), letto dallo stesso comparatore del resolver; ~~la timeline permette di cambiare l'ordine di dichiarazione~~.
  La colonna `Cleanup` compare quando il piano ha un'azione di quella classe.
  ➕ **2026-11-14** ([D-615](../../decisions/RT_PDR_00_Decision_Log.md) (5)): l'ordine di dichiarazione non decide mai la risoluzione, e resta nel
  piano e nel TurnLog solo per mostrarlo; nel Blast l'ordine della pila non decide i punti vita, perché il danno resta simultaneo anche fra due
  azioni della stessa unità (D-615 (3)). Lettura dell'assistente in D-615: la timeline mostra ancora l'ordine del comparatore, ma spostare una voce
  non cambia l'esito, e se offrire lo spostamento resta dell'owner dell'HUD; due copie della stessa azione si ordinano per bersaglio e cella, mai
  per dichiarazione. Le parti barrate seguivano D-613 (3), che D-615 (5) ribalta.
  ✅ **2026-11-19 — HUD-AP.5b ([#4159](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4159))**: la timeline del piano
  (`FRTPlanPreview`, CP 11.5 [#172](https://github.com/DegrassiAaron/refactor-tactics-main/issues/172)) porta ogni voce principale e ogni voce di
  Prep, non più la sola principale a fuoco, e `FRTPhasePreviewEntry::StackIndex` dà il posto nella pila della macro-fase, da 1. L'ordine è quello
  del resolver: nel Prep `NumberInstancesByContent`, come `ResolvePrep`; nel Blast e nel Cleanup `URTActionQueueLibrary::MainVisitLess`, la regola
  che `ARTTurnManager::MainTurnsOf` usava al suo interno e che ora è una funzione sola per entrambi. Il movimento resta una voce, con tutti i tratti.
  Area e linea di mira sulla mappa restano della principale a fuoco. ⚠️ **L'indice non ha ancora una vista che lo disegni**: la HUD non ha un widget
  della timeline, e sulla mappa i ghost delle voci si posano uno per voce e si impilano per cella, non per colonna. Le reazioni restano una sola
  in `FRTReactionPreview`: la lista nella timeline è un seguito di CP 38.15 ([#4116](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4116)). ⏳ A schermo: `PIE-HUD-AP-STACKS`.
- **Reazioni come lista** (§11, D-592): N diramazioni, ciascuna con nome, trigger, condizione e costo. ~~Due reazioni sullo stesso micro-step stanno
  in un solo prompt, una riga ciascuna, con HOLD per ultimo.~~
  ➕ **2026-11-19** ([D-630](../../decisions/RT_PDR_00_Decision_Log.md)): la frase barrata non era una decisione, e contraddiceva
  [D-167](../../decisions/RT_PDR_00_Decision_Log.md). Le finestre di più unità dello stesso giocatore nello stesso micro-step restano **in serie**.
  Per una sola unità il caso oggi non ha produttore: il prompt nasce solo per l'Overwatch, uno per piano, e per il `Brace` nel Blast, mentre
  le reazioni di slot scattano senza chiedere. Più bersagli della stessa reazione sono già un prompt solo (§11.2). Il criterio si riapre
  quando una reazione aprirà una finestra nel Move.
- **Azioni ripetute** (~~D-613 (2), come la legge l'assistente~~ [D-614](../../decisions/RT_PDR_00_Decision_Log.md)): un'azione con cooldown compare al più una volta, quelle senza (attacco base, Move,
  `Wait`) ~~si ripetono, con la riserva dell'autore sulle abilità ripetibili ancora da definire (`MSP-1.r`)~~ si ripetono finché il budget lo consente. Lo stato `Planned` diventa un
  contatore, e il rifiuto nomina l'occorrenza.
  ✅ **2026-11-18 — HUD-AP.5a ([#4159](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4159))**: `FRTAbilityCooldownView::PlannedCount` conta le voci del piano che portano la
  posizione del kit, in ogni classe, e lo slot mostra «×N» da 2 in su; il rifiuto del validatore nomina la copia colpevole («2ª copia»)
  nell'avviso `Critical` e nel tooltip (`PlanInvalidOccurrence`, da `OffendingDeclarationIndex`). Il contatore lo costruisce il C++ quando
  l'asset dello slot non lo dichiara. ⏳ A schermo: `PIE-HUD-AP-PLAN-COUNT`. Le pile e il prompt restano per HUD-AP.5b e HUD-AP.5c.
  ➕ *2026-11-19*: le pile sono implementate da HUD-AP.5b, nella nota della Ghost Timeline qui sopra; il prompt di HUD-AP.5c è rinviato da
  [D-630](../../decisions/RT_PDR_00_Decision_Log.md), nella nota delle reazioni come lista qui sopra.
  ➕ **2026-11-14**: la riserva di `MSP-1.r` è chiusa da D-614 (con cooldown una copia per piano, senza cooldown ripetibile finché il budget lo
  consente). Con [D-615](../../decisions/RT_PDR_00_Decision_Log.md) (4) `Action.Overwatch` prende cooldown 1: una per piano, e ancora in ogni turno.
  Con la (7) i sette moduli di reazione di oggi prendono cooldown 1, e un valore più alto entra con la skill che lo chiede. Con la (6) per la
  regola della copia conta il cooldown della riga di catalogo, prima della variante d'arma: l'attacco base resta ripetibile anche con
  `Weapon.Overcharge`. ⏳ Il cooldown 1 di Overwatch e moduli entra con E38, in CP 38.13 e CP 38.15; fino ad allora vale 0
  (`RTCatalogLibrary.cpp:1383-1385` per l'Overwatch, `:571` per i moduli).

## 19-bis.8 Criteri d'accettazione

Tutti `NOT RUN`: sono criteri, non esiti.

| Requisito | Criterio | Quando | Prova |
|---|---|---|---|
| 19-bis.1 | Piano vuoto: `Budget` 6, `Committed` 0, `Residual` 6. Move + attacco base: `Committed` 4, `Residual` 2, e `Committed` è il valore di `ActionPointsSpent` | subito | Automation su `URTHudViewModel`. ✅ `HudViewModel.ActionPointsReadTheValidatorSum` (#4150) |
| 19-bis.1 | Un budget del turno a 7 mostra sette pip col tratto «modificato» | dopo E38 | Automation. ✅ `HudViewModel.ActionPointPipsFollowTheView` e `ScreenHud.DockShowsActionPointPips` (#4150): il tratto è l'etichetta «AP» in `Cyan`; la causa nel tooltip no, nessun dato la porta |
| 19-bis.2 | Per ogni voce di Riktor e per le generiche il badge mostra `ActionPointCost`; `Wait` non ha badge | subito | Automation sul catalogo |
| 19-bis.3 | ~~Con un piano Move + attacco base + una reazione (6 AP), armare `Guard` (1) dà allo slot armato `Invalid` col reason `OverBudget` e gli altri slot non cambiano~~; con un piano Move + attacco base (4), armare la reazione (2) non accende niente. ➕ Da [D-625](../../decisions/RT_PDR_00_Decision_Log.md) (3): con un piano da 6 AP su un budget di 6, ogni slot che costa almeno 1 (`Guard` compreso) è spento e non si arma, col motivo `OverBudget` nel tooltip, e `Wait` (0) resta armabile; nessuno slot già pianificato cambia stato. La parte barrata era la proposta che D-625 scarta | `HUD-AP-1` decisa da D-625 | Automation. ✅ [#4153](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4153): `PlayerInput.UnaffordableActionDoesNotArm` e `HudViewModel.UnaffordableActionIsUnavailableWithItsReason`. «Il residuo basta» è letto come la spesa DOPO il gesto: la voce che il gesto sostituisce si libera (`ARTUnit::ActionPointsAfterArming`) |
| 19-bis.4 | All'hover su una cella raggiungibile i pip mostrano −2 senza click | subito | Automation sulla vista del percorso; PIE. ✅ [#4155](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4155): `ScreenHud.DockShowsTheGestureCost` (hover sulla cella e sullo slot, ventaglio `MovementOverBudget`, motivo all'hover), `HudViewModel.MovePreviewIsTheComposedPlanSpend` (la spesa prevista è quella del piano dopo il click, bande Move e Sprint), `HudViewModel.ActionPointPipsShowTheGesture`, `PlayerInput.UnaffordableMoveDoesNotPlan` (D-625 (2)). Il −2 del tratto nuovo aspetta CP 38.16; PIE ⏳ `PIE-HUD-AP-PREVIEW` |
| 19-bis.5 | Il tipo della vista dell'osservato non ha campi del piano o del budget; la vista dell'unità comandata li ha | subito | Automation. ✅ `Privacy.ActionPointsLiveOnlyInTheCommandedView` (#4150), su `FRTUnitCardView`, `FRTGlanceView` e `FRTInspectView`. ➕ La vista dello slot ha due eccezioni per nome esatto: `bOverBudget` (#4153) e, da [#4207](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4207), `ActionPointCost`, il costo di catalogo, provato per valore da `HudViewModel.CatalogActionPointCostIgnoresThePlan` |
| 19-bis.6 | La dock di Riktor ha i posti di D-612 (4), ognuno con un tasto | con il kit tradotto | Automation, accanto a `PlayerInput.EveryKitEntryIsReachable` |
| 19-bis.7 | Una voce del kit due volte nel piano: lo slot ne mostra il numero; un rifiuto della regola della copia nomina la copia colpevole | dopo E38 | Automation. ✅ [#4159](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4159) (HUD-AP.5a): `HudViewModel.PlannedCountsEveryCopy`, `HudViewModel.RefusalNamesTheOccurrence`; PIE ⏳ `PIE-HUD-AP-PLAN-COUNT` |
| 19-bis.7 | Due o più azioni nella stessa fase stanno in una pila con indici 1…N, nell'ordine del resolver; permutare la dichiarazione non cambia la pila | dopo E38 | Automation; PIE a 1920×1080. ✅ [#4159](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4159) (HUD-AP.5b): `Preview.StackFollowsTheResolverNotTheDeclaration`; PIE ⏳ `PIE-HUD-AP-STACKS`. L'indice è nel view model, e nessuna vista lo disegna ancora |
| 19-bis.7 | ~~Due reazioni sullo stesso micro-step danno un prompt solo~~ | rinviato | ⛔ Rinviato da [D-630](../../decisions/RT_PDR_00_Decision_Log.md): le finestre di più unità restano in serie ([D-167](../../decisions/RT_PDR_00_Decision_Log.md)), e per una sola unità il caso non ha produttore. Si riapre quando una reazione aprirà una finestra nel Move |

---

# 20. Layer / Elevation Indicator

Con mappe multilivello deve poter indicare:

- current layer;
- sopra/sotto;
- tetto;
- ponte;
- tunnel;
- transizione verticale.

Deve restare compatto.

La quota deve essere percepita principalmente nel mondo 3D, non trasformata in tabella HUD.

---

# 21. Objective State

Oltre al punteggio può comunicare:

- neutral;
- controlled;
- contested;
- capture progress;
- scoring next turn;
- objective changed;
- temporary lock;
- countdown.

---

# 22. Plan Health / Validity

Non limitarsi a `VALID / INVALID`.

Possibili stati:

- Plan Valid;
- 1 Warning;
- Friendly Fire Risk;
- Depends On Ally;
- Resource Conflict;
- Invalid Target;
- Path Recompute Required.

Il reason code deve arrivare dalla logica, non essere inferito dal widget.

---

# 23. Ping e coordinazione

Supporto futuro/contestuale:

- ping ricevuto;
- focus target;
- hold;
- block route;
- area attention;
- short label;
- temporary drawing.

Devono avere TTL e sparire automaticamente.

---

# 24. Tactical Overlay Selector

Controllo piccolo e richiudibile.

Esempio:

`TACTICAL VIEW ▼`

- Default
- Movement
- Threat
- Visibility
- Sound
- Terrain

Non usare sei pannelli sempre aperti.

---

# 25. Partial Knowledge

Non usare una classica mappa nera.

Una mappa nera è un velo opaco steso **sopra** un terreno noto: resta vietata.

🔴 **Qui seguiva «La mappa statica resta leggibile», e [D-225](../../decisions/RT_PDR_00_Decision_Log.md) l'ha
resa falsa il 2026-08-28.** La geometria che nessuno della squadra osserva **non si disegna** — che è un'altra
cosa dal coprirla: è l'assenza del disegno, non un disegno che nasconde.

Resta leggibile ciò che la squadra osserva o ha osservato.

Stati informativi:

## Hidden

Nessun marker.

## Uncertain Contact

`?` + area approssimata.

## Detected

Rappresentazione normale autorizzata.

## Last Contact

Marker storico fading.

La style guide include un Tactical Marker `LAST CONTACT`.

---

# 26. Sound / Acoustic Information

Il rumore è informazione, non rivelazione automatica della posizione esatta.

La modalità Sound può mostrare:

- direzione;
- area di incertezza;
- categoria;
- intensità;
- età;
- masking;
- rumore ambientale.

Possibili eventi HUD temporanei:

- footsteps detected;
- gunshot;
- explosion;
- electric discharge;
- environmental noise;
- decoy.

Il Sound overlay deve restare contestuale.

---

# 27. System Notices

Possibili notifiche transitorie:

- Plan Committed;
- Ally Changed Plan;
- Target No Longer Valid;
- Path Recomputed;
- Objective Updated;
- Contact Lost;
- Noise Detected;
- Reaction Armed;
- Connection Issue;
- Waiting For Server;
- Reconnected.

Non usare toast invasivi per ogni microevento.

---

# 28. Network / Competitive State

HUD tecnico necessario per build online:

- connection warning;
- reconnect;
- waiting for server;
- stale state;
- server response pending;
- desync/error, se rilevato.

Questi elementi devono essere separati dalla semantica gameplay.

---

# 29. Playback Controls

Durante Resolution possono esistere:

- pause visiva;
- speed;
- skip;
- focus event.

Sono controlli di presentazione.

Non alterano:

- snapshot;
- resolver;
- ordine logico;
- outcome;
- seed.

## 29.1 Cosa esiste in v0.1, e con quale superficie

> Scritto il **2026-08-16** con CP 47.7 ([#1015](https://github.com/DegrassiAaron/refactor-tactics-main/issues/1015)).
> Questa sezione descriveva quattro controlli **possibili**; due esistono, due no, e senza dirlo la sezione
> non distingue una decisione presa da una non ancora presa.

| Controllo | v0.1 | Dove |
|---|---|---|
| **skip** | ✅ il **comando** e l'**etichetta** (⏳ il posto non è giudicato in PIE) | `Spazio` → `ARTPlayerController.cpp:2109` → `SkipPlayback()`. L'etichetta `(Spazio: salta)` la rende `ControlHintText` nell'header, da `ARTHUD::ComposeControlHint` ([D-538](../../decisions/RT_PDR_00_Decision_Log.md)), **solo dove il tasto risponde**: in autobattle `OnLockIn` esce su `IsPlanningInputInert` e l'etichetta tace; ~~sta dentro `ComposeMatchStatusLine`, che nessuno chiama~~ |
| **speed** | ✅ il **comando** e l'**etichetta** (⏳ il posto non è giudicato in PIE) | `V` → `ARTPlayerController.cpp:2215` → `OnCyclePlaybackSpeed`. L'etichetta `Velocità: x1` la rende `ControlHintText`, da `ARTHUD::ComposeControlLabel` ([D-538](../../decisions/RT_PDR_00_Decision_Log.md)); il tasto `(V)` si nomina **solo dove risponde**: non se chi guarda comanda un'unità viva ([D-350](../../decisions/RT_PDR_00_Decision_Log.md)); ~~`x1 · x2 · x4` è `ComposePlaybackSpeedLabel`, che nessuno chiama~~ |
| **pause visiva** | ⛔ **fuori scope dichiarato** | è del Replay Player (`RT-FEAT-REPLAY-ARCHIVE`, #472/#999): lì si guarda una partita **registrata**, qui una **in corso** |
| **focus event** | ⏳ non deciso | nessuna issue |

> 🔴 **Rimisurato il 2026-09-15 su `6144b5d0`: entrambe le etichette sono uscite dallo schermo, e i
> due comandi no.** Le due celle dicevano ~~«✅ esiste»~~ e rimandavano al Canvas: la §A di
> [#1936](https://github.com/DegrassiAaron/refactor-tactics-main/issues/1936) ha rimosso i pannelli
> screen-space (`34b7a496`, 2026-09-07), e con la barra di stato se ne sono andati `(Spazio: salta)` e
> `x1 · x2 · x4`. I due tasti restano bindati e funzionanti — **il giocatore comanda il playback senza
> vedere che cosa sta comandando**: un comando muto non somiglia a un difetto, somiglia a un tasto che non fa nulla.
>
> Il buco è dichiarato e ha un owner: è la §F che deve portare quelle righe in UMG, dove la §4.1 le vuole,
> e il difetto dei compositori senza consumatore è
> [#2764](https://github.com/DegrassiAaron/refactor-tactics-main/issues/2764).

> ✅ **Chiusa nel codice e nell'asset il 2026-10-25 da [D-538](../../decisions/RT_PDR_00_Decision_Log.md).** Entrambe le etichette tornano a schermo nell'header UMG, in una riga sotto la barra (`ControlHintText`): `(Spazio: salta)` con la percentuale in Risoluzione, `(P: pausa)` e `(RMB: annulla)` in Pianificazione, `Velocità: xN` sempre. **Un tasto si nomina solo dove risponde**: `Spazio` e `RMB` non in autobattle, `(V)` non da una partita presidiata, `P` sempre. Il testo ha **una sede sola**, `ARTHUD::ComposeControlLabel`; il widget la inoltra senza ricomporla. Il posto lo giudica l'autore in PIE (`PIE-V01-SCREENHUD`): finora è misurato il testo, non il layout.

⚠️ ~~**La `speed` è resa in Canvas, non come widget §4.1, ed è una deviazione consapevole da §13.2.**~~ ~~**La `speed` non è resa affatto, e la deviazione da §13.2 resta.**~~ **Dal 2026-10-25 ([D-538](../../decisions/RT_PDR_00_Decision_Log.md)) la `speed` è resa come etichetta in sola lettura nell'header §4.1 (`Velocità: x2`, con `(V)` dove il tasto risponde); il *controllo* resta il tasto `V`, e la deviazione da §13.2 resta per quello.** La §13.2 elenca i `playback controls` fra gli elementi promossi nel `Resolution HUD`, cioè nel layer §4.1 — che è UMG. ~~In v0.1 il controllo vive nella riga di stato del Canvas, insieme a `skip`.~~ ~~Quella riga non esiste più (vedi la nota qui sopra): la deviazione si è trasformata da «resa altrove» in «non resa», che è **peggio** e non «uguale».~~ Le due ragioni che avevano motivato la deviazione reggono ancora, ed è il motivo per cui questa sottosezione si corregge invece di cancellarsi; in ordine di peso:

1. **Il contratto §4.1 vieta al widget di raggiungere il modello.** `URTScreenHudWidgetBase` non espone
   l'`ARTTurnManager` ai Blueprint — *«se non c'è il puntatore, non c'è il modo di ricalcolare»* — e
   `URTHudViewModel` è interamente `BlueprintPure`: **cinque viste, zero comandi**. Un controllo che
   *scrive* avrebbe richiesto di aprire una porta di scrittura in quel contratto, cioè una decisione
   architetturale, dentro un checkpoint che il suo stesso DoD dichiara «solo presentazione».
2. Un `WBP_RT_*` nuovo costa un `.uasset` — quindi una seduta d'editor dedicata e passi manuali —
   per un controllo che è un numero e un tasto.

**Quando questa deviazione va sciolta**: quando lo Screen HUD §4.1 acquisisce un percorso di *comando*
— cioè quando un widget avrà un modo dichiarato di scrivere nel modello. Allora `speed` e `skip` si
spostano insieme, e questa sottosezione va cancellata invece che aggiornata.

## 29.2 L'etichetta dice due numeri quando ne servono due

La velocità mostrata **non è sempre quella scelta**. La composizione è `Max(Viewer, Cap)`
(`URTPlaybackLibrary::EffectivePlaybackSpeed`, CP 47.2): quando il tetto di durata morde più forte della
preferenza, a scorrere è il tetto.

- coincidono → **un numero**: `x2`
- divergono → **due numeri, e chi vince**: `x2 -> x3 (tetto)`

⚠️ Mostrare la sola velocità scelta è l'implementazione che viene in mente per prima ed è **sbagliata**:
produce un'etichetta che dice `x1` mentre lo schermo scorre a `3x`. È il difetto che il controllo esiste
per togliere — dover dedurre il ritmo — aggravato dal fatto che un numero c'è e mente. Pinnato da
`RefactorTactics.HUD.PlaybackSpeedLabelDeclaresTheCapWhenItWins`.

⚠️ **Un limite noto, dichiarato**: la scelta **non sopravvive al riavvio** (`R`), perché `OpenLevel`
ricrea l'`ARTTurnManager`. Farla sopravvivere richiede uno stato fuori dall'attore, che v0.1 non ha.

---

# 30. Minimap

Per il vertical slice attuale:

**nessuna minimap permanente consigliata**.

Motivi:

- mappa relativamente contenuta;
- camera tattica;
- overview separata più leggibile;
- minimap duplicherebbe informazione.

Rivalutare solo quando dimensioni, verticalità e navigazione lo giustificano.

---

# 31. Persistente, contestuale, temporaneo

## Sempre visibile

- turn/phase/timer;
- selected unit essential state;
- compact team state;
- objective;
- essential action state.

## Contestuale

- target inspector;
- cost preview;
- facing;
- cover;
- elevation;
- ally intent detail;
- tactical overlay selector;
- warning details.

## Temporaneo

- Fast Reaction;
- combat result;
- objective capture;
- contact lost;
- noise detected;
- invalid plan;
- reconnect;
- system notice.

Questa classificazione è fondamentale per evitare sovraccarico.

---

# 32. Style Guide — palette

> ➕ **2026-11-29, [D-640](../../decisions/RT_PDR_00_Decision_Log.md)**: i colori delle fasi diventano quelli delle cornici delle icone dell'autore e sostituiscono quelli di D-233. ⏳ Non in codice e non in questa sezione: le tabelle qui sotto restano la fonte dei controlli sui colori finché la fetta dello stile dell'epic [#4206](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4206) non le riscrive insieme a `URTUIPalette` e al generatore dei glifi. Se valgono anche nell'overlay di mappa, dove [D-234](../../decisions/RT_PDR_00_Decision_Log.md) tiene i colori di squadra, è aperto.

Colori estratti dalla style guide PNG:

## Neutrali

| Token | Hex | Uso |
|---|---|---|
| `RT_UI_BG_Deep` | `#080F14` | fondo profondo |
| `RT_UI_BG_Panel` | `#151A23` | superfici panel |
| `RT_UI_BG_Raised` | `#212733` | superfici rialzate |
| `RT_UI_Frame_Deep` | `#203542` | bordi/struttura |
| `RT_UI_Frame_Mid` | `#4A5568` | bordi secondari |

## Accenti

| Token | Hex | Uso |
|---|---|---|
| `RT_UI_Cyan` | `#00E0FF` | focus, active, editing, shield |
| `RT_UI_Violet` | `#7C5CFF` | reaction, special state |
| `RT_UI_Amber` | `#FFD456` | selected, warning, commitment |
| `RT_UI_Red` | `#FF4D4D` | critical, invalid, low health |
| `RT_UI_White` | `#FFFFFF` | testo/icone ad alta priorità |

## Testo e fondi di stato

> Dal 2026-10-09, [D-482](../../decisions/RT_PDR_00_Decision_Log.md). Vengono dai mockup della skill bar e dalle
> tavole HUD A–F ([`hud-screens-2026-10`](../../research/design/hud/hud-screens-2026-10/SPECIFICA-ZONE.md)), che li
> usano tutte. Dove vivono a runtime lo dice [§32.1](#321-sede-a-runtime).

| Token | Hex | Uso |
|---|---|---|
| `RT_UI_Text_Primary` | `#E6EBF2` | testo corrente |
| `RT_UI_Text_Secondary` | `#A9B4C2` | etichette, testo di supporto |
| `RT_UI_Text_Disabled` | `#6B7684` | testo e icone spenti |
| `RT_UI_Frame_Off` | `#2E3746` | bordo spento |
| `RT_UI_BG_Selected` | `#2B2918` | fondo di uno slot selezionato |
| `RT_UI_BG_Reaction` | `#221E3A` | fondo di una reazione armata |
| `RT_UI_BG_Invalid` | `#2A1719` | fondo di uno stato non valido |
| `RT_UI_BG_ProfileActive` | `#0E2A33` | fondo della lettura del movimento attiva |

## Barra dei comandi e fasi

> Dal 2026-10-10, [D-489](../../decisions/RT_PDR_00_Decision_Log.md). Sono colori che la barra dei comandi usava già
> (#3498) e che §32 non aveva. Le quattro fasi sono quelle decise da [D-233](../../decisions/RT_PDR_00_Decision_Log.md):
> qui diventano token, senza cambiare valore. `Cleanup` resta senza colore ([D-232](../../decisions/RT_PDR_00_Decision_Log.md),
> `DEC-SB-3` aperta), e la reazione usa `RT_UI_Violet`, perché non è una quinta fase.

| Token | Hex | Uso |
|---|---|---|
| `RT_UI_Icon_Cooldown` | `#3A4454` | icona di un'azione in ricarica (`Stati.dc.html`) |
| `RT_UI_Violet_Light` | `#B9A8FF` | etichetta `REAZ.` e icona di una reazione armata (`Main.dc.html`) |
| `RT_UI_Phase_Prep` | `#56B4E9` | fase Prep |
| `RT_UI_Phase_Dash` | `#009E73` | fase Dash |
| `RT_UI_Phase_Blast` | `#D55E00` | fase Blast |
| `RT_UI_Phase_Move` | `#0072B2` | fase Move |

Nota: i token semantici possono derivare da questi colori, ma la UI non deve dipendere solo dal colore.

## 32.1 Sede a runtime

> Dal 2026-10-10, [D-489](../../decisions/RT_PDR_00_Decision_Log.md) (#3610).

Ogni token di questa sezione ha un valore in `ERTUIToken`, e il suo colore si legge con
`URTUIPalette::ColorFor(Token)` ([`RTUIPalette.h`](../../../Source/RefactorTactics/UI/HUD/RTUIPalette.h)): un
`FLinearColor` già decodificato da sRGB, che un Blueprint legge con un nodo puro. Il nome del valore è il token senza
`RT_UI_`: `Text_Primary` è `RT_UI_Text_Primary`.

- **Un widget non ricopia un colore di questa sezione.** Prende il token. `URTActionSlotWidget` lo fa dal
  costruttore; i `WBP_*` lo faranno con le sedute di stile. I colori che §32 non ha (il radar, l'overlay delle
  unità) restano letterali finché una seduta di stile non decide se portarli su un token, perché farlo cambia i pixel.
- **Questa tabella e la palette in C++ si controllano a vicenda.** `RefactorTactics.UI.Palette.MatchesStyleGuide`
  rilegge le righe `RT_UI_…` di questa sezione. Fallisce se un token dell'enum manca qui, se una riga qui manca
  nell'enum, o se un esadecimale non coincide.
- **Il generatore degli asset ne tiene una copia, e anche quella è controllata.** Le tabelle `CHROME` e
  `PHASE_INK` di `tools/hud-assets/generate_hud_assets.py` copiano i token di questa sezione che le icone usano.
  Il gate `PAL` del generatore, e il referto `python tools/hud-assets/color_metrics.py`, li confrontano per
  nome, rileggendo le righe di questa sezione e solo di questa: un valore cambiato da una parte sola è un
  rosso ([#3627](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3627)). Chi ritocca un token
  qui rilancia il referto: è fra i controlli di [`AGENTS.md`](../../../AGENTS.md) §9. ⚠️ Il token del testo spento
  di questa sezione **non** è il grigio semantico delle icone di
  [`02-color-system.md`](../../research/design/icon/visual-language/02-color-system.md): stessa parola, due
  token, due valori, e nessuno dei due va allineato all'altro.
- **Gli esadecimali scritti nei test dello slot non sono copie da migrare.** `RTActionSlotMockupLookTests` e
  `RTActionBarNamedPortsTests` li tengono letterali di proposito: sono l'oracolo, indipendente dalla palette, che
  dice che il passaggio ai token non ha cambiato un pixel.
- **Un token nuovo si aggiunge in due posti, nello stesso commit**: il valore in coda a `ERTUIToken`, con il suo
  caso in `URTUIPalette::SRGBFor`, e la riga in questa sezione.
- **Non è la palette degli overlay del mondo.** Quella è `URTOverlayPalette` (#1941). La linea dello scatto
  nel Canvas (`RTHUD.cpp`, [D-234](../../decisions/RT_PDR_00_Decision_Log.md)) resta un letterale, perché
  `overlay_colors()` di `tools/hud-assets/color_metrics.py` la rilegge da quella riga.

---

# 33. Style Guide — tipografia

> ➕ **2026-11-29, [D-640](../../decisions/RT_PDR_00_Decision_Log.md)**: per la barra delle azioni nuova l'autore ha scelto Kanit e Rubik, e l'opzione scelta dice che la regola dei caratteri dell'HUD cambia. ⏳ Non in codice: finché la fetta dello stile dell'epic [#4206](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4206) non li importa valgono Orbitron ed Exo 2. Fin dove arriva il cambio (testata, roster, registro) è aperto.

La style guide indica:

## Orbitron

Uso:

- headers;
- numeri;
- timer;
- phase label;
- valori importanti.

## Exo 2

Uso:

- UI;
- body text;
- label;
- descrizioni;
- tooltip.

Regole:

- leggibile a 1080p;
- evitare pesi troppo sottili;
- evitare testo molto piccolo;
- mantenere gerarchia chiara;
- non incorporare testo nei PNG riutilizzabili.

---

# 34. Style Guide — pannelli

Famiglie mostrate:

- Panel Primary;
- Panel Secondary;
- Panel Compact;
- Panel Tooltip;
- Panel Warning.

Caratteristiche:

- fondo scuro;
- bordi metallici sottili;
- cut corner;
- dettagli luminosi controllati;
- decorazione interna minima;
- centro relativamente uniforme.

## 34.1 Implementazione Unreal

Preferire pannelli **9-slice**.

Asset suggeriti:

- `RT_UI_Panel_Primary`
- `RT_UI_Panel_Secondary`
- `RT_UI_Panel_Compact`
- `RT_UI_Panel_Tooltip`
- `RT_UI_Panel_Warning`
- `RT_UI_Panel_FastReaction`
- `RT_UI_Panel_TeamIntent`

Non creare decori che si deformano quando il pannello viene ridimensionato.

---

# 35. Style Guide — pulsanti

Famiglie:

- Button Primary;
- Button Secondary;
- Button Icon.

Stati mostrati:

- Normal;
- Hover;
- Pressed;
- Disabled.

Asset suggeriti:

- `RT_UI_Button_Primary_*`
- `RT_UI_Button_Secondary_*`
- `RT_UI_Button_Icon_*`
- `RT_UI_Button_ConfirmPlan_*`

Il testo resta UMG.

---

# 36. Style Guide — portrait frame

Varianti:

- Own Character;
- Ally;
- Enemy / Neutral;
- Selected;
- KO / Unavailable.

Overlay separati:

- Ready;
- Editing;
- Selected;
- Targeted;
- Reaction Armed;
- Low Health;
- KO.

I portrait frame non devono dominare l'artwork del personaggio.

---

# 37. Style Guide — resource bars

Famiglie:

- Health;
- Shield;
- Resource;
- Timer / Progress.

Esempi presenti:

- Health `375 / 500`;
- Shield `250 / 350`;
- Resource `85 / 150`;
- Timer `23s`.

In Unreal separare:

1. frame;
2. fondo;
3. fill;
4. testo;
5. marker opzionali.

Non generare ogni percentuale come texture diversa.

---

# 38. Style Guide — icon system

La tavola include:

- Move;
- Wait;
- Guard;
- Overwatch;
- Attack;
- Dash;
- Cover;
- Height;
- Water;
- Fire;
- Electric;
- Reaction.

Requisiti:

- silhouette chiara;
- leggibile 24–48 px;
- preferibilmente tintabile;
- sfondo trasparente;
- coerenza di spessore;
- non eccessivamente dettagliata.

---

# 39. Style Guide — warning icons

Presenti:

- Critical;
- Friendly Fire;
- Collision;
- Insufficient Resource;
- Invalid Target;
- Uncertain Outcome.

Devono essere disponibili anche come:

- icon only;
- compact chip;
- full warning row.

---

# 40. Style Guide — tactical markers

Presenti:

- Confirmed;
- Predicted;
- Uncertain;
- Waypoint;
- Destination;
- Last Contact.

Aggiunte previste:

- Sound Contact;
- Targeted;
- Focus/Ping;
- Cover;
- Facing anchor.

---

# 41. Asset pipeline per Unreal

## 41.1 Cosa produrre come asset 2D

Buoni candidati:

- panel frame;
- button frame;
- action slot;
- portrait frame;
- status frame;
- resource frame;
- icon;
- warning icon;
- timeline node;
- reaction branch element;
- tactical marker;
- mask.

## 41.2 Cosa NON produrre come PNG statico

Non rasterizzare in asset fisso:

- path;
- AoE;
- reachable cells;
- facing cone;
- Overwatch cone;
- uncertainty area dinamica;
- ghost character;
- linee di targeting lunghe;
- riempimenti percentuali;
- cooldown numerici.

Questi elementi vanno generati dinamicamente in Unreal con:

- Material;
- UI Material;
- decals;
- geometry;
- instancing;
- line renderer custom;
- world-space primitives.

---

# 42. PNG e sorgenti

Per gli asset raster:

- PNG RGBA;
- alpha pulito;
- niente matte;
- crop consistente;
- padding consistente;
- niente testo incorporato;
- dimensioni power-of-two quando utile, non come dogma per UI;
- asset tintabile quando possibile.

Conservare anche la sorgente vettoriale/design quando disponibile.

---

# 43. Naming Unreal suggerito

Pattern:

`RT_UI_<Category>_<Name>_<State>`

Esempi:

- `RT_UI_Panel_Primary`
- `RT_UI_Panel_Warning`
- `RT_UI_Button_ConfirmPlan_Normal`
- `RT_UI_Button_ConfirmPlan_Hover`
- `RT_UI_Slot_Universal_Selected`
- `RT_UI_Slot_Ability_Cooldown`
- `RT_UI_Portrait_Selected`
- `RT_UI_Icon_Overwatch`
- `RT_UI_Icon_FriendlyFire`
- `RT_UI_Phase_Blast`
- `RT_UI_Branch_Reaction`
- `RT_UI_Marker_Uncertain`

---

# 44. Struttura Content suggerita

```text
Content/RT/UI/
├── HUD/
├── Panels/
├── Buttons/
├── ActionSlots/
├── PortraitFrames/
├── Bars/
├── Timeline/
├── Icons/
│   ├── Actions/
│   ├── Tactical/
│   ├── Environment/
│   └── Warnings/
├── Markers/
├── Materials/
└── Debug/
```

---

# 45. Componenti UMG suggeriti

Esempi di widget:

- `WBP_RT_TacticalHUD`
- `WBP_RT_TurnHeader`
- `WBP_RT_TeamRoster`
- `WBP_RT_TeamMember`
- `WBP_RT_SelectedUnitPanel`
- `WBP_RT_ObjectivePanel`
- `WBP_RT_ActionDock`
- `WBP_RT_ActionSlot`
- `WBP_RT_GhostTimeline`
- `WBP_RT_PhaseSlot`
- `WBP_RT_WarningStack`
- `WBP_RT_CombatLog`
- `WBP_RT_WhyPanel`
- `WBP_RT_FastReaction`
- `WBP_RT_TacticalViewSelector`

La logica competitiva non vive nei widget.

---

# 46. Stati HUD di riferimento

Per validare il design completo devono esistere almeno questi mockup:

## A. Planning — Clean

- nessun warning;
- unità selezionata;
- action dock;
- objective;
- roster.

## B. Planning — Selected + Warning

- azione selezionata;
- costo;
- warning;
- Ghost Timeline.

## C. Planning — Team Intent

- alleati con intenti;
- conflict warning;
- focus ally.

## D. Resolution

- action dock collassato;
- phase timeline;
- combat log;
- outcome.

## E. Fast Reaction

- prompt compatto;
- countdown;
- FIRE / HOLD.

## F. Partial Knowledge

- uncertain contact;
- last contact;
- sound contact.

---

# 47. Criteri di revisione visiva

## 47.1 Primo colpo d'occhio

Entro 2 secondi devo capire:

- fase;
- tempo;
- selected unit;
- azioni;
- conferma.

## 47.2 Centro libero

Pass/fail.

Se la HUD invade la scena, va ridotta.

## 47.3 Planning e Resolution

Devono sembrare lo stesso prodotto, con densità diversa.

## 47.4 Gerarchia

Livello 1:

- phase;
- timer;
- HP;
- Confirm Plan.

Livello 2:

- resource;
- objective;
- ally state;
- action detail.

Livello 3:

- warning detail;
- modifier;
- tooltip;
- explanation.

## 47.5 Action Dock

Universal e Hero Kit distinguibili, senza comunicare doppia action economy.

## 47.6 Ghost Timeline

Deve sembrare una timeline di fase, non una action queue.

## 47.7 Reaction

Deve essere immediatamente leggibile e selezionabile.

## 47.8 Character Panel

Non deve diventare RPG character sheet.

## 47.9 Warning

Forma + icona + pattern + colore.

## 47.10 Combat Log

Ignorabile quando non serve, utile quando serve.

## 47.11 Sci-fi restraint

Evitare:

- cockpit;
- neon ovunque;
- HUD da astronave;
- MMO chrome;
- texture rumorose;
- decorazione senza funzione.

---

# 47-bis. Accessibilità

> Aggiunta del **2026-08-09**. Il vincolo non è nuovo — «non affidarsi solo al colore» compare già in §15.1,
> §16 e nella checklist §50 — ma era **sparso in tre punti** e non copriva il caso più stretto del gioco: la
> finestra di reazione da 3,0 s. Questa sezione lo raccoglie e lo chiude.

## 47-bis.1 Il colore non porta mai il significato da solo

È la regola che governa tutte le altre. Ogni informazione codificata a colore deve essere leggibile anche da
chi quel colore non lo distingue, attraverso almeno un secondo canale:

| Informazione | Colore | Secondo canale obbligatorio |
|---|---|---|
| Certainty (§16) | opacità/tinta | **tratto**: pieno · tratteggiato · dissolto + `?` |
| Warning (§15) | tre livelli | **icona e forma**, più il testo |
| Squadra | palette | **posizione** e marker |
| Stato di uno slot (§7.1) | overlay | **testo** e cooldown numerico |
| Bank esaurito (§11-bis) | — | **forma o testo**, mai il solo colore |

La verifica è meccanica e va fatta prima di dichiarare finita una schermata: **portarla in scala di grigi e
rileggerla**. Se un'informazione sparisce, manca il secondo canale.

## 47-bis.2 La finestra di reazione è il caso stretto

Tre secondi sono il budget più severo dell'interfaccia, e ci si decide sotto pressione. Requisiti:

- countdown **sempre visibile**, non un'animazione periferica;
- lo stato urgente si distingue per **contrasto**, non per saturazione;
- **poche opzioni**, come già dice §11.1;
- nessun mini-gioco di precisione col mouse: il bersaglio si sceglie da un elenco, non mirando;
- percorso **tastiera e controller equivalente** a quello del mouse — è già requisito vincolante del Time
  Bank (§11-bis.2), e qui vale per ogni Decision Window. ✅ **La tastiera c'è da
  [D-491](../../decisions/RT_PDR_00_Decision_Log.md)**: l'opzione *i* si sceglie con il tasto del kit della
  posizione *i*, solo mentre la finestra è aperta. Il controller resta da fare.

## 47-bis.3 Leggibilità e movimento

- **1080p è la baseline**, non il caso limite: se un testo non si legge lì, non si legge;
- niente testo di cooldown minuscolo dentro un'icona — se non c'è spazio, l'informazione va altrove;
- **scala della UI** regolabile, e i pannelli devono reggerla senza sovrapporsi;
- **rimappatura** degli input;
- opzioni per **ridurre camera shake e motion**, e per l'**opacità degli overlay** (§24): chi fatica a
  distinguere due layer sovrapposti deve poterne attenuare uno.

## 47-bis.4 Che cosa questa sezione non promette

Non è una dichiarazione di conformità WCAG né un audit: è l'insieme di vincoli che il progetto si dà e che
la checklist di §50 verifica. Nessuno di questi punti è stato misurato su un giocatore reale — vanno nel
playtest di leggibilità di **E21**, insieme al resto della presentazione.

---

# 48. Brief compatto per Claude Design — HUD only

Usare la style guide PNG come riferimento visivo.

```text
Design HUD-only screens for RefactorTactics.

Use the provided RefactorTactics HUD Style Guide as the visual source of truth.

Create screen-space HUD components only.

No battlefield.
No map.
No characters in the world.
No hex grid.
No environment.
No tactical board.

Use transparent background or a neutral empty viewport placeholder.

Keep 70–80% of the center free for the future 3D isometric game view.

Maintain:
- dark translucent premium sci-fi/fantasy panels;
- restrained metallic frames;
- subtle angular/hex cuts;
- Orbitron for headers/numbers;
- Exo 2 for UI/body;
- palette based on #080F14, #151A23, #212733, #203542, #4A5568,
  with accents #00E0FF, #7C5CFF, #FFD456, #FF4D4D and #FFFFFF.

Create consistent states for:
Planning,
Resolution,
Fast Reaction.

Planning must include:
turn/phase/timer,
team roster,
objective,
selected unit,
Ghost Timeline,
Universal Actions,
Hero Kit,
warnings,
ally intent,
Confirm Plan.

Resolution must collapse planning controls and promote:
phase progression,
combat log,
event result,
WHY?,
playback state.

Fast Reaction must show a compact urgent prompt such as:
⚡ OVERWATCH
2.4 s
[FIRE] [HOLD]

Reaction is a branch, never a fifth phase.

Keep the HUD practical to reconstruct in Unreal Engine 5 UMG.
Do not flatten the whole interface into one large image.
```

---

# 49. Regola finale

Ogni elemento permanente deve superare questa domanda:

> Il giocatore ha bisogno di vederlo proprio adesso?

Se la risposta è no:

- collassarlo;
- mostrarlo on-hover;
- mostrarlo on-focus;
- trasformarlo in overlay mode;
- renderlo temporaneo.

Il battlefield 3D resta il protagonista.

---

# 50. Checklist per Definition of Done della HUD

Una feature HUD è considerata pronta quando:

- comunica lo stato corretto;
- non inventa logica competitiva;
- usa soltanto dati autorizzati;
- non espone planning avversario;
- ha stati default/hover/selected/disabled dove necessari;
- è leggibile a 1080p;
- non usa solo il colore — e **regge la prova in scala di grigi** (§47-bis.1);
- se apre una Decision Window, il percorso tastiera/controller è equivalente a quello del mouse (§47-bis.2);
- non degrada sensibilmente Slate/UI performance;
- è verificata in PIE e packaged build;
- ha debug/view-model sufficiente a spiegare eventuali mismatch;
- resta coerente con la style guide PNG.

---

## Fine documento
