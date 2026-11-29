# La barra delle azioni «a tastiera» con le icone nude — disegno

> **Data**: 2026-11-29. **Stato**: le scelte dell'autore sono registrate in [`D-640`](../../decisions/RT_PDR_00_Decision_Log.md); la divisione in fette (§7) e le scelte di costruzione marcate «lettura dell'assistente» aspettano la sua conferma. **Misurato su** `origin/main` = `690e7eaf2`.
> **Epic**: [#4206](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4206). **Tavola scelta**: [`6a-icone-nude.dc.html`](../../research/design/hud/barra-tastiera-2026-11/6a-icone-nude.dc.html).
> Nessun codice cambia con questo documento e nulla è stato eseguito: i fatti del §5 vengono da una lettura del codice, non da una partita.

## 1. Che cosa vuole l'autore

Il 2026-11-28 ha chiesto dei mockup della barra delle azioni e fra cinque proposte ha scelto la quarta, la «tastiera». Il 2026-11-29 ha disegnato le prime icone delle skill e ha chiesto di usarle «per fare la action bar, cercando uno stile adeguato». Fra tre prove di stile ha scelto la 6a: «icone nude. dobbiamo implementarlo e devi spiegarmi come faccio a cambiare l'icona, in un futuro».

Poi ha risposto a queste domande a scelta. Il testo che ha visto è nell'Appendice A.

| Punto | Scelta | Che cosa vuol dire |
|---|---|---|
| Da dove si parte | «Tutta la barra a tastiera» | Si rifà la barra del gioco come nella 6a, a fette |
| Come cambia un'icona | «A mano nell'Editor» | Trascina il file sopra la texture, o Reimport; nessuno strumento nuovo |
| Il fondo delle icone | «Le esporti tu trasparenti» | L'autore consegna PNG col fondo trasparente |
| I colori delle fasi | «Quelli delle icone, ovunque (Recommended)» | Ciano, giallo, rosso e viola in tutta l'interfaccia; sostituisce `D-233` |
| I caratteri | «Kanit e Rubik, come nel mockup (Recommended)» | Due famiglie nuove da importare, per la barra nuova |
| La scheda dell'unità | «Scende in basso, come nel mockup (Recommended)» | Ritratto, nome, vita, punti azione ed elenco del piano nel pannello in basso a sinistra |

## 2. Obiettivi e confini

**Obiettivi.** La barra in partita ha la struttura della 6a. L'autore cambia un'icona da solo, senza chiedere a una sessione. Una fase ha un colore solo su tutto lo schermo.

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

La tavola è una specifica di struttura e di stati, non di misure al pixel: l'ha disegnata l'assistente senza vederla resa.

## 5. Che cosa c'è oggi nel gioco

Dalla ricognizione del 2026-11-29. I simboli sono in `Source/RefactorTactics/UI/HUD/RTScreenHudWidgets.h` e `RTHudViewModel.h`, salvo dove è scritto.

| Pezzo della 6a | Oggi | Che cosa manca |
|---|---|---|
| Fascia bassa | una zona sola, `ERTHudZone::Bottom` (`D-456`), alta il 18% (`D-549`) | i due pannelli della 6a ne chiedono circa un quarto: §8 |
| Dock | `URTActionDockWidget`, `WBP_RT_ActionDock`; un solo `SlotBox`, popolato dal grafo Blueprint | due file, numeri e lettere |
| Slot | `URTActionSlotWidget`, `WBP_RT_ActionSlot`, con porte per nome che `RefreshLook` accende | icona grande senza riquadro, costo in AP, la resa degli stati |
| Nome, tasto, fase, ricarica, nel piano, non pagabile, vuoto, armata | ci sono: `FRTAbilityCooldownView`, `ERTActionSlotState` | niente |
| Costo in AP sullo slot | la fonte c'è (`FRTActionDef::ActionPointCost`), il campo nella vista no; la forma era aperta (`HUD-AP-2`) | il campo, e il distintivo |
| Stato «in anteprima» | esiste solo l'hover, che finisce in `FRTActionPointView::Preview` | da stabilire se serve un dato in più: §8 |
| Punti azione | `FRTActionPointView`, una fila di pip accanto alla lettura del movimento | esagoni, e la riga che li conta |
| Elenco del piano | nessun widget; l'ordine c'è in `FRTPhasePreviewEntry::StackIndex` | il widget |
| Scheda dell'unità | `URTSelectedUnitPanelWidget`, a metà schermo a sinistra (`progettazione-hud.md` §6.4), senza ritratto; sopra di lei gli avvisi di piano (`D-480`) | spostarla in basso, il ritratto |
| Icone | glifi grigi generati, in `DA_IconCatalog` | una sede per le icone illustrate: §6 |
| Colori di fase | `D-233`: Prep `#56B4E9`, Dash `#009E73`, Blast `#D55E00`, Move `#0072B2`; a runtime `URTUIPalette` | la tavolozza nuova e i suoi controlli |
| Caratteri | Orbitron ed Exo 2 (`progettazione-hud.md` §33) | Kanit e Rubik |

Le skill disegnate finora non sono nel gioco: Steel non è in codice, e Riktor ha Ram, Reconfigure, Impact Shot, Mortar Shot, Kinetic Panel e Interposition. La barra nuova mostrerà i glifi di oggi finché non arrivano i kit del catalogo.

## 6. Le icone illustrate, e come si cambiano

### 6.1 Un fatto che l'autore non aveva quando ha scelto

La domanda sul cambio delle icone diceva che una tabella, `DA_IconCatalog`, collega texture e skill, e l'opzione scelta che una skill nuova si aggiunge a mano a quella tabella. Non regge: il commandlet `RTBuildIconCatalog`, che importa i glifi generati, la ricostruisce da zero a ogni esecuzione (`Catalog->Icons.Reset()`, poi le sole chiavi richieste). Una riga scritta a mano sparirebbe alla prima rigenerazione, senza errore.

### 6.2 Due modi di tenerle

| Modo | Che cosa dà | Che cosa costa |
|---|---|---|
| Stessa tabella: il commandlet impara a conservare le righe a mano | una tabella sola, come diceva la domanda | lo strumento e l'autore salvano lo stesso `.uasset`, che è binario e non si unisce: una rigenerazione su un ramo e una modifica a mano su `main` vanno in conflitto |
| **Tabella a parte**, che nessuno strumento tocca | il file dell'autore lo salva solo l'autore | due tabelle; lo slot ne legge due |

**Lettura dell'assistente, ribaltabile**: la tabella a parte, `DA_SkillArt`, con una riga per skill (identificatore dell'azione, texture). Lo slot chiede prima a lei; se la skill non ha un'illustrazione, mostra il glifo del catalogo come oggi. Un'illustrazione si disegna a colori pieni, senza tinta e senza riquadro; un glifo resta com'è.

