# RefactorTactics — Architettura del codice

Mappa del modulo C++ `Source/RefactorTactics/` allo stato attuale. Per le decisioni vincolanti vedi
[piano canonico](../../product/piano-canonico-mvp.md); per lo stato per checkpoint vedi [roadmap](../../roadmap/roadmap-checkpoint.md).

> `CURRENT` · **Owner** della mappa del codice · **Riallineata al codice il 2026-08-08**.
>
> Il substrato **quadrato è stato rimosso al CP 7.2**: non esistono più `Grid/`, `Bot/RTBotLibrary`,
> `Turn/RTMovementResolver` né `FRTGridCoord`. La posizione autorevole è `FRTCellId` (assiale) e la mappa è un
> asset (`URTHexMapAsset`). Il punto di ritorno storico è il tag `pre-hex-only`.
>
> *(La versione precedente diceva che anche `Terrain/` era sparito: **esiste**, ricostruito per E8. Ed elencava
> «329 test in 49 file», un numero di due settimane prima — vedi la riga `Tests/`.)*

## Principi applicati

1. **Logica pura separata dagli Actor.** Le regole (griglia, path finding, movimento, danno, terreno, bot)
   vivono in `UBlueprintFunctionLibrary` con funzioni statiche pure → **testabili senza mondo/Actor**. Gli Actor
   (`ARTUnit`, `ARTTurnManager`, …) orchestrano ma non contengono la matematica.
2. **Cella logica vs rendering.** La posizione autorevole è `FRTCellId` (assiale q/r + Layer); il `FVector`
   serve solo a `ARTHexMapActor`/`ARTUnit` per posizionare le mesh.
3. **Resolver "raccogli poi applica".** Movimento e attacchi calcolano l'esito su uno **snapshot** dello stato
   iniziale e lo applicano insieme → l'**ordine dell'input non cambia il risultato** (coperto da test). L'ordine
   deterministico degli effetti simultanei è normato in [piano §5.1](../../product/piano-canonico-mvp.md) (APNAP, `FR-RESOLVE-*`).
4. **Autorità nel `ARTTurnManager`.** Il controller propone piani (preview); il turn manager valida
   (range, path a costo, bersaglio nemico/vivo, LOS) e risolve. Predisposto al futuro server-authority.
5. **Presentazione isolata.** Camera, HUD, colore team, viz del percorso sono presentazione: non decidono l'esito.

## Mappa per cartella

### La regola delle cartelle

