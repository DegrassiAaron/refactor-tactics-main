# `PIE-MAP-FASCE-MOVIMENTO`: le tavole del banco di resa, 2026-11-29

Questa cartella contiene le immagini delle fasce di movimento per la voce [`PIE-MAP-FASCE-MOVIMENTO`](../../test-manuali-pie.md) ([#4199](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4199), seconda fetta dell'epic [#4191](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4191); [D-635](../../../decisions/RT_PDR_00_Decision_Log.md); [disegno](../../../superpowers/specs/2026-11-27-pianificazione-aree-ed-effetto-design.md) §5.2), e la misura finale del ramo sulla sua testa. Non sono la PIE e non danno un verdetto: dicono che cosa il codice del ramo disegna, in un mondo di prova.

⚠️ **Questa nota descrive, non giudica.** Nessuna frase qui sotto dice che una fascia «si legge» o «non si legge» in partita: è la domanda del disegno, in fondo. La forma delle aree (bordo luminoso, griglia, tasto) è della prima fetta, e le sue tavole stanno in [`../4192/`](../4192/tavole-del-banco-di-resa-2026-11-29.md).

## Che cosa sono queste immagini, e che cosa non sono

- **Tavole di un banco di resa senza finestra**, non della PIE. Il banco è un commandlet dell'Editor (`-run=RTAreaBorderPlates`, `Source/RefactorTacticsEditor/Private/Bench/`): costruisce una board di prova, consegna le aree ai setter pubblici dell'attore della mappa (per le fasce `SetPreviewMovementFan`, quello che chiama il gioco), e fotografa la scena con una camera di cattura. Niente finestra di gioco, niente input.
- **Il mondo è di prova.** Un esagono pieno di raggio 7, un solo piano, niente HUD, **niente camera di gioco** (prospettiva fissa, angolo di campo di 40 gradi), due luci di prova, esposizione fissa. Le «unità» sono **cilindri** finti: alleata blu, neutra grigio medio. Non sono i modelli del gioco.
- **Le fasce le sceglie il banco**, non il calcolo dei costi: in `M1` un disco di raggio 1 attorno all'unità, poi un anello di una cella per fascia; in `M3` un disco di raggio 2. Il testo di ogni tavola lo dice: la tavola prova come le fasce si compongono e dove cade la riga fra due, **non quali tetti le separano**. Quali costi cadono in quale fascia lo provano i test (`RefactorTactics.MovementBands`, `RefactorTactics.ScreenHud`), non le immagini.
- **L'etichetta del click è HUD, e il banco non disegna l'HUD.** Nessuna di queste immagini la mostra, e **nessuno ha visto l'etichetta a schermo**: le sue righe le provano i test (`RefactorTactics.MoveClickLabel`, `RefactorTactics.HudTextBox`), che misurano testo e scatola, non pixel.
- **Due aspetti.** L'**aspetto neutro** è il colore della scena prima del post-processo, portato a sRGB e tagliato a uno: i colori sono quelli della palette. L'**aspetto di gioco** (`-GameLook`) usa il tonemapper e il bagliore del motore, con le stesse luci di prova; **non è l'aspetto del gioco**: il pavimento vi esce quasi bianco (riempimento di una cella senza area (215, 215, 215) contro (160, 160, 160) nel neutro, campioni letti dai due PNG a picco di `M1`).
- **Due inquadrature**: `-top`, a picco, e `-obl`, obliqua. Per `M1`, `M2` e `M3` sono copiate tutte e due; per `M1` in aspetto di gioco anche.
- **Le due immagini in aspetto di gioco** copiate qui (`M1-fasce-gamelook-top.jpg`, `M1-fasce-gamelook-obl.jpg`) sono conversioni in JPG, qualità 92, dei PNG prodotti dal banco, che pesavano circa due megabyte ciascuno. `manifest-gamelook.txt` le elenca col nome originale `.png`.
- **Le tavole della prima fetta** (da `A` a `L2`) le ha prodotte anche il lancio completo di questa misura, e `manifest.txt` le elenca tutte; non sono copiate di nuovo: le loro immagini stanno in [`../4192/`](../4192/tavole-del-banco-di-resa-2026-11-29.md), dal commit di quella fetta.
- **Commit**: `0f0f121151ad596e48a2eadb716efa0b2b2366cf`, ramo `feat/4199-tre-fasce-movimento`, albero pulito prima e dopo ogni lancio (`git status --porcelain` vuoto; i manifest scrivono «Albero: pulito»).
- **Piattaforma di shader**: `PCD3D_SM5`, su NVIDIA GeForce RTX 4070 (i due manifest).

## Che cosa il banco controlla, e che cosa no

Ogni tavola ha superato i controlli del banco, che i manifest riportano riga per riga: coerenza fra la tavola e la board (celle di ogni area, famiglie, strati), struttura delle famiglie (istanze, materiale, mappa di shader completa, proxy di rendering) e, nell'aspetto neutro, almeno 40 pixel a meno di 16 per canale dal colore atteso nella regione delle celle di ogni area. Il testo di `M1` e di `M2` ha in più una sezione **«Confini»**: per ogni coppia di fasce vicine conta i lati in comune e quale delle due li accende, letto dalle istanze mostrate.

Che cosa **non** controlla:

- **L'orientamento dei lati accesi** («lo verifica chi guarda», dicono i manifest).
- **Due fasce blu vicine**: il controllo dei pixel cerca il colore atteso nella regione delle celle di una fascia, e la corsa e i due tratti in più hanno lo stesso colore. Dice che c'è del blu, non quale delle tre righe blu sia.
- **Il tratteggio**: nessun controllo lo misura. Le misure del tratteggio in questa nota sono state prese a parte (sotto).
- **Nell'aspetto di gioco il controllo dei pixel non gira** (il tonemapper sposta i colori).

## Che cosa si vede

Ciò che segue viene dall'**aver aperto ogni immagine** e, per i dettagli, da ritagli a risoluzione piena (1:1, senza ridimensionare) e ingranditi; i numeri dei pixel sono letti dai PNG con uno script non versionato (nello scratchpad della sessione). ⚠️ L'immagine intera, 1920×1080, è stata guardata con uno strumento che la mostra ridotta: ciò che dipende da pochi pixel, come il tratteggio, è descritto dai ritagli 1:1 e dalle misure, non dalla vista d'insieme.

### M1: le fasce (`M1-fasce-top.png`, `M1-fasce-obl.png`)

Dal centro verso l'esterno: il **cilindro alleato** sulla cella `(0,0)` (a picco un disco azzurro chiaro, di sbieco un cilindro blu); il **perimetro giallo** (`#FFD60A`) del disco di sette celle attorno a lui; l'anello di una cella col **perimetro verde** (`#35C759`); poi **tre anelli blu** (`#1464FF`): la corsa e i due tratti in più; poi l'anello col **perimetro rosso cupo** (`#8B1E3F`) di ciò che gli Action Point non pagano; fuori, l'ultimo anello della mappa senza aree. La griglia è accesa ovunque (board senza velo): fra tutte le celle c'è lo spazio scuro.

**Su quale cella sta la riga fra due fasce**: sul lato della **cella interna**. Lungo la riga di pixel del centro (y = 540), andando verso destra, ogni riga colorata è larga circa tre pixel, ha il bagliore che sfuma verso l'interno della cella da cui viene, e subito dopo c'è lo spazio scuro fra le due celle: la gialla fa da bordo esterno alle celle gialle, la verde alle verdi, e così via. La riga rosso cupo è il bordo esterno dell'anello non pagato, e oltre lei la cella dell'ultimo anello non ha righe. Il testo della tavola dice lo stesso dai dati: per ogni coppia di fasce vicine, tutti i lati in comune li accende la fascia interna (per esempio fra silenzioso e movimento 18 lati, accesi 18 dal silenzioso e 0 dal movimento).

**Il tratteggio dei tratti in più accanto alla corsa.** Misurato lungo un lato verticale (colonne x = 1219, 1294 e 1368, righe 495–590, a picco): la riga della corsa è un tratto continuo di 44 pixel di (20, 100, 255); quelle dei due tratti in più alternano 6 pixel di (20, 100, 255) e 6 di (24, 75, 189), un blu più scuro, sopra lo stesso bagliore continuo; la luma dei due (Rec. 709 sui valori sRGB) è circa 94 contro 72. In un ritaglio a risoluzione piena (x 1080–1480, y 380–700, senza ridimensionare) il tratteggio dei due anelli esterni **si vede, debole**, e l'anello della corsa è continuo. Guardando la tavola intera ridotta non si distingue, ed è così che due osservatori della sessione l'hanno letto all'inizio. Se si legge in partita lo giudica l'autore.

**Il cursore** è un bordo sottile bianco sulla cella `(3,-2)`, una cella della corsa in alto a destra; sui due lati che confina col verde, la riga verde gli sta accanto e il bianco resta una linea più sottile.

**I cilindri**: quello alleato al centro; quello neutro **a cavallo** del lato fra `(0,2)` (verde) e `(-1,3)` (corsa), in basso, è una posa del banco e non del gioco. A picco è un disco grigio medio (il pixel (127, 127, 127), sul pavimento a (160, 160, 160)) sopra la riga verde; di sbieco il suo corpo sta davanti alla riga, che lì si interrompe: le fasce stanno **dietro** le unità (il testo della tavola: «dietro le unita'» per ogni fascia, «davanti» per il solo cursore).

### M1 in aspetto di gioco (`M1-fasce-gamelook-top.jpg`, `M1-fasce-gamelook-obl.jpg`)

La stessa scena col tonemapper del motore. Le celle escono quasi bianche; il giallo e il verde sono più chiari e meno saturi; il blu delle tre righe diventa un azzurro chiaro (109, 185, 240); il rosso cupo vira al rosa. Il tratteggio dei due tratti in più alterna, sei pixel e sei pixel come nel neutro, l'azzurro chiaro (109, 185, 240) e un blu più saturo: circa (45, 147, 226) sul perimetro del secondo tratto, circa (61, 149, 226) su quello del terzo; la luma (Rec. 709) è circa 173 contro 131 (136 sul terzo). Le misure sono prese dal PNG del banco, di cui qui c'è la conversione in JPG. In un ritaglio a risoluzione piena, del PNG e del JPG, il tratteggio **si vede chiaramente**, e l'anello della corsa è continuo. Il bordo bianco del cursore sta su una cella quasi bianca.

### M2: le fasce col tasto (`M2-fasce-tasto-top.png`, `M2-fasce-tasto-obl.png`)

Come `M1`, tenendo premuto il tasto (Maiusc sinistro, impostato dal banco): in più **un bordo sottile su ogni cella delle fasce**, nel colore della sua fascia: le sette celle gialle hanno ciascuna il proprio contorno giallo, e così le verdi, le blu e le rosso cupo. I perimetri luminosi restano dove erano. Con il bordo sottile su ogni cella anche i lati interni degli anelli blu hanno una riga blu. Lungo i perimetri dei due tratti in più l'alternanza di sei pixel resta (misurata sulle stesse colonne di `M1`): sul lato fra il secondo e il terzo tratto il blu più scuro diventa (22, 88, 222), sul perimetro esterno resta (24, 75, 189).

### M3: `Sneak` dichiarato (`M3-sneak-dichiarato-top.png`, `M3-sneak-dichiarato-obl.png`)

La sola area gialla: il perimetro giallo di un disco di raggio 2 (diciannove celle) attorno al cilindro alleato, nessun'altra riga e nessun cursore. Stessa mappa e stessa scala di `M1`. Nella vista obliqua il cilindro blu sta al centro dell'area, dentro il perimetro.

## Che cosa è stato misurato, e su quale commit

Misure del 2026-11-29 su `0f0f121151ad596e48a2eadb716efa0b2b2366cf`, dal worktree del ramo, con nessun altro processo `UnrealEditor` e nessuna build di un'altra sessione sulla macchina prima di ogni passo (`Get-CimInstance Win32_Process`, letto ogni volta). Ogni processo ha scritto il suo log con `-abslog` nello scratchpad della sessione (non versionato).

- **Build da zero**: `Build.bat RefactorTacticsEditor Win64 Development -Project=<worktree>\RefactorTactics.uproject -WaitMutex -Clean`, poi lo stesso comando senza `-Clean`. Uscita 0 tutte e due: è il `$LASTEXITCODE` letto in PowerShell subito dopo ciascun comando e scritto nell'output del comando, fuori dal repository. Il log della seconda dice `Result: Succeeded` e `Total execution time: 323.79 seconds`; ha compilato tutti i 46 blob unity di `RefactorTactics`, i 4 di `RefactorTacticsEditor` e il plugin `RTDeveloperTools` (62 azioni) e non ha righe `warning`. Albero pulito e `HEAD` invariato prima e dopo.
- **Suite intera**: `python tools/suite/esegui.py RefactorTactics --log <assoluto> --timeout 120`, sulla build qui sopra, albero pulito, `HEAD` e DLL invariati fra prima e dopo. **Trovati 4103, avviati 4103, completati 4103, rossi 0**, riga d'uscita `**** TEST COMPLETE. EXIT CODE: 0 ****`, in 290 s. Nel log nessuna firma di processo caduto (`Fatal error`, `Unhandled Exception`, `appError`, `Hung shadermap`, `Assertion failed`: zero righe ciascuna).
  - Per prefisso, dallo stesso log: `RefactorTactics.Determinism` 2 trovati, 0 rossi; `RefactorTactics.Replay` 128 trovati, 0 rossi, di cui `RefactorTactics.Replay.Privacy` 12, 0 rossi; `RefactorTactics.TurnLog` 73, 0 rossi; `RefactorTactics.Privacy` 20, 0 rossi.
  - I test che leggono i documenti: `RefactorTactics.PieSession.CatalogAmbiguityIsVisible`, `…CatalogDeclaresOnlyRealItems`, `…CatalogRegistryIsReadable`, `RefactorTactics.UI.Palette.MatchesStyleGuide` e `RefactorTactics.Meta.SatisfiedGatesAgreeWithTheDefinitionOfDone`: girati, verdi su `0f0f12115`. Il registro PIE, che `RefactorTactics.PieSession` legge, è cambiato dopo questa misura: il giro dopo le modifiche è in «Dopo le modifiche ai documenti», sotto.
  - Le famiglie del ramo, dallo stesso log: `MovementBands` 10, `AreaBorder` 68, `AreaOverlay` 10, `ScreenHud` 134, `MoveClickLabel` 11, `HudTextBox` 5, `HexMapActor` 52, `PlayerInput` 119, `HudViewModel` 83: nessun rosso.
  - **Avvisi nel log.** Le righe d'avviso sono di questi tipi (ognuna compare due volte, la seconda inoltrata da `LogAutomationController`): `Icona non caricabile` (109, tutte con l'id dell'icona vuoto, `''`, richieste da `ActionSlot`); `Icona non risolta` (109, con id di icone del progetto come `UI.Icon.Action.Hero.Riktor.ImpactShot` o `UI.Icon.Action.Guard`, richieste da `ActionSlot`); `Failed to find object` (41: 34 sotto `/Game/FabAsset/Paragon/`, 7 sotto `/Game/Prova/`, nomi che compaiono solo nei file di test); `The widget … does not have a World`; `il kit non nomina la skill …`; `Nessun ARTTurnManager nel livello`; `AUTOBATTLE …`; `Il livello non porta nessuna mappa esagonale`; la registrazione dei tag dei test MetaSound; e altre, meno numerose.
    - Le righe `/Game/FabAsset/` riguardano una cartella esclusa dal repository (`/Content/FabAsset/` in `.gitignore`), che in questo worktree non c'è. **Per le righe delle icone la causa non è stata accertata**: `Icona non caricabile` ha l'id vuoto, e `Icona non risolta` nomina icone del progetto, la cui cartella `Content/RT/UI/Icons/` è versionata e presente.
    - **Il ramo non tocca il codice né gli asset che emettono le righe delle icone.** `grep -rn "Icona non caricabile" Source` trova una sola riga di codice, `Source/RefactorTactics/UI/HUD/RTScreenHudWidgets.cpp:2080`; `grep -rn "Icona non risolta" Source` una sola, `Source/RefactorTactics/UI/Inspect/RTIconLibrary.cpp:410` (le altre righe trovate sono commenti e test). Nessuno dei due file, né `RTIconLibrary.h`, è fra quelli di `git diff --name-only 5f180a168 0f0f12115`, e quell'elenco non ha nessun file sotto `Content/`.
    - **Se queste righe compaiano anche sul commit di base non è stato misurato** in questa sessione: un log della suite sulla base non c'è.
    - Nelle righe d'avviso e d'errore sono stati cercati, uno per uno, i nomi senza estensione dei file del ramo sotto `Source/` e i nomi delle famiglie `MovementBands`, `AreaBorder`, `AreaOverlay`, `ScreenHud`, `MoveClickLabel`, `HudTextBox`, `HexMapActor`, `PlayerInput`, `HudViewModel`. Colpiscono `ScreenHud`, `RTHexMapActor` e `HexMapActor`, e nessun altro. `ScreenHud` colpisce solo il nome di classe `RTScreenHudWidgetBase_N` nelle righe «The widget … does not have a World», che non è un file del ramo: tolte quelle, zero righe. `RTHexMapActor` colpisce messaggi delle fixture che nominano la classe («Posa un ARTHexMapActor …», «L'ARTHexMapActor c'e' gia' …», «open a level containing an ARTHexMapActor …») e due righe `LogStaticMesh` scritte all'avvio dell'Editor, quando carica il livello salvato `L_DevSandbox` e prima di ogni test: i componenti `Cells` e `CellBorders` del suo `RTHexMapActor_0` hanno 6 `NumCustomDataFloats` e dati per istanza salvati per 3 (993 valori su 331 istanze). Nessuna riga del diff del ramo nomina `NumCustomDataFloats`, e il ramo non tocca `Content/`; se queste due righe ci siano anche sulla base, come per le altre, non è stato misurato.
    - Righe d'errore: due `Condition failed` prima di `Initializing Engine`, e due eventi attesi di un test verde (`RefactorTactics.HexMapValidation.NoWalkGeometryRulesCarryTheirOwnCode`).
- **Banco**: il lancio completo, in aspetto neutro, **uscita 0** in 35 s, **19 tavole** (da `A` a `L2`, più `M1`, `M2`, `M3`), tutte «riuscita» nel manifest; il lancio di `M1` in aspetto di gioco, **uscita 0** in 18 s, «riuscita». L'uscita è il `$LASTEXITCODE` letto in PowerShell subito dopo ciascun lancio e scritto nell'output del comando, fuori dal repository; i due log del banco riportano «Banco di resa: tutte le tavole riuscite» e «Commandlet RTAreaBorderPlatesCommandlet_0 finished execution (result 0)». Le righe di comando intere sono nei manifest:

  ```
  UnrealEditor-Cmd.exe <worktree>\RefactorTactics.uproject -run=RTAreaBorderPlates "-Out=<cartella>" -AllowCommandletRendering -unattended -nopause -nosplash -NoSound "-abslog=<log>"
  UnrealEditor-Cmd.exe <worktree>\RefactorTactics.uproject -run=RTAreaBorderPlates "-Out=<cartella>" -Scenes=M1 -GameLook -AllowCommandletRendering -unattended -nopause -nosplash -NoSound "-abslog=<log>"
  ```

### Le mutazioni

Dopo la suite e il banco, una alla volta, ciascuna da sola. Per ognuna: la riga cambiata a mano, la build incrementale (uscita 0 per tutte e dieci: il `$LASTEXITCODE` letto subito dopo `Build.bat`, e `Result: Succeeded` nel log di ciascuna), poi `python tools/suite/esegui.py RefactorTactics.MovementBands+RefactorTactics.AreaBorder+RefactorTactics.AreaOverlay+RefactorTactics.ScreenHud+RefactorTactics.MoveClickLabel+RefactorTactics.HudTextBox --log <assoluto> --timeout 60` (238 test trovati e completati ogni volta), poi la riga rimessa a mano e `git status --short` e `git diff` vuoti prima della mutazione successiva.

Tutte e dieci hanno fatto diventare rosso almeno un test: **nessun mutante sopravvissuto**. Nessuna è stata rimessa con `git stash` né con `git checkout`. I nomi dei test sono senza il prefisso `RefactorTactics.`; i messaggi sono quelli del log, accorciati.

| # | Che cosa cambia | Dove (sul commit misurato) | Test rossi, un messaggio ciascuno |
|---|---|---|---|
| 1 | `BandForCost` confronta con `<` invece di `<=` al tetto di `Sneak` | `Player/Overlay/RTMovementBands.cpp:105` | `MovementBands.CostsSplitAtTheProfileCeilings` («tetto di Sneak: costo 3, atteso Silent, letto Move»); `MovementBands.FanKeepsOrderAndCosts` («Silent: la fascia ha la sua cella e nessun'altra»); `ScreenHud.ACostlyCellMovesTheBand` («controllo: senza sovrapprezzo l'ultima entro il tetto di Sneak … attesa Silent, letta Move»); `ScreenHud.FanHasThreeBandsByCost` («l'ultima entro il tetto di Sneak: (q=2,r=0,L=0) a costo 2, attesa Silent, letta Move»); `ScreenHud.TheSilentBandIsTheSneakFan` («le celle Silent sono tante quante quelle del ventaglio di Sneak»: 7 invece di 19) |
| 2 | `BandForCost` ignora `ReservedProfileId` (le quattro righe del ramo tolte) | `Player/Overlay/RTMovementBands.cpp:92–95` | `MovementBands.ReservedWithdrawIsAllMove` («Withdraw riservato: costo 0, atteso Move, letto Silent»); `ScreenHud.AReservedWithdrawShowsOnlyMove` («con la riserva ogni cella del ventaglio e' Move»: 0 invece di 7); `MoveClickLabel.NamesTheProfileThePlanProduces` («premessa: ogni cella pagata e' nella fascia Move»: 0 invece di 7) |
| 3 | `BandForCost` mette ogni tratto in più in `Chained` | `Player/Overlay/RTMovementBands.cpp:127` | `MovementBands.CostsSplitAtTheProfileCeilings` («oltre due tratti: costo 19, atteso ChainedAlt, letto Chained»); `MovementBands.FanKeepsOrderAndCosts` («ChainedAlt: la fascia ha la sua cella e nessun'altra»); `MovementBands.RunDeniedHasNoRunBand` («oltre il secondo tratto: costo 13, atteso ChainedAlt, letto Chained»); `ScreenHud.EachExtraLegHasItsBand` («la prima del terzo: (q=4,r=0,L=0) a costo 16, attesa ChainedAlt, letta Chained») |
| 4 | `BuildFan` non somma `WaypointCost` | `Player/Overlay/RTMovementBands.cpp:147` | `MovementBands.FanKeepsOrderAndCosts` («Run: il costo e' quello del percorso piu' il waypoint»: 10 invece di 12); `ScreenHud.WaypointsCountInTheBand` («premessa: (q=5,r=-1,L=0) costa 6»: 1); `ScreenHud.FanPaysTheLegsTheResidualCovers` («il ventaglio somma il percorso posato»: 8 invece di 11); `MoveClickLabel.TheCostIsTheWholeMoveAfterAWaypoint` («premessa: la cella oltre il primo tratto costa, dall'unita', il tratto piu' uno»: 6 invece di 11); `MoveClickLabel.NoLabelWhereTheClickDoesNotMove` («premessa: senza la guardia la cella finale avrebbe un'etichetta») |
| 5 | L'ordine degli slot mette `Reachable` prima di `ReachableSilent` | `Map/Overlay/RTAreaBorderTypes.h:159` | `AreaBorder.Slots.EveryBandHasItsSlot` («fascia 1: il suo slot viene dopo quello della fascia piu' interna»); `AreaBorder.Compose.TheInnerBandOwnsTheSharedSide` («dir 0, corsa permessa: premessa, lo slot della fascia 1 viene dopo») |
| 6 | `FRTAreaBorderPresenter::SetMovementFan` non scrive lo slot `ReachableRun` | `Map/Overlay/RTAreaBorderPresenter.cpp:101` | `AreaBorder.Presenter.AFanIsComposedOnce` («un'istanza per fascia nella famiglia dietro»: 5 invece di 6); `AreaBorder.Planning.TheFanReachesTheBoardBandByBand` («la famiglia dietro ha sei istanze, una per fascia»: 5) |
| 7 | L'etichetta legge il profilo dalla fascia (silenzioso → `Sneak`, movimento → `Move`, il resto → `Sprint`) invece che da `ProfileForPlannedSteps` | `UI/HUD/Hover/RTMoveClickLabel.cpp:131–132` | `MoveClickLabel.NamesTheProfileThePlanProduces` («senza riserva: (q=-2,r=0,L=0) a costo 2 (posato 2): etichetta MovementProfile.Sneak, 2 AP [Silenzioso: 2 AP]; piano MovementProfile.Move»); `MoveClickLabel.ATinyRangeNeverOffersSilence` («controllo: col movimento base di Gadget il silenzio si offre»); `ScreenHud.ADeniedRunHasNoRunBand` («oltre il tetto di Move l'etichetta e' del movimento»: Sprint invece di Move) |
| 8 | La riga delle conseguenze scrive la durata come costante (2, il valore che i dati danno oggi alla corsa) | `UI/HUD/Hover/RTMoveClickLabel.cpp:57` | `MoveClickLabel.TheRunSaysWhatItCostsFromTheData` («copia: la riga dice 5 turni: Sbilanciato per 2 turni») |
| 9 | `RTMovementBands::InputsFor` ignora lo stato: `In.bRunDenied = false` | `Player/Overlay/RTMovementBands.cpp:161` | `ScreenHud.ADeniedRunHasNoRunBand` («a corsa negata nessuna cella e' nella fascia di corsa»: 240 invece di 0); `MoveClickLabel.NamesTheProfileThePlanProduces` («corsa negata: (q=-12,r=0,L=0) a costo 12 (posato 12): etichetta MovementProfile.Sprint … piano MovementProfile.Move») |
| 10 | `RTMoveClickLabel::ForHoveredCell` senza le guardie `IsDockReadOnly()` e `IsPlanningInputInert()` | `UI/HUD/Hover/RTMoveClickLabel.cpp:144` | `MoveClickLabel.NoLabelWhereTheClickDoesNotMove` («barra in sola lettura: nessuna riga»: 2 righe invece di 0; e «partita non presidiata: nessuna riga», lo stesso) |

⚠️ **La mutazione 5 la prendono due asserti sull'ordine stesso, non sul disegno che ne esce.** In `TheInnerBandOwnsTheSharedSide` la premessa sull'ordine degli slot è controllata prima della composizione, e quando fallisce il test esce: con questa mutazione l'asserto su quale fascia accende il lato in comune non è stato eseguito. Il test è rosso, e il mutante è preso; ma che il lato vada alla fascia sbagliata, con l'ordine sbagliato, nessun test lo ha mostrato in questa misura.

La mutazione 4 è stata compilata com'era scritta (la variabile locale rimasta senza uso non ha fermato la build). Le dieci build incrementali non hanno righe `warning`.

### Dopo l'ultima mutazione

Albero pulito (`git status --porcelain`, `git diff HEAD` e `git ls-files -o --exclude-standard` vuoti; `git diff --stat 0f0f12115 -- Source` vuoto), `HEAD` sempre `0f0f12115`. Poi una build ordinaria, uscita 0 (`$LASTEXITCODE`, e `Result: Succeeded` nel log), che ha ricompilato il blob unity con dentro l'ultimo file rimesso (`RTMoveClickLabel.cpp`; gli altri file mutati erano già stati ricompilati dalle build delle mutazioni successive), e un ultimo giro delle stesse sei famiglie: **238 trovati, 238 completati, 0 rossi**. L'albero che resta è quello misurato.

### Dopo le modifiche ai documenti

I test che leggono i documenti li leggono dal repository, non da una copia compilata: il registro PIE `RefactorTactics.PieSession`, `progettazione-hud.md` `RefactorTactics.UI`, la Definition of Done e il PIA `RefactorTactics.Meta`. Dopo l'ultima modifica al registro e al Decision Log, fatta insieme a questa versione della nota, con la stessa build e nessun file sotto `Source/` cambiato: `python tools/suite/esegui.py RefactorTactics.PieSession+RefactorTactics.Meta+RefactorTactics.UI --log <assoluto> --timeout 30` (log `documenti-famiglie-r1.log`, nello scratchpad della sessione): **140 trovati, 140 completati, 0 rossi**, riga d'uscita `EXIT CODE: 0`, e i cinque test nominati qui sopra `Success`.

### Che cosa non è stato eseguito

- **PIE**: `NOT RUN`. **Packaged**: `NOT RUN`. **Costo per fotogramma**: non misurato.

## Le letture prese in esecuzione che aspettano il giudizio dell'autore

Sono letture dell'assistente, non decisioni dell'autore. Per ciascuna, la tavola in cui si vede, o «non visibile sul banco».

1. I due colori nuovi, `#FFD60A` per il silenzioso e `#1464FF` per la corsa: tavole `M1` e `M2` (e `M3` per il giallo).
2. Le parole dell'etichetta (Movimento, Corsa, Silenzioso, Ripiegamento) sono diverse da quelle delle righe degli slot: non visibile sul banco.
3. L'etichetta dice il costo dell'intero movimento dopo il click, non la differenza: non visibile sul banco.
4. Il `Withdraw` imposto da un Overwatch armato si disegna in verde: non visibile sul banco.
5. Con la corsa negata (`Unbalanced`) i tratti in più sono verdi tratteggiati: non visibile sul banco.
6. Un'unità che non può muoversi tiene la propria cella nella fascia del movimento: non visibile sul banco.
7. Con `Sneak` dichiarato il ventaglio è giallo anche quando il suo tetto è zero, e resta la sola cella dell'unità: non visibile sul banco (`M3` mostra `Sneak` dichiarato su un disco di raggio 2 scelto dal banco, non su un tetto calcolato).
8. Due slot alternati per i tratti in più, così fra due tratti consecutivi c'è un bordo; con quattro o più tratti il bordo fra il terzo e il quarto sta sulla cella esterna: tavole `M1` e `M2` per il secondo e il terzo tratto, fra i quali il bordo sta sulla cella interna; il quarto tratto non c'è, e il bordo fra il terzo e il quarto non è visibile sul banco.
9. L'etichetta sta dentro il riquadro dello sguardo, in testa: non visibile sul banco.
10. Le righe dell'etichetta vanno a capo come quelle dello sguardo: non visibile sul banco.
11. Il tratteggio dei tratti in più accanto alla riga continua della corsa: lungo un lato i due anelli esterni alternano 6 pixel di (20, 100, 255) e 6 di (24, 75, 189) nell'aspetto neutro, (109, 185, 240) e circa (45, 147, 226) nell'aspetto di gioco, con luma (Rec. 709 sui valori sRGB) di circa 94 contro 72 nel neutro e 173 contro 131 nell'aspetto di gioco; in un ritaglio a risoluzione piena il tratteggio si vede, debole nel neutro e chiaro nell'aspetto di gioco, e l'anello della corsa è continuo; guardando la tavola intera ridotta non si distingue, ed è così che due osservatori della sessione del 2026-11-29 l'hanno letto all'inizio; se si legge in partita lo giudica l'autore. Tavole `M1` e `M2`, e `M1` in aspetto di gioco.

## La domanda del disegno

«le tre fasce si leggono come tre cose diverse? sai cosa ti costa la corsa prima di cliccare?»

## Che cosa resta da guardare in partita

Ciò che le tavole non possono mostrare, e che la voce non ha ancora visto:

- **L'etichetta a schermo**: i suoi colori sul nero del riquadro; il riquadro che passa dalla cella alla testa dell'unità quando arriva lo sguardo; due riquadri quando lo sguardo è ancora su un'altra cella; i nomi accentati del glossario sul Canvas.
- **Le fasce con la camera del gioco, le unità vere e le luci vere**: qui camera fissa, cilindri e due luci di prova.
- **Il costo per fotogramma**: non misurato.
- **Il pacchetto**: `NOT RUN`.

## Privacy

Leggendo il codice, e con un test (`RefactorTactics.MoveClickLabel.AHiddenEnemyChangesNothing`), un nemico che la squadra non ha osservato non cambia né la fascia, né il costo, né l'etichetta; e nemmeno un nemico osservato cambia il ventaglio: le celle occupate restano nel ventaglio ([D-446](../../../decisions/RT_PDR_00_Decision_Log.md)). Il ramo non aggiunge nessun canale nuovo. Un canale che esisteva già diventa più leggibile: il terreno esplorato ma non in vista tiene il suo costo vero, e ora si vede a ogni confine fra due fasce invece che al solo confine fra pagato e non pagato.

## Limiti non corretti qui

- **Il perimetro accanto a un pannello di bordo** (muro o copertura): la riga luminosa corre sul lato su cui il pannello è centrato, e dietro un pannello alto rivolto alla camera quasi sparisce. È il limite della prima fetta, misurato nelle tavole `L1` e `L2` di [`../4192/`](../4192/tavole-del-banco-di-resa-2026-11-29.md), e vale per ogni fascia; ha una issue sua, [#4200](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4200).
