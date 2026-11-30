#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Map/RTCellId.h"
#include "Map/Actor/RTOverlayArea.h" // FRTOverlayArea: le anteprime sono aree semantiche (#1941)
#include "Turn/Playback/RTPlaybackTracer.h" // FRTPlaybackTracer: il tracer in volo, in celle (`#2454`)
#include "Turn/Playback/RTPlanPreview.h" // #172: la timeline che i ghost disegnano
#include "Perception/RTTeamKnowledge.h" // FRTTeamKnowledge: l'ingresso del velo ([D-227])
#include "Perception/Veil/RTVeilTransition.h" // FRTVeilTransitionParams: le due costanti di tempo del velo (`#2874`)
#include "Map/RTHexCellData.h"
#include "Map/Actor/RTLayerPresentation.h" // FRTLayerPresentationTuning: le leve con cui e' stato scritto il trattamento (#3679)
#include "Perception/Veil/RTVisibilityBorder.h" // FRTExposedEdge: i lati della linea di confine della vista (#3761)
#include "Perception/RTEnemyArcLibrary.h" // FRTEnemyArcView: gli archi dei nemici in vista (#3762)
#include "Map/Overlay/RTAreaBorderPresenter.h" // #4192: le aree a bordo, tenute per valore
#include "Map/Overlay/RTMovementFan.h" // #4199: il ventaglio diviso per fasce, tenuto per valore
#include "RTHexMapActor.generated.h"

class UInstancedStaticMeshComponent;
class URTAreaBorderComponent;
class UMaterialInstanceDynamic;
class UPrimitiveComponent;
class UStaticMesh;
class URTHexMapAsset;

/**
 * Modalita' di visualizzazione dei layer (H4): tutti i piani impilati, solo il layer attivo, o il layer attivo
 * in primo piano con gli altri a contorno.
 *
 * I valori vanno aggiunti IN CODA: l'enum e' serializzato negli asset e sui livelli, e inserirne uno in mezzo
 * rimapperebbe le mappe gia' salvate su una modalita' diversa da quella scelta.
 */
UENUM(BlueprintType)
enum class ERTLayerViewMode : uint8
{
	AllLayers,  // mostra tutte le celle di tutti i layer (impilate per quota)
	ActiveOnly, // mostra solo le celle del layer attivo (isola il piano)
	/**
	 * Mesh sul SOLO layer attivo (come ActiveOnly), gli altri piani disegnati a contorno dall'editor mode
	 * (`RTHexEditor::DrawSurfaceOverlay`): si vede cosa c'e' sopra e sotto senza perdere di vista il piano
	 * su cui si sta lavorando.
	 *
	 * I piani di contesto non producono istanze, quindi non hanno collisione: il raycast del click non puo'
	 * colpirli e il pennello non puo' finire sul piano sbagliato.
	 */
	Focus
};

/**
 * Visualizzatore della mappa esagonale: genera un'ISTANZA per cella (ISM), NON un Actor per cella. Nessuna
 * autorita' sui dati: legge le celle da URTHexMapAsset (o genera un graybox demo se l'asset e' assente).
 * La logica (coordinate/pathfinding) resta separata dal rendering.
 */
/**
 * Quali famiglie di istanze una ricostruzione deve rifare — `#1865`, punto 3.
 *
 * 🔑 **La granularita' e' la FAMIGLIA e non la cella, ed e' una decisione** (2026-09-05). Per cella
 * soddisferebbe l'AC alla lettera e costerebbe il rischio piu' alto del rendering: `RemoveInstance`
 * rimescola gli indici, e su quelli poggiano dodici array paralleli — `InstanceCells`, `GlyphCells[4]`,
 * `Relief`/`Blocker`/`Border`/`EdgeFeature` per `Cells`/`BaseScale`/`LastVeilState` — con
 * `ApplyKnowledgeVeil` che ha un `ensure` proprio sugli indici stantii.
 *
 * Per famiglia gli indici restano coerenti: una famiglia si azzera e si riempie tutta, quindi nessun array
 * parallelo va risistemato. Cio' che NON e' nella maschera non viene ne' pulito ne' riempito, e resta
 * esattamente com'era.
 *
 * ⚠️ **Non promette la proporzionalita' alla modifica**: il costo resta lineare nella mappa, su meno
 * famiglie.
 *
 * ## ⌫ E dal 2026-09-10 la ricostruzione non e' piu' l'unica strada (`#2761`)
 *
 * Questo blocco diceva anche: *«`HexMapActor.RebuildCostScalesWithTheMapNotTheEdit` continua a misurarlo, e
 * non cade»*. Quel test **e' caduto**, per costruzione: `RepaintCells` riallinea le celle una per una senza
 * ricostruire nessuna famiglia, e il suo opposto — `HexMapActor.EditCostScalesWithTheEditNotTheMap` — porta
 * i numeri nuovi accanto alla baseline vecchia.
 *
 * 🔑 **La decisione del 2026-09-05 non era sbagliata: era senza presidio.** Il rischio che nominava —
 * *«`RemoveInstance` rimescola gli indici»* — e' reale ed e' rimasto reale; cio' che e' cambiato e' che ora
 * ha tre guardiani invece di zero:
 *
 *  - `RemoveInstanceMirrored` **chiede al motore** quale semantica di indice sta usando invece di
 *    assumerne una — e sono due, con una **console variable** fra i tre modi di sceglierla;
 *  - `VerifyMappingIdentity` confronta le POSIZIONI e non i soli conteggi, cioe' coglie la permutazione che
 *    l'`ensureMsgf` storico lasciava passare;
 *  - `HexMapActor.IncrementalRepaintEqualsFullRebuild` confronta la board incrementale con quella di un
 *    rebuild totale, cella per cella e colore per colore.
 *
 * ⛔ **Questo enum resta**, e resta la via sicura: `RepaintCells` risponde `false` su tutto cio' che non e'
 * un riallineamento, e il chiamante ricostruisce.
 */
UENUM(meta = (Bitflags))
enum class ERTRebuildFamily : uint8
{
	None         = 0,
	/** Il pavimento: transform e colore della superficie. */
	Cells        = 1 << 0,
	/** I glifi di superficie: `SurfaceRingCount` decide quante e quale dei quattro ISM. */
	Glyphs       = 1 << 1,
	/** Il rilievo del costo di movimento: `ReliefHeightForCost` decide se esiste. */
	Relief       = 1 << 2,
	/** Le colonne di blocco a vista e a passo. */
	Blockers     = 1 << 3,
	/** Pannelli di bordo: coperture, porte e muri interni. */
	EdgeFeatures = 1 << 4,
	/** La griglia di contorno delle celle. */
	Borders      = 1 << 5,
	/** Il corpo strutturale sotto le superfici. */
	Bodies       = 1 << 6,
	/**
	 * Il volume con cui una SUPERFICIE si dichiara nello spazio: `URTHexLibrary::SurfaceVolumeFor` decide se
	 * esiste e che forma ha (`#2936`). Oggi il solo fumo.
	 */
	SurfaceVolumes = 1 << 7,
	/** Tutto: il comportamento di sempre, ed e' il default di `RebuildInstances`. */
	All          = 0xFF
};
ENUM_CLASS_FLAGS(ERTRebuildFamily);

/**
 * Un colpo a una struttura **gia' risolto**, nella forma in cui il playback lo mostra (`#2828`).
 *
 * ⚠️ **Non e' `FRTStructureHit` e non e' `FRTCoverDamageResult`**, benche' descriva lo stesso fatto: le
 * due vivono nella simulazione e portano cio' che serve a DECIDERE — danno raccolto, integrita' residua,
 * indice dell'attaccante. Questa porta cio' che serve a DISEGNARE, e nient'altro. Tenerne una terza e' piu'
 * onesto che far entrare una struct di simulazione in un actor di presentazione.
 */
struct FRTPlaybackStructureHit
{
	/** La cella che porta la copertura. Con `Toward` identifica il bordo. */
	FRTCellId Cell;

	/** La cella oltre il bordo colpito. */
	FRTCellId Toward;

	/** Ricevuto, mai dedotto da un'integrita' a zero: [D-175] distingue la caduta dalla scadenza. */
	bool bDestroyed = false;

	FRTPlaybackStructureHit() = default;
	FRTPlaybackStructureHit(const FRTCellId& InCell, const FRTCellId& InToward, bool bInDestroyed)
		: Cell(InCell), Toward(InToward), bDestroyed(bInDestroyed) {}
};

UCLASS()
class REFACTORTACTICS_API ARTHexMapActor : public AActor
{
	GENERATED_BODY()

public:
	ARTHexMapActor();

	/** Sorgente autorevole delle celle (se assente/vuota, si usa il graybox demo). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RefactorTactics|HexMap")
	TObjectPtr<URTHexMapAsset> MapAsset;

	/** Mesh della cella. Se assente si usa il prisma esagonale di `GetCellPrismMesh`. */
	UPROPERTY(EditAnywhere, Category = "RefactorTactics|HexMap")
	TSoftObjectPtr<UStaticMesh> CellMesh;

	/**
	 * Il prisma esagonale con cui si disegna una cella: mesh **generata in codice**, condivisa da tutte le
	 * istanze e costruita una volta sola.
	 *
	 * ⚠️ Nasce da un difetto visto a schermo nella seduta `U22`: le celle si vedevano come **dischi**, perche'
	 * erano istanze di `/Engine/BasicShapes/Cylinder` mentre il contorno evidenziato veniva da `HexCorners`.
	 * Due percorsi diversi per la stessa forma, quindi il bordo era un esagono e il pieno un cerchio. Qui i
	 * vertici arrivano da `URTHexLibrary::HexCorners`: **la stessa funzione**, non una seconda copia della
	 * convenzione pointy-top, ed e' cio' che impedisce ai due disegni di divergere di nuovo.
	 *
	 * Convenzioni ereditate dal cilindro che sostituisce, per non spostare niente di quanto gia' tarato:
	 * circumraggio **`RTCellPrismRadius`** (`PlanarScale` divide per quello) e Z **centrato**, cioe' le
	 * costanti di [`Map/Actor/RTMapVisuals.h`](RTMapVisuals.h) — dove sono uscite dal namespace anonimo con #983.
	 * Cambiarle muoverebbe ogni lift di debug-line insieme al disco.
	 *
	 * 🔵 Generata invece che autorata come `.uasset`: un binario in piu' sarebbe un path da leasare, e due
	 * `.uasset` non si fondono. Questa si diffa e si testa.
	 */
	UFUNCTION(BlueprintPure, Category = "RefactorTactics|HexMap",
		meta = (ToolTip = "Il prisma esagonale della cella: circumraggio RTCellPrismRadius (50 uu), mezza-altezza 50 uu, centrato sull'origine. Chi lo posa lo scala."))
	static UStaticMesh* GetCellPrismMesh();

	/**
	 * Mesh del GLIFO di superficie (`#956`, `D-183`): `RingCount` corone esagonali concentriche, piatte.
	 *
	 * E' il secondo canale della board — colore E forma — e si legge a picco come **contrasto d'area**: 9,7% /
	 * 18,4% / 26,2% / 32,9% della faccia per uno / due / tre / quattro anelli. E' l'unico criterio che la
	 * seduta U18 ha misurato leggibile dall'alto (`PIE-HEX-VIZ-COSTO` ✅ contro `PIE-HEX-VIZ-BLOCCHI` ❌,
	 * dove «la differenza e' una proporzione che la vista di lavoro azzera»).
	 *
	 * Gli anelli crescono VERSO L'INTERNO dal bordo del disco (`0,95` del raggio), con spessore e gap come
	 * **frazioni del raggio** e non in uu: con `#1155` (`HexSize` -> 150) le proporzioni si conservano, mentre
	 * scritti assoluti il glifo passerebbe dal 5,3% al 3,5% del raggio — il difetto che `D-163` registra per
	 * le altezze.
	 *
	 * `RingCount <= 0` restituisce `nullptr`: cinque superfici su nove sono mono-canale per scelta.
	 * Una cache per conteggio, come `GetCellPrismMesh`, e i vertici chiesti a `URTHexLibrary::HexCorners` —
	 * mai a un secondo `cos(60k-30)` scritto qui, che e' il difetto di `#712`.
	 */
	static UStaticMesh* GetCellGlyphMesh(int32 RingCount);

	/**
	 * L'anello di BORDO della cella (#1758): una corona esagonale piatta sul perimetro, che dice dove una
	 * cella finisce e comincia la vicina.
	 *
	 * 🔴 **Non e' il contorno di `rt.Debug.DrawCells`, ed e' la ragione per cui questa mesh esiste.** Quello
	 * e' una debug-line disegnata nel Tick dietro un comando console, e un giocatore non digita un comando
	 * per sapere dove finisce una cella: questa e' geometria istanziata, accesa per default, che vive nella
	 * board come i glifi.
	 *
	 * Stessa disciplina di `GetCellGlyphMesh`: una sola per processo, `TStrongObjectPtr` invece di
	 * `AddToRoot`, e i vertici chiesti a `URTHexLibrary::HexCorners` — mai un secondo `cos(60k-30)` scritto
	 * qui, che e' il difetto che `#712` ha pagato a schermo con un bordo esagonale su un pieno circolare.
	 */
	static UStaticMesh* GetCellBorderMesh();

	/**
	 * La trasformazione del pannello di un muro interno, dai due estremi del segmento in coordinate LOCALI
	 * alla cella.
	 *
	 * 🔴 Sta qui, pura e statica, perche' la prima stesura era dentro `RebuildInstances` e sbagliava di
	 * **90 gradi**: metteva lo yaw LUNGO il muro, mentre nella convenzione dei pannelli (cubo engine da
	 * 100 uu) la X e' lo SPESSORE e la Y la lunghezza — quindi il muro veniva disegnato di traverso rispetto
	 * al gesto. L'errore e' della stessa famiglia di tutti gli altri di `#712`: due convenzioni che devono
	 * accordarsi e nessuna asserzione che le tenga insieme.
	 *
	 * `EdgeRotation` fa la stessa cosa per i bordi e la fa gia' giusta — il suo asse X punta al VICINO, cioe'
	 * perpendicolare al bordo — ma non e' riusabile qui: deriva l'angolo dai due centri di cella, e un muro
	 * interno non ha nessun vicino da guardare.
	 *
	 * `RefactorTactics.HexMap.InteriorWallPanelFollowsTheSegment` lo verifica.
	 */
	static FTransform InteriorWallPanel(const FVector2D& LocalA, const FVector2D& LocalB,
		const FVector& CellCentreWorld, float PanelHeight, float PanelThickness);

	/**
	 * Materiale delle celle: legge i tre `PerInstanceCustomData` che `RebuildInstances` scrive e li usa come
	 * colore, cosi' ogni cella si legge per superficie. Se assente, l'ISM tiene il materiale della mesh e le
	 * celle restano grigie — degrado silenzioso, non un errore.
	 *
	 * ⚠️ Sta QUI e non nel livello, benche' il materiale si possa assegnare anche al componente in editor:
	 * `MapSource = GeneratedTestArena` costruisce la mappa a runtime e non ha nessun livello dove assegnare
	 * niente. Un'assegnazione fatta solo su `L_HexArena` lascerebbe grigie proprio le sessioni U2..U6, che
	 * sull'arena d'autore non girano.
	 */
	UPROPERTY(EditAnywhere, Category = "RefactorTactics|HexMap")
	TSoftObjectPtr<UMaterialInterface> CellMaterial =
		TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/RT/Core/Grid/M_HexCell.M_HexCell")));

	/**
	 * Materiale dei VOLUMI (#3706, [D-508]): legge i sette `PerInstanceCustomData` di `RTLayerPresentation` — la tinta
	 * del piano e il trattamento di D-501 — sulle quattro famiglie che lo ricevono: `EdgeFeatures`, `Blockers`,
	 * `StructuralBodies` e `SurfaceVolumes`. Lo costruisce il commandlet `RTBuildHexVolumeMaterial` (`D-229`).
	 *
	 * ⛔ **`Relief` non e' una famiglia dei volumi, ed e' una scelta**: il rilievo del costo e' uno strumento di lettura,
	 * non un oggetto, e non riceve ne' tinta del piano ne' trattamento. Su un piano che non e' l'attivo resta pieno: e' un
	 * limite dichiarato di #3706. ➕ Dal 2026-10-15 (#3760, seduta `U89`) ne prende pero' il grafo, in un'istanza col suo
	 * colore proprio, un grigio chiaro: il materiale di default della mesh, in luce piena, lo faceva leggere «nero». Senza
	 * dati per istanza il materiale legge i canali a zero, cioe' opaco e nel suo colore. ➕ Per la stessa seduta anche
 * `SurfaceVolumes`, che resta una famiglia, ha un'istanza sua: il colore della superficie che porta il volume, il fumo,
 * invece del grigio scuro dei prismi.
	 *
	 * Se assente, le quattro famiglie tengono il materiale della loro mesh e i dati per istanza sono inerti: niente
	 * tinta e niente trattamento, come prima di #3706. Sta qui e non nel livello per la ragione di `CellMaterial`.
	 */
	UPROPERTY(EditAnywhere, Category = "RefactorTactics|HexMap")
	TSoftObjectPtr<UMaterialInterface> VolumeMaterial;

	/** Una famiglia dei volumi che riceve tinta e trattamento, con le celle delle sue istanze. */
	struct FRTVolumeFamily
	{
		UInstancedStaticMeshComponent* Component = nullptr;
		const TArray<FRTCellId>* Cells = nullptr;
		const TCHAR* Name = TEXT("");
	};

	/** Le quattro famiglie, nell'ordine in cui si scrivono. Le leggono `ApplyLayerPresentation` e i test. */
	TArray<FRTVolumeFamily> GetVolumeFamilies() const;

	/** Dimensione esagono (cm) usata se MapAsset e' assente. */
	UPROPERTY(EditAnywhere, Category = "RefactorTactics|HexMap")
	float HexSize = 150.f;

	/** Quota tra layer (cm) usata se MapAsset e' assente. */
	UPROPERTY(EditAnywhere, Category = "RefactorTactics|HexMap")
	float LayerHeight = 250.f;

	/** [H4] Layer attivo: usato per il filtro di visualizzazione e come layer di generazione/painting. */
	UPROPERTY(EditAnywhere, Category = "RefactorTactics|HexMap|Layer")
	int32 ActiveLayer = 0;

	/** [H4] Come mostrare i layer: tutti impilati, solo quello attivo, o l'attivo con gli altri a contorno. */
	UPROPERTY(EditAnywhere, Category = "RefactorTactics|HexMap|Layer")
	ERTLayerViewMode LayerView = ERTLayerViewMode::AllLayers;

	/**
	 * [Focus] Quanti piani sopra e sotto disegnare come contorno di contesto (0 = nessuno, come ActiveOnly).
	 * Oltre questa distanza dal layer attivo il piano non viene disegnato: su una mappa alta il contesto
	 * completo e' rumore, e quello che serve mentre si dipinge sono i piani vicini.
	 *
	 * Non ha effetto fuori da `Focus`, e non tocca le istanze: e' un parametro di sola presentazione.
	 */
	UPROPERTY(EditAnywhere, Category = "RefactorTactics|HexMap|Layer", meta = (ClampMin = "0", ClampMax = "8"))
	int32 GhostLayerRange = 2;

