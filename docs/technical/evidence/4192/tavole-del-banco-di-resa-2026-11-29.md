# `PIE-MAP-AREE-BORDO`: le tavole del banco di resa, 2026-11-29

Questa cartella contiene le immagini che l'autore giudicherà per la voce [`PIE-MAP-AREE-BORDO`](../../test-manuali-pie.md) ([#4192](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4192), prima fetta dell'epic [#4191](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4191); [D-635](../../../decisions/RT_PDR_00_Decision_Log.md); [disegno](../../../superpowers/specs/2026-11-27-pianificazione-aree-ed-effetto-design.md) §5.1). Non sono la PIE e non danno un verdetto: dicono che cosa il codice del ramo disegna, in un mondo di prova.

⚠️ **Questa nota descrive, non giudica.** Nessuna frase qui sotto dice che un'area «si legge» o «non si legge» in partita: è la domanda dell'autore, in fondo.

## Che cosa sono queste immagini

- **Tavole di un banco di resa**, non della PIE. Il banco è un commandlet dell'Editor (`-run=RTAreaBorderPlates`, `Source/RefactorTacticsEditor/Private/Bench/`): costruisce una board di prova, consegna le aree ai setter pubblici dell'attore della mappa (quelli che chiama il gioco), e fotografa la scena con una camera di cattura. Gira **senza finestra e senza input**.
- **Il mondo è di prova.** Un esagono pieno di raggio 5 (in F anche un mezzanino di raggio 2 sul piano 1), niente HUD, **niente camera di gioco** (prospettiva fissa, angolo di campo di 40 gradi), due luci di prova senza ombre, esposizione fissa. Le «unità» sono **cilindri** finti: alleata blu, nemica rossa, neutra grigio medio. Non sono i modelli del gioco.
- **Aspetto neutro**: il colore della scena prima del post-processo, portato a sRGB e tagliato a uno. I colori sono quelli della palette, senza il bagliore e il tonemapper del motore; **non è l'aspetto del gioco**. In questo aspetto **le linee non compaiono**: il percorso, la linea di mira e quella del tiro interrotto sono linee del Tick dell'attore, non entrano nella cattura. Il testo di ogni tavola dice quali linee ha impostato e che qui non si vedono. Con l'opzione `-GameLook` il banco le mostra, ma con i colori del motore: non è stata usata per queste immagini.
- **Due inquadrature**: `-top` a picco e `-obl` obliqua. Di ogni tavola è copiata la vista più leggibile; di **C1, C2 e D** tutte e due. Le viste non copiate restano nel banco, che non è versionato: `manifest.txt` elenca tutti i file del lancio, non solo quelli di questa cartella.
- **Commit**: `6dab03548de1e00daf2be6438555379ed6f3f564`, ramo `feat/4192-aree-a-bordo`, albero pulito (`git status --short` vuoto prima e dopo il lancio; il manifest scrive «Albero: pulito»).
- **Comando**, dal worktree del ramo, con nessun altro processo `UnrealEditor` sulla macchina:

  ```
  UnrealEditor-Cmd.exe <worktree>\RefactorTactics.uproject -run=RTAreaBorderPlates "-Out=<cartella>" -AllowCommandletRendering -unattended -nopause -nosplash -NoSound "-abslog=<log>"
  ```

  Uscita **0**, tutte le tavole «riuscita» nel manifest. La riga intera, con i percorsi del lancio, è nel `manifest.txt`.
- **Piattaforma di shader**: `PCD3D_SM5`, su NVIDIA GeForce RTX 4070 (il manifest; il log del lancio dice RHI D3D12, livello di funzionalità SM5). Non è `PCD3D_SM6` e non è nessuna piattaforma del pacchetto.
- **Riproducibilità**: i PNG e i testi di questo lancio sono identici, byte per byte (`cmp`), a quelli di un lancio precedente sul commit `3bfe3e92e`. Fra i due commit sono cambiati solo l'helper che compila gli shader nei test (`RTMaterialShaderCompile`) e il suo test, non il gioco e non il banco.

## Che cosa provano

Che **sulla testa del ramo le aree, il cursore, l'origine dell'attacco, l'arco di vista e la griglia si disegnano**, con le forme e i colori descritti sotto. Ogni tavola con aree ha superato i controlli del banco: per ogni area richiesta almeno un'istanza mostrata dalle famiglie, materiale, mappa di shader completa e proxy di rendering per ogni famiglia usata, e, nell'aspetto neutro, almeno 40 pixel a meno di 16 per canale dal colore atteso nella regione delle celle di ogni area. Il testo di ogni tavola elenca, area per area, le celle, la famiglia (dietro o davanti alle unità), lo strato, quali lati sono accesi e i pixel contati.

Ciò che segue viene dall'**aver aperto ogni immagine copiata** (e, per i dettagli piccoli, un ritaglio ingrandito); i colori sono quelli che il testo della tavola dichiara per ogni area.

### A: ventaglio di movimento, senza il tasto (`A-ventaglio-top.png`)

Le celle raggiungibili hanno un **bordo verde luminoso** (`#35C759`) lungo il perimetro, con un alone verso l'interno, e l'interno vuoto. Attorno c'è la fascia «oltre il residuo», con il perimetro **cremisi** (`#8B1E3F`); dove le due aree confinano il lato è disegnato una volta sola, in verde. Le celle del percorso hanno un **bordo sottile ciano** (`#28DCDC`) ciascuna. Il cursore è un **bordo sottile bianco** sulla sua cella, visibile su tutti i sei lati: sui lati che coincidono col perimetro verde, il verde luminoso gli sta accanto e il bianco resta una linea più sottile. La griglia è accesa ovunque (board senza velo): linee scure fra tutte le celle.

### B: la stessa col tasto (`B-ventaglio-tasto-top.png`)

Come A, e in più **un bordo sottile su ogni cella delle aree**: verde sul ventaglio, cremisi sulla fascia, ciano sul percorso. Il bianco del cursore resta su tutti i sei lati della sua cella, accanto al verde.

### C1: attacco, origine dentro l'area (`C1-attacco-origine-dentro-top.png`, `-obl.png`)

Le **tre portate** sono tre gruppi di celle con il perimetro luminoso e l'interno vuoto: **viola** `#AF52DE` (libera), **rosa** `#FF145B` (bloccata), **ambra** `#C98A2B` **tratteggiata** (senza verdetto). Le **celle colpite** hanno il perimetro **rosso** `#FF453A` con l'alone verso l'interno e il bordo sottile sulle celle interne; la cella dell'alleata nell'area è **arancio** `#FA9B0A`. L'**origine dell'attacco** è un **esagono a sei lati luminosi** lavanda quasi bianco (`#DCDCFF`) con l'alone verso l'interno, sulla cella `(0,0)`; nella vista obliqua l'alone si vede **sopra la base del cilindro blu** che ci sta. Il **cursore** è un bordo sottile bianco sulla cella a ovest dell'origine, accanto a lei.

### C2: origine sul bordo dell'area (`C2-attacco-origine-sul-bordo-top.png`, `-obl.png`)

Come C1, ma l'origine sta su `(-1,0)`, una cella del bordo ovest dell'area colpita, con lo stesso esagono lavanda a sei lati e lo stesso alone sopra la base del cilindro. Il cursore bianco è sulla cella accanto a ovest, `(-2,0)`, **fuori** dall'area colpita.

### D: nemico a fuoco (`D-nemico-a-fuoco-top.png`, `-obl.png`)

Le due aree di movimento del nemico sono **due contorni verdi tratteggiati, annidati**: il disco attorno al nemico e la fascia «solo correndo» attorno al disco, con lo stesso colore e lo stesso tratteggio; il confine fra le due è un contorno solo. L'**arco di vista** è una **riga luminosa salmone** (`#FF7C6C`) lungo il perimetro delle celle che il nemico vede: un ventaglio rivolto a ovest (il testo della tavola: il nemico guarda a ovest e vede fino a quattro celle). Dove il suo bordo coincide con quello di un'area di movimento si vede una riga sola, salmone. Nella vista obliqua la riga **passa sopra il cilindro neutro**. La cella del nemico ha un alone salmone sui sei lati e, sopra, il cursore bianco (il mouse è puntato sul nemico).

### E1: il velo, senza il tasto (`E1-velo-top.png`)

La **metà sinistra è in vista**: celle grigie, e **l'anello della griglia non c'è** (fra le celle resta solo lo spazio scuro). La **metà destra è ricordata**: celle scure verde-blu con un contorno ciano sottile, la pianta. Il ventaglio e la fascia a cavallo hanno il perimetro **su tutte e due le metà**. Il cursore bianco sta su una cella ricordata.

### E2: il velo, col tasto (`E2-velo-tasto-top.png`)

Come E1, e col tasto **l'anello della griglia ricompare sulla metà in vista** (a un confronto affiancato con E1 è una linea sottile e chiara lungo il bordo di ogni cella), insieme al bordo sottile su ogni cella del ventaglio e della fascia, su tutte e due le metà.

### F1: due piani, senza il tasto (`F1-due-piani-top.png`)

Il **mezzanino** (piano 1) è un'isola più chiara e traslucida sopra le celle a terra. L'area ha celle su tutti e due i piani: il **perimetro verde** e la **fascia cremisi** si disegnano sul mezzanino e a terra. Il cilindro alleato, a terra sotto l'isola, risulta schiarito. Il cursore bianco è su una cella del mezzanino `(3,-2,L1)`, in alto a destra.

### F2: due piani, col tasto (`F2-due-piani-tasto-top.png`)

Come F1, con **un bordo sottile su ogni cella delle aree**, sul mezzanino e a terra.

### G: controllo (`G-controllo-top.png`)

Nessuna area: la mappa, due unità, la griglia accesa ovunque. Serve a dire che il banco disegna la board: se qui non si vedesse la griglia, le altre tavole non direbbero niente.

### H: portata dell'azione armata (`H-portata-armata-top.png`)

Un **anello 1–3 viola** (`#AF52DE`) attorno al tiratore, con il perimetro esterno e quello interno (la cella del tiratore ha un suo contorno viola). Il testo dice che sta **davanti** alle unità. Il cursore bianco è dentro l'anello.

### I: tiro interrotto (`I-tiro-interrotto-top.png`)

La cella che blocca il tiro ha un **bordo sottile blu** (`#32ADE6`); il testo dice che sta **dietro** le unità. Il cursore bianco è sulla cella accanto. **La linea del tiro non compare**: è una linea, e questo è l'aspetto neutro.

## Che cosa non provano

- **La leggibilità in partita.** Nessuna di queste immagini dice se un'area si capisce, se il cursore si distingue, se le celle si contano.
- **La resa con la camera e le luci del gioco**: qui prospettiva fissa, due luci di prova, esposizione fissa, aspetto neutro. Il bagliore e il tonemapper del motore non ci sono.
- **Le unità vere**: sono cilindri. Come un'area o un'origine si leggono sopra un modello animato non si vede.
- **L'HUD**, il mouse, i gesti, la barra, i tooltip, le dissolvenze del velo, la linea di confine della vista, il pavimento del livello.
- **Le linee** (percorso, mira, tiro interrotto): non compaiono in questo aspetto.
- **L'ordine di profondità delle tre portate** (decisione (3) sotto): in C1 nessun cilindro incrocia il perimetro di una delle tre, quindi la tavola ne mostra i colori e le forme, non la profondità.
- **Packaged**: `NOT RUN`.

**La voce `PIE-MAP-AREE-BORDO` resta ⏳, in attesa del giudizio dell'autore.** Questa nota non cambia lo stato di nessuna voce.

## La storia, in tre righe

1. La prima esecuzione del banco, il 2026-11-29, ha mostrato che **nel gioco non si vedeva nessun bordo**: il piano delle aree aveva la faccia frontale verso il basso, e tutti i test erano verdi, perché asserivano istanze e dati per istanza e non la faccia.
2. La correzione è nel commit `d9d1ccfc9` («il piano delle aree guarda in su, e la famiglia davanti si disegna dopo»).
3. Il banco ora **fa fallire la tavola se un'area non si vede**. Provato il 2026-11-29 rimettendo in locale la mesh di prima (poi tolta): ogni tavola con aree fallisce, nominando l'area e l'immagine, e `G`, che non ne ha, passa.

## Le scelte prese in esecuzione che aspettano il giudizio dell'autore

Sono letture dell'assistente, non decisioni dell'autore. Per ciascuna, la tavola in cui si vede.

1. **L'origine dell'attacco è un esagono a sei lati luminosi, disegnato attraverso le unità**: il suo alone copre la base dell'unità che ci sta sopra. Tavole C1 e C2, vista obliqua.
2. **Il cursore è bianco e sottile, l'origine lavanda quasi bianco**: si distinguono per forma, non per tono. Tavola C1, dove stanno su celle vicine.
3. **I tre stati della portata stanno dietro le unità**, come prima. Tavola C1; ⚠️ nessun cilindro incrocia il loro perimetro, quindi la profondità non si vede (vedi sopra).
4. **Sotto un lato tratteggiato il bagliore resta continuo**: tratteggiata è la riga, non l'alone. Tavole C1 (ambra) e D (verde).
5. **Le due fasce di movimento del nemico a fuoco hanno stesso colore e stesso tratteggio**, annidate. Tavola D.
6. **L'arco di vista è un bordo luminoso sul lato delle celle, davanti alle unità.** Tavola D, vista obliqua.
7. **La linea del percorso resta ciano** (`PathTrace`): un bianco coinciderebbe col cursore. Non è visibile in queste tavole; il testo della tavola A lo dice.
8. **Il tasto è il solo Maiusc sinistro.** Le tavole B, E2 e F2 mostrano l'effetto del tasto tenuto; le tavole A, E1 e F1 sono le stesse scene senza. Il banco imposta lo stato del tasto, non preme niente.
9. **La griglia è spenta sulle celle in vista e resta sul terreno ricordato.** Tavola E1.

## La domanda per l'autore

«senza tasto, capisci dove finisce ogni area? col tasto, conti le celle?»

## Che cosa è stato misurato sullo stesso commit

Sono misure del 2026-11-29 su `6dab03548`, albero pulito. Non riguardano i pixel.

- **Build ricostruita da zero** (`Build.bat RefactorTacticsEditor Win64 Development … -Clean`, poi la build): uscita 0, nessuna riga `warning`, nessun file escluso dall'unity.
- **Suite intera** (`python tools/suite/esegui.py RefactorTactics --log <assoluto> --timeout 60`): trovati 4061, avviati 4061, completati 4061, nessun rosso.
- **Una mutazione** (in `RTAreaEdgeLibrary.cpp`, il bit di un lato dal valore numerico della direzione invece di `URTHexLibrary::EdgeIndexForDirection`): `RefactorTactics.AreaBorder` dà 20 test rossi su 62; ripristinato il file e ricompilato, 62 su 62 verdi.
- **PIE**: `NOT RUN`. **Packaged**: `NOT RUN`.