### 6.3 Come l'autore cambia un'icona

Vale da quando la fetta dello slot è in `main`. Nomi e cartelle sono una proposta.

1. Esporta l'icona da Affinity come **PNG col fondo trasparente**, quadrata.
2. Per **sostituire** un'icona che c'è già: nell'Editor apre `/Game/RT/UI/SkillArt/` e trascina il file sopra la texture della skill; oppure sovrascrive il file di origine, poi clic destro sulla texture e *Reimport*. Salva. La tabella non si tocca.
3. Per una skill **nuova**: trascina il PNG in `/Game/RT/UI/SkillArt/`, lo chiama `T_RT_SkillArt_<Eroe>_<Skill>`, gli dà le impostazioni delle icone di oggi (gruppo *UI*, compressione *UserInterface2D*, niente mipmap), poi apre `DA_SkillArt` e aggiunge la riga con l'identificatore dell'azione e la texture. Salva tutti e due.
4. Committa i `.uasset` cambiati.

Un test controlla che ogni riga della tabella punti a una texture che esiste, con quelle impostazioni, e a un'azione che esiste: un errore di battitura diventa un rosso, non un'icona che manca in partita.

La guida completa, con le catture, è un deliverable della fetta dello slot: `docs/technical/tooling/guida-icone-delle-skill.md`.