	/** Se MapAsset e' assente/vuoto, genera un esagono pieno di questo raggio (0 = niente demo). */
	UPROPERTY(EditAnywhere, Category = "RefactorTactics|HexMap")
	int32 DemoRadius = 4;

	/** Superficie assegnata dal generatore editor (GenerateIntoAsset). */
	UPROPERTY(EditAnywhere, Category = "RefactorTactics|HexMap")
	ERTHexSurface DemoSurface = ERTHexSurface::Floor;

	/** [Editor] Genera nell'asset assegnato un esagono pieno (DemoRadius, DemoSurface), marca dirty e ridisegna. */
	UFUNCTION(CallInEditor, Category = "RefactorTactics|HexMap")
	void GenerateIntoAsset();

	/** [Editor] Svuota celle, transizioni, muri interni, binding, regioni No-Walk e volumi a scatola dell'asset (#3918, `D-556`; #3929, `D-558`), marca dirty e ridisegna. */
	UFUNCTION(CallInEditor, Category = "RefactorTactics|HexMap")
	void ClearAsset();

	/**
	 * [Editor] Scrive nell'asset l'**arena della v0.1**: il layout che soddisfa i tre criteri del `done_when`
	 * di U1, verificati da `RefactorTactics.Arena.ArenaV01MeetsAllThreeCriteria` e non a occhio.
	 *
	 * **Sostituisce** celle e transizioni dell'asset: serve a partire da un layout corretto, non a fondersi con
	 * quello che c'era. I muri interni e i binding su celle che RESTANO si conservano, e quelli su celle sparite
	 * si potano (#3918, `D-556`): per ripartire da zero c'e' *Clear*. Su un asset senza muri interni preesistenti,
	 * `rt.Arena.Check` deve dare tre `[ok]`.
	 */
	UFUNCTION(CallInEditor, Category = "RefactorTactics|HexMap")
	void GenerateArenaV01IntoAsset();

	/**
	 * Nome della fixture da scrivere nell'asset: `ArenaV01`, `RelayBasin`, `RelayLite`, `TestArena`,
	 * `CoverYard`, `BlockYard`, `GrayKitYard`, `VisionSplit`, `ProbeYard`, `LayerStack`, `LayerYard`, `SmokeDark`.
	 *
	 * ⚠️ **Completato il 2026-08-31, e ne mancavano tre**: `GrayKitYard`, `VisionSplit` e `ProbeYard` erano
	 * nel dispatcher e non qui. Il test qui sotto verifica **una direzione sola** — che ogni nome elencato
	 * costruisca — quindi un nome che esiste e non e' elencato resta invisibile: non e' rotto, e' solo
	 * introvabile da chi legge il tooltip invece del codice.
	 *
	 * ⚠️ **L'autorita' e' `URTMatchSetupLibrary::KnownFixtureIds()`**, non questa riga: e' un tooltip di
	 * `UPROPERTY`, quindi un literal che UHT deve poter leggere a compile time e che non puo' chiamare una
	 * funzione. Resta percio' un elenco a mano — l'ultimo — e nominava `DemoArena`, che non ha un ramo nel
	 * dispatcher (`#1459`). A tenerlo allineato ci pensa
	 * `RefactorTactics.HexMap.EveryListedFixtureNameBuilds`.
	 */
	UPROPERTY(EditAnywhere, Category = "RefactorTactics|HexMap")
	FString FixtureId = TEXT("ArenaV01");

	/**
	 * [Editor] Scrive nell'asset la fixture indicata da `FixtureId`, **sostituendo** celle e transizioni: i muri interni
	 * e i binding su celle che restano si conservano, quelli su celle sparite si potano (#3918, `D-556`).
	 *
	 * Esiste perche' le fixture vivevano solo in codice e nessuno poteva aprirle in editor: `CoverYard` e'
	 * l'unica mappa con una copertura ALTA e `RelayBasin` l'unica con una porta, quindi senza questo pulsante
	 * quei due casi non erano guardabili — e cio' che non si guarda non si verifica.
	 *
	 * Nome sconosciuto -> non tocca nulla e lo dice: meglio un asset invariato che uno svuotato per un refuso.
	 */
	UFUNCTION(CallInEditor, Category = "RefactorTactics|HexMap")
	void GenerateFixtureIntoAsset();

	/** [Editor] Esegue il validator sull'asset e logga gli errori. */
	UFUNCTION(CallInEditor, Category = "RefactorTactics|HexMap")
	void ValidateAsset();

	/** [Editor] Cella bersaglio del painting per-cella. */
	UPROPERTY(EditAnywhere, Category = "RefactorTactics|HexMap|Paint")
	FRTCellId PaintCellTarget;

	UPROPERTY(EditAnywhere, Category = "RefactorTactics|HexMap|Paint")
	ERTHexSurface PaintSurface = ERTHexSurface::Floor;

	UPROPERTY(EditAnywhere, Category = "RefactorTactics|HexMap|Paint")
	int32 PaintMoveCost = 1;

	UPROPERTY(EditAnywhere, Category = "RefactorTactics|HexMap|Paint")
	bool bPaintBlocksMovement = false;

	/** [Editor] Applica superficie/costo/blocco a PaintCellTarget (la crea se assente). Annullabile (Undo/Redo). */
	UFUNCTION(CallInEditor, Category = "RefactorTactics|HexMap|Paint")
	void PaintTargetCell();

	/** Scrive Surface/MoveCost/bBlocksMovement sulla cella Id (la crea se assente, preserva Height/LOS). Annullabile. */
	void PaintCellData(const FRTCellId& Id, ERTHexSurface Surface, int32 MoveCost, bool bBlocksMovement);

	/**
	 * Rimuove la cella Id dall'asset **con la sua cascata** (i muri interni, gli archi e i binding che la nominavano,
	 * #3322, `D-553`): la stessa che toglie `Canc` sulla selezione. Vero se esisteva. Annullabile.
	 */
	bool EraseCell(const FRTCellId& Id);

	/** [H4] Cella di partenza della transizione verticale/speciale (bridge/tunnel/scale/ascensore). */
	UPROPERTY(EditAnywhere, Category = "RefactorTactics|HexMap|Transition")
	FRTCellId TransitionFrom;

	/** [H4] Cella di arrivo della transizione (tipicamente su un altro layer). */
	UPROPERTY(EditAnywhere, Category = "RefactorTactics|HexMap|Transition")
	FRTCellId TransitionTo;

	UPROPERTY(EditAnywhere, Category = "RefactorTactics|HexMap|Transition")
	int32 TransitionCost = 2;

	UPROPERTY(EditAnywhere, Category = "RefactorTactics|HexMap|Transition")
	ERTHexTransitionKind TransitionKind = ERTHexTransitionKind::Stair;

	/** Se vero, crea/rimuove anche l'arco inverso (transizione percorribile nei due sensi). */
	UPROPERTY(EditAnywhere, Category = "RefactorTactics|HexMap|Transition")
	bool bTransitionBidirectional = true;

	/**
	 * [Editor] Aggiunge la transizione TransitionFrom->TransitionTo (e l'inversa se bidirezionale). Annullabile.
	 * Rifiuta, con un avviso nel log, una scala che salta un piano: vedi `AddTransitionData`.
	 */
	UFUNCTION(CallInEditor, Category = "RefactorTactics|HexMap|Transition")
	void AddVerticalTransition();

	/**
	 * Aggiunge la transizione From->To (e l'inversa se bidirezionale) se entrambe le celle esistono. Annullabile.
	 *
	 * Rifiuta una scala fra layer non adiacenti (`URTHexArcLibrary::IsTransitionLayerSpanLegal`, `#3348`): e' la
	 * primitiva di scrittura, quindi la regola vale per ogni chiamante, non solo per il bottone dei Details.
	 */
	void AddTransitionData(const FRTCellId& From, const FRTCellId& To, int32 Cost,
		ERTHexTransitionKind Kind, bool bBidirectional);

	/** [Editor] Rimuove la transizione TransitionFrom->TransitionTo (e l'inversa se bidirezionale). Annullabile. */
	UFUNCTION(CallInEditor, Category = "RefactorTactics|HexMap|Transition")
	void RemoveVerticalTransition();

	/** Rimuove la transizione From->To (e l'inversa se bBothDirections) dall'asset. Vero se ha rimosso. Annullabile. */
	bool RemoveTransitionData(const FRTCellId& From, const FRTCellId& To, bool bBothDirections);

	/**
	 * Celle percorribili che nessuno raggiunge dagli spawn. Calcolate **pigramente**: la visita del grafo
	 * avviene alla prima richiesta dopo un cambiamento, non a ogni ricostruzione.
	 *
	 * La pigrizia non e' un'ottimizzazione preventiva. `RebuildInstances` **non** e' il punto in cui la mappa
	 * ha finito di cambiare: il tool Paint la chiama a ogni `OnClickDrag`, cioe' molte volte al secondo mentre
	 * si trascina il pennello. Calcolare li' avrebbe fatto una BFS sull'intero grafo per ogni cella dipinta,
	 * per un dato che serve solo a chi disegna l'overlay — e solo se l'overlay e' acceso.
	 *
	 * Invalidare e' O(1); il calcolo lo paga chi lo guarda.
	 */
	const TArray<FRTCellId>& GetUnreachableCells() const;

	/** Ricostruisce tutte le istanze dalle celle (asset o demo). */
	UFUNCTION(BlueprintCallable, CallInEditor, Category = "RefactorTactics|HexMap")
	/**
	 * Ricostruisce le istanze delle famiglie richieste. Il default `All` e' il comportamento di sempre:
	 * ogni chiamante esistente — bootstrapper, scenari, `OnConstruction`, `OnMapChanged` — resta invariato.
	 *
	 * ⚠️ Passare una maschera parziale e' sicuro solo se il cambio non tocca le altre famiglie: la matrice
	 * campo→famiglia e' scritta su `#1865`. `OnMapChanged` non sa cosa e' cambiato (undo/redo), quindi resta
	 * il fallback totale.
	 */
	void RebuildInstances(ERTRebuildFamily Families = ERTRebuildFamily::All);

	/**
	 * 🔑 **Riallinea le SOLE celle date, senza ricostruire nessuna famiglia** — `#2761`.
	 *
	 * Vero se ha potuto farlo; **falso se il chiamante deve ricostruire**, e quel falso e' parte del
	 * contratto, non un errore: dichiara che il per-cella non copre il caso e che la via sicura resta
	 * `RebuildInstances`. Non ricostruisce da solo — chi chiama sa quale maschera gli serve.
	 *
	 * ## Cosa riallinea
	 *
	 * Le due famiglie che [D-183] accoppia sulla superficie, che sono anche le due che il percorso runtime
	 * ricostruiva per intero a ogni cambio di terreno:
	 *
	 *  - il **disco**, di cui la superficie decide il colore. Si riscrive il colore GIA' moltiplicato per il
	 *    fattore di attenuazione corrente, e `LastVeilState` non si tocca: scrivere il colore pieno darebbe
	 *    una cella a piena luminosita' sopra un ricordo, e marcarla `Unwritten` perche' il velo la riscriva
	 *    butterebbe via una dissolvenza di `#2875` gia' in volo — `Unwritten` non attenua, fa uno **snap**;
	 *  - la **corona di glifi**, di cui la superficie decide la PRESENZA e l'anello (`SurfaceRingCount`).
	 *    Qui c'e' geometria da aggiungere e togliere, ed e' l'unico punto in cui questa classe rimuove
	 *    un'istanza singola.
	 *
	 * ## 🔴 Perche' risponde falso, e sono casi reali
	 *
	 *  - la cella non e' nella mappatura `InstanceCells`: e' **nuova**, e una cella nuova non e' un
	 *    riallineamento ma una costruzione;
	 *  - la cella e' sparita dall'asset: il suo disco va **rimosso**, e rimuovere dal disco rimescolerebbe
	 *    gli indici di tutte le altre famiglie che vi si appoggiano — vedi `RemoveInstanceMirrored`;
	 *  - la **posa** del disco non e' piu' quella che la cella impone: `AddOrUpdateCell` alza `Revision` per
	 *    qualunque campo, `Height` compreso, e questo percorso riscrive colori e presenza, non geometrie;
	 *  - l'elenco e' **VUOTO**: la revisione si e' mossa per qualcosa che non passa dalle celle — una
	 *    transizione, per esempio — e rispondere `true` salterebbe in silenzio la ricostruzione di prima;
	 *  - la board viene dal ramo **demo** (`DemoRadius`), che non ha un asset da cui rileggere.
	 *
	 * ⚠️ **Non tocca rilievo, volumi di blocco, pannelli di bordo, griglia e corpi strutturali**, e non e'
	 * una dimenticanza: nessuna di quelle famiglie dipende dalla superficie. Il rilievo dipende dal COSTO e i
	 * volumi dal blocco — se un giorno il percorso runtime mutasse anche quelli, la riga da aggiungere e'
	 * qui, e il test di equivalenza la chiederebbe cadendo.
	 *
	 * ⛔ **PRIVATA, e la ragione è il colore.** Lascia il disco al colore attenuato con il fattore corrente,
	 * che è coerente **solo** dentro il giro di velo che la chiama: un chiamante esterno che la usasse per
	 * conto suo, fra un velo e l'altro, scriverebbe un colore che nessuno riconcilia. Il suo unico chiamante
	 * è il blocco di sincronizzazione dentro `ApplyKnowledgeVeil`.
	 */
private:
	bool RepaintCells(const TArray<FRTCellId>& Ids);

public:
	/**
	 * Quante istanze l'ultimo `RepaintCells` ha creato e quante ne ha rimosse.
	 *
	 * 🔑 **Esiste per la stessa ragione di `LastRebuildCreatedInstances`**: senza, «ho ridipinto una cella» e
	 * «ho rifatto la famiglia» lasciano la stessa board, e nessun test puo' distinguerli. Contatore di
	 * EVENTO, azzerato a ogni chiamata.
	 */
	int32 LastRepaintTouchedInstances() const { return LastRepaintTouched; }

	/**
	 * Il punto d'ingresso di `OnMapChanged`: ricostruisce **tutto**.
	 *
	 * 🔑 **Esiste perche' quel delegate non sa cosa e' cambiato, e non e' un limite da aggirare**: nasce per
	 * *«undo/redo, editing dal suo editor»* — vie non mediate dalle API — dove l'informazione non c'e'
	 * proprio. Un fallback totale li' e' la risposta giusta, non una rinuncia.
	 *
	 * ⚠️ E serve anche tecnicamente: un `TMulticastDelegate<void()>` non lega una funzione con parametro,
	 * nemmeno con un default. Il default di `RebuildInstances` vale per i chiamanti C++, non per i delegate.
	 */
	void RebuildAllForAssetChange() { RebuildInstances(ERTRebuildFamily::All); }

	/**
	 * Cella corrispondente a un'istanza.
	 *
	 * ⚠️ Fuori range risponde `FRTCellId()`, cioe' `(0,0,0)` — una cella **valida**, non un sentinella: chi
	 * chiama non puo' distinguere «origine della mappa» da «indice inesistente», e deve validare l'indice
	 * PRIMA (`URTHexLibrary::PickTargetsSelectableCells` lo fa per il raycast di selezione).
	 */
	FRTCellId CellForInstance(int32 InstanceIndex) const;

	/** Numero di celle attualmente rappresentate (istanze ISM). Diagnostica e test. */
	int32 NumInstanceCells() const { return InstanceCells.Num(); }

	/**
	 * Quanti VOLUMI di superficie sono disegnati (`#2936`). Diagnostica e test.
	 *
	 * 🔑 **Conta QUESTA famiglia e non l'aggregato**: `GetAuxiliaryVeilCounts` somma rilievo, blocchi, bordi
	 * e corpi, quindi un test scritto su quel totale diventerebbe verde per qualunque geometria comparsa —
	 * cioe' passerebbe per la ragione sbagliata. Cio' che va legato al dato e' *questa* famiglia: la cella
	 * che diventa fumo acquista un volume, e lo perde quando la superficie torna indietro.
	 */
	int32 NumSurfaceVolumeInstances() const { return SurfaceVolumeCells.Num(); }

	/**
	 * Stende il velo della fog of war sulla board, secondo cio' che UNA squadra sa ([D-225], [D-227]).
	 *
	 * Tre stati e non due, ed e' la conseguenza diretta di [D-227]:
	 *
	 * | stato della cella | resa |
	 * |---|---|
	 * | in `VisibleCells` — osservata ORA | piena luminosita' |
	 * | in `ExploredCells` ma non visibile — **ricordo** | RGB moltiplicato per `RTVeilExploredFactor` |
	 * | in nessuna delle due — mai vista | **non disegnata** ([D-225]) |
	 *
	 * 🔴 **Non e' un costruttore.** `RebuildInstances` resta l'unico, e questa funzione **ricalcola** il colore
	 * da `URTHexLibrary::SurfaceColor` invece di memorizzarlo: un colore cachato sarebbe la seconda verita'
	 * sulla superficie, e le due divergerebbero al primo colpo di pennello.
	 *
	 * ⚠️ **Precondizione dichiarata e verificata.** `InstanceCells` e' stato DERIVATO: un `RebuildInstances`
	 * fra il calcolo del velo e la sua applicazione lascia indici stantii, e l'esito non e' un crash ma
	 * **celle velate sbagliate** — un difetto che si legge come «problema grafico» per settimane. L'`ensure`
	 * costa nulla e lo rende rumoroso.
	 *
	 * ⚠️ **Chi sia il viewer NON lo decide questa firma**: riceve una conoscenza gia' scelta dal chiamante.
	 * In 2v2 offline contro bot e' il team del giocatore; spettatore e replay riporteranno la domanda.
	 *
	 * 🔴 **Copre TUTTE E CINQUE le famiglie di istanze che `RebuildInstances` monta**, non il solo disco:
	 * `Cells`, `SurfaceGlyphs`, `Relief`, `Blockers` ed `EdgeFeatures`. Velare il disco e lasciare in piedi
	 * colonne, lastre e pannelli farebbe leggere muri, coperture e porte dell'INTERA board prima di averla
	 * esplorata — cioe' proprio l'informazione che [D-225] dichiara di non disegnare — e il difetto sarebbe
	 * invisibile a `GetVeilCounts`, che guarda il solo `Cells`.
	 *
	 * ⚠️ **Su quelle tre il velo NASCONDE e basta, non attenua.** Non portano custom data per istanza — nessun
	 * `SetCustomDataValue` in `RebuildInstances` — quindi un ricordo si distingue da un'osservazione solo sul
	 * disco sottostante. Attenuarle richiederebbe un canale nei loro materiali, che questa fetta non apre.
	 */
	UFUNCTION(BlueprintCallable, Category = "RefactorTactics|HexMap")
	void ApplyKnowledgeVeil(const FRTTeamKnowledge& Knowledge);

