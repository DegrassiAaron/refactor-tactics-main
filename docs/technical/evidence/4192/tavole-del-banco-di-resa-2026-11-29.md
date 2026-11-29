# `PIE-MAP-AREE-BORDO`: le tavole del banco di resa, 2026-11-29

Questa cartella contiene le immagini che l'autore giudicherà per la voce [`PIE-MAP-AREE-BORDO`](../../test-manuali-pie.md) ([#4192](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4192), prima fetta dell'epic [#4191](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4191); [D-635](../../../decisions/RT_PDR_00_Decision_Log.md); [disegno](../../../superpowers/specs/2026-11-27-pianificazione-aree-ed-effetto-design.md) §5.1). Non sono la PIE e non danno un verdetto: dicono che cosa il codice del ramo disegna, in un mondo di prova.

⚠️ **Questa nota descrive, non giudica.** Nessuna frase qui sotto dice che un'area «si legge» o «non si legge» in partita: è la domanda dell'autore, in fondo.

Questa è la seconda stesura della nota. La prima era sul commit `6dab03548`; dopo, il banco ha avuto tavole nuove (J, K, L1, L2) e due cambiate (C1, C2), e la revisione ha corretto una descrizione sbagliata (l'anello della griglia in E2, ora una riga scura). Tutti i testi e le immagini di questa cartella vengono dai lanci sul commit dichiarato qui sotto. La data resta quella del primo lancio, 2026-11-29: i lanci di questa stesura sono dello stesso giorno.

## Che cosa sono queste immagini

- **Tavole di un banco di resa**, non della PIE. Il banco è un commandlet dell'Editor (`-run=RTAreaBorderPlates`, `Source/RefactorTacticsEditor/Private/Bench/`): costruisce una board di prova, consegna le aree ai setter pubblici dell'attore della mappa (quelli che chiama il gioco), e fotografa la scena con una camera di cattura. Gira **senza finestra e senza input**.
- **Il mondo è di prova.** Un esagono pieno di raggio 5 (in F anche un mezzanino di raggio 2 sul piano 1), niente HUD, **niente camera di gioco** (prospettiva fissa, angolo di campo di 40 gradi), due luci di prova senza ombre, esposizione fissa. Le «unità» sono **cilindri** finti: alleata blu, nemica rossa, neutra grigio medio. Non sono i modelli del gioco. Alcune tavole mettono un cilindro neutro **a cavallo** di un lato del perimetro: è una posa del banco, non del gioco (un'unità vera sta sul centro di una cella), e il testo di quelle tavole lo dice.
- **Due aspetti.** L'**aspetto neutro** è il colore della scena prima del post-processo, portato a sRGB e tagliato a uno: i colori sono quelli della palette, senza il bagliore e il tonemapper del motore. In questo aspetto **le linee non compaiono**: il percorso, la linea di mira e quella del tiro interrotto sono linee del Tick dell'attore, non entrano nella cattura; il testo di ogni tavola dice quali linee ha impostato. L'**aspetto di gioco** (`-GameLook`) usa il tonemapper e il bagliore del motore, con le stesse luci di prova, e mostra le linee. **Non è l'aspetto del gioco**: il pavimento vi esce molto chiaro (in A, il riempimento di una cella senza area misura (215, 215, 215) nell'aspetto di gioco e (160, 160, 160) nel neutro; sul contorno della cella del cursore il pixel più chiaro è (240, 240, 240) contro (255, 255, 255): campioni letti dai due PNG).
- **Due inquadrature**: `-top`, a picco, e `-obl`, obliqua. Per ogni tavola è copiata **una** vista, tranne **C1, C2, D, J, K, L1 e L2**, di cui sono copiate tutte e due. Le tavole A, B, E1, E2, F1, F2, G, H e I sono copiate **a picco**: senza occlusione dei cilindri, e con il perimetro di ogni area seguibile per intero. Le viste non copiate restano nel banco, che non è versionato: i manifest elencano tutti i file dei lanci, non solo quelli di questa cartella.
- **Commit**: `afef98ea6209b9ebdb14b574772b3a9348c8ef4d`, ramo `feat/4192-aree-a-bordo`, albero pulito (`git status --short` vuoto prima e dopo ogni lancio; i manifest scrivono «Albero: pulito»).
- **Comandi**, dal worktree del ramo, con nessun altro processo `UnrealEditor` sulla macchina:

  ```
  UnrealEditor-Cmd.exe <worktree>\RefactorTactics.uproject -run=RTAreaBorderPlates "-Out=<cartella>" -AllowCommandletRendering -unattended -nopause -nosplash -NoSound "-abslog=<log>"
  UnrealEditor-Cmd.exe <worktree>\RefactorTactics.uproject -run=RTAreaBorderPlates "-Out=<cartella>" "-Scenes=A,B,C1,C2,I,J" -GameLook -AllowCommandletRendering -unattended -nopause -nosplash -NoSound "-abslog=<log>"
  ```

  Il primo, in aspetto neutro, fa **tutte le tavole** (`manifest.txt`): uscita **0**, tutte «riuscita». Il secondo, in aspetto di gioco, fa A, B, C1, C2, I e J (`manifest-gamelook.txt`): uscita **0**, tutte «riuscita». Le righe intere, con i percorsi dei lanci, sono nei manifest.
- **Le due immagini in aspetto di gioco** copiate qui (`A-ventaglio-gamelook-top.jpg`, `J-mira-gamelook-obl.jpg`) sono conversioni in JPG, qualità 92, dei PNG prodotti dal banco: i PNG pesavano quasi due megabyte ciascuno. `manifest-gamelook.txt` le elenca col nome originale `.png`.
- **Piattaforma di shader**: `PCD3D_SM5`, su NVIDIA GeForce RTX 4070 (i due manifest). Non è `PCD3D_SM6` e non è nessuna piattaforma del pacchetto.
- **Rispetto alla prima stesura** (lancio sul commit `6dab03548`): A, B, D, E1, E2, F1, F2, G, H e I sono identiche, byte per byte (`cmp`), sia come PNG sia come testo; **C1 e C2 cambiano** (ora sono stati che il gioco produce, vedi sotto); **J, K, L1 e L2 sono nuove**.

## Che cosa il banco controlla, e che cosa no

Ogni tavola con aree ha superato i controlli del banco, che i manifest riportano **riga per riga**: coerenza fra la tavola e la board (celle di ogni area, famiglie, strati, muri), struttura delle famiglie (istanze, materiale, mappa di shader completa, proxy di rendering) e, nell'aspetto neutro, almeno 40 pixel a meno di 16 per canale dal colore atteso nella regione delle celle di ogni area. Il testo di ogni tavola elenca, area per area, le celle, la famiglia (dietro o davanti alle unità), lo strato, quali lati sono accesi e i pixel contati.

I manifest dicono anche che cosa il banco **non** prova, e va letto prima delle immagini:

- **L'orientamento dei lati accesi.** Il controllo dei pixel conferma che un'area si vede, non che i lati accesi siano quelli giusti: «una maschera ruotata di 60 gradi lascerebbe le tavole verdi: l'orientamento dei lati lo verifica chi guarda».
- **Le linee**, in ogni aspetto: sono impostate e, in aspetto di gioco, compaiono, ma il banco non le verifica a pixel.
- **Nell'aspetto di gioco il controllo dei pixel non gira** (il tonemapper sposta i colori).
- La resa nel gioco: HUD, camera, luci e post-processo del livello, unità vere, input.

## Che cosa provano

Che **sulla testa del ramo le aree, il cursore, l'origine dell'attacco, l'arco di vista e la griglia si disegnano**, con le forme e i colori descritti sotto, e che i testi delle tavole dicono la stessa cosa che la board riporta. Ciò che segue viene dall'**aver aperto ogni immagine** (e, per i dettagli piccoli, un ritaglio ingrandito); i colori sono quelli che il testo della tavola dichiara per ogni area.

### A: ventaglio di movimento, senza il tasto (`A-ventaglio-top.png`)

Le celle raggiungibili hanno un **bordo verde luminoso** (`#35C759`) lungo il perimetro, con un alone verso l'interno, e l'interno vuoto. Attorno c'è la fascia «oltre il residuo», con il perimetro **cremisi** (`#8B1E3F`); dove le due aree confinano il lato è disegnato una volta sola, in verde. Le celle del percorso hanno un **bordo sottile ciano** (`#28DCDC`) ciascuna. Il cursore è un **bordo sottile bianco** sulla sua cella, visibile su tutti i sei lati: sui lati che coincidono col perimetro verde, il verde luminoso gli sta accanto e il bianco resta una linea più sottile. La griglia è accesa ovunque (board senza velo): linee scure fra tutte le celle.

### A in aspetto di gioco (`A-ventaglio-gamelook-top.jpg`)

La stessa scena col tonemapper del motore. I colori si spostano (il verde è più chiaro e meno saturo, il cremisi vira al rosa), le celle escono quasi bianche, e compare la **polilinea del percorso**: una linea ciano sottile che attraversa i centri delle cinque celle del percorso, dall'unità alleata. Il bordo del cursore è bianco su celle quasi bianche.

### B: la stessa col tasto (`B-ventaglio-tasto-top.png`)

Come A, e in più **un bordo sottile su ogni cella delle aree**: verde sul ventaglio, cremisi sulla fascia, ciano sul percorso. Il bianco del cursore resta su tutti i sei lati della sua cella, accanto al verde. (In aspetto di gioco, la stessa tavola mostra le stesse linee di A e i bordi sottili su ogni cella; il PNG non è copiato qui.)

### C1: attacco armato, origine dentro l'area colpita (`C1-attacco-origine-dentro-top.png`, `-obl.png`)

Uno stato che il gioco produce: un'azione a bersaglio è armata e il suo bersaglio è già nel piano (il testo della tavola cita le righe di `RTPlanningPreview::Refresh`). La **portata armata** è un anello **viola** (`#AF52DE`) attorno al tiratore, con il perimetro luminoso; l'**area colpita** è un disco **rosso** (`#FF453A`) attorno al bersaglio, il cilindro rosso su `(0,0)`, con il perimetro luminoso e un bordo sottile su ogni cella. Dove i due perimetri coincidono si legge il rosso, e il viola resta come alone accanto. La cella dell'**alleata** nell'area è **arancio** (`#FA9B0A`). L'**origine** è un **esagono a sei lati luminosi** lavanda quasi bianco (`#DCDCFF`) con alone verso l'interno, sul tiratore `(-1,0)`, dentro l'area colpita; nella vista obliqua l'alone si vede **sopra la base del cilindro blu**. Il **cursore** è un bordo sottile bianco sulla cella a ovest dell'origine, `(-2,0)`. In aspetto di gioco compare la linea di mira, una linea sottile e chiara dall'origine al cilindro del bersaglio (le immagini `C1-...-gamelook-*` non sono copiate).

### C2: origine sul bordo dell'area (`C2-attacco-origine-sul-bordo-top.png`, `-obl.png`)

Come C1, ma il tiratore sta su `(-2,0)`, a distanza 2 dal bersaglio: l'origine è una cella dell'anello esterno dell'area colpita, la più a ovest, con lo stesso esagono lavanda a sei lati e lo stesso alone sopra la base del cilindro blu. Il cursore bianco è sulla cella a ovest, `(-3,0)`, **fuori** dall'area colpita, dentro l'anello viola della portata.

### D: nemico a fuoco (`D-nemico-a-fuoco-top.png`, `-obl.png`)

Le due aree di movimento del nemico sono **due contorni verdi tratteggiati, annidati**: il disco attorno al nemico e la fascia «solo correndo» attorno al disco, con lo stesso colore e lo stesso tratteggio; il confine fra le due è un contorno solo. L'**arco di vista** è una **riga luminosa salmone** (`#FF7C6C`) lungo il perimetro delle celle che il nemico vede: un ventaglio rivolto a ovest (il testo della tavola: il nemico guarda a ovest e vede fino a quattro celle). Dove il suo bordo coincide con quello di un'area di movimento si vede una riga sola, salmone. Nella vista obliqua la riga **passa sopra il cilindro neutro**. La cella del nemico ha un alone salmone sui sei lati e, sopra, il cursore bianco (il mouse è puntato sul nemico).

### E1: il velo, senza il tasto (`E1-velo-top.png`)

La **metà sinistra è in vista**: celle grigie, e **l'anello della griglia non c'è** (fra le celle resta solo lo spazio scuro). La **metà destra è ricordata**: celle scure verde-blu con un contorno ciano sottile, la pianta. Il ventaglio e la fascia a cavallo hanno il perimetro **su tutte e due le metà**. Il cursore bianco sta su una cella ricordata.

### E2: il velo, col tasto (`E2-velo-tasto-top.png`)

Come E1, e col tasto **l'anello della griglia ricompare sulla metà in vista come una riga scura di circa un pixel**, sul bordo di ogni cella, che ispessisce lo spazio scuro fra le celle. Non è una riga chiara. Misurato sulla riga di pixel y=105 delle due immagini a picco: in E2 accanto al bordo di ogni cella compare un pixel (25, 25, 25) che in E1 non c'è; nella regione x 660–1000, y 50–250, i pixel di quel valore sono 0 in E1 e 771 in E2. Con il tasto ci sono inoltre il bordo sottile su ogni cella del ventaglio e della fascia, su tutte e due le metà.

### F1: due piani, senza il tasto (`F1-due-piani-top.png`)

Il **mezzanino** (piano 1) è un'isola più chiara e traslucida sopra le celle a terra. L'area ha celle su tutti e due i piani: il **perimetro verde** e la **fascia cremisi** si disegnano sul mezzanino e a terra. Il cilindro alleato, a terra sotto l'isola, risulta schiarito. Il cursore bianco è su una cella del mezzanino `(3,-2,L1)`, in alto a destra.

### F2: due piani, col tasto (`F2-due-piani-tasto-top.png`)

Come F1, con **un bordo sottile su ogni cella delle aree**, sul mezzanino e a terra.

### G: controllo (`G-controllo-top.png`)

Nessuna area: la mappa, due unità, la griglia accesa ovunque. Serve a dire che il banco disegna la board: se qui non si vedesse la griglia, le altre tavole non direbbero niente.

### H: portata dell'azione armata (`H-portata-armata-top.png`)

Un **anello 1–3 viola** (`#AF52DE`) attorno al tiratore, con il perimetro esterno e quello interno (la cella del tiratore ha un suo contorno viola). Il testo dice che sta **davanti** alle unità. Il cursore bianco è dentro l'anello.

### I: tiro interrotto (`I-tiro-interrotto-top.png`)

La cella che blocca il tiro ha un **bordo sottile blu** (`#32ADE6`); il testo dice che sta **dietro** le unità. Il cursore bianco è sulla cella accanto. **La linea del tiro non compare** in questo aspetto. (In aspetto di gioco compare come una linea sottile azzurra dall'unità alleata fino al centro della cella che blocca, dove si ferma; il PNG non è copiato qui.)

### J: la mira (`J-mira-top.png`, `-obl.png`; `J-mira-gamelook-obl.jpg`)

Skill armata e cursore sul bersaglio. La **portata armata** è un anello **viola** luminoso attorno al tiratore `(-2,0)`, con il perimetro che gira attorno alla sua cella e, a ovest, arriva al bordo della mappa; l'**area colpita** è un gruppo di sette celle **rosse** attorno al bersaglio `(1,0)`, con un'alleata in `(2,-1)` in **arancio**; l'**origine** è l'esagono lavanda a sei lati sul tiratore; il **cursore** è il bordo sottile bianco sulla cella del bersaglio. Non ci sono ventaglio, tre stati né percorso: nel gioco, con una skill armata, non compaiono. L'area colpita esce dall'anello della portata sul lato est e i due perimetri si toccano. **Due cilindri neutri sono a cavallo del perimetro viola e di quello rosso** (posa del banco): nella vista obliqua la riga viola e quella rossa passano **sopra il corpo** del cilindro, come un tratto luminoso alla base e sul fianco. In aspetto di gioco (`J-mira-gamelook-obl.jpg`) compare la **linea di mira**: una linea sottile e chiara dal tiratore alla cella del bersaglio.

### K: la skill in hover (`K-skill-in-hover-top.png`, `-obl.png`)

Solo i tre stati della portata, come quando il cursore è su uno slot della barra: l'anello 1–4 attorno al tiratore `(0,0)`, **diviso a mano dal banco** in **libero** (viola), **bloccato** (un cuneo a sud-est, rosa `#FF145B`) e **senza verdetto** (un arco a ovest, ambra tratteggiata `#C98A2B`); la mappa piatta non ha ostacoli che diano un verdetto, e il testo lo dice. Il confine fra libero e bloccato è disegnato una volta sola, in viola, quindi il rosa compare solo sul lato esterno del cuneo. Non ci sono cursore, colpite, origine né mira. Un cilindro neutro è a cavallo di un lato esterno di ciascuno dei tre. **Le tre righe stanno dietro i corpi**: nella vista obliqua si interrompono dove il cilindro le copre, e a picco il disco in cima al cilindro copre la riga. È il contrario di J, dove la riga passa sopra il corpo.

### L2 e L1: i muri sul perimetro (`L2-senza-muri-top.png`, `-obl.png`; `L1-muri-sul-perimetro-top.png`, `-obl.png`)

**L2** è il riferimento: un ventaglio di movimento, un disco di raggio 2 scelto dal banco su una mappa piatta di raggio 5, **senza** pannelli. **L1** è lo stesso ventaglio con **20 pannelli di bordo** (coperture erette da `URTHexCoverLibrary::AddCover`, che l'attore posa come `EdgeFeatures`): **10 alti** sui lati che guardano il basso dell'immagine, cioè dalla parte della camera obliqua, e **10 bassi** su quelli che guardano l'alto; i lati est e ovest non hanno pannello. Il pannello è **centrato sul lato**, lo stesso su cui corre la riga luminosa del perimetro; il banco non la sposta. Il testo di L1 elenca ogni pannello letto dall'asset (cella, lato, cella dall'altra parte, alto o basso, di quale area è il perimetro).

**Che cosa si vede accanto a un pannello**, descritto e non giudicato:

- **Dall'alto** (`L1-...-top.png`): la riga verde corre per **tutta la lunghezza** del lato, più stretta che in L2, con una striscia sottile più scura della cella (la cima del pannello) subito fuori. Alto o basso non si distinguono.
- **Di sbieco** (`L1-...-obl.png`): sui lati con **pannello alto rivolto alla camera** il pannello è una scatola nera e grigia che copre la striscia: del verde restano punti ai vertici e il tratto dei lati est e ovest. Sui lati con **pannello basso sul lato lontano** la striscia sta davanti al pannello e si vede per tutta la lunghezza, con la faccia nera del pannello dietro.

**Come sono stati misurati i numeri.** Un conteggio di pixel verdi (canale verde sopra il rosso di 60, sopra il blu di 40 e sopra 120) a meno di 9 pixel dal segmento che ciascuno dei 30 lati del perimetro occupa nell'immagine, proiettato con la posa della camera del banco, in L1 e in L2; il rapporto L1/L2 è la parte che resta. Script di misura non versionato (nello scratchpad della sessione), rilanciato su queste immagini; è un conteggio di pixel, **non una lunghezza**, e non dice se la riga si legge.

| Vista | Lati | Pixel verdi con pannelli | senza pannelli | Resta visibile |
|---|---|---|---|---|
| a picco | pannello basso | 2229 | 3336 | 67% |
| a picco | pannello alto | 2136 | 3315 | 64% |
| a picco | senza pannello | 2944 | 3203 | 92% |
| obliqua | pannello alto, rivolto alla camera | 479 | 3791 | 13% |
| obliqua | pannello basso, sul lato lontano | 1784 | 2919 | 61% |
| obliqua | senza pannello | 2014 | 2931 | 69% |

Sui lati senza pannello la vista obliqua non dà 100%: i lati est e ovest in basso stanno dietro i pannelli alti vicini (lettura dell'ondata di correzioni che ha costruito la tavola, non verificata a parte).

## Che cosa non provano

- **La leggibilità in partita.** Nessuna di queste immagini dice se un'area si capisce, se il cursore si distingue, se le celle si contano.
- **La resa con la camera e le luci del gioco**: qui prospettiva fissa, due luci di prova, esposizione fissa. L'aspetto neutro non ha il bagliore né il tonemapper del motore; quello di gioco li ha, ma con le luci di prova.
- **Le unità vere**: sono cilindri. Come un'area o un'origine si leggono sopra un modello animato non si vede.
- **L'HUD**, il mouse, i gesti, la barra, i tooltip, le dissolvenze del velo, la linea di confine della vista, il pavimento del livello.
- **L'orientamento dei lati accesi** (vedi sopra: lo verifica chi guarda) e le **linee** a pixel.
- Gli stati di C1, C2, J e K sono **composti leggendo il codice**, non osservati in partita: in particolare che l'azione resti armata dopo il click sul bersaglio (`RTPlayerController.cpp`, `bPrincipaleNelPiano`) e che il cursore sulla barra lasci la mappa senza cursore (la fascia bassa dell'HUD).
- **Packaged**: `NOT RUN`.

**La voce `PIE-MAP-AREE-BORDO` resta ⏳, in attesa di una seduta in partita.** Questa nota non cambia lo stato di nessuna voce; il giudizio dell'autore sulle tavole è più sotto.

## La storia, in tre righe

1. La prima esecuzione del banco, il 2026-11-29, ha mostrato che **nel gioco non si vedeva nessun bordo**: il piano delle aree aveva la faccia frontale verso il basso, e tutti i test erano verdi, perché asserivano istanze e dati per istanza e non la faccia.
2. La correzione è nel commit `d9d1ccfc9` («il piano delle aree guarda in su, e la famiglia davanti si disegna dopo»).
3. Il banco ora **fa fallire la tavola se un'area non si vede**. Provato il 2026-11-29 rimettendo in locale la mesh di prima (poi tolta): ogni tavola con aree fallisce, nominando l'area e l'immagine, e `G`, che non ne ha, passa.

## Il giudizio dell'autore sulle tavole (2026-11-29)

Il 2026-11-29, a fetta unita, l'assistente ha scritto all'autore: "Tu guardi le tavole della fetta 1. [...] Le tre che pesano sulla fetta 2 sono i muri (`L1`, `L2`), la mira (`J`) e l'origine dell'attacco (`C1`, `C2`)." E in chiusura: "Se le tavole ti vanno bene, o mi dici che cosa cambiare, basta un «via fetta 2» e parto dal piano." **Risposta dell'autore, alla lettera: "vanno bnene".**

Che cosa copre, e che cosa no:

- **Copre le tavole di questa nota**, e con loro le scelte 1–9 dell'elenco qui sotto, così come le tavole le mostrano. Restano come sono.
- **Non è la PIE.** Il giudizio riguarda immagini di un banco senza finestra. La voce `PIE-MAP-AREE-BORDO` resta ⏳ finché non c'è una seduta in partita, e la sua domanda non ha ancora una risposta data guardando il gioco.
- **La scelta 10 (i pannelli di bordo) è un limite, non una resa da approvare.** Nello stesso messaggio l'assistente ha proposto di correggerlo nella fetta 2 dell'epic [#4191](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4191). La revisione del piano di quella fetta ha poi trovato che il rimedio pensato poteva rivelare un pannello mai visto e disegnare la riga sopra le unità: il limite ha una issue sua, [#4200](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4200), con i due rimedi considerati.

## Le scelte prese in esecuzione che aspettano il giudizio dell'autore

Sono letture dell'assistente. Il titolo è quello di quando la nota è stata scritta: il 2026-11-29 l'autore ha giudicato le tavole (sezione qui sopra), e la partita non le ha ancora viste. Per ciascuna, la tavola in cui si vede.

1. **L'origine dell'attacco è un esagono a sei lati luminosi, disegnato attraverso le unità**: il suo alone copre la base dell'unità che ci sta sopra. Tavole C1, C2 e J, vista obliqua.
2. **Il cursore e l'origine differiscono per forma, non per tono.** Il cursore è un bordo di cella sottile e bianco (`#FFFFFF`); l'origine è un esagono a sei lati luminosi, con alone, lavanda quasi bianco (`#DCDCFF`): due colori vicini, due forme diverse (bordo sottile contro esagono con alone). **Se si distinguono lo giudica l'autore.** Tavole C1, C2 e J, dove stanno su celle vicine o a poca distanza.
3. **I tre stati della portata stanno dietro le unità**, come prima; **la portata armata sta davanti**. Tavola K per i tre stati (la riga si interrompe dove il cilindro la copre) e tavola J per la portata armata (la riga passa sopra il corpo, vista obliqua).
4. **Sotto un lato tratteggiato il bagliore resta continuo**: tratteggiata è la riga, non l'alone. Tavole K (ambra) e D (verde).
5. **Le due fasce di movimento del nemico a fuoco hanno stesso colore e stesso tratteggio**, annidate. Tavola D.
6. **L'arco di vista è un bordo luminoso sul lato delle celle, davanti alle unità.** Tavola D, vista obliqua.
7. **La linea del percorso resta ciano** (`PathTrace`): un bianco coinciderebbe col cursore. Non è visibile nell'aspetto neutro; compare in `A-ventaglio-gamelook-top.jpg`, e il testo della tavola A lo dice.
8. **Il tasto è il solo Maiusc sinistro.** Le tavole B, E2 e F2 mostrano l'effetto del tasto tenuto; le tavole A, E1 e F1 sono le stesse scene senza. Il banco imposta lo stato del tasto, non preme niente.
9. **La griglia è spenta sulle celle in vista e resta sul terreno ricordato.** Tavola E1. Col tasto l'anello ricompare come una riga scura di un pixel (E2).
10. **I pannelli di bordo accanto al perimetro.** La riga luminosa di un'area corre sul lato della cella, lo stesso su cui è centrato un eventuale pannello (muro o copertura), e non si sposta. Tavole L1 (con i pannelli) e L2 (senza): a picco resta visibile circa due terzi dei pixel verdi su un lato con pannello (92% su uno nudo); di sbieco dietro un pannello alto rivolto alla camera ne resta il 13%, davanti a un pannello basso sul lato lontano il 61% (tabella sopra). **In questa fetta non è stata corretta.** Servirebbe uno spostamento della riga verso l'interno dove il lato ha un pannello, come fa già la linea del confine della vista (`RTVisionBorderPanelInset` in `RTHexMapActor.cpp`, [#3761](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3761)); lo giudica l'autore se vale una fetta propria.

## La domanda per l'autore

«senza tasto, capisci dove finisce ogni area? col tasto, conti le celle?»

## Che cosa resta da guardare in partita

Ciò che le tavole non possono mostrare, e che questa voce non ha ancora visto:

- **L'ordine di disegno rispetto agli effetti traslucidi del gioco (VFX) e in playback.** Le famiglie dei bordi sono materiali traslucidi: se un effetto li copre o ne è coperto lo dice solo la partita.
- **Un piano superiore opaco sopra un'area.** Le tavole a due piani (F1, F2) usano un mezzanino traslucido.
- **Tonemapper, antialiasing temporale e nebbia** sulle righe sottili e sul bianco del cursore contro il lavanda dell'origine. L'aspetto di gioco del banco usa luci di prova, e il pavimento vi esce molto chiaro (le misure sono nella sezione «Che cosa sono»).
- **Il costo per fotogramma**: non misurato.
- **Il pacchetto**: `NOT RUN`.

## Che cosa è stato misurato sullo stesso commit

Misure del 2026-11-29 su `afef98ea6209b9ebdb14b574772b3a9348c8ef4d`, albero pulito all'inizio di ogni passo. Non riguardano i pixel. Il commit e lo stato dell'albero sono scritti nei log di ogni passo (cartella dei log del piano, non versionata).

- **Build ricostruita da zero**: `Build.bat RefactorTacticsEditor Win64 Development -Project=<worktree>\RefactorTactics.uproject -WaitMutex -Clean`, poi lo stesso comando senza `-Clean`. Uscita 0, nessuna riga `warning`, nessun file escluso dall'unity.
- **Suite intera**: `python tools/suite/esegui.py RefactorTactics --log <assoluto> --timeout 60`. Trovati 4062, avviati 4062, completati 4062, nessun rosso, nessuna firma di processo caduto nel log. Rispetto alla misura sul commit `6dab03548` (4061 test) c'è **un test in più**, `RefactorTactics.AreaBorder.Component.ShowAcceptsItsOwnShownList`, e **nessun nome in meno**.
- **Mutazione (a)**: in `Source/RefactorTactics/Map/Overlay/RTAreaEdgeLibrary.cpp`, `EdgeBit`, la riga `return static_cast<uint8>(1u << URTHexLibrary::EdgeIndexForDirection(Direction));` diventa `return static_cast<uint8>(1u << static_cast<int32>(Direction));` (il bit del lato dal valore numerico della direzione, non dal ponte fra le due numerazioni). Compilato il solo file, poi `python tools/suite/esegui.py RefactorTactics.AreaBorder --log <assoluto> --timeout 30`: **20 test rossi su 63**. Ripristinato il file dal commit (`git checkout HEAD -- <file>`), ricompilato: 63 su 63 verdi.
- **Mutazione (c)**: in `Source/RefactorTactics/Map/Overlay/RTAreaBorderComposer.cpp`, `AreaBorderComposeGlowMask`, la riga `Mask &= static_cast<uint8>(~Bit);` diventa `Mask |= Bit;` (il lato condiviso con una cella vinta da un'altra area non si spegne mai: resta acceso su entrambe). Stesso comando: **3 test rossi su 63**: `AreaBorder.Compose.SharedSideGoesToHigherPriority`, `AreaBorder.Compose.SharedSideIsDrawnOnce`, `AreaBorder.Compose.SideStaysLitNextToAnEveryCellWinner`. Ripristinato dal commit, ricompilato: 63 su 63 verdi.
- **PIE**: `NOT RUN`. **Packaged**: `NOT RUN`.