## 7. Le fette

Proposta dell'assistente, da confermare. Ogni fetta ha la sua issue, il suo ramo, i suoi test e la sua voce PIE; quelle che toccano un Blueprint si scrivono nel clone principale, con l'Editor.

1. **Dati dello slot** ([#4207](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4207)). Il costo in AP nella vista dello slot; il gruppo delle reazioni e dell'overclock nella lettura; la questione dello stato «in anteprima». Solo C++ e test.
2. **Stile.** La tavolozza delle fasi presa dalle icone, in `URTUIPalette`, in `progettazione-hud.md` §32 e nel generatore dei glifi; i controlli sui colori rifatti; Kanit e Rubik importati. Qui si misura se la tavolozza nuova regge il controllo per chi vede male i colori.
3. **Lo slot nudo.** `WBP_RT_ActionSlot` come nella 6a: icona grande, nome sempre visibile, tasto, costo, gli stati del §4. Con lui `DA_SkillArt` e la guida del §6.3.
4. **Due file.** `WBP_RT_ActionDock` con la fila dei numeri e la fila delle lettere.
5. **Il pannello di sinistra.** La scheda dell'unità scende nella fascia bassa, col ritratto e i punti azione a esagoni.
6. **L'elenco del piano**, nell'ordine di risoluzione.
7. **Rifinitura.** L'altezza della fascia, l'indicatore del piano, la lettura del movimento; le voci PIE e le catture.

La prima non cambia niente di ciò che si vede e serve a tutte le altre; la seconda e la terza si possono scambiare.

## 8. Aperto

- **L'altezza della fascia.** `D-549` la fissa al 18%; i due pannelli della 6a ne chiedono circa un quarto. Va deciso su una cattura, non su un documento.
- **I valori dei colori.** Quelli della tavola (Prep `#1CF6FC`, Dash `#FFC62B`, Blast `#FF4F6E`, reazione `#C084FC`) li ha scelti l'assistente a occhio sulle icone: vanno campionati dalle cornici vere.
- **Il colore del Move**, che oggi è `#0072B2` e fra le icone non ha una cornice.
- **Se la tavolozza nuova regge i controlli** (`tools/hud-assets/color_metrics.py`, `UI.Palette.MatchesStyleGuide`). Se non regge, si ritoccano le tinte, e lo decide l'autore.
- **Lo stato «in anteprima».** Nella 6a è l'azione armata che non è ancora nel piano. Oggi «armata» è `Selected` e l'anteprima dei punti azione nasce dall'hover.
- **Il ritratto.** Non esiste nessun asset.
- **Dove vanno** gli avvisi di piano, che oggi stanno sopra la scheda dell'unità (`D-480`); i chip `PRINCIPALE`, `MOVIMENTO`, `REAZIONE`, che l'elenco del piano potrebbe sostituire; l'indicatore del piano e la lettura del movimento, che oggi stanno nel dock e nella 6a no; `Sneak`, che oggi è un distintivo e nella 6a è un tasto a lettera.
- **Il tasto `0`** e l'overclock (`KIT-3`); quali voci stanno nella barra (`KIT-1`, `KIT-2`).
- **I caratteri del resto dell'HUD.** La domanda chiedeva della barra nuova: se testata, roster e registro passano anche loro a Kanit e Rubik non è deciso.
- **La licenza** di Kanit e di Rubik va letta all'import, come si è fatto per Orbitron ed Exo 2.

## 9. Che cosa non cambia

Nessuna regola di gioco. Costi, fasi, ricariche, validazione del piano e ordine degli slot restano quelli in vigore: per `D-397` il numero è un tasto letto e l'ordine delle azioni è identità. La presentazione continua a leggere lo stato dalla simulazione e non decide niente.

## Appendice A. Il testo che l'autore ha visto, alla lettera

Le domande a scelta del 2026-11-29, estratte dalla trascrizione della sessione. «(Recommended)» è l'etichetta dell'assistente.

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