	/**
	 * LA LINEA DI CONFINE della vista della squadra (#3761): un tratto lungo ogni lato fra una cella che la
	 * squadra vede adesso e una cella della mappa che non vede.
	 *
	 * 🔑 **Riceve le celle viste, conserva soltanto i lati.** I lati li calcola
	 * `URTVisibilityBorderLibrary::ExposedEdgesFacingMapCells`, che e' pura e ha i suoi test; qui non si
	 * consulta la linea di vista e non si tiene la conoscenza di squadra ([D-242]). La chiama chi stende il
	 * velo, `URTKnowledgeVeilPresenter`, negli stessi due punti e con la stessa conoscenza: la linea e il velo
	 * non possono raccontare due viste diverse.
	 *
	 * ⏱️ **Il CONTENUTO e' lo stesso, il tempo no.** Il velo converge verso il nuovo stato con la dissolvenza di
	 * `#2875`; la linea passa subito al confine nuovo. Per la durata della dissolvenza la linea chiude gia' le celle
	 * che il velo sta ancora accendendo, o non chiude piu' quelle che sta spegnendo.
	 *
	 * ⚠️ Si disegna nel line batcher del mondo, come l'anteprima di pianificazione, e mai con `DrawDebug*`:
	 * in Shipping `DrawDebugLine` non disegna (#3508).
	 */
	void SetVisionBorder(const TArray<FRTCellId>& VisibleCells);

	/** I lati della linea di confine, nell'ordine stabile di `ExposedEdges`. Diagnostica e test. */
	const TArray<FRTExposedEdge>& GetVisionBorder() const { return VisionBorder; }

	/**
	 * GLI ARCHI DEI NEMICI IN VISTA (#3762), uno per nemico e chiave la sua cella: i lati che chiudono cio' che vede,
	 * gia' calcolati sul solo terreno che la squadra conosce (`URTEnemyArcLibrary::ArcsOfEnemiesInView`). Li scrive il
	 * presenter del velo; la mappa li conserva, e ne disegna soltanto quelli che il giocatore chiede.
	 */
	void SetEnemyArcs(const TMap<FRTCellId, FRTEnemyArcView>& ArcsByEnemyCell);

	/**
	 * QUALE ARCO SI DISEGNA (#3762, [D-521]): **uno solo**. Quello del nemico sulla cella sotto il
	 * cursore, se ce n'e' uno; altrimenti quello del nemico che il giocatore ha cliccato per ispezionarlo.
	 *
	 * 🔑 Nella seduta `U89` l'autore ha chiesto *«l'arco visto deve essere solo quello del nemico
	 * selezionato/hoverato»*: il tasto che mostrava gli archi di tutti i nemici in vista non c'e' piu', perche' gli
	 * archi sovrapposti non si leggevano e non si capiva di chi fossero.
	 *
	 * La chiama `ARTPlayerController::UpdateEnemyArcFocus`. Se non cambia niente non tocca lo slot dell'arco.
	 */
	void SetEnemyArcFocus(const FRTCellId& InHoveredCell, bool bHasHover, const FRTCellId& InInspectedCell,
		bool bHasInspected);

	/** L'arco che si disegna adesso, in un elenco di zero o un elemento. Diagnostica e test. */
	TArray<FRTEnemyArcView> GetShownEnemyArcs() const;

	/**
	 * Quanto resta acceso il terreno RICORDATO ma non osservato. Non e' una preferenza estetica: sotto una
	 * certa soglia il ricordo diventa indistinguibile dal nascosto, e i tre stati tornano due.
	 */
	static constexpr float RTVeilExploredFactor = 0.35f;

	/**
	 * Il colore delle linee della PIANTA, cioe' del terreno ricordato (#3760): il ciano chiaro, «quasi olografico», che
	 * l'autore ha scelto sulla tavola P2 fra il bianco e l'ambra. Lo scrive il velo sull'anello della griglia di ogni
	 * cella ricordata, e tinge i volumi ricordati.
	 */
	static FLinearColor PlanColor();

	/**
	 * Il FONDO della cella ricordata (#3760, seduta `U89`): il colore della pianta, scuro. L'autore ha scelto «Fondo tenue
	 * color pianta», perche' il solo anello si leggeva come «mai visto», che e' nero.
	 */
	static FLinearColor PlanFloorColor();

#if !UE_BUILD_SHIPPING
	/**
	 * 🔑 **Le quattro frazioni del volume-cella, il vocabolario di forma del debug della conoscenza.**
	 *
	 * Sono frazioni di `H` — l'altezza del volume-cella — come ogni altezza di questo progetto da [D-168].
	 * Con `LayerHeight` al suo default valgono `83 · 125 · 167 · 250` uu.
	 *
	 * ⚠️ **Sono quattro e gli stati sono TRE, e la quarta non ha oggi un significato da dire.** Il mapping
	 * assegnato e' `3/3` osservata · `2/3` ricordata · `1/3` mai vista; `1/2` esiste nel vocabolario perche'
	 * e' stata richiesta, non perche' qualcosa la usi. Inventarle uno stato — «ricordo scaduto», «parziale» —
	 * significherebbe creare un quarto valore che il modello di conoscenza **non ha**: `FRTTeamKnowledge`
	 * porta `VisibleCells` ed `ExploredCells`, e il terzo stato e' l'assenza da entrambe. E' il difetto che
	 * [D-146] registra per le cinque voci che non corrispondevano al modello reale.
	 *
	 * 🔴 **Una sola mesh, quattro scale — non quattro mesh.** I quattro volumi differiscono per la sola
	 * altezza, quindi quattro `FMeshDescription` sarebbero quattro copie della stessa geometria che si
	 * possono desincronizzare. E' la disciplina che il disco della cella gia' segue: `GetCellPrismMesh` e'
	 * una sola, e `RTCellFlatScale` la schiaccia.
	 */
	static constexpr float RTKnowledgeVolumeFractions[4] = { 1.f / 3.f, 1.f / 2.f, 2.f / 3.f, 1.f };

	/** Indici in `RTKnowledgeVolumeFractions`, per non scrivere `0` e `2` dove si intende uno STATO. */
	static constexpr int32 RTKnowledgeVolumeHidden = 0;      // 1/3 — mai vista
	static constexpr int32 RTKnowledgeVolumeRemembered = 2;  // 2/3 — ricordo
	static constexpr int32 RTKnowledgeVolumeLit = 3;         // 3/3 — osservata ORA

	/**
	 * Il prisma esagonale del debug: circumraggio `RTCellPrismRadius`, alto `2 · RTCellPrismRadius` e con il
	 * **PIVOT ALLA BASE** — `Z` in `[0, 2R]`, non centrato come `GetCellPrismMesh`.
	 *
	 * 🔴 **Il pivot e' la meta' del valore dello strumento.** Con un pivot centrato un volume a `1/3`
	 * sporgerebbe di `1/6 H` — 42 uu — SOTTO il pavimento della cella, dentro il layer inferiore: quattro
	 * volumi che non appoggiano sullo stesso piano non sono confrontabili a vista, ed e' l'unica cosa che
	 * questo strumento deve permettere. E' il «pivot contract» di §4 del contratto graybox, applicato qui.
	 */
	static UStaticMesh* GetKnowledgeVolumeMesh();

	/**
	 * Accende o spegne i volumi di conoscenza, ricostruendoli da zero secondo cio' che UNA squadra sa.
	 *
	 * ⚠️ **Non tocca il velo.** `ApplyKnowledgeVeil` continua a decidere la board; questo aggiunge un canale
	 * sopra, e i due si leggono insieme. Spegnendolo la board resta come il velo l'ha lasciata.
	 */
	void SetKnowledgeDebugEnabled(bool bEnabled, const FRTTeamKnowledge& Knowledge);

	/** Se il debug della conoscenza e' acceso. */
	bool IsKnowledgeDebugEnabled() const { return bKnowledgeDebug; }

	/**
	 * Quanti volumi per stato il debug ha posato: mai viste, ricordate, osservate. Per i test.
	 *
	 * ⚠️ **Legge lo stato REALE delle istanze, non un contatore**, ed e' la stessa disciplina di
	 * `GetVeilCounts`: *«un contatore proverebbe che la funzione sa contare, non che ha disegnato»*. La
	 * frazione si ricava dalla scala Z dell'istanza contro `LayerHeight` corrente — non da un letterale,
	 * cosi' il conteggio resta vero anche se la quota fra i piani cambia.
	 */
	void GetKnowledgeDebugCounts(int32& OutHidden, int32& OutRemembered, int32& OutLit) const;

	/**
	 * Quante istanze l'overlay ha DAVVERO posato — diagnostica, e serve a una domanda che i tre conteggi non
	 * possono piu' rispondere (`#2250`).
	 *
	 * 🔑 `GetKnowledgeDebugCounts` risponde `Hidden > 0` per **complemento**, quindi resta vero anche se
	 * l'overlay disegnasse tutto: un test scritto sui suoi numeri non potrebbe accorgersi della regressione.
	 * Questo conta gli oggetti in scena, ed e' l'unico modo di provare che le mai viste non si disegnano.
	 */
	int32 KnowledgeVolumeInstanceCount() const;

	/**
	 * Quante istanze l'ultima ricostruzione ha CREATO, su tutte le famiglie — `#1865`, punto 3.
	 *
	 * 🔑 **Esiste perche' senza di lui l'AC non e' falsificabile.** L'issue chiede che *«il numero di istanze
	 * ricreate sia proporzionale alla modifica, non alla mappa»*, e oggi quel numero non si puo' leggere: un
	 * rebuild totale e uno parziale sono indistinguibili da fuori, quindi nessun test puo' dire se
	 * l'ottimizzazione e' avvenuta — ne' accorgersi che e' regredita.
	 *
	 * ⚠️ **E' un contatore di EVENTO, non uno stato**, ed e' il motivo per cui qui non vale la regola di
	 * `GetKnowledgeDebugCounts` (*«leggi le istanze, non un contatore»*). Li' la domanda e' «cosa c'e' in
	 * scena», e la scena e' la fonte; qui e' «quante ne ho create l'ultima volta», che la scena non ricorda:
	 * mille istanze ricreate e mille istanze aggiornate lasciano la stessa board.
	 */
	int32 LastRebuildCreatedInstances() const { return LastRebuildCreated; }
#endif

	/**
	 * Quante istanze il velo ha lasciato accese, ricordate e nascoste. Diagnostica e test.
	 *
	 * ⏱️ **Da `#2875` e' un oracolo A CONVERGENZA, e la precisazione non e' pedanteria.** Fra accesa e
	 * ricordata questa funzione distingue **leggendo il colore scritto**, ed e' la scelta giusta — *«un
	 * contatore proverebbe che la funzione sa contare, non che ha disegnato»*. Ma con il filtro il colore di
	 * una cella che passa da ricordata a osservata **attraversa** i valori intermedi: contata a meta'
	 * dissolvenza risulta ancora un ricordo. ∴ chi vuole la partizione aspetta che
	 * `GetVeilCellsInTransition()` torni a **zero**.
	 *
	 * ⚠️ Il passaggio da e verso `Hidden` resta **istantaneo** (decisione (i) di `#2875`, [D-225]), quindi
	 * `OutHidden` e' esatto in ogni istante: e' solo la riga fra accese e ricordate che si sposta nel tempo.
	 */
	void GetVeilCounts(int32& OutVisible, int32& OutExplored, int32& OutHidden) const;

	/**
	 * Lo stesso conteggio per le famiglie che NON sono il disco: rilievo del costo, volumi di blocco e
	 * pannelli di bordo. Disegnate contro nascoste, e non tre stati — su queste il velo non attenua.
	 *
	 * ⚠️ Esiste perche' `GetVeilCounts` guarda il solo `Cells`: un velo che nascondesse il disco e lasciasse
	 * in piedi colonne, lastre e pannelli tornerebbe **un conteggio perfetto** mentre rivela muri, coperture
	 * e porte dell'intera board. Sulla graybox il difetto e' invisibile — `MakeFlatArena` non produce nessuna
	 * di queste geometrie — quindi serve un canale che le guardi.
	 */
	void GetAuxiliaryVeilCounts(int32& OutDrawn, int32& OutHidden) const;

	/**
	 * Quante istanze l'ultimo `ApplyKnowledgeVeil` ha davvero TOCCATO.
	 *
	 * ⚠️ E' la misura che rende visibile il salto: senza, un velo che riscrive tutto e uno che riscrive il
	 * bordo del cono sono indistinguibili — stesso risultato a schermo, due ordini di grandezza di
	 * differenza nel costo.
	 */
	int32 GetLastVeilTouchedCells() const { return LastVeilTouchedCells; }

	/**
	 * 🔑 **Le costanti di tempo con cui il velo ATTENUA invece di saltare** (`#2875`, filtro di `#2874`).
	 *
	 * ⚠️ **Il contenuto continua a seguire i punti di refresh; solo la CONVERGENZA verso quel contenuto
	 * segue il tempo.** E' la precisazione che la DoD di `#1535` chiedeva — quella riga diceva «⛔ nessun
	 * `Tick`» e va letta per cio' che il suo test misura: `Veil.FollowsRefreshPoints` conta le emissioni di
	 * `OnTeamKnowledgeRefreshed` contro i tick spesi, cioe' garantisce che la **conoscenza** segua i turni.
	 * Un filtro che interpola verso un target gia' deciso non emette e non ricalcola niente.
	 *
	 * ➕ E il precedente esisteva gia': `ARTHUD::Tick` chiama `UpdateObserverVeil()` a ogni fotogramma per
	 * decidere `ARTUnit::bKnownToObserver`, con `RefactorTactics.Veil.DriverRunsOnTick` a tenerlo fermo. Le
	 * due meta' della stessa fog of war — board e unita' — seguono ora la stessa regola.
	 *
	 * 🔑 **`FRTVeilTransitionParams::Instant()` spegne il filtro**, e serve come ramo di confronto: con quello
	 * la board e' identica a quella di prima di `#2875`, e un test puo' dimostrarlo senza rimuovere il codice.
	 */
	void SetVeilTransitionParams(const FRTVeilTransitionParams& InParams) { VeilTransition = InParams; }
	const FRTVeilTransitionParams& GetVeilTransitionParams() const { return VeilTransition; }

	/** Quante istanze stanno ancora attenuando. **Zero = converso**, ed e' cio' che spegne il `Tick`. */
	int32 GetVeilCellsInTransition() const { return VeilCellsInTransition; }

	/**
	 * Il colore che il velo ha DAVVERO scritto su un'istanza del disco, letto dal buffer per istanza.
	 *
	 * ⚠️ **Legge lo stato reale, non il fattore interno**, ed e' la stessa disciplina di `GetVeilCounts`:
	 * *«un contatore proverebbe che la funzione sa contare, non che ha disegnato»*. Esporre
	 * `VeilDisplayFactor` renderebbe verdi dei test che non guardano cio' che si vede.
	 *
	 * `false` se il disco non c'e', se l'indice non e' valido, o se il componente non porta custom data.
	 */
	bool GetVeilWrittenColor(int32 InstanceIndex, FLinearColor& OutColor) const;

	/** Stati che il velo scrive per istanza. `Unwritten` distingue «mai velata» da «velata e nascosta». */
	static constexpr uint8 RTVeilUnwritten = 0xFF;
	static constexpr uint8 RTVeilHidden = 0;
	static constexpr uint8 RTVeilRemembered = 1;
	static constexpr uint8 RTVeilLit = 2;

	/**
	 * La superficie di una cella, riletta dall'asset. Fuori dall'asset — o sul graybox demo, che non ha
	 * terreni — risponde `Floor`, che e' cio' che `RebuildInstances` disegna nello stesso caso.
	 */
	ERTHexSurface SurfaceForCell(const FRTCellId& Cell) const;

	/**
	 * Filtro layer (H4): solo `AllLayers` impila i piani; `ActiveOnly` e `Focus` tengono solo il layer
	 * attivo. Un'UNICA regola, condivisa da `RebuildInstances` (le istanze) e `RebuildCoordinateLabels`
	 * (le terne incise): due formule per lo stesso filtro sono il difetto che questo file evita gia' per la
	 * geometria dell'esagono (`URTHexLibrary::CellCorners`) — qui vale lo stesso principio.
	 */
	bool PassesLayerFilter(int32 Layer) const;

	/**
	 * Il colpo di un raycast di selezione cade su una cella selezionabile di QUESTO actor?
	 *
	 * Vero solo se e' stato colpito **proprio** il componente delle celle — non un altro componente dello
	 * stesso actor, come il rilievo del costo, che e' geometria di lettura — e se l'indice di istanza che
	 * accompagna il colpo appartiene davvero a quel componente.
	 *
	 * Le due condizioni sono una regola sola: `Result.Item` si riferisce al componente COLPITO, quindi
	 * risolverlo contro un altro componente restituisce una cella valida e sbagliata. Verificare l'ACTOR non
	 * basta, e il difetto non si manifesterebbe come errore ma come pennello che dipinge altrove.
	 */
	bool IsPickOnSelectableCell(const UPrimitiveComponent* HitComponent, int32 InstanceIndex) const;

	/** La mappa esagonale del livello (la prima trovata), oppure nullptr se il livello non ne ha. */
	static ARTHexMapActor* FindInWorld(const UWorld* World);

	/**
	 * Contesto geometrico della mappa: origine = posizione dell'ACTOR, scala (HexSize/LayerHeight) dall'ASSET
	 * autorevole o, se manca, dall'actor stesso (graybox demo). Ritorna l'asset (nullptr se assente).
	 *
	 * UNICO punto da cui passano le conversioni cella<->mondo: risoluzione, playback e input del giocatore
	 * devono condividere la stessa scala, altrimenti l'anteprima e l'esito divergono.
	 *
	 * 🔑 **#3632 — e' il contesto della PRESENTAZIONE.** La quota dei piani e' quella con cui la board e' posata
	 * (`GetPosedLayerHeight()`): in vista strategica quella dell'asset moltiplicata per `StrategicLayerSeparation`.
	 * Puo' farlo perche' la simulazione non usa la quota: misurato il 2026-10-11, nessun codice di `Turn/`,
	 * `Combat/`, `Perception/`, `Pathfinding/` o `Bot/` trasforma una posizione di mondo in una cella, e quando
	 * trasforma una cella in una posizione lo fa per POSARE un modello su una cella gia' decisa. ⛔ Chi trasforma
	 * una posizione di mondo in una cella AUTOREVOLE (lo spawn da marker, i template) usa `GetAuthoringHexContext`.
	 */
	const URTHexMapAsset* GetHexContext(FVector& OutOrigin, float& OutHexSize, float& OutLayerHeight) const;

	/** Il contesto con la quota VERA dell'asset, per le conversioni autorevoli mondo->cella (#3632). */
	const URTHexMapAsset* GetAuthoringHexContext(FVector& OutOrigin, float& OutHexSize, float& OutLayerHeight) const;

	/** Il fattore di separazione che la vista CHIEDE: 1 in tattica, `StrategicLayerSeparation` in strategica (#3632). */
	float GetPresentationSeparation() const;

	/** La quota dei piani che la vista CHIEDE: quella dell'asset per `GetPresentationSeparation()` (#3632). */
	float GetPresentationLayerHeight() const;

	/**
	 * La quota con cui la board E' posata (#3632): quella che chi disegna accanto alle istanze deve usare. Cambia
	 * solo con una ricostruzione intera; prima della prima, e' quella che la vista chiede.
	 */
	float GetPosedLayerHeight() const;

