# La barra delle azioni «a tastiera» con le icone nude — disegno

> **Data**: 2026-11-29. **Stato**: le scelte dell'autore sono registrate in [`D-640`](../../decisions/RT_PDR_00_Decision_Log.md); la divisione in fette (§7) l'ha confermata il 2026-11-30, sul testo dell'Appendice A.3; le altre scelte di costruzione marcate «lettura dell'assistente» restano ribaltabili. **Misurato su** `origin/main` = `690e7eaf2`.
> **Epic**: [#4206](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4206). **Tavola scelta**: [`6a-icone-nude.dc.html`](../../research/design/hud/barra-tastiera-2026-11/6a-icone-nude.dc.html).
> Nessun codice cambia con questo documento e nulla è stato eseguito: i fatti del §5 vengono da una lettura del codice, non da una partita.

## 1. Che cosa vuole l'autore

Il 2026-11-28 ha chiesto dei mockup della barra delle azioni; fra cinque proposte ha poi scelto la quarta, la «tastiera». Il 2026-11-29 ha disegnato le prime icone delle skill e ha chiesto di usarle «per fare la action bar, cercando uno stile adeguato». Fra tre prove di stile ha scelto la 6a: «icone nude. dobbiamo implementarlo e devi spiegarmi come faccio a cambiare l'icona, in un futuro».

Poi ha risposto a queste domande a scelta. Il testo che ha visto è nell'Appendice A.

| Punto | Scelta | Che cosa vuol dire |
|---|---|---|
| Da dove si parte | «Tutta la barra a tastiera» | Si rifà la barra del gioco come nella 6a, a fette |
| Come cambia un'icona | «A mano nell'Editor» | Trascina il file sopra la texture, o Reimport; nessuno strumento nuovo |
| Il fondo delle icone | «Le esporti tu trasparenti» | L'autore consegna PNG col fondo trasparente |
| I colori delle fasi | «Quelli delle icone, ovunque (Recommended)» | Ciano, giallo, rosso e viola nell'interfaccia; sostituisce `D-233`. La mappa non era nella domanda: §8 |
| I caratteri | «Kanit e Rubik, come nel mockup (Recommended)» | Kanit e Rubik per la barra nuova; la regola dei caratteri dell'HUD cambia. Fin dove, è aperto: §8 |
| La scheda dell'unità | «Scende in basso, come nel mockup (Recommended)» | Ritratto, nome, vita, punti azione ed elenco del piano nel pannello in basso a sinistra; il lato sinistro dello schermo resta libero per la mappa |

## 2. Obiettivi e confini

**Obiettivi.** La barra in partita ha la struttura della 6a. L'autore cambia un'icona da solo, senza chiedere a una sessione. Una fase ha un colore solo nell'interfaccia.

**Fuori da questo lavoro.** I kit nuovi di Steel e di Riktor, a cui le icone disegnate appartengono ([#4171](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4171), [#4169](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4169)). I comandi a lettera che cambiano per `D-636`…`D-639` ([#4195](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4195), [#4196](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4196), [#4197](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4197)). I glifi di fase e di stato, che restano quelli generati. Il resto dell'HUD: testata, roster, registro.

**Da evitare.** Una barra che decide qualcosa: legge la simulazione e basta. Due sorgenti per i colori. Icone che spariscono quando si rigenerano i glifi (§6.1).

## 3. Approcci considerati

Da dove partire, come l'assistente li ha posti all'autore:

| Approccio | Che cosa dà | Che cosa costa |
|---|---|---|
| Icone e slot sulla barra di oggi | le icone nel gioco presto, con poco rischio | la barra resta una fila sola; la struttura della 6a non arriva |
| **Tutta la barra a tastiera** | la 6a intera: due pannelli, due file, elenco del piano | più lungo, a fette; tocca decisioni già prese sulla fascia bassa |
| Prima un kit vero | le icone hanno subito una skill a cui attaccarsi | la barra non cambia finché il kit non è accettato e scritto |

L'autore ha scelto il secondo. L'assistente raccomandava il primo.

## 4. Che cosa mostra la 6a

Due pannelli in basso.

- **A sinistra**: ritratto, nome e ruolo dell'unità in comando, vita; i punti azione come esagoni (nel piano, in anteprima, liberi) con la riga che li conta; l'elenco delle azioni nel piano, nell'ordine in cui si risolvono, con la riga tratteggiata di quella armata in anteprima.
- **A destra**: la fila dei numeri, i tasti da `1` a `0`, con attacco base, abilità del kit, reazioni e overclock. Ogni tasto ha l'icona senza riquadro, il nome sempre visibile, la fase, il tasto in alto a sinistra e il costo in AP in alto a destra. Sotto, la fila delle lettere per le azioni comuni.

Gli stati di un tasto, senza scritte:

| Stato | Come si vede |
|---|---|
| Nel piano | riga lime sotto il tasto |
| Armata, in anteprima | cornice bianca, anello ciano, tasto sollevato |
| In ricarica | icona attenuata, numero grande dei turni |
| Non pagabile | icona attenuata, cornice tratteggiata |
| Vuoto | cornice tratteggiata |

Il gioco ha anche stati che la tavola non disegna: `Invalid` e `Warning` (`D-459`), e `Unavailable` per un motivo diverso dal costo. Come si vedono sulla barra nuova è aperto (§8).

La tavola è una specifica di struttura e di stati, non di misure al pixel: l'ha disegnata l'assistente senza vederla resa.

## 5. Che cosa c'è oggi nel gioco

Dalla ricognizione del 2026-11-29. I simboli sono in `Source/RefactorTactics/UI/HUD/RTScreenHudWidgets.h` e `RTHudViewModel.h`, salvo dove è scritto.

| Pezzo della 6a | Oggi | Che cosa manca |
|---|---|---|
| Fascia bassa | una zona sola, `ERTHudZone::Bottom` (`D-456`), alta il 18% (`D-549`) | i due pannelli della 6a ne chiedono circa un quarto: §8 |
| Dock | `URTActionDockWidget`, `WBP_RT_ActionDock`; un solo `SlotBox`, popolato dal grafo Blueprint | due file, numeri e lettere |
| Slot | `URTActionSlotWidget`, `WBP_RT_ActionSlot`, con porte per nome che `RefreshLook` accende | icona grande senza riquadro, costo in AP, la resa degli stati |
| Nome, tasto, fase, ricarica, nel piano, non pagabile, vuoto, armata | ci sono: `FRTAbilityCooldownView`, `ERTActionSlotState` | nessun dato; manca la resa di `Invalid` e `Warning` |
| Costo in AP sullo slot | la fonte è `FRTActionDef::ActionPointCost` (`Ability/RTActionDef.h`); da [#4207](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4207) la vista dello slot lo porta. Nessuna variante lo cambia. La forma era aperta (`HUD-AP-2`) | il distintivo |
| Stato «in anteprima» | dello **slot**: un'azione armata che non è nel piano si riconosce da `Selected` e `!bPlanned`. Dei **punti azione**: li dà il gesto sotto il cursore (`ARTPlayerController::ActionPointsAfterGestureNow`), cioè lo slot sotto il puntatore o una cella del ventaglio. Reazioni e azioni su di sé entrano nel piano quando si armano; le principali a bersaglio e gli scatti al click sul bersaglio o sulla cella. Finché non si clicca, la loro spesa non è contata da nessuna parte: col cursore sul loro slot `Preview` vale 0, perché `IsAbilityInPlan` risponde vero per l'azione armata | per lo slot nessun dato; **la spesa in anteprima di un'azione armata e non ancora nel piano manca** (§8, fetta 5). Chiuso così con [#4207](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4207) |
| Punti azione | `FRTActionPointView`, una fila di pip accanto alla lettura del movimento | esagoni, e la riga che li conta |
| Elenco del piano | nessun widget; l'ordine c'è in `FRTPhasePreviewEntry::StackIndex` | il widget |
| Scheda dell'unità | `URTSelectedUnitPanelWidget`, a metà schermo a sinistra (`progettazione-hud.md` §6.4), senza ritratto; sopra di lei gli avvisi di piano (`D-480`) | spostarla in basso, il ritratto |
| Icone | glifi grigi generati, in `DA_IconCatalog` (`D-031`); la vista dello slot porta già `IconId` e `FallbackIconId` | una sede per le icone illustrate: §6 |
| Colori di fase | `D-233`: Prep `#56B4E9`, Dash `#009E73`, Blast `#D55E00`, Move `#0072B2`; a runtime `URTUIPalette` | la tavolozza nuova e i suoi controlli |
| Caratteri | Orbitron ed Exo 2 (`progettazione-hud.md` §33) | Kanit e Rubik |

Le skill disegnate finora non sono nel gioco: Steel non è in codice, e Riktor ha Ram, Reconfigure, Impact Shot, Mortar Shot, Kinetic Panel e Interposition. La barra nuova mostrerà i glifi di oggi finché non arrivano i kit del catalogo.

## 6. Le icone illustrate, e come si cambiano

### 6.1 Un fatto che l'autore non aveva quando ha scelto

La domanda sul cambio delle icone diceva che una tabella, `DA_IconCatalog`, collega texture e skill, e l'opzione scelta che una skill nuova si aggiunge a mano a quella tabella. Non regge: il commandlet `RTBuildIconCatalog`, che importa i glifi generati, la ricostruisce da zero a ogni esecuzione (`Catalog->Icons.Reset()`, poi le sole chiavi richieste). Una riga scritta a mano sparirebbe alla prima rigenerazione, senza errore. Il difetto colpiva anche l'opzione che l'assistente raccomandava, che avrebbe scritto nella stessa tabella.

Della scelta resta ciò che non dipende dalla tabella: a mano nell'Editor, nessuno strumento da scrivere. Nessuno strumento non vuol dire nessun codice: servono una tabella, la lettura dallo slot e un test.

### 6.2 Due modi di tenerle

| Modo | Che cosa dà | Che cosa costa |
|---|---|---|
| Stessa tabella: il commandlet impara a conservare le righe a mano | una tabella sola, come diceva la domanda | lo strumento e l'autore salvano lo stesso `.uasset`, che è binario e non si unisce: una rigenerazione su un ramo e una modifica a mano su `main` vanno in conflitto |
| **Tabella a parte**, che nessuno strumento tocca | il file dell'autore lo salva solo l'autore | due tabelle; lo slot ne legge due |

**Lettura dell'assistente, ribaltabile**: la tabella a parte, `DA_SkillArt`, con una riga per skill (identificatore dell'azione, texture). Lo slot chiede prima a lei; se la skill non ha un'illustrazione, mostra il glifo del catalogo come oggi. Un'illustrazione si disegna a colori pieni, senza tinta e senza riquadro; un glifo resta com'è. La regola di `D-031` regge: lo slot non referenzia una texture, la chiede a una tabella per chiave.

### 6.3 Come l'autore cambia un'icona

Vale da quando la fetta dello slot è in `main`. Nomi e cartelle sono una proposta.

1. Esporta l'icona da Affinity come **PNG col fondo trasparente**, quadrata.
2. Per **sostituire** un'icona che c'è già: nell'Editor apre `/Game/RT/UI/SkillArt/` e trascina il file sopra la texture della skill; oppure sovrascrive il file di origine, poi clic destro sulla texture e *Reimport*. Salva. La tabella non si tocca.
3. Per una skill **nuova**: trascina il PNG in `/Game/RT/UI/SkillArt/`, lo chiama `T_RT_SkillArt_<Eroe>_<Skill>`, gli dà le impostazioni delle icone di oggi (gruppo *UI*, compressione *UserInterface2D*, niente mipmap), poi apre `DA_SkillArt` e aggiunge la riga con l'identificatore dell'azione e la texture. Salva tutti e due.
4. Committa i `.uasset` cambiati.

Un test controlla che ogni riga della tabella punti a una texture che esiste, con quelle impostazioni, e a un'azione che esiste: un errore di battitura diventa un rosso, non un'icona che manca in partita.

La guida completa, con le catture, è un deliverable della fetta dello slot: `docs/technical/tooling/guida-icone-delle-skill.md`.

## 7. Le fette

Proposta dell'assistente, confermata dall'autore nei punti e nell'ordine dell'Appendice A.3. Ogni fetta ha la sua issue, il suo ramo, i suoi test e la sua voce PIE; quelle che toccano un Blueprint si scrivono nel clone principale, con l'Editor.

1. **Il costo in AP nella vista dello slot** ([#4207](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4207)). Il costo di ogni azione entra in `FRTAbilityCooldownView`, per tutti i produttori della vista: `BuildAbilityCooldowns`, `BuildIdleBar`, `BuildPublicBar`, `BuildCatalogActionRow`. Solo C++ e test; ciò che si vede non cambia. Il confine di privacy: il costo è un dato di catalogo, pubblico come il kit di un nemico osservato (`D-533`); «non pagabile» parla del piano, e resta dell'unità che si comanda, com'è oggi. Con questa fetta si chiude per iscritto la questione dell'anteprima (§5).
2. **Stile.** I colori delle fasi presi dalle icone e i colori di stato della tavola (la riga lime, l'anello dell'azione armata) diventano token in `progettazione-hud.md` §32 (`D-482`), in `URTUIPalette` e nel generatore dei glifi; i controlli sui colori si rifanno; Kanit e Rubik si importano. Non parte senza le risposte dell'autore del §8.
3. **Lo slot nudo.** `WBP_RT_ActionSlot` come nella 6a: icona grande, nome sempre visibile, tasto, costo, gli stati del §4 più `Invalid` e `Warning`. Con lui `DA_SkillArt` e la guida del §6.3. Si chiude con una cattura a 1920×1080 su cui l'autore decide l'altezza della fascia, prima della fetta 4.
4. **Due file.** `WBP_RT_ActionDock` con la fila dei numeri e la fila delle lettere. La fila delle lettere mostra le generiche che il gioco ha quel giorno: nomi e insieme cambiano con #4195, #4196 e #4197, non qui.
5. **Il pannello di sinistra e l'elenco del piano**, insieme. La scheda dell'unità scende nella fascia bassa, con i punti azione a esagoni e l'elenco delle azioni nell'ordine di risoluzione. Prima va deciso dove vanno gli avvisi di piano e che fine fanno i chip; il ritratto resta un segnaposto finché non c'è un asset.
6. **Rifinitura.** L'indicatore del piano, la lettura del movimento e `Sneak` (`D-457`); le voci PIE e le catture.

Perché in quest'ordine: la 1 serve a tutte; la 2 dà alla 3 i colori degli stati; l'altezza della fascia vincola le due file, e si decide su una cattura vera fra la 3 e la 4.

## 8. Aperto

Sono risposte che servono dall'autore. Accanto a ognuna, la fetta che ferma.

- **Il perimetro dei colori** (fetta 2). La domanda chiedeva della barra nuova; l'opzione scelta dice dell'interfaccia e dello schermo. Sulla mappa il colore oggi è l'identità di squadra (`D-234`): ciano le proprie unità, giallo il nemico rivelato. Prep ciano e Dash giallo coincidono con quei due. Se i colori nuovi restano nell'interfaccia, la mappa non cambia ma lo stesso ciano dice due cose diverse nei due posti; se valgono anche sulla mappa, le squadre vogliono colori nuovi. `D-234` aveva considerato e scartato di portare i colori di fase sulla mappa.
- **I valori dei colori** (fetta 2). Quelli della tavola (Prep `#1CF6FC`, Dash `#FFC62B`, Blast `#FF4F6E`, reazione `#C084FC`) li ha scelti l'assistente a occhio sulle icone: vanno campionati dalle cornici vere.
- **Il colore del Move** (fetta 2), che oggi è `#0072B2` e fra le icone non ha una cornice.
- **Il viola della reazione** (fetta 2). La reazione non è una macro-fase di `D-232`, e in §32 ha già un viola suo, `RT_UI_Violet`: resta quello, o diventa quello della cornice.
- **Il ciano sulla barra dice due cose** (fetta 2): la fase Prep e l'anello dell'azione armata.
- **Se la tavolozza nuova non regge i controlli** (fetta 2): `tools/hud-assets/color_metrics.py` e `UI.Palette.MatchesStyleGuide` misurano contrasto e distanza per chi vede male i colori. Se una tinta non passa, si ritocca la tinta o si accetta lo scarto: lo decide l'autore.
- **Fin dove arrivano Kanit e Rubik** (fetta 2): la barra nuova di sicuro; testata, roster e registro, da dire.
- **La licenza** di Kanit e di Rubik va letta all'import, come si è fatto per Orbitron ed Exo 2.
- **Come si vedono `Invalid` e `Warning`** (fetta 3), che la tavola non disegna, e `Unavailable` quando il motivo non è il costo.
- **Un'azione armata e non ancora nel piano** (fette 3 e 5). La tavola disegna questo caso: uno scatto armato, la riga tratteggiata nell'elenco e la sua spesa in anteprima negli esagoni. Lo slot si può disegnare coi dati di oggi (fetta 3). La spesa no (§5): se gli esagoni e l'elenco la mostrano, il dato lo aggiunge la fetta 5, e prima lo decide l'autore, perché cambia ciò che si vede.
- **L'altezza della fascia** (fetta 4). `D-549` la fissa al 18%; i due pannelli della 6a ne chiedono circa un quarto. Si decide sulla cattura della fetta 3.
- **Dove vanno gli avvisi di piano** (fetta 5), che oggi stanno sopra la scheda dell'unità (`D-480`), se il lato sinistro resta libero; e i chip `PRINCIPALE`, `MOVIMENTO`, `REAZIONE`, che l'elenco del piano potrebbe sostituire.
- **Il ritratto** (fetta 5). Non esiste nessun asset.
- **L'indicatore del piano, la lettura del movimento e `Sneak`** (fetta 6): oggi stanno nel dock, e `Sneak` è un distintivo cliccabile (`D-457`); nella 6a il dock non li ha, e `Sneak` è un tasto a lettera.
- **Il tasto `0` e l'overclock** (`KIT-3`). Nel gioco oggi non c'è nessun dato per l'overclock: la barra lo mostrerà quando esiste. Quali voci stanno nella barra resta di `KIT-1` e `KIT-2`.

## 9. Che cosa non cambia

Nessuna regola di gioco. Costi, fasi, ricariche, validazione del piano e ordine degli slot restano quelli in vigore: per `D-397` il numero è un tasto letto e l'ordine delle azioni è identità. La presentazione continua a leggere lo stato dalla simulazione e non decide niente.

## Appendice A. Il testo che l'autore ha visto, alla lettera

I messaggi dell'autore e le domande a scelta, estratti dalla trascrizione della sessione. «(Recommended)» è l'etichetta dell'assistente.

### A.0 I messaggi

In ordine di tempo. Il primo è del 2026-11-28 e continua oltre la riga citata; gli ultimi due sono del 2026-11-29.

- «voglio far far a claude design dei mockup per la barra di azioni , voglio fare almeno 3-5 mockup di HUD e UI»
- «Proposta 4, ma dobbiamo lavorarci.»
- «dobbiamo usare queste skill icon per fare la action bar, cercando uno stile adeguato»
- «icone nude. dobbiamo implementarlo e devi spiegarmi come faccio a cambiare l'icona, in un futuro»

Le domande che seguono sono del 2026-11-29.

### A.1 Giro 1

**Domanda 1** (titolo: «Da dove»). Da dove partiamo a implementare le icone nude? Le skill che hai disegnato (le sei di Steel, Electrocute di Riktor) non esistono ancora nel gioco: Steel non è in codice e Riktor ha il kit vecchio.

- **Icone e slot, sulla barra di oggi (Recommended)**: Porto nel gioco le tue icone (import, catalogo) e insegno allo slot della barra attuale a mostrarle nude, con gli stati della 6a. Le skill di oggi senza un tuo disegno tengono il glifo grigio. Limite: le tue icone si vedranno in partita solo quando arrivano i kit di Steel e di Riktor.
- **Tutta la barra a tastiera**: Rifaccio la barra del gioco come nella 6a: due pannelli, fila dei numeri, lettere, elenco del piano, punti azione a esagoni. È un lavoro a fette, più lungo; le icone entrano come una delle fette.
- **Prima un kit vero**: Prima portiamo in codice Steel o il kit nuovo di Riktor, così le icone hanno skill a cui attaccarsi. Serve prima accettare quel kit, come hai fatto per Gadget (#4171, #4169).

Risposta dell'autore: **Tutta la barra a tastiera**

**Domanda 2** (titolo: «Cambio»). Come vuoi cambiare un'icona in futuro? Oggi le texture si importano nell'Editor di Unreal e una tabella (DA_IconCatalog) dice quale texture va con quale skill.

- **Cartella e un comando (Recommended)**: Salvi il file col nome della skill (Steel.BullRush.png) in una cartella del progetto e lanci un comando: importa l'immagine e aggiorna la tabella da solo. Per cambiarla sovrascrivi il file e rilanci il comando. Lo strumento va scritto una volta.
- **A mano nell'Editor**: Trascini il file nel Content Browser sopra la texture che c'è già, o fai Reimport. Nessuno strumento da scrivere, ma ogni skill nuova va aggiunta a mano anche alla tabella.

Risposta dell'autore: **A mano nell'Editor**

**Domanda 3** (titolo: «Fondo»). Il fondo blu scuro delle tue icone: nel gioco non c'è il trucco che ho usato nel mockup per farlo sparire. Ogni file ha un blu un po' diverso.

- **Lo tolgo in automatico (Recommended)**: Lo stesso comando rende trasparente il blu tenendo il bagliore della cornice, e importa un PNG con trasparenza. Tu continui a salvare i JPG come escono. Rischio: su qualche icona il bagliore può uscire più debole, e va guardato.
- **Le esporti tu trasparenti**: Mi dai PNG col fondo già trasparente, da Affinity. Risultato più pulito, ma è un passo in più per ogni icona, e le immagini di Gemini vanno ripulite a mano.
- **Resta il riquadro**: L'icona tiene il suo fondo e la barra prende lo stesso blu. Semplice, ma sul bordo si vedrà un quadrato dove i blu non coincidono: non sono più icone nude.

Risposta dell'autore: **Le esporti tu trasparenti**

### A.2 Giro 2

**Domanda 4** (titolo: «Colori»). I colori delle fasi. Nel gioco oggi sono Prep azzurro, Dash verde, Blast arancio (D-233, scelti perché si distinguono anche per chi vede male i colori, con un controllo automatico). Le tue icone hanno la cornice Prep ciano, Dash gialla, Blast rossa, reazione viola. Sulla barra nuova quali valgono?

- **Quelli delle icone, ovunque (Recommended)**: L'interfaccia prende i colori delle tue cornici: ciano, giallo, rosso, viola. Una fase ha un colore solo sullo schermo. Sostituisce D-233; il controllo sui colori si rifà sulla tavolozza nuova, e la forma della cornice resta il secondo segnale.
- **Restano quelli di oggi**: L'interfaccia tiene azzurro, verde e arancio di D-233; le icone tengono le loro cornici. Nessun controllo da rifare, ma la stessa fase avrebbe due colori: uno nell'icona e uno nelle scritte.
- **Ridisegno le cornici**: Rifai tu le cornici delle icone nei colori di D-233. Resta una tavolozza sola, quella già controllata, ma è lavoro tuo su ogni icona.

Risposta dell'autore: **Quelli delle icone, ovunque (Recommended)**

**Domanda 5** (titolo: «Caratteri»). I caratteri. Il mockup usa Kanit per titoli e numeri e Rubik per i testi; il gioco oggi ha Orbitron ed Exo 2. Quali usa la barra nuova?

- **Kanit e Rubik, come nel mockup (Recommended)**: Sono arrotondati e pieni, vicini al tratto delle tue icone. Vanno importati nel gioco (sono liberi, licenza OFL) e la regola dei caratteri dell'HUD cambia.
- **Restano Orbitron ed Exo 2**: Nessun carattere nuovo da importare. La barra prende forma, colori e icone del mockup, ma le scritte restano quelle squadrate di oggi.

Risposta dell'autore: **Kanit e Rubik, come nel mockup (Recommended)**

**Domanda 6** (titolo: «Scheda»). La scheda dell'unità in comando. Oggi sta a metà schermo sulla sinistra, con nome, vita e tre riquadri del piano, e non ha un ritratto. Nel mockup sta nel pannello in basso a sinistra, con ritratto, punti azione ed elenco del piano. Dove va?

- **Scende in basso, come nel mockup (Recommended)**: Un posto solo per l'unità in comando: ritratto, nome, vita, punti azione ed elenco del piano nel pannello in basso a sinistra. Il lato sinistro dello schermo resta libero per la mappa.
- **Resta dov'è**: La scheda resta a metà schermo com'è oggi. Il pannello in basso a sinistra porta solo punti azione ed elenco del piano.

Risposta dell'autore: **Scende in basso, come nel mockup (Recommended)**


### A.3 La conferma delle fette (2026-11-30)

Il testo che l'assistente ha scritto all'autore, e la risposta.

> **Le fette che propongo**
>
> 1. **Il costo in AP nella vista dello slot.** Solo codice e test, a schermo non cambia niente.
> 2. **Stile.** Colori delle fasi e degli stati, Kanit e Rubik. Aspetta le tue risposte sui colori.
> 3. **Lo slot nudo.** Icona grande, nome, tasto, costo, stati; la tabella delle icone e la guida. Si chiude con una cattura su cui decidi l'altezza della fascia.
> 4. **Due file.** Numeri e lettere.
> 5. **Il pannello di sinistra e l'elenco del piano.**
> 6. **Rifinitura.**
>
> Le tue icone si vedranno in partita solo quando arrivano i kit di Steel e di Riktor; fino ad allora la barra nuova mostra i glifi di oggi.
>
> Confermi le fette in quest'ordine? Se sì, scrivo il piano della prima e parto.

Risposta dell'autore: **si**