**Al massimo 15 file C++ per cartella** (`.h`, `.cpp`, `.inl`), su tutto `Source/`: è la decisione dell'autore del
2026-11-11 ([#4061](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4061)). Una cartella che la supera si
divide per **responsabilità**, non in ordine alfabetico: `Turn/` tiene alla radice il solo orchestratore, e il resto
sta in `Actions/`, `Resolution/`, `Reaction/`, `Log/`, `Pacing/`, `Playback/` e `Format/`.

- Un `.h` e il suo `.cpp` stanno **sempre insieme**. Nel modulo Editor, `Public/` e `Private/` si dividono con le
  **stesse** sottocartelle: una feature, due metà.
- **`Tests/` rispecchia il codice.** Un test sta nella cartella del codice che verifica (`Tests/Turn/Playback/`
  per `Turn/Playback/`). Se la cartella speculare supera il tetto, si divide per tema (`Tests/UI/HUD/Intent/`).
  Le fixture usate da più aree stanno in `Tests/Shared/`, e i gate sui test stessi in `Tests/Meta/`.
- Le cartelle di **soli dati** (`Tests/Golden/`, `Tests/Fixtures/`) non contano: non sono codice.
- Gli include si scrivono **dalla radice del modulo** (`"Turn/Resolution/RTHexSimLibrary.h"`), mai relativi alla
  cartella del file. Così un file si sposta senza rompere chi lo include.
- 🔴 **La regola ha un gate**: `python tools/architettura/mappa-cartelle.py --verifica` esce 1 se una cartella
  supera il tetto. La mappa della riorganizzazione è `tools/architettura/mappa-cartelle-4061.json`, e
  `sposta-cartelle.py <mappa> --solo-riferimenti` porta un branch nato prima ai percorsi nuovi.

### Le cartelle

| Cartella / file | Tipo | Responsabilità |
|---|---|---|
| `RefactorTactics.{h,cpp}` | Modulo | Primary game module + categoria log `LogRT` |
| `Core/RTTypes.h` | `USTRUCT` | `FRTTraversalEdge` (arco di traversata esplicito fra due celle) |
| `Core/RTGameplayTags.h` | Tag nativi | `Status.Root` · `Status.Slow` · `Status.Reveal` |
| `Map/RTCellId.h`, `RTHexCellData.h` | `USTRUCT`/enum | `FRTCellId` (assiale q/r + Layer), `ERTHexDirection`, `FRTHexCellData` (superficie/costo/blocchi), `FRTHexEdge` (transizioni) |
| `Map/RTHexLibrary` | Function Library (pure) | Matematica esagonale pointy-top: vicini, `HexDistance`, `HexArea`, `AxialToWorld`/`WorldToAxial`/`WorldToLayer`, `StableLess`, **`HexLine`** (lerp intero + arrotondamento cubico) e **`HexCone`** (ventaglio 120° = due settori a 60°) |
| `Map/Vision/RTHexVisionLibrary` | Function Library (pure) | `HasLineOfSight` sulla mappa esagonale: linea planare sul layer del tiratore, estremi mai bloccanti, celle assenti non bloccanti ([spec](../systems/h6-4-hex-vision-spec.md)) |
| `Map/RTHexMapAsset`, `RTHexMapActor` | `UPrimaryDataAsset` / `AActor` | Asset autorevole della mappa (celle in ordine stabile, transizioni, `ComputeHash`, `Revision`, `ValidateMap`, primitive di stroke, `FloodRegion`) e rendering ISM. Le istanze sono una **vista derivata**: `OnConstruction` (apertura livello, spostamento, spawn) e `PostEditChangeProperty` la ricostruiscono dall'asset — non va tenuta allineata a mano. **Undo/redo**: l'actor non fa parte della transazione (a cambiare è l'asset), quindi `URTHexMapAsset::PostEditUndo` **invalida la cache** `Id→indice` e notifica via `OnMapChanged`, a cui l'actor si iscrive |
| `Pathfinding/RTHexPathLibrary` | Function Library (pure) | Grafo tattico: `GraphNeighbors` (vicini + archi espliciti), A* deterministico `FindPath` / `FindPathAvoiding` (ostacoli dinamici) |
| `Selection/RTSelectable.h` | `UINTERFACE` | `IRTSelectable` (`OnSelected`/`OnDeselected`) |
| `Camera/RTCameraPawn` | `APawn` | Camera tattica: SpringArm inclinato, pan, zoom |
| `Camera/RTCameraGestures` | Classe C++ senza riflessione | **I gesti della camera** ([#4065](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4065)): lo stato dei tasti tenuti (`Ctrl`, tasto centrale, `Ctrl`+sinistro, `Ctrl`+destro) e l'aritmetica che trasforma un movimento in orbita, dolly, precision pan o peek; il pan da tastiera, il rientro del peek, l'edge pan, lo zoom della rotella. Il controller la possiede e inoltra: legge dal mondo cio' che solo lui sa (cella sotto il cursore, cursore nella scena, schermata bloccante, viewport). La taratura resta `UPROPERTY` del controller |
| `Player/RTPlayerController` | `APlayerController` | Enhanced Input **in C++** (`BindInputActions`: la tabella azione → evento → handler, provata da `PlayerInput.EveryActionIsBoundOnItsEvents`); selezione; pianificazione abilità + bersaglio + movimento (cella singola o **path a waypoint**); lock-in. Da [#4065](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4065) possiede e inoltra i carichi qui sotto, e implementa le loro interfacce `F…Host` |
| `Player/Input/RTInputKeys` | Namespace puro | Le tabelle dei tasti (kit, generiche, `Sneak`, `Invio`, `BackSpace`, `Tab`, `N`) e le etichette dei badge: una sede, letta dalla mappatura, dai binding e dall'HUD |
| `Player/Planning/RTFacingDeclaration` · `RTFacingHost` | Classe C++ + interfaccia | **La dichiarazione del verso finale** ([D-367](../../decisions/RT_PDR_00_Decision_Log.md), [D-463](../../decisions/RT_PDR_00_Decision_Log.md)): lo stato del selettore e le regole del gesto. Parla col controller solo attraverso `FRTFacingHost` |
| `Player/Planning/RTPlanningSnapshot` | Namespace puro | La fotografia su cui si pianifica: lo snapshot per osservatore chiesto al TurnManager, col tetto di [D-425](../../decisions/RT_PDR_00_Decision_Log.md) |
| `Player/Overlay/RTPlanningOverlayArbiter` · `RTPlanningOverlayHost` | Classe C++ + interfaccia | **L'arbitro delle aree di pianificazione** ([#3511](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3511), [#3750](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3750)): ingressi, confronto, sorgente (piano, fuoco, skill in hover), contatori. Legge il controller solo attraverso `FRTPlanningOverlayHost` |
| `Player/Overlay/RTPlanningPreview` | Namespace | Lo scrittore dell'anteprima sulla mappa, e le domande sulla mira che servono anche all'armo (`MostraLaPortata`, `OrigineDiMira`) |
| `Player/RTPlayerState` | `APlayerState` | L'identita' di squadra del giocatore, e la sua unica porta di lettura ([D-285](../../decisions/RT_PDR_00_Decision_Log.md)). `TeamId` **non e' una `UPROPERTY` editabile**: e' stato di runtime scritto da `AssignTeam(int32)`. `TeamIdOf(const APlayerController*)`, statica e pura, **assorbe** l'ex `ARTHUD::ViewerTeamIdOf` e resta l'unico lettore del progetto; ripiega su `0` per tre cause distinte — controller nullo, nessun `PlayerState`, `PlayerState` di classe sbagliata (il caso che produce `InitializeActorsForPlay` nei mondi di prova) |
| `Unit/RTUnit` | `AActor` + `IRTSelectable` | Team, cella (`FRTCellId`), HP/scudo, energia/ultimate; lista abilità `TArray<URTActionData*>`; piani (`PlannedCell`/`PlannedPath`/`PlannedWaypoints`/`PlannedAttackTarget`/`PlannedAbilityIndex`/`PlannedDashAbility`/`PlannedReactionAbility`), scritti **solo dai mutatori del piano** di `ARTUnit`: una porta per operazione (`DeclarePlannedMainAction`, `DisarmPlannedMainAction`, `SetPlannedMove`, `RebasePlannedMove`, `FreezePlannedAim`, ...), senza regole di gioco dentro. Una scrittura a mano fa fallire `Meta.PlanFieldsAreWrittenOnlyThroughTheUnit` ([#4068](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4068)), anche nei test ([#4076](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4076)): lì, dove nessun mutatore produce lo stato voluto, si passa da `FRTUnitPlanTestAccess` (`Tests/Shared/RTUnitPlanTestAccess.h`), che il codice di gioco non può usare; status (tag→turni); kiting; colore team (`M_Unit`); eliminazione. Il roster viene **interamente** dal catalogo eroi (`ConfigureFromHeroData`). ⚠️ Questa cella dichiarava che `ERTArchetype{Ranger,Guardian}` *«sopravvive come configurazione di test (`ConfigureAsArchetype`)»*: enum e funzione sono stati **rimossi** — `git grep ERTArchetype -- Source/` non risponde nulla |
| `Unit/RTAnimCatalogTypes.h`, `RTAnimCatalogLibrary` | `USTRUCT` + Function Library (pure, tranne `ValidateGestureClips` che apre gli asset) | **Owner del formato del catalogo animazioni** (#2445). `FRTAnimCatalog` (`formatVersion`, `nextId`, voci) letto da `Data/Anim/AnimCatalog.json` — **authoring source text-based versionato, fuori da ogni `.uasset`**. Ogni voce separa `Derived` (rigenerabile dall'asset) da `Authored` (giudizio umano: `Status`, `Label`, note), e la separazione e' **strutturale**, non una convenzione sui nomi. `AV_ID` (`AV_0001`) e' coniato **solo** da `AllocateIds` a partire dall'high-water mark persistito `nextId`, **mai** da `max(esistenti)+1`: e' cio' che impedisce a un ID rimosso di tornare su un'altra clip. Validator in due meta': `ValidateCatalog` **strutturale** (gira ovunque, vuoto = valido, **catalogo vuoto = NON valido**) e `ValidateReferents` **condizionale** — richiede i pack Paragon gitignorati (`.gitignore:105`) e con `bOutRan = false` obbliga chi chiama a scrivere `NOT RUN`, mai `PASS`. ⛔ Non entra in nessun percorso di decisione: TurnLog, ordinamento e `StateHash` non lo vedono. `Data/` **non** e' in `DirectoriesToAlwaysStageAsUFS`: non entra nel pacchetto. Da #3563: `formatVersion` 2 e `FRTAnimBinding::ActionId` (vuoto = binding di ruolo); `ValidateCatalog` difende una sola attiva **per pool** — `(eroe, ruolo)` o `(eroe, ruolo, azione)` — e rifiuta un `actionId` ignoto o su un ruolo diverso da `Cast`/`Attack`. ➕ #3596: un terzo validatore, `ValidateGestureClips`, **apre** la clip di ogni binding attivo su un gesto (`Cast`, `Attack`) e rifiuta un'additiva con lo stesso predicato del runtime (`RTClipIsAdditive`, #3590); una clip che non si carica è contata come non verificata, mai come valida. Il commandlet `RTBuildAnimBindings` non genera la classe autorata se uno dei due rifiuta (`ValidateForGeneration`). |
| `RTAnimBrowserModel`, `SRTAnimBrowserPanel`, `SRTAnimPreviewViewport` (Editor) | modello puro + Slate | **Il browser delle animazioni** (#2443). Il MODELLO vive separato dal widget perche' resti qualcosa da misurare: Slate su un editor vivo non lo vede nessun automation test. ⛔ `ApplyUserStatus` e' l'**unico punto del progetto che scrive `Status`** — non e' una promessa, e' la struttura: nessun percorso automatico (scan, bind, filtro, caricamento) la attraversa. `BindToRole` rifiuta cio' che non e' `Promoted` e la variante entra **sempre inattiva**; `MakeActive` e' atomico; `Unbind` dell'attiva lascia il ruolo **senza attiva** e non elegge una sostituta. ⚠️ L'anteprima ha una `FPreviewScene` propria: `RTScenarioPreviewActor` mostra scenari esagonali e **zero** riferimenti a skeletal — misurato, non dedotto. La mesh viene dallo **Skeleton della clip**, e se manca la scena resta vuota **dichiarando perche'** |
| `Content/Build/RTBuildAnimBindingsCommandlet` (Editor) | Commandlet | **Genera `/Game/RT/Anim/ABP_RTUnitAuthored`** dai binding del catalogo (#2443). E' il ponte fra il testo e il runtime: il pannello scrive un file diffabile, il gioco legge il C++. `D-229` — la sorgente e' il codice, l'asset e' il suo output, come `RTBuildGrayboxMeshes` e `RTBuildIconCatalog`. ⚠️ Cio' che lo rende utile e non cerimoniale: `ClipsPerHero` e' `EditDefaultsOnly` e `ApplyUnitAnimClass` dichiara che *«una Anim Class gia' scelta in Blueprint VINCE»*, quindi l'asset scavalca il default **senza ricompilare**. ⛔ Si rifiuta di generare da un catalogo non valido: due attive sullo stesso `(eroe, ruolo)` sono rappresentabili nel testo e non a runtime, e generare comunque farebbe dipendere la clip che suona dall'**ordine delle righe di un file**. Uso: `UnrealEditor-Cmd <progetto> -run=RTBuildAnimBindings [-DryRun]` — si avvia ed esce da solo. Da #3563 non sostituisce piu' `ClipsPerHero`: `MergeClipsPerHero` **fonde per pool** il catalogo sopra il default C++ della classe base `URTUnitAnimInstance`, quindi eroi e pool che il catalogo non nomina tengono il default, e un binding con `actionId` va in `PerAction` |
| `Map/Actor/RTLayerPresentation` (la tinta dei volumi) | Namespace puro + leve | **La tinta che dice il piano di un volume** ([D-508](../../decisions/RT_PDR_00_Decision_Log.md), #3706): `VolumeTint(piano, piano attivo, mappa a più piani)` dà colore (`BorderColorFor`) e forza, zero su una mappa a un piano; i sette dati per istanza dei volumi (`VolumeNumCustomDataFloats`: tinta, trattamento, forza), il colore proprio tarato (`VolumeOwnColor`) e la leva `rt.Map.Layers.VolumeTint`. Li scrive `ARTHexMapActor::ApplyLayerPresentation` sulle famiglie di `GetVolumeFamilies` (`EdgeFeatures`, `Blockers`, `StructuralBodies`, `SurfaceVolumes`; `Relief` no), dopo che `ApplyVolumeMaterial` ha dato loro `M_HexVolume` |
| `Content/Materials/RTHexVolumeMaterial`, `RTBuildHexVolumeMaterialCommandlet`, `Content/Materials/RTMaterialRecipe.h` (Editor) | Ricetta + Commandlet | **Genera `/Game/RT/Core/Grid/M_HexVolume`** (#3706, D-229): superficie illuminata, `Masked`, usabile sulle mesh istanziate; un nodo Custom compone desaturazione, tinta e luce, e dà anche il riflesso. `HexVolume.MaterialMatchesTheRecipe` confronta l'asset con la ricetta. `RTMaterialRecipe::ClearGraph` svuota un grafo prima di ricostruirlo: `DeleteAllMaterialExpressions` del motore ne lascia indietro la metà. ➕ [#3725](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3725): da tre espressioni in su; su due le toglie entrambe. Ora la usa anche la ricetta del master graybox (`RTGraybox::BuildMasterGraph`), e nessuna ricetta chiama più la funzione del motore |
| `Content/Materials/RTHexAreaBorderMaterial`, `RTBuildHexAreaBorderMaterialCommandlet` (Editor) | Ricetta + Commandlet | **Genera `/Game/RT/Core/Grid/M_HexAreaBorder` e `M_HexAreaBorderFront`** ([#4192](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4192), D-229): una ricetta con un parametro, `Unlit` e traslucidi, usabili sulle mesh istanziate; il secondo è senza test di profondità. Un nodo Custom accende i lati del piano esagonale dalle maschere per istanza di `RTAreaBorder` (lati luminosi, tratteggiati, sottili), con le normali dei sei lati calcolate da `URTHexLibrary` e scritte come costanti. `HexAreaBorder.MaterialMatchesTheRecipe` confronta i due asset con la ricetta, `HexAreaBorder.EdgeNormalsFollowTheLibrary` le normali con la libreria |
| `Camera/RTCameraExposure` | Namespace puro + leve | **L'esposizione fissa della camera di gioco** ([D-501](../../decisions/RT_PDR_00_Decision_Log.md), #3723): `FRTCameraExposureTuning` (fissa, o l'adattamento del motore; la compensazione in stop) e `RTCameraExposure::Apply`, che scrive nelle impostazioni di post-process il metodo `AEM_Manual` senza la camera fisica e la compensazione, e nient'altro. `ARTCameraPawn` la applica alla nascita; `SyncExposure` la riallinea alle leve `rt.Camera.FixedExposure*`, che `ARTHUD` rilegge a ogni giro. Test: `CameraExposure.*` |
| `Unit/RTUnitLayerOutline` | Namespace puro + leve | **Il contorno che dice il piano di un'unità** ([D-508](../../decisions/RT_PDR_00_Decision_Log.md), #3705): lo stencil del custom depth per relazione (`StencilForLayer`, da `RTLayerPresentation::Relation`), quale passa attraverso la geometria (`ShowsThroughGeometry`: solo «sotto»), il colore (`BorderColorFor`), i nomi dei parametri di `M_UnitLayerOutline` e le leve `rt.Unit.LayerOutline*`. Lo stencil lo decide `ARTHUD::UnitOutlineStencilForUnit` dalla vista di chi guarda; lo applica `ARTUnit::RefreshComponentVisibility` ai soli corpi mostrati; il post-process lo porta `ARTCameraPawn::SyncUnitLayerOutline` |
| `Content/Materials/RTUnitOutlineMaterial`, `RTBuildUnitOutlineMaterialCommandlet` (Editor) | Ricetta + Commandlet | **Genera `/Game/RT/Characters/Shared/Materials/M_UnitLayerOutline`** (#3705, D-229): un post-process con un nodo Custom il cui codice è scritto dagli stencil del runtime. `UnitOutline.MaterialMatchesTheRecipe` confronta l'asset con la ricetta |
| `Ability/RTActionData`, `RTActionDef.h` | `UPrimaryDataAsset` + `USTRUCT` | `URTActionData` e `FRTActionDef`: `ActionId`, `ResolutionPhase`, `Priority` intera, `RangeCells`, `CostMP`, `CooldownTurns`, `Fallback`, `Slot`, `MovementStyle`, `Effects`, `ReactionTrigger`, `bFriendlyFire` ([catalogo](../../balance/RT_ActionCatalog_v0.1.md)) |
| `Ability/RTHeroData`, `RTHeroCatalogLibrary` | `UPrimaryDataAsset` + Function Library | `URTHeroData` (statistiche, kit, varianti) e il catalogo dei 4 eroi ([catalogo](../../balance/RT_HeroCatalog_v0.1.md)) |
| `Ability/RTEquipmentData`, `RTCatalogLibrary` | `UPrimaryDataAsset` + Function Library | Equipaggiamento e **validator** dei cataloghi (ID unici, niente float nei campi interi, mappatura di fase totale) |
| `Turn/Resolution/RTTurnRules` | Function Library (pure) | `ERTMatchPhase` + `NextPhase`; `ERTMatchOutcome` + `EvaluateOutcome`; **fine partita a tre vie** (CP 10.3): `FRTMatchState`/`FRTMatchResult` + `EvaluateMatchEnd` (eliminazione → obiettivo → `RoundLimit`, parità = pareggio dichiarato) e i testi `DescribeOutcome`/`DescribeEndReason`, unica fonte per log e HUD |
| `Turn/Format/RTMatchFormatData` | `UPrimaryDataAsset` + `USTRUCT` | `URTMatchFormatData` (formato di partita: `FormatId`, `FormatVersion`, `RoundLimit`, `ExpectedRounds`, `ScoreToWin`) e `FRTMatchRules`, le regole **risolte** che il `TurnManager` legge — una sola verità per valore ([issue #185](../../gameplay/spec-durata-partita-e-scala-mappe.md)) |
| `Turn/Format/RTMatchFormatLibrary` | Function Library (pure) | `ValidateFormat`/`ValidateRules` (elenco errori, forma di `ValidateMap`), `ResolveRules` **fail-closed** (mai un ripiego: quello è politica di `ARTGameMode`), `MakeFallbackRules` + `FallbackFormatId` |
| `Turn/Resolution/RTHexSim.h` | `USTRUCT`/struct | `FRTHexSimUnit` (UnitId/cella/vivo/`MoveBudget`), `FRTHexReachableCell`, `FRTHexMoveResult`; `FRTHexSnapshot` (struct puro: mappa referenziata + hash/revisione, occupazione copiata; vive solo dentro una fase) |
| `Turn/Resolution/RTHexSimLibrary` | Function Library (pure) | Simulazione su griglia esagonale — **l'unica**, non più uno strato parallelo ([spec `AS-BUILT`](../systems/h6-hex-sim-spec.md)): `MakeSnapshot`/`ValidateSnapshot`/`IsSnapshotStale`, `IsCellFree`, `ReachableCells` (Dijkstra entro `MoveBudget`), `FindPathForUnit` (A* che evita le unità), `ResolveHexPaths` (microstep simultanei), `ToLogCoord`/`BuildMoveLog` (voci di TurnLog dagli esiti → replay) |
| `Turn/Log/RTTurnLogLibrary` | Function Library (pure) | Ordine totale/hash permutazione-invariante del TurnLog; serializzazione binaria versionata con **topologia** (`ERTLogTopology`) nei flags dell'header e **identità del formato** (`FormatId`, versione 4) subito dopo, checksum FNV e I/O su file, tutto fail-closed; `CompareSerializedTraces` confronta il **contesto prima del contenuto** (`ERTTraceComparison`: *formato diverso* non è *divergenza*). Il `FormatId` **non entra nell'hash**: nessun hash golden viene invalidato |
| `Turn/RTTurnManager` | `AActor` | Orchestratore: fasi, timer 30s, `PlanBots`, `ResolvePrep` (scudo/self-buff), `ResolveCombat` (Blast), `ResolveMovement` (Move + hazard fine turno), combat log, `LastMoveRoutes` (viz post-lock), esito. Il playback della risoluzione non vive più qui: lo delega a `Turn/Playback/` (#4057), e ne tiene l'API pubblica come facciata |
| `Combat/RTCombatLibrary` | Function Library (pure) | `ApplyDamage` (scudo poi HP), `GainEnergy`, `IsUltimateReady`, `EffectiveMoveRange` (Root/Slow), `IsAbilityUsable`, `IsIntentVisibleTo` (**invariante #6**), `EffectiveAttackPower(Base, OccupantDamageBonus)` — bonus **generico** di cella, **non** «altura»: ogni call site runtime passa `0` ([D-024](../../decisions/RT_PDR_00_Decision_Log.md)) |
| `Combat/RTHexCombatLibrary`, `RTOffensiveActionLibrary` | Function Library (pure) | Risoluzione del combattimento su hex: forme di targeting, LOS, niente fuoco amico; azioni offensive del catalogo |
| `Map/Cover/RTHexCoverLibrary` | Function Library (pure) | Copertura **di bordo** (E9): `EdgeDirection`, `CoverBetween`, `BlocksTraversal` (consultata **sia** dal path **sia** dalla LOS: una sola risposta a «questo bordo è chiuso»), `ApplyStructureDamage` → `CoverDamaged`/`CoverDestroyed` |
| `Terrain/RTTerrainData.h`, `RTTerrainLibrary` | `USTRUCT` + Function Library (pure) | Superfici, stati temporanei, propagazione elettrica, fuoco/acqua (E8) |
| `Turn/Reaction/RTReactionLibrary` | Function Library (pure) | Reazioni componibili e `Intercept` (E5). È il caso `AllowedResponses ≤ 1` del modello unificato di [ADR-0004](../../decisions/adr-0004-finestre-di-reazione.md), non un meccanismo separato |
| `Turn/Actions/RTActionQueueLibrary`, `RTActionEffectLibrary`, `RTActionFallbackLibrary` | Function Library (pure) | Motore azioni (E4): ordine per priorità intera, effetti, fallback |
| `Turn/Resolution/RTMovementActionLibrary` | Function Library (pure) | Profili di movimento: `IsLinear`, stili `Budget`/`LinearDash`/`LinearCharge`/`LinearLeap` |
| `Turn/Format/RTMatchSetupLibrary` | Function Library (pure) | Allestimento della partita |
| `Turn/Pacing/RTPacingLibrary`, `RTPacing.h` | Function Library (pure) | Pacing del turno misurato; console `rt.Debug.Pacing` |
| `Turn/Playback/RTPlaybackLibrary` | Function Library (pure) | Presentazione della risoluzione: **riproduce**, non decide (invariante #1) |
| `Turn/Playback/RTPlaybackDirector`, `RTPlaybackHost.h`, `RTPlaybackSignals.h` | Classe C++ senza riflessione + interfaccia | **Il playback di presentazione** (#4057, E50): stato, orologio, cursori, controlli (pausa, passo, stop) e uscite verso gli Actor, fuori dall'orchestratore. Parla con `ARTTurnManager` solo attraverso `FRTPlaybackHost` (mondo, unità, log, tick, `IsResolving`, chiusura del turno); le manopole e i sei delegate restano `UPROPERTY` del TurnManager, che ne espone l'API come facciata. ⛔ Non scrive stato canonico: legge la timeline e chiede `ConcludeTurn` |
| `Turn/Actions/RTIntentPrivacyLibrary` | Function Library (pure) | `FilterForTeam` → `FRTIntentView` (**invariante #6**). Con [D-021](../../decisions/RT_PDR_00_Decision_Log.md) la privacy comprende anche il **tempo**: è qui che andrà il confine per le finestre di E14 |
| `ScenarioHarness/` | Function Library + `USTRUCT` | **Scenario Test Harness**: `URTScenarioLoader` (JSON versionato da `Scenarios/`), `URTScenarioRunner` (esegue nel **percorso di gioco reale**), `URTTestReportWriter` (`result.json`), `FRTTestScenario`/`FRTTestResult`, console `rt.Test.*` in `RTTestConsole.cpp`. **Nessun Actor di test** ([spec](../tooling/test-automatico-unreal.md)) |
| `Combat/RTCombatResolver` | Function Library | `FRTUnitCombatState`, `FRTAttack`; `ResolveAttacks` (raccogli-poi-applica, focus-fire) |
| `Bot/RTHexBotLibrary` | Function Library (pure) | Bot su griglia **esagonale** ([spec](../systems/h6-5-hex-bot-spec.md)): stessa politica del quadrato (`ScorePlan`/`ChooseBestPlan`) con distanza esagonale e LOS d'asset; `BuildCandidates` deriva le mosse da `ReachableCells` (budget/blocchi/occupanti/archi già applicati), `PlanUnit` sceglie |
| `UI/HUD/RTHUD` | `AHUD` | Barre HP/scudo, energia, barra abilità, timer/fase, combat log, anteprima piani (ciano/reveal), viz percorso (waypoint + traccia risolta post-lock) |
| `Map/Actor/RTHexOverlayConsole.cpp` | Console command | `rt.Debug.DrawCells`: overlay di leggibilità della mappa (superficie, blocca-movimento in rosso, blocca-vista in giallo). Strumento di sviluppo, sola lettura — in partita le celle sono cilindri identici e una mappa che non comunica le proprie regole rende il playtest cieco |
| Anteprima di pianificazione | in `ARTHexMapActor` | `SetPreviewPath` (percorso, ciano) · `SetPreviewMovementFan` (dove posso arrivare: dal 2026-11-29, [#4199](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4199), il ventaglio diviso in fasce per costo, `FRTMovementFan`; `SetPreviewReachableCells` ne è la forma a due fasce, raggiungibili e non pagate; prima la parte pagata era un'area sola, verde tenue) · `SetPreviewHitCells` (zona colpita, **rosso**; alleati nell'area in **arancione**). Le celle arrivano **già calcolate** da `ReachableCells`/`HexHitCells`: l'anteprima non ricalcola nulla, altrimenti potrebbe divergere dall'esito (invariante #1). Alimentata da `RTPlanningPreview::Refresh`, che si raggiunge dall'arbitro (`FRTPlanningOverlayArbiter`, chiamato da `ARTPlayerController::UpdatePlanningOverlay`): a ogni tick confronta gli ingressi (`FRTPlanningOverlayInputs`) e calcola solo se uno è cambiato ([#3511](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3511)). Si spegne da un punto solo, `ARTHexMapActor::ClearPlanningPreview`, ogni volta che le aree non si mostrano (commit, risoluzione, playback, `Modal`, KO dell'unità, fine partita) |
| `RTGameMode` | `AGameModeBase` | **Composition root**, non allestitore: imposta pawn/controller/HUD/**`PlayerStateClass`**, decide *scenario vs partita*, risolve le tre precedenze (`ResolveMapSource`/`ResolveAutobattle`/`ResolveMatchPlanningSeconds`), chiama il bootstrapper, collega frontend e presentation, avvia il replay, **assegna i posti** (`AssignSeats()`, idempotente, derivati dal formato — `SeatsPerTeam = UnitsPerTeam / UnitsPerPlayer` — chiamata sia da `OnPostLogin` sia da `SetupHexMatch` perche' il loro ordine non e' garantito, [D-285](../../decisions/RT_PDR_00_Decision_Log.md)). Il *come* nasce una partita sta in `Match/` |
| `Match/RTMatchBootstrapper` | classe C++ pura (statica) | **COME nasce una partita**: sorgente mappa, formato e validazione contro la mappa, regole e ritmo al `TurnManager`, celle di partenza, formazioni, roster, spawn ed equipaggiamento. Riceve valori gia' risolti (`FRTMatchBootstrapConfig`) — **non legge console variable ne' riga di comando**, ed e' cio' che rende l'allestimento verificabile senza sporcare lo stato globale del processo |
| `Frontend/RTMatchFrontendBridge` | struct di funzioni statiche | La **politica** del confine col frontend dal lato partita: consuma la richiesta invece di leggerla, dichiara l'annuncio senza richiesta pendente, porta il verdetto al Result senza ricalcolarlo. Il *cablaggio* — delegate dinamici e `OpenLevelByName`, che e' il seam dei test — resta in `RTGameMode` |
| `Perception/Veil/RTKnowledgeVeilPresenter` | `UObject` | Stende il velo sulla board per la squadra del **proprio client**: il viewer e' `ARTPlayerState::TeamIdOf(Cast<APlayerController>(GetOuter()))`, non piu' un letterale sul controller. Presentation-only — non decide visibilita', non calcola conoscenza, non tocca stato autorevole. ⚠️ Legge ancora una conoscenza canonica **locale**: il canale sanificato per squadra e' [debito di rete dichiarato](../../decisions/RT_PDR_00_Decision_Log.md) |
| `ScenarioHarness/RTScenarioCoordinator` | classe C++ pura | Ciclo di vita a runtime di uno scenario: caricamento, sessione, avanzamento un passo per frame, referto. Il GameMode decide **se** si gioca uno scenario; questo sa **come** si esegue |
| `Tests/` | Automation | Resolver, fasi, combat, bot, terreno, hex (mappa/path/layer/**sim**), TurnLog (hash/serializzazione/topologia), visione, coperture, catalogo, azioni, reazioni, eroi, match, scenari. **Il numero si misura, non si cita** — ultima misura **419 unici in 64 file** al commit `3335e36` (2026-08-08); ripartizione per area in [`../../README.md`](../../README.md). Comando: `grep -rhoE '"RefactorTactics\.[A-Za-z0-9_.]+"' --include='*.cpp' Source/RefactorTactics/Tests \| sort -u \| wc -l`. Attenzione: nella *unity build* i file di test condividono la translation unit → gli helper nei namespace anonimi devono avere **nomi distinti fra file** |

## La pipeline, dall'alto

```text
Input giocatore  ·  Bot  ·  Scenario Harness
                    ↓            (tre sorgenti di intento, UN solo percorso)
            Planned Intent
                    ↓
              Turn Manager                    ← unico punto di autorità (invariante #5)
                    ↓
           Segment Snapshot                   ← mappa + hash + revisione + occupazione
                    ↓
        Action Queue → Resolver               ← raccogli poi applica, ordine per priorità intera
                    ↓
         Decision Boundary?  ──sì──┐          ← E14: finestra di reazione, fra i segmenti
                    │ no           │
                    │         risposta autorizzata
                    │              │
                    │←─────────────┘          ← nuovo segmento, nuovo snapshot
                    ↓
                 TurnLog                      ← hash permutazione-invariante, serializzazione versionata
                    ↓
              Presentazione                   ← riproduce, non decide
```

Il punto che questa forma rende visibile: **lo Scenario Harness entra dalla stessa porta del giocatore**. Non
esiste un percorso di test che salta il resolver — se esistesse, i test misurerebbero un gioco diverso da
quello che si gioca.

Attraversano la pipeline, senza essere fasi: la **mappa** (`URTHexMapAsset`), il **path**
(`URTHexPathLibrary`), la **LOS** (`URTHexVisionLibrary`), le **coperture** (`URTHexCoverLibrary`),
l'**ambiente** (`URTTerrainLibrary`) e le **reazioni** (`URTReactionLibrary`).

## Flusso di un turno

```
Inizio pianificazione (ARTTurnManager::StartPlanningTimer, 30s)
  → PlanBots(): ogni unità bot sceglie bersaglio/abilità o si avvicina (path/cost/hazard-aware, kiting)
  → il giocatore pianifica (click): abilità (1/2/3) + bersaglio + movimento (cella singola o path a waypoint)
      · preview con validazione (range, path a costo, LOS)
  → timer 30s

Lock-in (Spazio) oppure timeout → LockInAndResolve()
  → RunPhaseLoop(): NextPhase attraversa le fasi, e ESCE se una di esse si sospende ([D-356])
      · Prep  → ResolvePrep():    abilità di supporto (bSelfTarget) → scudo / self-buff
      · Dash  → (riservata: mobilità rapida, nessuna abilità la usa ancora)
      · Blast → ResolveCombat():  raccoglie gli attacchi validi (nemico/vivo/in portata/LOS, posizione ATTUALE)
                ResolveAttacks (snapshot, danni sommati per bersaglio, EffectiveAttackPower/Altura)
                → ApplyCombatState → status/energia → eliminazione a HP ≤ 0
      · Move  → ResolveMovement(): path compositi → ResolvePaths (microstep, cross-damage terreno)
                → PlaceOnCell → hazard di fine turno (Lava) + terreno dinamico (Erba→Fuoco)
  → ⏸️ se una fase si e' sospesa su una finestra di reazione ([D-355]) il ciclo esce **lasciando `Phase`
     sulla fase che si e' fermata** ([D-356]): il turno non e' finito, il playback parte sulla timeline
     parziale, e chi chiude la finestra rientra in `RunPhaseLoop()` e poi in `ConcludeResolution()`.
     Durante l'attesa `GetPhase()` risponde `Move` (o `Blast`, quando il `Brace` sapra' sospendere —
     [#2692](https://github.com/DegrassiAaron/refactor-tactics-main/issues/2692)), **mai** `Planning`.
  → TickCooldowns / TickStatuses ; EvaluateOutcome(vivi team0, vivi team1):
      · InProgress → nuovo turno (StartPlanningTimer)
      · altrimenti → MatchEnded (turni fermi, HUD "PARTITA FINITA")
```

**Ordine delle fasi**: `Prep → Dash → Blast → Move → Cleanup`. Il **Move normale è l'ultima fase volontaria**:
si agisce e si spara dalla posizione attuale, poi ci si sposta (modello *Atlas Reactor*). `Dash`, `Charge` e
`Leap` sono mobilità **speciali** della fase `Dash`; `Sneak`, `Move` e `Sprint` sono **profili** del movimento
normale e risolvono nel `Move` ([D-015](../../decisions/RT_PDR_00_Decision_Log.md)).

> ⚠️ **Divergenza documento/codice, misurata il 2026-08-08.** Nel codice `Action.Sprint` è in
> `ERTResolutionPhase::FastMovement` e consuma **movimento più azione principale**, mentre D-015 lo vuole
> profilo del `Move` nel **solo** slot movimento. La decisione è presa, la migrazione no: `Action.Sprint`
> compare in 15 file fra codice e test, e cancellarlo in una passata documentale romperebbe test e replay.
> Tracciato in [`../../DOC_CONFLICT_MATRIX.md`](../../DOC_CONFLICT_MATRIX.md) riga 41.

## Confine con ciò che non esiste ancora

| Area | Stato | Dove vive il confine |
|---|---|---|
| **E13 — Team Knowledge** | non implementata | Oggi la vista è una statistica a catalogo che non decide nulla. LOS, rilevamento e conoscenza di squadra andranno separati; il rumore è un **secondo canale**, propagato con interi sul grafo — mai `SphereOverlap` |
| **E14 — Decision Window** | non implementata | `URTReactionLibrary` è già il caso `AllowedResponses ≤ 1`. Ciò che manca è il **boundary fra segmenti**, non un secondo motore di reazioni. Vincolo di privacy: [D-021](../../decisions/RT_PDR_00_Decision_Log.md) |
| **E16 — Facing** | non implementata | Il facing esiste come **presentazione** (`URTPlaybackLibrary::DirectionYaw`). Diventerà stato di gioco con più valori per round ([D-020](../../decisions/RT_PDR_00_Decision_Log.md)): snapshot e TurnLog dovranno dire *quale* facing ha usato ciascun consumatore |
| **Rete** | fuori dalla v0.1 | `ARTTurnManager` è già l'unico punto di autorità; i piani diventeranno RPC server-side con replica filtrata per squadra |
| **GAS** | fuori dalla v0.1 | Le abilità sono dati (`URTActionData`), non `GameplayAbility`. Divergenza dal PDR **dichiarata**, non dimenticata |
| **StateTree · Behavior Tree · EQS · Learning Agents · Mass AI** | perimetro deciso, nessuno adottato | [D-095](../../decisions/RT_PDR_00_Decision_Log.md). Il core dell'AI competitiva è un **utility planner custom**, perché deve produrre un *breakdown* di punteggio e un albero di comportamento non lo produce. StateTree può orchestrare le macro-fasi del turno, mai calcolare il piano migliore; Behavior Tree resta per prototipi non competitivi; EQS è laboratorio, e il runtime interroga la mappa tattica discreta; Learning Agents solo offline; Mass AI fuori scope. **Non riapre NavMesh**, chiusa da [ADR-0002](../../decisions/adr-0002-griglia-esagonale.md) |

> **Perché quella riga esiste.** Fino al 2026-08-11 il progetto aveva deciso cosa il bot *fa* e mai con quale
> strumento di Unreal: `StateTree`, `EQS` e `Learning Agents` avevano **zero occorrenze** in `docs/` e
> `Source/`. È la lacuna in cui un framework entra per abitudine invece che per scelta — sono gli strumenti
> che l'editor offre per primi, e chi apre il progetto per implementare il bot li trova prima di trovare il
> Decision Log.

## Come si estende

Ogni nuova regola nasce come **funzione pura con test** prima del wiring negli Actor. È la ragione per cui la
maggior parte di questa mappa è fatta di `UBlueprintFunctionLibrary`: si testano senza mondo e senza Actor.

Il pathfinding multilivello (PF.4) e le reazioni componibili (E5), che le versioni precedenti di questo
documento elencavano qui come *north-star* da costruire, sono **fatti**: vedi
[`spec-pathfinding-pf3-pf4.md`](spec-pathfinding-pf3-pf4.md) e `Turn/Reaction/RTReactionLibrary`.