	/**
	 * #3632 — allinea la board alla vista di chi guarda. Lo chiama l'HUD a ogni fotogramma.
	 *
	 * Se la quota chiesta differisce da quella posata, ricostruisce le istanze, ridisegna nello stesso fotogramma
	 * il velo che la board mostrava (riletto dallo stato scritto sul disco, non dalla conoscenza di squadra) e
	 * ripresenta i fantasmi del piano. Con la separazione a 1 (default) non ricostruisce niente.
	 *
	 * Ritorna `true` quando la quota a cui le unita' erano state posate non e' piu' quella della board: chi le posa
	 * (`ARTTurnManager::RefreshPresentationGeometry`) deve riposarle, e `OutPreviousLayerHeight` dice da quale.
	 */
	bool SyncStrategicPresentation(bool bStrategic, float* OutPreviousLayerHeight = nullptr);
	bool IsStrategicPresentation() const { return bStrategicPresentation; }

	/**
	 * **#3679 — il piano attivo DI CHI GUARDA, come dato di presentazione** ([D-501]).
	 *
	 * Scrive nei canali 3..5 dei custom data di `Cells` e `SurfaceGlyphs` il trattamento di ogni piano
	 * rispetto a `InActiveLayer` (`RTLayerPresentation::Treatment`): i piani sopra traslucidi, quelli sotto spenti. I bordi
	 * (`CellBorders`) non lo ricevono: dicono il piano col colore, il bordo dell'attivo marcato ([D-508]); sul loro canale 3
	 * c'e' la maschera della griglia, scritta da `WriteBorderRingMask` (#4192), e il 4 e il 5 restano a zero. Lo chiama
	 * `ARTPlayerController` quando il piano cambia e a ogni fotogramma; rifa' il lavoro solo se il piano o le leve
	 * `rt.Map.Layers.*` sono cambiati. Ritorna `true` quando ha scritto.
	 *
	 * ⛔ **Non tocca `ActiveLayer`**, che e' lo stato di authoring dell'editor mode: due scrittori su un campo solo sono
	 * il difetto che D-255 descrive. ⛔ **Non tocca i canali 0..2**, che sono del colore e del velo: una cella mai
	 * vista resta non disegnata su qualunque piano stia.
	 */
	bool SyncActiveLayerPresentation(int32 InActiveLayer);

	/** Il piano che la board presenta come attivo, o `INDEX_NONE` se nessuno gliel'ha ancora detto. */
	int32 GetPresentedActiveLayer() const { return bLayerPresentationApplied ? PresentedActiveLayer : INDEX_NONE; }

	/**
	 * Se la presentazione in corso e' «a piu' piani»: lo e' quando le istanze DISEGNATE stanno su piu' di un piano
	 * (`ApplyLayerPresentation`). Lo legge il contorno delle unita' (#3705), che deve dire lo stesso piano dei bordi.
	 */
	bool IsPresentationMultiLayer() const { return bLayerPresentationApplied && bPresentationMultiLayer; }

	/** Fissa la separazione (per i test): ogni test dichiara il valore che misura, invece di ereditare il default. */
	void SetStrategicLayerSeparationForTest(float InSeparation) { StrategicLayerSeparation = InSeparation; }

	/**
	 * #3760: rimette il ricordo ATTENUATO su tutte le famiglie, come prima della pianta. Esiste per i test del meccanismo
	 * che resta nel codice — la dissolvenza di `#2875` fra osservato e ricordato — e che nessuna famiglia usa piu' da
	 * [D-520]. Va chiamata prima del primo velo.
	 */
	void SetVeilMemoryAttenuatedForTest(bool bInAttenuated) { bVeilMemoryAttenuatedForTest = bInAttenuated; }

	/**
	 * `#3899`: il guardiano delle mappature (`VerifyAllMappings`) e' interno al velo e non aveva un modo di essere interrogato da solo,
	 * quindi nessun test poteva provare che vede una famiglia. Esiste per questo e per niente altro: restituisce lo stesso verdetto,
	 * SENZA l'`ensure` (`bReport` falso), che stampa una pila a livello Error e scatta una sola volta per processo.
	 */
	bool VerifyAllMappingsForTest() const { return VerifyAllMappings(/*bReport=*/ false); }

	/**
	 * #3632 — di quanto si allontanano i piani nella vista strategica: la quota a schermo e' quella dell'asset per
	 * questo fattore, le celle restano dove sono nel modello. `1` e' neutro.
	 *
	 * 🔑 **Default 2: l'ha scelto l'autore in isometrica, sulle catture della seduta PIE `U81`** (2026-10-11, #3678,
	 * [D-501] (7)), confrontando 3 e 2 sui tre piani sovrapposti di `Visual.Map.LayerStack`: a 3 la cima usciva dal
	 * quadro, a 2 i tre piani ci stanno. Prima valeva 3, scelto in prospettiva nella seduta `U78` (#3632) sui due piani
	 * di `Visual.Map.MultiLevel`. La stessa leva in console e' `rt.Map.StrategicLayerSeparation` (che, se > 0, vince
	 * su questa proprieta').
	 */
	UPROPERTY(EditAnywhere, Category = "RefactorTactics|HexMap", meta = (ClampMin = "1.0", ClampMax = "10.0"))
	float StrategicLayerSeparation = 2.f;

	// --- Anteprima di pianificazione (SOLA PRESENTAZIONE) -------------------------------------------------
	// Invariante #1: questi metodi non decidono nulla. Ricevono cio' che il simulatore ha gia' deciso e lo
	// disegnano. Le aree e il cursore sono istanze delle due famiglie a bordo (#4192, `Map/Overlay/`); restano linee il
	// percorso, la linea di mira, quella del tiro interrotto, il confine della vista e l'impronta dei colpi in playback.

	/** Cella sotto il cursore: `bValid` false (o cella non nella mappa) = nessuna evidenziazione. */
	void SetHoveredCell(const FRTCellId& Cell, bool bValid);

	/** Percorso pianificato da evidenziare (vuoto = nessuna traccia). Celle consecutive, partenza inclusa. */
	void SetPreviewPath(const TArray<FRTCellId>& Path);

	/**
	 * Celle colpite dall'attacco pianificato (vuoto = nessuna anteprima). `AllyCells` e' il sottoinsieme
	 * occupato da UNITA' ALLEATE: si disegna in arancione perche' il fuoco amico va visto **prima** del
	 * lock-in, non dedotto dai danni dopo.
	 *
	 * Le celle arrivano gia' calcolate da `URTHexCombatLibrary::HexHitCells` (funzione pura, gia' testata):
	 * qui non si ricalcola nulla, altrimenti anteprima ed esito potrebbero divergere (invariante #1).
	 */
	void SetPreviewHitCells(const TArray<FRTCellId>& HitCells, const TArray<FRTCellId>& AllyCells);

	/**
	 * Le celle che l'azione armata colpirebbe sul bersaglio sotto il cursore (#3512). Un dato suo: non tocca l'anteprima del
	 * bersaglio dichiarato, e si disegna come quella. Le calcola chi chiama, che non considera un nemico che la squadra non
	 * conosce: qui si disegna cio' che arriva. `bPredicted` e' la `Certainty` delle due aree.
	 */
	void SetPreviewHoverHit(const TArray<FRTCellId>& HitCells, const TArray<FRTCellId>& AllyCells, bool bPredicted);
	const FRTOverlayArea& GetPreviewHoverHitArea() const { return PreviewHoverHitArea; }
	const FRTOverlayArea& GetPreviewHoverAllyArea() const { return PreviewHoverAllyArea; }

	/**
	 * Celle raggiungibili dall'unita' selezionata col budget corrente (vuoto = nessuna anteprima).
	 * Vengono da `URTHexSimLibrary::ReachableCells`: budget, blocchi, occupanti e archi sono gia' applicati.
	 * ➕ `OverBudgetCells` (#4155, [D-625] (2); E38 CP 38.16, [D-628] (3)): le celle del tratto che il residuo di Action Point non paga,
	 * nel significato `MovementOverBudget`; le due liste non si sovrappongono. `PathCosts` e' il costo in Movement Point del percorso
	 * che un click sulla cella comporrebbe (`GetPreviewMoveCost`); vuota se chi chiama non lo sa.
	 * ➕ #4199: e' il ventaglio a due fasce, `Move` e `Unpaid` (`FRTMovementFan::FromMoveAndUnpaid`), dato a `SetPreviewMovementFan`.
	 */
	void SetPreviewReachableCells(const TArray<FRTCellId>& ReachableCells,
		const TArray<FRTCellId>& OverBudgetCells = TArray<FRTCellId>(),
		const TMap<FRTCellId, int32>& PathCosts = TMap<FRTCellId, int32>())
	{
		SetPreviewMovementFan(FRTMovementFan::FromMoveAndUnpaid(ReachableCells, OverBudgetCells, PathCosts));
	}

	/**
	 * Il ventaglio diviso per fasce (#4199, [D-635] (3)), gia' deciso da `RTMovementBands::BuildFan`: si copia e si posa, uno slot
	 * per fascia (`FRTAreaBorderPresenter::SetMovementFan`). Sostituisce il ventaglio intero, anche quello di `SetPreviewReachableCells`.
	 */
	void SetPreviewMovementFan(const FRTMovementFan& Fan);

	/**
	 * Le celle entro la portata dell'azione armata, significato `AbilityRange` (vuoto = nessuna anteprima) — `#3507`.
	 * Vengono da `URTCombatLibrary::TargetableRangeCells`, la stessa classificazione del click: qui non si ricalcola.
	 */
	void SetPreviewRangeCells(const TArray<FRTCellId>& RangeCells);

	/**
	 * Le DUE aree di movimento di chi e' a fuoco (`#3750`, D-552): dove arriva col movimento normale (`NormalCells`) e dove
	 * arriva SOLO correndo (`RunOnlyCells`, al netto della prima). Vuoti = nessuna area.
	 *
	 * 🔑 **E' un secondo canale e non un riuso di `SetPreviewReachableCells`**: quello e' il ventaglio dell'unita' comandata,
	 * `Confirmed`, e i due non si mostrano insieme (l'arbitro, `FRTPlanningOverlayInputs::ActiveSource`) ma hanno
	 * significati diversi. Lo stile e' `Predicted`: e' il MASSIMO che il nemico puo' raggiungere, non cio' che fara'.
	 * Le celle arrivano gia' calcolate da `URTFocusAreaLibrary::MoveAreasFor`: qui non si ricalcola niente.
	 */
	void SetPreviewFocusAreas(const TArray<FRTCellId>& NormalCells, const TArray<FRTCellId>& RunOnlyCells);

	/**
	 * La portata di una skill sotto il cursore, a TRE STATI (`#3750`, fetta D; spec §4 e P7): le celle dove il tiro e' `FreeCells`
	 * (libero), `BlockedCells` (bloccato) o `UnverdictedCells` (in portata, senza verdetto: la linea attraversa celle che la
	 * squadra non vede adesso). Vuoti = nessuna portata in hover.
	 *
	 * 🔑 **Un canale a parte e non `SetPreviewRangeCells`**: quello e' la portata dell'azione ARMATA (`#3507`), a due stati, e
	 * i due non si mostrano insieme (l'arbitro, `FRTPlanningOverlayInputs::ActiveSource`). Le libere hanno lo stesso significato
	 * (`AbilityRange`) e il viola della portata armata; le bloccate e quelle senza verdetto hanno un significato e una tinta
	 * propri (`AbilityRangeBlocked` rosa, `AbilityRangeUnverdicted` ambra, [D-561]). Le celle arrivano gia' classificate da
	 * `URTRangeVerdictLibrary`: qui non si ricalcola niente.
	 */
	void SetPreviewSkillRange(const TArray<FRTCellId>& FreeCells, const TArray<FRTCellId>& BlockedCells,
		const TArray<FRTCellId>& UnverdictedCells);

	/** Cio' che l'anteprima disegnera': il ventaglio, la portata e le due aree del fuoco. Servono ai test. */
	const TArray<FRTCellId>& GetPreviewReachableCells() const { return PreviewFan.PaidCells(); }
	const FRTMovementFan& GetPreviewMovementFan() const { return PreviewFan; }
	const TArray<FRTCellId>& GetPreviewRangeCells() const { return PreviewRangeArea.Cells; }
	const TArray<FRTCellId>& GetPreviewFocusNormalCells() const { return PreviewFocusNormalArea.Cells; }
	const TArray<FRTCellId>& GetPreviewFocusRunOnlyCells() const { return PreviewFocusRunArea.Cells; }
	const TArray<FRTCellId>& GetPreviewSkillFreeCells() const { return PreviewSkillFreeArea.Cells; }
	const TArray<FRTCellId>& GetPreviewSkillBlockedCells() const { return PreviewSkillBlockedArea.Cells; }
	const TArray<FRTCellId>& GetPreviewSkillUnverdictedCells() const { return PreviewSkillUnverdictedArea.Cells; }

	/**
	 * Origine e mira dell'attacco pianificato: da DOVE parte il colpo e verso cosa. `bValid = false` spegne
	 * entrambe.
	 *
	 * 🔴 **L'origine non e' sempre la cella in cui l'unita' si trova ora.** Il ciclo risolve
	 * `Prep -> Dash -> Blast -> Move`: uno scatto pianificato si applica PRIMA degli attacchi, quindi sposta
	 * l'origine di questo turno. La cella la deriva `URTHexCombatLibrary::BlastOriginCell` — qui non si
	 * calcola, si riceve.
	 *
	 * `bOriginPredicted` distingue un'origine confermata (cella corrente) da una prevista (cella dello
	 * scatto, che la collisione simultanea puo' accorciare): il disegno la rende con un tratteggio, cioe' un
	 * canale non cromatico.
	 */
	void SetPreviewAttack(const FRTCellId& OriginCell, const FRTCellId& AimCell, bool bValid,
		bool bOriginPredicted);

	/**
	 * L'origine che l'anteprima d'attacco sta mostrando, e se e' accesa. Sola lettura: servono a chi verifica che
	 * area colpita, click e slot partano dalla stessa cella ([D-464], #3509) anche con un'azione `Single`, la cui
	 * area non si sposta con l'origine e quindi non la rivela.
	 */
	const FRTCellId& GetPreviewAttackOrigin() const { return PreviewAttackOrigin; }
	bool IsPreviewAttackValid() const { return bPreviewAttackValid; }

	/**
	 * 🔑 **Posa i GHOST della timeline: uno per fase del piano** — `CP 11.5` ([#172]).
	 *
	 * Una timeline **vuota li toglie**, ed e' il caso dell'annullamento: chi spegne l'anteprima chiama questa
	 * con un `FRTPlanPreview` di default, senza un secondo metodo che faccia la stessa cosa con un altro nome.
	 *
	 * ⚠️ **Non disegna: POSA.** Le istanze restano dove sono messe, quindi nessun fotogramma successivo paga
	 * niente — a differenza di `DrawPlanningPreview`, che riemette le sue linee a ogni `Tick` (nel line batcher
	 * del mondo da `#3508`, prima con `DrawDebugLine`) e per questo lo tiene acceso. E' la voce «aggiornamento a frequenza limitata» della DoD, ottenuta togliendo
	 * il bisogno di aggiornare invece che rallentandolo.
	 */
	void SetPlanPreview(const FRTPlanPreview& Preview);

	/**
	 * L'ultima timeline ricevuta, com'era, anche dove i ghost non si posano (un mondo senza componente). Sola
	 * lettura: serve a chi verifica cosa il controller ha chiesto alla timeline — origine e rifiuto del Blast
	 * ([D-464], #3509) — senza ricostruirlo dai ghost, che di un rifiuto non portano traccia.
	 */
	const FRTPlanPreview& GetPlanPreview() const { return LastPlanPreview; }

	/**
	 * Quanti ghost sono posati, e su quali celle. Per i test e per la diagnostica.
	 *
	 * ⚠️ **Legge la MAPPATURA, non il componente**: e' la stessa disciplina di `GetVeilCounts` al contrario —
	 * qui la domanda e' «quali celle ho dichiarato», e il componente non conserva le celle. I due numeri
	 * devono coincidere, e `Preview.GhostsArePooledNotSpawned` lo verifica.
	 */
	const TArray<FRTCellId>& GetPlanGhostCells() const { return PlanGhostCells; }

	/** Quante istanze il componente dei ghost porta davvero. Vedi `GetPlanGhostCells()`. */
	int32 PlanGhostInstanceCount() const;

	/**
	 * La linea di tiro che NON passa: da dove parte e dove si ferma — `#2742`.
	 *
	 * 🔑 **Riceve il verdetto gia' calcolato**, come `SetPreviewAttack` riceve l'origine gia' derivata:
	 * `BlockedAt` viene da `URTHexVisionLibrary::DescribeLineOfSight` attraverso
	 * `URTSightLineLibrary::AuthorizedSightLines`, e questo actor non ricalcola nulla.
	 *
	 * ⛔ **La conoscenza e' gia' entrata a monte.** Chi chiama passa solo linee che l'osservatore poteva
	 * vedere: qui non si rifiltra, che sarebbe il secondo contratto di conoscenza ([D-225]).
	 *
	 * Chiamare con `bBlocked = false` spegne la linea, ed e' cio' che fa ogni click che non finisce in
	 * copertura — inclusa la selezione a vuoto.
	 */
	void SetPreviewSightBlock(bool bBlocked, const FRTCellId& From, const FRTCellId& BlockedAt);

	/**
	 * L'ORACOLO del tratto rifiutato nel mondo — `#2742`, aperto da `#3064`.
	 *
	 * 🔑 **Nascono perche' quel canale non aveva UNA sola asserzione automatica**:
	 * `grep -rn "SetPreviewSightBlock" Source/RefactorTactics/Tests/` non trovava un solo file, e cio' che
	 * nessun test legge si rompe in silenzio — che e' come il difetto di `#3064` e' arrivato fin qui. Sono i
	 * gemelli di `NumPreviewHitCells()` e `IsPreviewHitCell()` e hanno lo stesso contratto: leggono lo stato
	 * REALE che il disegno consuma, non un contatore parallelo che passerebbe anche sbagliando.
	 *
	 * ⛔ **Si interroga `HasPreviewSightBlock()`, non l'id del blocco**: `(0,0,0)`
	 * e' una cella vera ed e' indistinguibile da «nessun blocco». E' la stessa trappola che il
	 * campo `bHasPreviewSightBlock` documenta per il disegno, e un test che leggesse l'id marcherebbe
	 * l'origine dell'arena in ogni mondo in cui non c'e' alcun blocco.
	 */
	bool HasPreviewSightBlock() const { return bHasPreviewSightBlock; }

	/** L'origine del tratto correntemente mostrato. Ha senso solo con `HasPreviewSightBlock()` vero. */
	const FRTCellId& GetPreviewSightFrom() const { return PreviewSightFrom; }

	/** Dove il tratto si ferma. Ha senso solo con `HasPreviewSightBlock()` vero. */
	const FRTCellId& GetPreviewSightBlockedAt() const { return PreviewSightBlockedAt; }

	/**
	 * L'impronta a terra di un colpo **gia' risolto**, durante il playback — `#2454`, `D-301`.
	 *
	 * 🔑 **Canale distinto da quello di pianificazione, e la distinzione e' di CICLO DI VITA.**
	 * `SetPreviewHitCells` mostra cio' che *accadrebbe* e muore al lock-in; questo mostra cio' che
	 * **e' accaduto** e muore a `FinishPlayback`. Non convivono mai nello stesso momento del turno, ed e'
	 * per questo che due array separati non producono due grammatiche.
	 *
	 * ⛔ **Si copia e basta.** Le celle arrivano da `FRTResolvedEvent::HitCells`, che il resolver ha gia'
	 * prodotto con `HexHitCells`: richiamarlo qui sarebbe la seconda implementazione di una primitiva
	 * canonica dentro la presentazione, che e' cio' che `D-301` punto (1) esclude a monte.
	 *
	 * ⚠️ **Additivo**: ogni chiamata AGGIUNGE l'impronta di un evento, perche' la regola della v0.1 e'
	 * `un evento -> un segnale` e due impronte nello stesso Blast restano due fatti. `ClearPlaybackFootprint`
	 * e' l'unico modo di svuotare.
	 */
	void AddPlaybackFootprint(const TArray<FRTCellId>& FootprintCells);

	/** Spegne il canale di playback. Lo chiama `FinishPlayback`: nessuna impronta sopravvive al turno. */
	void ClearPlaybackFootprint();

	/**
	 * Un colpo a una **struttura** gia' risolto, durante il playback — `#2828`.
	 *
	 * 🔑 **Il soggetto e' un BORDO**, e per questo prende due celle invece di una: e' la convenzione che
	 * il dato ha ai due capi (`FRTStructureHit` la dichiara, il TurnLog la scrive in `SrcCell`/`TgtCell`).
	 *
	 * ⛔ **Si copia e basta**, come l'impronta qui sopra. I valori arrivano da `FRTResolvedEvent`, che li
	 * porta dal resolver: questo actor **non** chiama `FirstCoveredEdge`, **non** chiede alla mappa cosa ci
	 * fosse su quel lato e **non** converte in `ERTHexDirection` con `EdgeDirection`. Ognuna delle tre
	 * sarebbe la seconda risposta a una domanda gia' chiusa — invariante #1, e il divieto esplicito di
	 * `#2828`.
	 *
	 * ⚠️ **`bDestroyed` si riceve, non si deduce da un'integrita' a zero.** [D-175] distingue la
	 * distruzione dalla scadenza e dallo spostamento, e dedurla da un numero rifarebbe quella distinzione
	 * qui, dove non ha un owner.
	 *
	 * ⚠️ **Additivo**, come l'impronta: `un evento -> un segnale`, e due muri colpiti nello stesso Blast
	 * sono due fatti. ⛔ Nessuna deduplicazione, nemmeno sullo stesso bordo colpito due volte.
	 */
	void AddPlaybackStructureHit(const FRTCellId& Cell, const FRTCellId& Toward, bool bDestroyed);

	/** Spegne il canale. Lo chiama `FinishPlayback`, accanto a `ClearPlaybackFootprint`. */
	void ClearPlaybackStructureHits();

	/** Conteggi dell'anteprima (diagnostica e test headless: il disegno non e' verificabile senza schermo). */
	int32 NumPreviewHitCells() const { return PreviewHitArea.Cells.Num(); }
	int32 NumPreviewAllyHitCells() const { return PreviewAllyHitArea.Cells.Num(); }
	/** Le celle del ventaglio, pagate e no (E38 CP 38.16). */
	int32 NumPreviewReachableCells() const { return PreviewFan.Num(); }
	/** Celle dell'impronta di playback correntemente mostrate (oracolo headless di `#2454`). */
	int32 NumPlaybackFootprintCells() const { return PlaybackFootprintCells.Num(); }

	/**
	 * I tracer in volo nel fotogramma corrente (`#2454`). Li consegna `ARTTurnManager` a ogni tick del Blast e li
	 * SOSTITUISCE in blocco: il volo e' funzione dell'orologio del playback, non uno stato che si accumula.
	 *
	 * Separato dall'impronta come quella lo e' dall'anteprima: lo spegne `ClearPlaybackTracers`, chiamato a fine
	 * Blast e da `FinishPlayback`. ⛔ Nessun filtro qui: la conoscenza l'ha gia' applicata chi consegna.
	 */
	void SetPlaybackTracers(const TArray<FRTPlaybackTracer>& Tracers);

	/** Spegne il canale. */
	void ClearPlaybackTracers();

	int32 NumPlaybackTracers() const { return PlaybackTracers.Num(); }
	const TArray<FRTPlaybackTracer>& GetPlaybackTracers() const { return PlaybackTracers; }

	/**
	 * Le cue del profilo FX nel fotogramma corrente (#3578, spec «il profilo FX» §2.4, R10): attivazione, `Marker`,
	 * `AreaPulse`, `ConeSweep`. Le consegna `ARTTurnManager::PushPlaybackCues` e le SOSTITUISCE in blocco, come i
	 * tracer: sono funzione dell'orologio. Un canale proprio, separato dal tracer, che resta com'e'.
	 * ⛔ Nessun filtro qui: la conoscenza l'ha gia' applicata chi consegna.
	 */
	void SetPlaybackCues(const TArray<FRTPlaybackCue>& Cues);

	/** Spegne il canale. */
	void ClearPlaybackCues();

	int32 NumPlaybackCues() const { return PlaybackCues.Num(); }
	/** L'oracolo headless: QUALE cue, su QUALE cella (spec §2.5 — il gate D-278 non vede una cue mai chiamata). */
	const TArray<FRTPlaybackCue>& GetPlaybackCues() const { return PlaybackCues; }

	/** Vero se la cella e' fra quelle colpite dall'anteprima corrente (test). */
	bool IsPreviewHitCell(const FRTCellId& Cell) const { return PreviewHitArea.Cells.Contains(Cell); }
	/** Vero se la cella e' fra quelle colpite **e** occupata da un alleato (test del fuoco amico). */
	bool IsPreviewAllyHitCell(const FRTCellId& Cell) const { return PreviewAllyHitArea.Cells.Contains(Cell); }
	/**
	 * Vero se la cella e' fra quelle raggiungibili nell'anteprima corrente, in qualunque fascia del ventaglio (#4199). La
	 * leggono i test e il gesto del movimento sotto il cursore (`ARTPlayerController::ActionPointsAfterGestureNow`, #4155).
	 */
	bool IsPreviewReachableCell(const FRTCellId& Cell) const { return PreviewFan.Contains(Cell); }
	/** Vero se la cella e' nel ventaglio del tratto che il residuo non paga, `MovementOverBudget` (#4155, E38 CP 38.16). */
	bool IsPreviewOverBudgetCell(const FRTCellId& Cell) const { return PreviewFan.BandOf(Cell).Get(ERTMoveBand::Count) == ERTMoveBand::Unpaid; }
	/** Le celle del tratto che il residuo non paga (test). */
	const TArray<FRTCellId>& GetPreviewOverBudgetCells() const { return PreviewFan.CellsOf(ERTMoveBand::Unpaid); }
	/**
	 * Il costo in Movement Point del percorso che un click sulla cella comporrebbe, come il ventaglio l'ha calcolato; `INDEX_NONE` per una
	 * cella fuori dal ventaglio o senza costo (E38 CP 38.16). Lo legge il gesto sotto il cursore: quanti tratti la cella apre.
	 */
	int32 GetPreviewMoveCost(const FRTCellId& Cell) const { return PreviewFan.CostOf(Cell); }
	/** Vero se la cella e' nell'impronta di playback corrente (test). */
	bool IsPlaybackFootprintCell(const FRTCellId& Cell) const { return PlaybackFootprintCells.Contains(Cell); }

	/**
	 * I colpi a struttura correntemente mostrati — oracolo headless di `#2828`.
	 *
	 * 🔑 **Restituisce la lista e non un conteggio**, perche' la domanda che il gate deve poter fare e'
	 * *«quello che e' arrivato qui e' ESATTAMENTE quello che l'evento portava?»*. Con un `Num()` il test
	 * proverebbe che qualcosa e' arrivato, non **che cosa** — e un consumo che ricalcolasse il bordo
	 * resterebbe verde.
	 */
	const TArray<FRTPlaybackStructureHit>& GetPlaybackStructureHits() const { return PlaybackStructureHits; }

	/** Cella attualmente evidenziata e sua validita' (diagnostica e test). */
	FRTCellId GetHoveredCell() const { return HoveredCell; }
	bool IsHoveredCellValid() const { return bHoveredValid; }

	/** Numero di celle nella traccia di anteprima (diagnostica e test). */
	int32 NumPreviewPathCells() const { return PreviewPathArea.Cells.Num(); }

	/**
	 * **Il RESET UNICO delle aree di pianificazione** — `#3511`. Spegne ventaglio, portata, area colpita con i suoi
	 * alleati (anche quella sotto il cursore, #3512), mira, rotta, tratto di linea di tiro e timeline dei ghost, **in un punto solo**.
	 *
	 * 🔴 Esiste perche' l'elenco dei setter viveva nel ramo `Unit == nullptr` di `RTPlanningPreview::Refresh`, e il
	 * tratto di LOS non c'era: restava a schermo fino al click successivo (`#3064`). Chi aggiunge un'area di
	 * pianificazione la spegne QUI, accanto al suo setter, e non in un chiamante da ricordare.
	 *
	 * ⚠️ **Non tocca l'hover**: la cella sotto il cursore e' il cursore, non un'area di pianificazione, e resta
	 * accesa anche a pianificazione spenta. ⛔ Non tocca nemmeno il playback (`ClearPlayback*`): e' un altro canale.
	 */
	void ClearPlanningPreview();

	/**
	 * Quante celle l'anteprima di pianificazione disegna per un SIGNIFICATO — `#3511`. `0` per un significato che
	 * l'anteprima non disegna (`Hover`: e' il cursore).
	 *
	 * 🔑 **E' l'oracolo del reset, per ogni voce di `URTOverlayPalette::AllMeanings()`**: un test non elenca le
	 * superfici una per una (`PreviewCellsLit` lo faceva, e si dimenticava della portata), le chiede per
	 * significato. `AttackOriginAim` e `Vision` non sono insiemi di celle ma un segno solo: valgono `1` se acceso.
	 * Lo `switch` non ha `default`, cosi' un significato nuovo deve dire qui se l'anteprima lo disegna.
	 */
	int32 NumPlanningPreviewCells(ERTOverlayMeaning Meaning) const;

	/**
	 * Overlay di LEGGIBILITA': disegna ogni cella col colore della sua superficie, con marcatori distinti per
	 * «blocca il movimento» e «blocca la vista». Serve perche' in partita le celle sono tutte cilindri identici:
	 * fango, ostacoli e muri sono invisibili, e una mappa che non comunica le proprie regole contraddice il
	 * pilastro «leggibilita' tattica».
	 *
	 * E' uno **strumento di sviluppo** (si accende da `rt.Debug.DrawCells`), non la presentazione definitiva:
	 * quella richiede materiali per superficie ed e' M8/M9. Sola lettura: non decide nulla (invariante #1).
	 */
	void SetCellOverlayEnabled(bool bEnabled);
	bool IsCellOverlayEnabled() const { return bCellOverlay; }

	/**
	 * 🔑 **Il toggle della griglia: presentazione, non debug** (#1758).
	 *
	 * ⚠️ **Non e' `SetCellOverlayEnabled` e non gli somiglia**, ed e' l'unica cosa che questa coppia di
	 * funzioni deve dire chiaramente: quello accende un overlay di **debug-line** dietro
	 * `rt.Debug.DrawCells`, disegnato nel `Tick`, spento per default e dichiarato «non la presentazione
	 * definitiva»; questo accende o spegne la **geometria istanziata** che il giocatore vede sempre.
	 * `rt.Debug.DrawCells` resta, e resta uno strumento di sviluppo.
	 *
	 * 🔴 **Non ricostruisce niente, e il DoD lo pretende con un test invece che con un'ispezione**: commuta la
	 * VISIBILITA' del componente, che e' `O(1)`. Un `RebuildInstances` qui rifarebbe l'intera board a ogni
	 * pressione — su arena piena sono 7 651 celle — e soprattutto **azzererebbe lo stato del velo**
	 * (`LastVeilState` e sorelle si resettano con gli indici), quindi il primo velo successivo ridipingerebbe
	 * tutto. Un toggle di presentazione che invalida il velo non e' sola presentazione.
	 *
	 * ⛔ **Non muta `FRTMapState`, graph revision, path cache, snapshot, TurnLog o stato di rete.** Il
	 * componente e' una vista DERIVATA: spegnerlo non toglie una cella dal grafo, esattamente come nasconderla
	 * col velo non la rende intraversabile.
	 */
	void SetCellBordersVisible(bool bVisible);
	bool AreCellBordersVisible() const { return bCellBordersVisible; }

	/**
	 * #4192: la griglia e' spenta di norma sulle celle in vista (`RTGridVisibility`); questo la accende OVUNQUE finche' un tasto e'
	 * tenuto. Riscrive la maschera di ogni anello (canale 3) e marca la famiglia una volta sola. Non ricostruisce, non muove il velo.
	 */
	void SetGridShownEverywhere(bool bShow);
	bool IsGridShownEverywhere() const { return bGridShownEverywhere; }

	/** #4192: il tasto "mostra ogni bordo": la griglia su ogni cella E i lati sottili di ogni cella delle aree, insieme. */
	void SetAllHexBordersShown(bool bShow);

	/** #4192: le richieste del disegno a bordo e le loro due famiglie (`bFront`: quella senza test di profondita'). */
	FRTAreaBorderPresenter& GetAreaBorderPresenter() { return AreaBorderPresenter; }
	URTAreaBorderComponent* GetAreaBorderFamily(bool bFront) const { return bFront ? AreaBordersFront : AreaBorders; }

	/** #4192: dove sta l'istanza di una cella nello strato `Layer`, come la board la posa. `false` se l'asset non ha la cella. */
	bool PoseAreaBorderCell(const FRTCellId& Cell, ERTAreaBorderLayer Layer, FTransform& OutTransform) const;

protected:
	virtual void Tick(float DeltaSeconds) override;

	/** Disegna l'overlay di leggibilita' (debug-line): superficie, blocco del movimento, blocco della vista. */
	void DrawCellOverlay() const;

	/** Overlay di leggibilita' attivo (acceso da console, spento per default). */
	bool bCellOverlay = false;

	/**
	 * Griglia attiva. 🔑 **`true`, e il default e' un requisito del DoD di #1758, non una preferenza**: il
	 * confine fra celle e' cio' con cui si conta il movimento, quindi la board lo mostra senza che nessuno
	 * lo chieda. E' il contrario esatto di `bCellOverlay`, che nasce spento perche' e' un debug.
	 */
	bool bCellBordersVisible = true;

	/**
	 * Debug dei volumi di conoscenza attivo (acceso da `rt.Debug.Knowledge`, spento per default).
	 *
	 * ⚠️ **Dichiarato SENZA guardia, e la scelta e' la stessa di `LastRebuildCreated`**: il confine di
	 * questo strumento *«passa dall'API, non dal componente»* — lo dichiara l'intestazione di
	 * `KnowledgeVolumes` poco piu' sotto — quindi cio' che non esiste in Shipping e' il **modo di
	 * accenderlo** (`SetKnowledgeDebugEnabled`, `rt.Debug.Knowledge`), non il byte che ne ricorda lo stato.
	 *
	 * 🔴 **Con la guardia, la Shipping non compilava** (`#2395`): `RebuildInstances` lo legge e lo azzera
	 * nel proprio percorso — condiviso, non diagnostico — e quel codice non puo' portarsi dietro un `#if`
	 * senza spezzare in due il rendering. Un `bool` di un byte, sempre `false` dove nessuno puo' accenderlo,
	 * costa meno di un ramo di preprocessore in mezzo alla ricostruzione della board.
	 *
	 * ⛔ **Restano guardati l'accessore e chi lo scrive**: `IsKnowledgeDebugEnabled()` e
	 * `SetKnowledgeDebugEnabled(...)`. E' li' che il confine deve passare, ed e' li' che `G1` lo verifica —
	 * i simboli `rt.Debug.Knowledge` e `RT_KnowledgeVolume` restano **assenti** dal binario Shipping.
	 */
	bool bKnowledgeDebug = false;

	/** Disegna le linee dell'anteprima (polilinea del percorso, mira, tiro interrotto) e il playback: nessun effetto sulla logica. Le aree e il cursore sono istanze delle famiglie `AreaBorders` (#4192). */
	void DrawPlanningPreview() const;

	/** Disegna la linea di confine della vista (#3761). Nessun effetto sulla logica. */
	void DrawVisionBorder() const;

	/**
	 * Un tratto lungo ogni lato dell'elenco, sul pavimento della sua cella (#3761), nel line batcher del mondo: la linea di
	 * confine della vista. Dove sul lato sta un pannello — copertura o porta — il tratto si sposta verso il centro della
	 * cella, davanti al pannello: sul lato gli starebbe dentro. L'arco di un nemico non passa da qui: e' un'istanza (#4192).
	 */
	void DrawEdgeLines(const TArray<FRTExposedEdge>& Lati, const FColor& Colore, float Spessore) const;

	/** I lati della linea di confine (#3761). Vedi `SetVisionBorder`. */
	TArray<FRTExposedEdge> VisionBorder;

	/** Gli archi dei nemici in vista (#3762). Vedi `SetEnemyArcs`. */
	TMap<FRTCellId, FRTEnemyArcView> EnemyArcs;

	/** Quale arco chiede il giocatore (#3762). Vedi `SetEnemyArcFocus`. */
	bool bEnemyArcHover = false;
	FRTCellId EnemyArcHoveredCell;
	bool bEnemyArcInspected = false;
	FRTCellId EnemyArcInspectedCell;

	/**
	 * L'arco da disegnare adesso, o nessuno: prima il nemico sotto il cursore, poi quello ispezionato.
	 *
	 * @param OutEnemyCell se non nullo e c'e' un arco, la cella del nemico che lo possiede.
	 */
	const FRTEnemyArcView* FocusedEnemyArc(FRTCellId* OutEnemyCell = nullptr) const;

	/** Porta nello slot `EnemyArc` l'arco che si mostra adesso, o lo svuota (#4192). Lo chiamano i due setter. */
	void RefreshEnemyArcSlot();

	/** Cella sotto il cursore, impostata dal controller. */
	FRTCellId HoveredCell;

	/** Falso = niente evidenziazione (cursore fuori dalla mappa). */
	bool bHoveredValid = false;

	/**
	 * Le quattro aree d'anteprima, TIPIZZATE — `#1941`, casella 1 della sua DoD.
	 *
	 * 🔑 **Erano `TArray<FRTCellId>` nudi, e il tipo che le descrive esisteva gia'.** `FRTOverlayArea`
	 * porta il significato, la certezza e — derivato dalle celle — il piano; `URTOverlayPalette` decide
	 * colore, scala, priorita' e profondita' a partire dal significato. Finche' i produttori passavano
	 * array nudi, il significato viveva **nel punto di disegno**: `DrawPlanningPreview` lo riappiccicava a
	 * ogni ciclo, e un quinto significato sarebbe nato come un quinto ciclo invece che come un dato.
	 *
	 * ⛔ **Questo non cambia niente di osservabile, ed e' voluto.** Le stesse celle, gli stessi colori, lo
	 * stesso ordine: cio' che cambia e' che il prossimo consumatore — l'*area fill* aggregata di `#1944` —
	 * trova un tipo invece di quattro array e un lambda.
	 *
	 * ⚠️ **`Source` resta `NAME_None` e non e' una dimenticanza**: nessun chiamante ha oggi un'identita' da
	 * passare, e sceglierne una qui — unita'? azione? sistema? — sarebbe inventare una convenzione che il
	 * docstring del tipo lascia aperta. Entra col chiamante che ne ha una.
	 */
	FRTOverlayArea PreviewPathArea;
	FRTOverlayArea PreviewHitArea;
	/** Sottoinsieme di `PreviewHitArea` occupato da alleati: fuoco amico. */
	FRTOverlayArea PreviewAllyHitArea;
	/** Le stesse due aree per il bersaglio sotto il cursore (#3512): un dato a parte, `SetPreviewHoverHit`. */
	FRTOverlayArea PreviewHoverHitArea;
	FRTOverlayArea PreviewHoverAllyArea;
	/** Il ventaglio per fasce, il tratto che il residuo non paga compreso (#4155, #4199), e il costo del percorso fino a ogni cella. */
	FRTMovementFan PreviewFan;
	/** La portata dell'azione armata (`#3507`): in targeting prende il posto del ventaglio, `PreviewFan`. */
	FRTOverlayArea PreviewRangeArea;
	/**
	 * Le due aree di movimento di chi e' a fuoco (`#3750`): la normale e quella raggiunta solo correndo. Significato
	 * `Movement`, certezza `Predicted`. Non si mostrano insieme al ventaglio: lo decide l'arbitro, non l'attore.
	 */
	FRTOverlayArea PreviewFocusNormalArea;
	FRTOverlayArea PreviewFocusRunArea;
	/**
	 * La portata di una skill in hover, a tre stati (`#3750`, fetta D): tiro libero, tiro bloccato, in portata senza verdetto.
	 * Tre significati ([D-561]): `AbilityRange` (libero), `AbilityRangeBlocked`, `AbilityRangeUnverdicted` (certezza `Uncertain`).
	 * Non si mostrano insieme alla portata armata.
	 */
	FRTOverlayArea PreviewSkillFreeArea;
	FRTOverlayArea PreviewSkillBlockedArea;
	FRTOverlayArea PreviewSkillUnverdictedArea;

	/** Cella da cui parte l'attacco pianificato — post-scatto quando lo scatto si applica. */
	/**
	 * La LINEA DI TIRO INTERROTTA, e dove si interrompe — `#2742`.
	 *
	 * 🔴 **Non e' una seconda linea accanto a quella di mira.** `AttackOriginAim` disegna gia' una spezzata
	 * fra attaccante e bersaglio, ma solo quando il piano RIESCE: `OnSelect` chiama `RTPlanningPreview::Refresh`
	 * nel ramo `bReady && Reason == Ok`. Quando la traiettoria e' interrotta non c'e' piano, quindi non c'e'
	 * linea — ed e' precisamente il caso che il giocatore avrebbe bisogno di vedere.
	 *
	 * ∴ i due stati sono **mutuamente esclusivi per costruzione**: o il piano esiste e si vede la mira, o
	 * non esiste e si vede dove la linea si e' fermata. Non si sovrappongono mai.
	 *
	 * ⚠️ **`bHasPreviewSightBlock` e non l'id `PreviewSightBlockedAt`**: una cella `(0,0,0)` e' vera
	 * e sarebbe indistinguibile da «nessun blocco». E' la stessa ragione per cui `ComputeBlockerMarks` legge
	 * `bHasBlocker` invece dell'id (`#2697`).
	 */
	bool bHasPreviewSightBlock = false;

	/** L'origine della linea interrotta. */
	FRTCellId PreviewSightFrom;

	/** Dove la linea si e' fermata — `FRTLineOfSightResult::BlockedAt`, non ricalcolato. */
	FRTCellId PreviewSightBlockedAt;

	/**
	 * Celle investite dai colpi gia' risolti, mostrate durante il playback (`#2454`).
	 *
	 * ⚠️ Separato da `PreviewHitArea` **per ciclo di vita**, non per grammatica: il colore e' lo stesso
	 * `ERTOverlayMeaning::Attack`, perche' l'area colpita significa la stessa cosa prima e dopo. Ciò che
	 * cambia e' chi la spegne.
	 */
	TArray<FRTCellId> PlaybackFootprintCells;

	/** I tracer del fotogramma corrente: vedi `SetPlaybackTracers`. */
	TArray<FRTPlaybackTracer> PlaybackTracers;

	/** #3578: le cue del profilo FX consegnate dal playback. */
	TArray<FRTPlaybackCue> PlaybackCues;

	/**
	 * I colpi a struttura mostrati durante il playback (`#2828`). Stesso ciclo di vita dell'impronta: nasce
	 * col playback, muore a `FinishPlayback`.
	 */
	TArray<FRTPlaybackStructureHit> PlaybackStructureHits;

	FRTCellId PreviewAttackOrigin;
	/** Cella verso cui punta la mira (bersaglio dichiarato o cella mirata). */
	FRTCellId PreviewAttackAim;
	/** Falso = nessun attacco pianificato: origine e linea di mira restano spente. */
	bool bPreviewAttackValid = false;
	/** Vero = l'origine viene dallo scatto pianificato: prevista, non confermata (linea tratteggiata). */
	bool bPreviewOriginPredicted = false;

	/** Vero se qualcosa va disegnato: evita di tenere il Tick acceso su un actor che non mostra nulla. */
	bool HasAnythingToDraw() const;
	/**
	 * Ricostruisce la vista a ogni costruzione dell'actor: apertura del livello, spostamento, undo, spawn.
	 * Le istanze ISM sono una vista DERIVATA dall'asset (autorevole): senza questo, riaprendo il livello la
	 * griglia non viene ridisegnata e InstanceCells resta vuoto (il click non saprebbe piu' a quale cella
	 * corrisponde un'istanza).
	 */
	virtual void OnConstruction(const FTransform& Transform) override;

#if WITH_EDITOR
	/** Aggiorna la vista quando si cambia asset, layer, dimensioni o mesh dal pannello Details. */
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;

	/**
	 * Map Check: le segnalazioni che riguardano il LIVELLO e non un singolo marker — nessun attore mappa,
	 * piu' di uno, oppure nessun asset assegnato.
	 *
	 * ⚠️ **Le emette questo attore e non gli `ARTSpawnPoint`**: sono fatti del livello, e un livello con
	 * quattro marker le ripeterebbe quattro volte. Le regole restano di `URTMapTemplateLibrary`, che e' anche
	 * cio' che i test esercitano headless: qui si chiede il verdetto e si sceglie quale parte pubblicare.
	 */
	virtual void CheckForErrors() override;

	/** Disiscrive dall'asset prima della distruzione (nessun delegate pendente su un actor morto). */
	virtual void BeginDestroy() override;

	/**
	 * Si iscrive alle notifiche dell'asset mostrato (undo/redo): l'actor non fa parte di quelle transazioni,
	 * quindi senza notifica continuerebbe a mostrare lo stato precedente finche' qualcos'altro non lo forza.
	 * Idempotente: rifa' il bind solo se MapAsset e' cambiato.
	 */
	void BindToMapAsset();
	void UnbindFromMapAsset();

	/** Asset a cui siamo attualmente iscritti (puo' cambiare quando si riassegna MapAsset). */
	TWeakObjectPtr<URTHexMapAsset> BoundAsset;
	FDelegateHandle MapChangedHandle;
#endif

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RefactorTactics|HexMap")
	TObjectPtr<UInstancedStaticMeshComponent> Cells;

	/**
	 * Rilievo che mostra il COSTO di attraversamento: un blocco alto quanto il sovrapprezzo della cella.
	 *
	 * **Collisione disabilitata, e non e' un dettaglio.** Il raycast di selezione valida il COMPONENTE
	 * (`IsPickOnSelectableCell`, dal 2026-08-12 — prima confrontava l'actor, e un colpo qui produceva una
	 * cella valida e SBAGLIATA: era il difetto di `#588`). Oggi un colpo su questa geometria non sbaglia
	 * cella, viene **scartato**: la risoluzione ripiega sul piano del layer e si perde la precisione del
	 * colpo sulla mesh delle celle. Non e' piu' «dipinge dove non ho cliccato», ma resta una degradazione
	 * silenziosa, e per una geometria di sola lettura non c'e' niente da guadagnarci.
	 *
	 * E' la stessa ragione per cui i piani di contesto di `Focus` non diventano istanze.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RefactorTactics|HexMap")
	TObjectPtr<UInstancedStaticMeshComponent> Relief;

	/**
	 * Volume della SUPERFICIE (`#2936`): il terzo canale con cui una cella dice cosa e', dopo il colore e il
	 * glifo inciso. Oggi lo porta il solo fumo — `URTHexLibrary::SurfaceVolumeFor` e' l'unica autorita' sulla
	 * forma, e le altre otto superfici restituiscono zero.
	 *
	 * ⛔ **Famiglia PROPRIA e non dentro `Blockers`**, e non e' una preferenza: quella e' costruita dai flag
	 * `bBlocksLineOfSight` / `bBlocksMovement`, che il fumo **non ha** — non interrompe la linea, ne cappa la
	 * portata a 2. Metterlo li' conflaterebbe due regole che il gioco tiene distinte, e il primo a pagarlo
	 * sarebbe il test che conta i volumi di blocco.
	 *
	 * ⛔ E non dentro `Relief`, che misura il **costo di movimento**: il fumo costa 1 come il pavimento.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RefactorTactics|HexMap")
	TObjectPtr<UInstancedStaticMeshComponent> SurfaceVolumes;

	/**
	 * La NEBBIA ([D-520] (5), #3760): una colonna esagonale traslucida per cella, dal fondo del disco fino al piano
	 * sopra, su ogni cella che la squadra non vede adesso — ricordata o mai vista. Una istanza per cella, nello stesso
	 * ordine di `Cells`: la colonna `I` e' la cella `InstanceCells[I]`, e la nebbia e' il complemento di quanto il suo
	 * disco e' osservato. Vedi `WriteFog`.
	 *
	 * ⛔ Nessuna collisione: la nebbia non ruba il click o l'hover alla cella sotto di lei.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RefactorTactics|HexMap")
	TObjectPtr<UInstancedStaticMeshComponent> FogVolumes;

	/**
	 * Volumi delle due regole di blocco: dove non si passa, e dove non si vede attraverso.
	 *
	 * **Un solo componente per due forme**, e non e' un compromesso: un ISM porta una sola `StaticMesh`, ma le
	 * ISTANZE hanno scale indipendenti — e qui la forma *e'* la scala. Un cilindro stretto e alto legge come
	 * colonna, uno largo e basso come lastra. Due componenti avrebbero dato due mesh diverse al prezzo di due
	 * cicli di vita da tenere allineati, per una differenza che la scala gia' produce.
	 *
	 * Le due forme sono **concentriche e annidate** con i canali gia' presenti — contorno di superficie 0.85,
	 * lastra della vista 0.75, rilievo del costo 0.60, colonna del blocco 0.40 — cosi' una cella che dice tre
	 * cose le mostra tutte e tre invece di sovrapporle.
	 *
	 * `NoCollision` per la stessa ragione di `Relief`: il raycast valida il componente, quindi un colpo qui
	 * verrebbe scartato e la risoluzione ripiegherebbe sul piano — nessun errore, ma precisione persa.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RefactorTactics|HexMap")
	TObjectPtr<UInstancedStaticMeshComponent> Blockers;

	/**
	 * Il CORPO sotto una superficie: il volume che `URTStructuralBodyLibrary::DeriveBodies` calcola da
	 * `FRTHexCellData::BodyFill` (`#1865`).
	 *
	 * 🔑 **Una famiglia sua e non un riuso di `Cells`**, perche' risponde a una domanda diversa: `Cells` e' il
	 * pavimento su cui si gioca — ha collisione, e' il proxy di click della selezione, e porta il colore della
	 * superficie — mentre questo e' cio' che si vede **sotto** e non si calpesta. Metterli insieme darebbe al
	 * corpo la collisione della cella, e un click sul fianco di una collina selezionerebbe una cella che il
	 * giocatore non sta guardando.
	 *
	 * ⛔ **Nessuna collisione, nessun custom data**: non e' terreno, non entra nel velo, non e' selezionabile.
	 * E' geometria che riempie un vuoto visivo.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RefactorTactics|HexMap")
	TObjectPtr<UInstancedStaticMeshComponent> StructuralBodies;

	/**
	 * Pannelli su BORDO: coperture e porte. Sono l'unica cosa della mappa che non appartiene a una cella ma a
	 * un **lato**, e l'overlay a cerchi centrati non poteva dirle — da che lato si e' riparati e' cio' che
	 * decide se una posizione e' buona.
	 *
	 * Ha una **mesh propria** (cubo) e non condivide quella dei blocchi, ed e' l'unico caso in cui un secondo
	 * componente e' giustificato: un pannello non e' un cilindro schiacciato, e nessuna scala trasforma l'uno
	 * nell'altro. Dove la scala bastava — colonna contro lastra — `Blockers` resta un componente solo.
	 *
	 * `NoCollision` come gli altri: il raycast valida il componente, e un colpo qui verrebbe scartato.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RefactorTactics|HexMap")
	TObjectPtr<UInstancedStaticMeshComponent> EdgeFeatures;

	/**
	 * Il GLIFO di superficie (`#956`, `D-183`): il secondo canale della board, colore E forma.
	 *
	 * **Quattro componenti e non uno**, perche' un ISM porta una sola mesh e i quattro segni sono quattro
	 * mesh — una per conteggio di anelli. L'indice e' `RingCount - 1`.
	 *
	 * Portano custom data come `Cells`, e sono gli unici due a farlo: il colore del glifo e' una costante
	 * scura, mentre rilievo, blocchi e bordi restano col materiale di default per la ragione gia' scritta
	 * sopra — tingerli direbbe una cosa falsa.
	 *
	 * `NoCollision` e `CastShadow = false` come gli altri tre: sono strumenti di lettura, non scenografia.
	 */
	// ⚠️ Niente `BlueprintReadOnly`: UHT rifiuta un array statico esposto a Blueprint. Resta `VisibleAnywhere`,
	// che e' cio' che serve — questi componenti si guardano nel dettaglio dell'attore, non si leggono da BP.
	UPROPERTY(VisibleAnywhere, Category = "RefactorTactics|HexMap")
	TObjectPtr<UInstancedStaticMeshComponent> SurfaceGlyphs[4];

	/**
	 * 🔑 **La GRIGLIA: il confine fra due celle, in partita e senza comando console** (#1758).
	 *
	 * 🔴 **Il difetto che chiude non e' «manca un colore».** Il colore di superficie in partita esisteva gia'
	 * — `Cells` lo porta per istanza dal 2026-08-23 — ma due celle adiacenti della STESSA superficie restano
	 * due prismi dello stesso colore appoggiati l'uno all'altro: il colore non dice **dove finisce una**. Su
	 * un gioco in cui il costo si conta in celle, chi non vede il confine non puo' contare il movimento.
	 * Superficie e confine sono due canali diversi, e la board ne aveva uno solo.
	 *
	 * ⚠️ **Porta custom data come `Cells` e `SurfaceGlyphs`, e per la stessa ragione**: senza, il velo
	 * potrebbe solo NASCONDERE il bordo, e ricordo e osservazione diventerebbero indistinguibili sulla
	 * griglia — lo stesso buco che `Relief`, `Blockers` ed `EdgeFeatures` hanno per costruzione.
	 *
	 * ⚠️ **Il colore e' la costante scura del glifo, non la tavolozza delle superfici** ([D-183]): il bordo
	 * appartiene al registro «segno inciso», e tingerlo come il terreno raddoppierebbe il canale che esiste
	 * gia' invece di aggiungerne uno.
	 *
	 * `NoCollision` e `CastShadow = false` come le altre famiglie di lettura: il raycast di selezione valida
	 * il COMPONENTE (`IsPickOnSelectableCell`), quindi un colpo qui verrebbe scartato — e un bordo che
	 * proiettasse ombra disegnerebbe una seconda griglia sfalsata sulla board.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RefactorTactics|HexMap")
	TObjectPtr<UInstancedStaticMeshComponent> CellBorders;

	/**
	 * #4192: le due famiglie delle aree a bordo, dietro e davanti alle unita' (lo decide `URTOverlayPalette::DrawsThroughUnits`).
	 * Le tiene in vita questa classe; le posa `AreaBorderPresenter`, che non ricostruisce niente della board.
	 */
	UPROPERTY(VisibleAnywhere, Category = "RefactorTactics|HexMap")
	TObjectPtr<URTAreaBorderComponent> AreaBorders;
	UPROPERTY(VisibleAnywhere, Category = "RefactorTactics|HexMap")
	TObjectPtr<URTAreaBorderComponent> AreaBordersFront;
	FRTAreaBorderPresenter AreaBorderPresenter;

	/**
	 * 🔴 **I volumi di conoscenza: uno strumento di ISPEZIONE, e l'unico componente della board che disegna
	 * cio' che la squadra NON sa.**
	 *
	 * Rende leggibili in ALTEZZA i tre stati che `ApplyKnowledgeVeil` rende in colore e presenza —
	 * `3/3` osservata, `2/3` ricordata, `1/3` mai vista. E' il canale FORMA che [D-146] chiede accanto al
	 * colore, applicato alla conoscenza invece che alla superficie.
	 *
	 * ⛔ **Perche' non contraddice [D-225], che dichiara «mai vista: non si disegna».** Quella decisione ha
	 * per attore il GIOCATORE, e vieta la «mappa nera» a schermo in partita. Qui l'attore e' chi sviluppa, e
	 * vedere cio' che il giocatore non vede e' il mestiere di un debug.
	 *
	 * ⚠️ **Il confine passa dall'API, non dal componente, e la ragione e' un vincolo di UHT**: una
	 * `UPROPERTY` non puo' stare dentro `#if !UE_BUILD_SHIPPING` — *«must not be inside preprocessor blocks,
	 * except for WITH_EDITORONLY_DATA»* — e `WITH_EDITORONLY_DATA` sarebbe sbagliato, perche' questo
	 * strumento deve funzionare anche in una build Development cooked, dove vale `0`. Quindi il componente
	 * esiste sempre, **vuoto e invisibile**, mentre `SetKnowledgeDebugEnabled` — l'unica cosa che lo popola —
	 * non esiste in Shipping. Un ISM senza mesh e senza istanze non disegna niente e non costa niente: cio'
	 * che va tolto e' il modo di riempirlo.
	 *
	 * ⚠️ **E il confinamento lo verifica la BUILD, non un test**, perche' nessun test puo' misurarlo: una
	 * suite gira in Development, dove il simbolo c'e' per definizione, e un test che ne constatasse la
	 * presenza non direbbe nulla su Shipping. L'oracolo e' il gate `G1` del DoD v0.1 — compilare il target
	 * Shipping, dove anche `WITH_DEV_AUTOMATION_TESTS` vale `0`.
	 *
	 * ✅ **Fatto il 2026-08-29, e con l'oracolo giusto**: `Result: Succeeded`, e poi le stringhe cercate nei
	 * due binari — `rt.Debug.Knowledge` e `RT_KnowledgeVolume` **assenti** dallo Shipping, presenti nel DLL
	 * di Development. Una build che passa proverebbe solo che il codice compila; e' l'assenza del simbolo a
	 * provare che non e' stato spedito. Il dettaglio, con il suo controllo di sanita', sta in
	 * `Map/Vision/RTKnowledgeDebugConsole.cpp`.
	 *
	 * ⌫ **QUESTA RIGA DICEVA CHE «NON partecipa a `RebuildInstances`», e dal 2026-09-04 e' falsa.** `#2222`
	 * (`81ef73d4`) ha aggiunto a `RebuildInstances` il ramo che **azzera** questi volumi, perche' erano
	 * l'unica famiglia che sopravviveva alla ricostruzione e lasciava appesi i prismi della board
	 * precedente. Il `.cpp` lo dichiara — *«l'OTTAVA famiglia, ed era l'unica che sopravviveva a questa
	 * funzione»* — e per cinque giorni ha detto il contrario di questa intestazione. Corretto il 2026-09-09
	 * durante `#2395`. **Cio' che resta vero e' il seguito**: non vengono RICOSTRUITI, e la ragione e'
	 * quella scritta qui sotto.
	 *
	 * ⚠️ **Non viene RIPOPOLATO da `RebuildInstances`, ed e' una scelta contro un difetto noto.** Le altre cinque
	 * famiglie hanno array paralleli (`InstanceCells`, `…BaseScale`, `Last…VeilState`) che un
	 * `RebuildInstances` di mezzo lascia stantii — l'header di `ApplyKnowledgeVeil` lo dichiara: *«celle
	 * velate SBAGLIATE, un difetto che si legge come "problema grafico" per settimane»*. Questo componente si
	 * **ricostruisce da zero** a ogni chiamata, quindi non ha indici da tenere allineati e non puo' entrare
	 * in quello stato. Costa piu' CPU di un aggiornamento incrementale: e' debug, e la correttezza vale piu'
	 * della frequenza.
	 *
	 * ⚠️ **Il buco che colma, e che oggi non ha altro rimedio.** Su `Relief`, `Blockers` ed `EdgeFeatures` il
	 * velo *«NASCONDE e basta, non attenua»* perche' non portano custom data: ricordo e osservazione sono
	 * **indistinguibili**. L'altezza non passa dal materiale, quindi li distingue dove il colore non arriva.
	 */
	UPROPERTY(VisibleAnywhere, Category = "RefactorTactics|HexMap")
	TObjectPtr<UInstancedStaticMeshComponent> KnowledgeVolumes;

#if WITH_EDITORONLY_DATA
	/**
	 * Le coordinate incise sul pavimento (#1920). **Solo editor**, e non e' un ottavo ISM.
	 *
	 * 🔑 **Perche' un `ULineBatchComponent` e non un disegno per frame.** La GEOMETRIA (i punti di ogni
	 * stroke) si calcola una volta, quando la mappa cambia, invece che a ogni frame come farebbe un
	 * `DrawDebugLine` posato da `Tick` — il ricalcolo per evento che #711 ha gia' pagato, un costo che
	 * nessun test misura e che si scopre solo quando il viewport smette di seguire il mouse.
	 *
	 * ⚠️ **Non e' pero' un vantaggio assoluto sul costo PER FRAME.** `ULineBatchComponent::TickComponent`
	 * scorre comunque tutte le linee registrate a ogni frame, e la sua scene proxy le riemette al PDI per
	 * ogni vista: disegnare `N` linee resta `O(N)` a ogni frame, qui come con `DrawDebugLine`. Cio' che si
	 * evita e' il costo di RICOSTRUIRE quell'`N` — l'iterazione su celle/glifi/stroke di
	 * `RebuildCoordinateLabels` — a ogni frame invece che a ogni cambiamento della mappa.
	 *
	 * ⚠️ Le sette famiglie di ISM sono canali di lettura DELLA PARTITA. Questo no: in una build di gioco
	 * il componente non esiste, e si verifica per assenza.
	 *
	 * ⚠️ **`WITH_EDITORONLY_DATA` e non `WITH_EDITOR`, per la `UPROPERTY`**: UHT rifiuta una `UPROPERTY`
	 * dentro `WITH_EDITOR` — *«UProperties should not be wrapped by WITH_EDITOR, use WITH_EDITORONLY_DATA
	 * instead»* — mentre la funzione sotto, che non e' una `UPROPERTY`, resta sotto `WITH_EDITOR` come nel
	 * resto del file. Le due macro coincidono per i target di questo progetto (Editor vs Game), quindi il
	 * confine «solo editor» e' lo stesso.
	 */
	UPROPERTY(VisibleAnywhere, Category = "RefactorTactics|HexMap")
	TObjectPtr<class ULineBatchComponent> CoordinateLabels;
#endif

#if WITH_EDITOR
	/** Ridisegna le terne di tutte le celle. Nessuna decisione: consuma `BuildCellLabel`. */
	void RebuildCoordinateLabels();
#endif

	/**
	 * Mapping instance index -> FRTCellId (per selezione/debug). Stato DERIVATO, non serializzato:
	 * viene rigenerato da RebuildInstances a ogni costruzione dell'actor.
	 */
	/** Contatore dell'ultima ricostruzione (`#1865`): quante istanze sono state create, non aggiornate. */
	int32 LastRebuildCreated = 0;

	TArray<FRTCellId> InstanceCells;

	/**
	 * La scala PIENA di ogni istanza di `Cells`, per indice. Stato DERIVATO come `InstanceCells`.
	 *
	 * ⚠️ Serve perche' il velo nasconde portando la scala a zero, e da una scala **gia'** a zero non si
	 * risale a quella piena: senza questo array il primo `ApplyKnowledgeVeil` sarebbe irreversibile, e la
	 * cella tornata visibile resterebbe invisibile per sempre.
	 */
	TArray<FVector> InstanceBaseScale;

	/**
	 * Mapping instance index -> `FRTCellId` per i QUATTRO componenti dei glifi, e le loro scale piene.
	 * Stato DERIVATO, rigenerato da `RebuildInstances`.
	 *
	 * ⚠️ Esistono perche' i glifi hanno un'indicizzazione PROPRIA: il glifo `N` non e' la cella `N`, dato che
	 * cinque superfici su nove non ne ricevono nessuno (`SurfaceRingCount` restituisce zero). Velare la corona
	 * riusando gli indici di `InstanceCells` colpirebbe la cella sbagliata — e il difetto sarebbe silenzioso,
	 * perche' il conteggio delle istanze velate tornerebbe giusto.
	 */
	TArray<FRTCellId> GlyphCells[4];
	TArray<FVector> GlyphBaseScale[4];

	/**
	 * Gli stessi array per la griglia. **Un'istanza per cella, uno-a-uno con `InstanceCells`** — a differenza
	 * di `Relief`/`Blockers`/`EdgeFeatures`, che saltano celle o ne aggiungono due.
	 *
	 * ⚠️ **Restano array propri e non si riusa `InstanceCells`**, nonostante l'uno-a-uno: il giorno in cui il
	 * bordo saltasse una cella — un layer filtrato, una superficie senza griglia — gli indici divergerebbero
	 * e il velo colpirebbe la cella sbagliata **senza che nessun conteggio se ne accorga**. E' precisamente
	 * il difetto che l'header di `GlyphCells` documenta per i glifi.
	 */
	TArray<FRTCellId> BorderCells;
	TArray<FVector> BorderBaseScale;
	TArray<uint8> LastBorderVeilState;

	/**
	 * Gli stessi due array per le TRE famiglie di geometria che non sono ne' il disco ne' il glifo: il rilievo
	 * del costo, i volumi di blocco vista/movimento e i pannelli di bordo (coperture e porte).
	 *
	 * ⚠️ La loro indicizzazione non e' quella delle celle **e non e' nemmeno uno-a-uno**: `Relief` salta il
	 * pavimento, `Blockers` puo' aggiungere DUE istanze sulla stessa cella — lastra e colonna insieme — ed
	 * `EdgeFeatures` una per copertura e una per porta. Ecco perche' la cella si registra per ISTANZA e non
	 * si ricava: senza, il velo colpirebbe la geometria di un'altra cella.
	 */
	TArray<FRTCellId> ReliefCells;
	TArray<FVector> ReliefBaseScale;
	TArray<uint8> LastReliefVeilState;
	TArray<FRTCellId> SurfaceVolumeCells;
	TArray<FVector> SurfaceVolumeBaseScale;
	TArray<uint8> LastSurfaceVolumeVeilState;
	/** La nebbia (#3760): la scala piena di ogni colonna, e quanta nebbia vi e' scritta (`-1` mai scritta). */
	TArray<FVector> FogBaseScale;
	TArray<float> FogShown;
	TArray<FRTCellId> BlockerCells;
	TArray<FVector> BlockerBaseScale;
	TArray<uint8> LastBlockerVeilState;
	TArray<FRTCellId> EdgeFeatureCells;
	/**
	 * L'ALTRA cella del bordo di ogni pannello, parallela a `EdgeFeatureCells` (`#3691`, [D-502] punto (d)).
	 *
	 * 🔴 **Un pannello di bordo sta fra due celle, e il velo ne guardava una sola**: quella che dichiara la
	 * copertura o la porta. Chi stava davanti a un muro non lo vedeva, se dietro non aveva mai guardato.
	 * Da D-502 il pannello si nasconde solo se la squadra non ha mai visto **nessuna** delle due celle.
	 *
	 * ⚠️ Per un muro interno, che sta dentro una cella e non su un bordo, l'altra cella e' la cella stessa:
	 * il velo resta quello di prima.
	 */
	TArray<FRTCellId> EdgeFeatureOtherCells;
	TArray<FVector> EdgeFeatureBaseScale;
	/** #3760: vedi `SetVeilMemoryAttenuatedForTest`. */
	bool bVeilMemoryAttenuatedForTest = false;
	TArray<uint8> LastEdgeFeatureVeilState;

	/**
	 * 🔴 **La mappatura del CORPO STRUTTURALE, che mancava** (`#2731`).
	 *
	 * Fino al 2026-09-10 `StructuralBodies` era **l'unica famiglia visiva che `ApplyKnowledgeVeil` non
	 * poteva nascondere**, e la ragione era strutturale invece che una dimenticanza di una riga: il suo sito
	 * di `AddInstance` non registrava niente, quindi non esisteva nessun indice da velare. `BodyCells` non
	 * compariva da nessuna parte nel repository.
	 *
	 * ⛔ **La conseguenza era un leak, non un difetto estetico**: su una mappa le cui celle dichiarano
	 * `BodyFill != None`, un giocatore vedeva il **volume solido sotto celle che la sua squadra non aveva
	 * mai osservato** — la geometria che [D-225] dichiara di non disegnare. E' la forma esatta del difetto
	 * che il commento in `ApplyKnowledgeVeil` chiama *«il piu' grave che questa funzione poteva avere»* per
	 * le tre famiglie corrette allora; questa non c'era ancora.
	 *
	 * ⚠️ **E nessun test poteva vederlo**: `GetVeilCounts` legge il solo `Cells`, quindi la copertura era
	 * cieca per costruzione su tutte le famiglie tranne la prima. Il guardiano che lo prende ora non e' una
	 * lista di famiglie da tenere aggiornata — sarebbe la stessa dimenticanza un livello piu' su — ma
	 * `Veil.EveryInstanceFamilyDisappearsUnderAnEmptyKnowledge`, che **enumera i componenti** e chiede a
	 * ciascuno quante istanze restino disegnate sotto una conoscenza vuota. Una decima famiglia si presenta
	 * da sola.
	 */
	TArray<FRTCellId> BodyCells;
	TArray<FVector> BodyBaseScale;
	TArray<uint8> LastBodyVeilState;

	/**
	 * Lo stato che il velo ha SCRITTO per ultimo su ogni istanza: `0` nascosta, `1` ricordata, `2` accesa —
	 * `0xFF` quando non e' mai stato scritto. Stato DERIVATO, azzerato da `RebuildInstances` insieme agli
	 * indici a cui si riferisce.
	 *
	 * ⚠️ **Non e' un'ottimizzazione preventiva: e' la risposta a una misura.** Riscrivere tutte le istanze a
	 * ogni velo costa **~2,2 s** su arena piena (7 651 celle; 2 624 ms alla prima misura, 2 160 ms sulla suite
	 * del 2026-08-28 — la macchina sposta il numero, non l'ordine di grandezza), contro un budget di
	 * due refresh per turno. Fra due refresh consecutivi pero' cambia solo il bordo del cono, quindi il
	 * lavoro utile e' una frazione minima del totale: si tocca cio' che cambia, e il resto si salta.
	 */
	TArray<uint8> LastVeilState;

	/** #3632 — vista strategica di chi guarda, come l'ha dichiarata `SyncStrategicPresentation`. */
	bool bStrategicPresentation = false;

	/** #3679 — il piano attivo di chi guarda, come l'ha dichiarato `SyncActiveLayerPresentation`. */
	int32 PresentedActiveLayer = 0;

	/** #3679 — vero dopo la prima `SyncActiveLayerPresentation`: prima, la board si vede come senza trattamento. */
	bool bLayerPresentationApplied = false;

	/** #3679 — le leve con cui il trattamento e' stato scritto: se cambiano in console, si riscrive. */
	FRTLayerPresentationTuning AppliedLayerTuning;

	/** #3679 — scrive il trattamento di `PresentedActiveLayer` su tutte le famiglie che lo ricevono. */
	void ApplyLayerPresentation();

	/** #3706 — mette `VolumeMaterial` sulle famiglie dei volumi. Dopo ogni `SetStaticMesh`, che riporta gli slot alla mesh. */
	void ApplyVolumeMaterial();

	/**
	 * #3706 — l'istanza di `VolumeMaterial` dei pannelli di bordo: stesso grafo, ma col colore proprio del cubo dei
	 * pannelli invece che dei prismi (`RTLayerPresentation::VolumeOwnColor`).
	 */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> EdgePanelVolumeMaterial;

	/**
	 * #3760, seduta `U89` — l'istanza di `VolumeMaterial` del RILIEVO del costo, col suo colore proprio, un grigio chiaro.
	 * Vedi `VolumeMaterial` e `ApplyVolumeMaterial`.
	 */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> ReliefVolumeMaterial;

	/**
	 * #3760, seduta `U89` — l'istanza di `VolumeMaterial` dei VOLUMI DI SUPERFICIE, col colore della superficie che li
	 * porta: oggi il solo fumo (`URTHexLibrary::SurfaceVolumeFor`). Vedi `ApplyVolumeMaterial`.
	 */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> SurfaceVolumeMaterial;

	/** #3760, seduta `U89` — l'istanza di `VolumeMaterial` della NEBBIA, col suo grigio freddo. Vedi `ApplyVolumeMaterial`. */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> FogVolumeMaterial;

	/** #3704 — la mappa disegnata ha piu' di un piano: lo misura `ApplyLayerPresentation`, sulle istanze. */
	bool bPresentationMultiLayer = false;

	/**
	 * #3704 — il colore di base del bordo di una cella ([D-508]): nero sul piano attivo, bianco sopra, viola sotto. Il velo
	 * lo moltiplica per il suo fattore. Prima che chi guarda dica il suo piano, e su una mappa a un piano, e' il grigio
	 * scuro di sempre.
	 */
	FLinearColor BorderBaseColorFor(const FRTCellId& Cell) const;

	/**
	 * #3632 — il fattore di separazione con cui le istanze sono POSATE. Lo scrive solo una ricostruzione intera (o la
	 * prima): una parziale ripone le sue famiglie a questo fattore, cosi' la board non resta mai mista. Si conserva
	 * il fattore e non la quota: la base (asset o actor) resta quella corrente. `-1` finche' non e' posata.
	 */
	float AppliedLayerSeparation = -1.f;

	/**
	 * #3632 — la quota che `SyncStrategicPresentation` ha visto l'ultima volta, cioe' quella a cui chi posa le unita'
	 * le ha posate. Distinta dalla quota posata perche' una ricostruzione intera esterna puo'
	 * cambiare la quota posata fra due giri, e le unita' vanno riposate lo stesso. `-1` prima del primo giro.
	 */
	float LastSyncedLayerHeight = -1.f;
	TArray<uint8> LastGlyphVeilState[4];

	/**
	 * La `URTHexMapAsset::Revision` su cui le istanze derivate sono state costruite (`#2894`).
	 *
	 * 🔴 **Esiste perche' senza di lui una superficie creata IN PARTITA non cambiava niente a schermo.** Il
	 * colore di una cella vive nel `CustomData` delle istanze e lo scrive `RebuildInstances`, che aveva **due
	 * chiamanti e sono entrambi `OnConstruction`**: `Action.Ignite`, `Action.CreateWater` e
	 * `Hero.Muiren.MistVeil` cambiavano il terreno, la simulazione ne teneva conto, e chi guardava non vedeva
	 * nulla.
	 *
	 * ⛔ **Non e' una cache della superficie, ed e' la differenza che conta**: `SurfaceForCell` continua a
	 * rileggere dall'asset, e resta l'unica verita' sul colore. Qui c'e' un **numero di versione**, cioe' la
	 * domanda «e' cambiato qualcosa?» — non una copia del dato, che sarebbe la seconda verita' che il
	 * commento di `SurfaceForCell` dichiara di voler evitare.
	 *
	 * ⚠️ `INDEX_NONE` significa «mai sincronizzato»: la prima velatura ricostruisce sempre, e il caso non si
	 * confonde con la `Revision 0` di un asset appena creato.
	 */
	int32 LastSyncedMapRevision = INDEX_NONE;

	/** Vedi `LastRepaintTouchedInstances()`. Contatore di evento, azzerato a ogni `RepaintCells`. */
	int32 LastRepaintTouched = 0;

	/**
	 * Cio' che i pannelli di bordo disegnano, letto dall'asset all'ultima ricostruzione di `EdgeFeatures`
	 * (`#3687`): coperture, porte e muri interni, in forma piatta e confrontabile.
	 *
	 * 🔴 **Esiste perche' i bordi cambiano in partita e il riallineamento di fine turno non lo sapeva.**
	 * `ApplyStructureDamage` abbatte un muro, `AddCover` ne erige uno, `SetDoorState` apre una porta: tutti
	 * passano da `AddOrUpdateCell` e muovono `Revision`, ma il blocco che segue la revisione dentro
	 * `ApplyKnowledgeVeil` ricostruiva solo le famiglie della superficie. Il muro abbattuto restava in piedi
	 * fino al `Tab`, l'unica ricostruzione completa a runtime.
	 *
	 * ⚠️ **Una copia esatta e non un hash**: una collisione rimetterebbe in piedi, in silenzio, proprio il
	 * difetto che questo campo chiude. I bordi sono sparsi, quindi la copia costa poco.
	 *
	 * ⛔ **Non e' una cache dei bordi**: `RebuildInstances` continua a leggere dall'asset. Qui c'e' solo la
	 * risposta a «i bordi sono cambiati?», come `LastSyncedMapRevision` lo e' per la revisione.
	 */
	TArray<int32> EdgeLayoutAtLastBuild;

	/** Scrive in `Out` la forma piatta dei bordi dell'asset: vedi `EdgeLayoutAtLastBuild`. */
	void CollectEdgeLayout(TArray<int32>& Out) const;

	/**
	 * Il componente dei ghost della timeline (`#172`). Vedi `SetPlanPreview`.
	 *
	 * ⚠️ **Non partecipa a `RebuildInstances`**, e non e' la svista che `#2222` aveva trovato sui volumi di
	 * conoscenza: quelli sopravvivevano a una ricostruzione della board restando appesi su celle diventate
	 * altre celle. Qui il contenuto e' il PIANO CORRENTE, che non deriva dall'asset e che il produttore
	 * riscrive a ogni refresh dell'anteprima — una board ricostruita sotto un piano vivo riceve i ghost nuovi
	 * al primo refresh, e quello arriva prima di qualunque fotogramma utile.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RefactorTactics|HexMap",
		meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UInstancedStaticMeshComponent> PlanGhosts;

	/**
	 * ➕ **Il contorno dei ghost** ([D-508], #3704): uno per ghost, alla stessa posa, del colore del piano della sua cella
	 * rispetto a quello attivo. Il riempimento resta il colore della certezza. Nascosto su una mappa a un piano.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RefactorTactics|HexMap",
		meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UInstancedStaticMeshComponent> PlanGhostBorders;

	/** #3704 — riscrive il colore dei contorni dei ghost dal piano attivo presentato. */
	void ApplyPlanGhostBorderColors();

	/** La cella di ogni ghost, per indice. Stato DERIVATO, riscritto da `SetPlanPreview`. */
	TArray<FRTCellId> PlanGhostCells;

	/** La timeline ricevuta da `SetPlanPreview`. Vedi `GetPlanPreview`. */
	FRTPlanPreview LastPlanPreview;

	/** Il colore che rende un livello di certezza. Vedi `SetPlanPreview`. */
	static FLinearColor GhostColorForCertainty(ERTIntentCertainty Certainty);

	/**
	 * Cambia ogni volta che la mappatura cella→istanza puo' essersi mossa: una ricostruzione, oppure un
	 * `RepaintCells` che ha aggiunto o rimosso un glifo.
	 *
	 * 🔑 **Serve a pagare il guardiano UNA volta per mappatura invece che a ogni velo.** `VerifyMappingIdentity`
	 * e' `O(N)` con una lettura di trasformata per istanza — lo stesso ordine del velo stesso, quindi
	 * raddoppierebbe il costo di una funzione che gira due volte per turno e a ogni passo di playback.
	 * Verificarlo quando la mappatura cambia coglie comunque ogni rimescolamento: una permutazione non nasce
	 * fra un velo e l'altro se nessuno ha toccato le istanze.
	 */
	int32 VeilMappingRevision = 0;

	/** L'ultima `VeilMappingRevision` per cui il guardiano caro e' passato. Vedi sopra. */
	int32 LastVerifiedMappingRevision = INDEX_NONE;

	/**
	 * 🔴 **Rimuove l'istanza `Index` dal componente E dai suoi array paralleli, con la STESSA semantica di
	 * indice** — `#2761`.
	 *
	 * ⚠️ **`RemoveInstance` non ha una sola semantica, e questa e' la trappola che l'issue prevedeva.**
	 * `UInstancedStaticMeshComponent::RemoveInstanceInternal` sceglie a runtime fra `RemoveAt` — gli indici
	 * successivi scalano di uno — e `RemoveAtSwap` — l'ULTIMA istanza prende il posto liberato — e la scelta
	 * dipende da tre cose, di cui una e' una **console variable**:
	 *
	 *     bUseRemoveAtSwap = bForceRemoveAtSwap || bSupportRemoveAtSwap
	 *                     || r.InstancedStaticMeshes.ForceRemoveAtSwap != 0
	 *
	 * ∴ un array parallelo che ricopiasse **una** delle due semantiche resterebbe allineato finche' nessuno
	 * tocca quella CVar, e si disallineerebbe in silenzio il giorno in cui qualcuno la accende — con l'esito
	 * che il commento di `VeilInstances` gia' descrive: *«non un crash ma celle velate SBAGLIATE»*. Questa
	 * funzione **chiede al componente** invece di assumere, e `HexMapActor.PerCellRemovalMirrorsTheEngine` la
	 * misura sotto entrambe.
	 */
	static bool RemoveInstanceMirrored(UInstancedStaticMeshComponent* Component, int32 Index,
		TArray<FRTCellId>& CellsOfInstance, TArray<FVector>& BaseScale, TArray<uint8>* LastState,
		TArray<float>* DisplayFactor);

	/** Vero se questo componente rimuove con `RemoveAtSwap`. Vedi `RemoveInstanceMirrored`. */
	static bool UsesRemoveAtSwap(const UInstancedStaticMeshComponent* Component);

	/**
	 * Monta il glifo di `Id` sull'anello dato, con gli array paralleli al seguito. Vero se l'ha montato.
	 *
	 * ⚠️ **Ripete la formula di `RebuildInstances` invece di chiamarla**, ed e' il debito che questo
	 * percorso porta: due siti che posano la stessa istanza possono divergere. E' anche cio' che
	 * `HexMapActor.IncrementalRepaintEqualsFullRebuild` esiste per impedire — se divergessero, il confronto
	 * cella per cella con il rebuild totale cadrebbe.
	 */
	bool AddGlyphInstanceForCell(int32 RingIndex, const FRTCellId& Id);

	/** Quante istanze l'ultimo velo ha toccato. Diagnostica: vedi `GetLastVeilTouchedCells`. */
	int32 LastVeilTouchedCells = 0;

	/**
	 * 🔑 **`DisplayVisibility`: il fattore che si DISEGNA ora, mentre insegue quello che lo stato impone**
	 * (`#2875`). Un `float` per istanza, parallelo a `Last…VeilState` e azzerato con lui da `RebuildInstances`.
	 *
	 * ⚠️ **Si interpola il FATTORE, non il colore.** Il colore pieno di una cella e' `SurfaceColor` della sua
	 * superficie e non cambia mai; cio' che cambia fra osservato e ricordato e' il moltiplicatore — `1.0`
	 * contro `RTVeilExploredFactor`. Tenere il fattore costa **un** `float` per istanza invece di tre, e
	 * soprattutto lascia il colore dove sta: ricalcolato da `SurfaceForCell` a ogni scrittura, mai
	 * memorizzato. Un colore cachato sarebbe la seconda verita' sulla superficie che `ApplyKnowledgeVeil`
	 * dichiara di non volere.
	 *
	 * 🔴 **Il target non si memorizza: si DERIVA da `Last…VeilState`.** `Lit` -> `1.0`, `Remembered` ->
	 * `RTVeilExploredFactor`. Un secondo array di target sarebbe un dato che qualcuno dovrebbe tenere
	 * d'accordo con lo stato, e i due divergerebbero al primo ramo dimenticato.
	 *
	 * ⛔ **Solo le tre famiglie che hanno un canale colore per istanza**: disco, corone dei glifi e griglia.
	 * `Relief`, `Blockers` ed `EdgeFeatures` il velo li nasconde e basta, e attenuarli richiederebbe un canale
	 * nei loro materiali che questa fetta non apre.
	 */
	TArray<float> VeilDisplayFactor;
	TArray<float> GlyphDisplayFactor[4];
	TArray<float> BorderDisplayFactor;

	/** #4192: il tasto che accende la griglia ovunque e' tenuto. Lo legge solo `WriteBorderRingMask`. */
	bool bGridShownEverywhere = false;

	/**
	 * #4192: l'UNICO scrittore del canale 3 di un'istanza di `CellBorders`, la sua trasparenza in `M_HexCell`. Lo chiamano la nascita
	 * dell'istanza, `VeilInstances`, `AdvanceVeilFamily`, `ApplyLayerPresentation` e `SetGridShownEverywhere`. Giudica con
	 * `RTGridVisibility::RingMaskFor`; un indice assente o un fattore negativo in `BorderDisplayFactor` e' una cella che il velo non
	 * ha ancora giudicato, quindi con la griglia accesa. Non marca il render state: chi chiama lo fa una volta in coda.
	 */
	void WriteBorderRingMask(int32 InstanceIndex);

	/**
	 * ➕ #3760: i fattori dei VOLUMI, quando il loro ricordo e' il pannello traslucido della pianta: quanto l'istanza e'
	 * osservata, 1 vista e 0 ricordata. Restano vuoti con l'attenuazione di prima. Vedi `VolumeDisplayFactorFor`.
	 */
	TArray<float> EdgeFeatureDisplayFactor;
	TArray<float> BlockerDisplayFactor;
	TArray<float> BodyDisplayFactor;

	/**
	 * 🔑 **Quante istanze non hanno ancora raggiunto il proprio fattore.** E' il segnale con cui il `Tick` si
	 * spegne: **zero significa converso**, e da li' in poi il velo non costa piu' niente per fotogramma.
	 *
	 * ⚠️ Senza, «il velo sta sfumando» e «il velo ha finito e continua a pagarne il costo» sarebbero
	 * indistinguibili da fuori — lo stesso difetto che `GetLastVeilTouchedCells` rende misurabile sull'altra
	 * meta' del problema.
	 */
	int32 VeilCellsInTransition = 0;

	/** Le due costanti di tempo, editabili per i test e per il ramo `Instant`. Vedi `SetVeilTransitionParams`. */
	FRTVeilTransitionParams VeilTransition;

	/**
	 * Avanza di `DeltaSeconds` i fattori che non sono ancora al proprio target, e riscrive il colore delle
	 * sole istanze che si sono mosse.
	 *
	 * ⚠️ **Scandisce tutte le istanze, ma solo mentre qualcosa si muove**: `VeilCellsInTransition` spegne il
	 * `Tick` a convergenza, quindi il costo a regime e' **zero**, non «un confronto per istanza per
	 * fotogramma». Durante una transizione il confronto e' un `float` per istanza e la scrittura tocca la
	 * sola banda che cambia — la stessa disciplina di `Last…VeilState`, un livello piu' sotto.
	 */
	void AdvanceVeilTransition(float DeltaSeconds);

	/**
	 * CHE COSA FA UNA FAMIGLIA DI ISTANZE NEL RICORDO (#3760, la pianta).
	 *
	 * | valore | una cella esplorata e non osservata |
	 * |---|---|
	 * | `Attenuate` | si disegna coi colori veri moltiplicati per `RTVeilExploredFactor` — com'era prima della pianta |
	 * | `Hide` | non si disegna, come una cella mai vista: il rilievo e i volumi di superficie |
	 * | `Plan` | si disegna col colore della pianta, a piena luminosita'. L'anello della griglia |
	 * | `PlanFloor` | si disegna col fondo della pianta, `PlanFloorColor`. Il disco |
	 * | `PlanFade` | sfuma verso il fondo della pianta e smette di disegnarsi. I glifi |
	 * | `PlanVolume` | resta un volume, tinto col colore della pianta e semitrasparente. Muri, coperture, porte, celle che bloccano, corpi |
	 *
	 * 🔑 **Fino a #3760 il ricordo era «Attenuate» per tutte.** La prima stesura della pianta faceva `Plan` l'anello e
	 * `Hide` tutto il resto, coi muri ridisegnati a linee. La seduta `U89` l'ha respinta: il solo anello si leggeva come
	 * «mai visto», il cambio secco disturbava, e i muri non andavano ne' a terra ne' in cima. Le scelte dell'autore stanno
	 * in [D-520].
	 *
	 * 🔑 **Per la pianta il fattore di `#2875` e' quanto l'istanza e' osservata**, 1 vista e 0 ricordata, e il colore e'
	 * l'interpolazione fra il colore della pianta e quello vero: e' la dissolvenza fra osservato e ricordato, di nuovo.
	 * `Attenuate` oggi non lo usa nessuna famiglia; resta per i test del meccanismo.
	 *
	 * ⚠️ **La pianta vive nell'anello della griglia**, quindi una griglia spenta (`SetCellBordersVisible(false)`) la
	 * spegnerebbe con lei. Oggi nessun chiamante di produzione la spegne.
	 */
	enum class ERTVeilMemory : uint8 { Attenuate, Hide, Plan, PlanFloor, PlanFade, PlanVolume };

	/** Il trattamento del ricordo di ogni famiglia (#3760). */
	ERTVeilMemory MemoryFor(const UInstancedStaticMeshComponent* Component) const;

	/** Il colore di una famiglia a ricordo pieno, per i trattamenti che ne hanno uno (`Plan`, `PlanFloor`, `PlanFade`). */
	static bool RememberedColorFor(ERTVeilMemory Ricordo, FLinearColor& Out);

	/** Il fattore di una famiglia dei volumi, se il suo ricordo e' il pannello traslucido; altrimenti `nullptr`. */
	TArray<float>* VolumeDisplayFactorFor(const UInstancedStaticMeshComponent* Component);

	/**
	 * Tinta e trattamento di UN'istanza di una famiglia dei volumi (#3706, #3760): quelli del suo piano ([D-501],
	 * [D-508]), spostati verso il pannello traslucido della pianta di quanto l'istanza non e' osservata. E' l'unico
	 * scrittore di quei canali: lo chiamano sia la presentazione dei piani sia il velo.
	 */
	void WriteVolumeAppearance(UInstancedStaticMeshComponent* Famiglia, const FRTCellId& Cell, int32 I, float Osservata);

	/**
	 * La nebbia (#3760, [D-520] (5)): per ogni colonna, quanta nebbia c'e' — `1` su una cella mai vista, il complemento
	 * di quanto il disco e' osservato su una cella vista o ricordata, quindi segue la sua dissolvenza — e la scrive.
	 * Una colonna senza nebbia non si disegna. La chiamano il velo, ogni passo della dissolvenza e la presentazione dei
	 * piani. Una board mai velata, e l'attenuazione di prima, non hanno nebbia.
	 */
	void WriteFog();

	/** Un passo del filtro su UNA famiglia. Risponde quante istanze restano in movimento. */
	int32 AdvanceVeilFamily(UInstancedStaticMeshComponent* Component, const TArray<FRTCellId>& CellsOfInstance,
		const TArray<uint8>& LastState, TArray<float>& DisplayFactor, float DeltaSeconds,
		TFunctionRef<bool(const FRTCellId&, FLinearColor&)> BaseColor);

	/**
	 * Il velo su UNA famiglia di istanze. Esiste perche' le famiglie sono cinque e la regola e' una sola:
	 * scritta cinque volte, la sesta famiglia nascerebbe scoperta e nessun conteggio se ne accorgerebbe — che
	 * e' esattamente come `Relief`, `Blockers` ed `EdgeFeatures` erano rimasti fuori dalla prima stesura.
	 *
	 * `BaseColor` riempie il colore PIENO della cella e risponde `false` se quella famiglia non ha un canale
	 * colore per istanza: in quel caso il velo agisce sulla sola scala, e ricordato e osservato restano
	 * indistinguibili su quella geometria.
	 *
	 * @return quante istanze sono state davvero toccate.
	 */
	int32 VeilInstances(UInstancedStaticMeshComponent* Component, const TArray<FRTCellId>& CellsOfInstance,
		const TArray<FVector>& BaseScale, TArray<uint8>& LastState, TArray<float>* DisplayFactor,
		const TSet<FRTCellId>& Visible, const TSet<FRTCellId>& Explored,
		TFunctionRef<bool(const FRTCellId&, FLinearColor&)> BaseColor,
		const TArray<FRTCellId>* OtherCellOfInstance = nullptr);

	/**
	 * 🔴 **Il guardiano che i conteggi non sono** — `#2761`.
	 *
	 * Il presidio storico di `VeilInstances` confronta `GetInstanceCount()` con `CellsOfInstance.Num()`, e
	 * **due array della stessa lunghezza con le celle SCAMBIATE lo superano in silenzio**. E' precisamente il
	 * difetto che il percorso per-cella puo' introdurre: `RemoveInstance` rimescola gli indici, e un array
	 * parallelo che ricopiasse la semantica sbagliata resterebbe lungo uguale e mappato storto.
	 *
	 * Questo confronta le POSIZIONI: l'istanza `I` deve stare dove sta la cella `CellsOfInstance[I]`.
	 *
	 * ⚠️ **Il confronto e' RELATIVO alla prima istanza, non assoluto**, ed e' l'unico modo di renderlo vero
	 * anche dopo che qualcuno ha spostato l'actor: le istanze sono in spazio mondo e non seguono l'actor
	 * finche' non passa un `RebuildInstances`, quindi un confronto assoluto griderebbe al lupo su una board
	 * perfettamente allineata. Una traslazione comune non e' un rimescolamento; una permutazione si', e
	 * sopravvive alla sottrazione.
	 *
	 * ⛔ **NON si applica ai pannelli di bordo.** `EdgeFeatures` posa le sue istanze sul PUNTO MEDIO di un
	 * lato (`EdgeMidpointWorld`), non sul centro della cella: per quella famiglia la posizione non e' una
	 * funzione della sola cella mappata, e il confronto direbbe il falso. Resta col solo conteggio, ed e'
	 * dichiarato qui invece di essere dimenticato.
	 *
	 * @param bReport  vero (il predefinito, e l'unico valore della produzione): se la mappatura e' rimescolata scatta l'`ensure`. Falso
	 *                 per i test (`VerifyAllMappingsForTest`, `#3899`): il verdetto e' lo stesso, ma l'`ensure` stampa una pila a livello
	 *                 Error e scatta una sola volta per processo, quindi non e' un oracolo che un test possa attendere.
	 * @return vero se la mappatura regge.
	 */
	bool VerifyMappingIdentity(const UInstancedStaticMeshComponent* Component,
		const TArray<FRTCellId>& CellsOfInstance, bool bCompareHeight, bool bReport = true) const;

	/**
	 * Il guardiano su TUTTE le famiglie mappate, in un punto solo. Vero se ognuna regge.
	 *
	 * 🔑 **Sta qui e non dentro `VeilInstances` perche' il suo esito e' UNO**: se una mappatura e'
	 * rimescolata, le altre non sono «probabilmente a posto», sono non verificate — derivano tutte dallo
	 * stesso giro di costruzione.
	 */
	bool VerifyAllMappings(bool bReport = true) const;

	/** La posa del glifo di una cella. Sede UNICA della formula: la usano `RebuildInstances` e il per-cella. */
	FTransform GlyphTransformForCell(const FRTCellId& Id, int32 Height, float InHexSize,
		float InLayerHeight) const;

	/** Stato DERIVATO, non serializzato: cache pigra, invalidata da `RebuildInstances`. */
	mutable TArray<FRTCellId> UnreachableCells;
	mutable bool bUnreachableDirty = true;
};
