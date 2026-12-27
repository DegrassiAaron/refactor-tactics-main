#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Turn/Actions/RTActionQueue.h"
#include "Turn/Resolution/RTTurnRules.h" // ERTMatchPhase: le chiavi d'ordine partono dalla macro-fase
#include "RTActionQueueLibrary.generated.h"

class ARTUnit;

/**
 * Le chiavi con cui UN'UNITA' entra nell'ordine di risoluzione — cella, identita' stabile, nome dell'Actor.
 *
 * 🔑 **E' una struct e non tre parametri sciolti** perche' la chiave e' cio' che va tenuto insieme: un
 * comparatore che ne prende sei allineati e' il posto in cui prima o poi si invertono due argomenti dello
 * stesso tipo. E perche' un test possa costruirla **senza un mondo**: `ARTUnit` e' un Actor, e la regola
 * d'ordine non ha bisogno di uno per essere provata.
 *
 * ⛔ Nessun puntatore, nessun ordine di spawn, nessun indice di registrazione: sono i tre input che
 * `URTActionQueueLibrary::UnitOrderLess` esiste per tenere fuori dalla decisione.
 */
struct FRTUnitOrderKey
{
	/** Prima chiave: la cella logica, confrontata con `URTHexLibrary::StableLess`. */
	FRTCellId Cell;

	/** Identita' di partita ([D-063]). `0` significa «non ancora assegnata», non «unita' zero». */
	int32 StableUnitId = 0;

	/**
	 * Ultimo spareggio, per il solo caso in cui `StableUnitId` non esista ancora.
	 *
	 * 🔴 **Questa chiave separa due unita' solo se i loro NOMI sono diversi**, e la premessa che lo
	 * garantisce va detta con il modo di verificarla — perche' e' esattamente cio' che manco' a `#990`.
	 *
	 * L'unicita' dei nomi `UObject` vale **dentro un solo Outer**, e per un Actor l'Outer e' la `ULevel`. ∴ la
	 * chiave e' un ordine totale finche' **tutte le unita' vivono in un solo livello**. Oggi e' vero: sono
	 * spawnate nel livello persistente (`FRTMatchBootstrapper`, `FRTScenarioSession`) e il progetto non carica
	 * sublevel. La premessa si ricontrolla cosi':
	 *
	 *     git grep -n "SpawnActor.*ARTUnit" -- Source/RefactorTactics    # da dove nascono
	 *     git grep -n "LoadStreamLevel\|ULevelStreaming" -- Source/RefactorTactics   # deve essere vuoto
	 *
	 * ⛔ **Il giorno in cui cadesse, questa chiave non basta piu' e nessuna sua variante aiuta**: due Actor in
	 * livelli diversi possono avere nomi identici byte per byte, e li' non c'e' confronto di stringhe che
	 * separi. Servirebbe una quarta chiave davvero unica — che oggi non esiste e **non va inventata qui**.
	 *
	 * ⚠️ **E nei target Runtime la coppia `Unit_Alpha`/`UNIT_ALPHA` non e' nemmeno rappresentabile come due
	 * nomi**: `WITH_CASE_PRESERVING_NAME` vale `WITH_EDITORONLY_DATA`, e l'engine lo documenta —
	 * *«enabled for the Editor and any Programs (such as UHT), but not the Runtime»* (`NameTypes.h:25-30`).
	 * Senza preservazione del caso i due registrano sullo **stesso** `FNameEntry`, e `GetName()` restituisce la
	 * stessa stringa a entrambi. ∴ il case-sensitive di questa chiave conta **in Editor**, dove gira
	 * l'automation; in packaged e' la premessa dell'Outer unico a reggere tutto. ⛔ Il case-sensitive da solo
	 * non chiude il buco fuori dall'Editor.
	 *
	 * ⛔ `operator<` resta comunque escluso: `FString::UEOpLessThan` e' `Stricmp(...) < 0`, quindi non e' un
	 * ordine totale sui byte nemmeno dove il caso e' preservato. E' lo stesso difetto da cui
	 * `URTTurnLogLibrary::EntryLess` si guarda sui campi del TurnLog (v10).
	 *
	 * 🔑 Il costo di `AActor::GetName()` — che passa da `FName::ToString()` e alloca — si paga **una volta
	 * per unita'**, non a ogni confronto: `SortUnitsForResolution` costruisce le chiavi prima di ordinare.
	 */
	FString ActorName;

	FRTUnitOrderKey() = default;
	FRTUnitOrderKey(const FRTCellId& InCell, int32 InStableUnitId, FString InActorName)
		: Cell(InCell), StableUnitId(InStableUnitId), ActorName(MoveTemp(InActorName)) {}
};

/**
 * Le chiavi con cui UNA VOCE PRINCIPALE di un'unita' entra nell'ordine delle visite del Blast e del Cleanup (E38 CP 38.14,
 * #4115; la struct da HUD-AP.5b, #4159).
 *
 * 🔑 **Una struct senza Actor**, come `FRTUnitOrderKey`: la riempie `ARTTurnManager::MainTurnsOf` in risoluzione e la
 * riempie il produttore della timeline del piano (`RTPlanningPreview`) in pianificazione, e la regola che le confronta
 * e' una sola, `URTActionQueueLibrary::MainVisitLess`. La regola non sta dentro `MainTurnsOf` perche' quella e'
 * protetta e legge gli Actor: la timeline non potrebbe chiederle l'ordine (HUD-AP.5b).
 */
struct FRTMainVisitKey
{
	/** La macro-fase dell'azione (`URTCatalogLibrary::MapResolutionPhase`) come intero; `-1` per una voce senza azione. */
	int32 MacroPhase = -1;

	/** `FRTActionDef::Priority`; `0` per una voce senza azione. */
	int32 Priority = 0;

	/** `FRTActionDef::ActionId`; `NAME_None` per una voce senza azione. */
	FName ActionId;

	/** Il bersaglio-unita' per identita' di partita ([D-063]); `INDEX_NONE` senza un bersaglio-unita'. */
	int32 TargetStableUnitId = INDEX_NONE;

	/** La cella di mira: quella dichiarata, la mira congelata ([D-415]) o la cella del bersaglio. */
	FRTCellId AimCell;

	/** Il bordo di copertura dichiarato: `0` nessuno, altrimenti la direzione piu' uno. */
	uint8 CoverEdge = 0;

	/** La posizione della voce nel piano: l'ultimo spareggio, fra copie identiche in tutto il contenuto. */
	int32 DeclarationIndex = INDEX_NONE;
};

/**
 * Ordine di risoluzione di un turno: quello delle **azioni** e quello delle **unita'**, deterministici
 * entrambi.
 *
 * ⚠️ **La regola e' pura; due funzioni di comodo no.** `MakeUnitOrderKey` e `SortUnitsForResolution`
 * prendono `ARTUnit`, e l'header lo dichiara in avanti invece di includerlo: la classe NON e' *«senza
 * Actor»* (#2922). Cio' che e' vero, ed e' la parte che conta, e' che `InstanceLess` e `UnitOrderLess` —
 * le due regole — non toccano nessun Actor e si provano senza un mondo.
 *
 * Una sola sede per la regola d'ordine, come `URTTurnLogLibrary` lo e' per il TurnLog. Se la scelta di
 * "chi risolve prima" fosse sparsa fra le fasi, due punti del codice potrebbero divergere e l'esito di un
 * turno dipenderebbe da quale ha ragione.
 */
UCLASS()
class REFACTORTACTICS_API URTActionQueueLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Ordine fra due azioni pianificate. Vero se A risolve prima di B.
	 *
	 * Chiavi, in ordine: **macro-fase di Atlas** (`Prep -> Dash -> Blast -> Move -> Cleanup`) -> `Priority`
	 * intera crescente -> `ActionId` -> `SourceUnitId` -> `EventSequence` -> `TargetUnitId` -> `TargetCell`
	 * (`URTHexLibrary::StableLess`) -> `bInterrupted`.
	 *
	 * ⚠️ **TOTALE sulle chiavi dichiarate, NON esaustivo su `FRTActionInstance`**, e la distinzione va tenuta:
	 * «totale» senza qualifica direbbe piu' del vero. Di `Def` il confronto guarda tre sottocampi —
	 * `ResolutionPhase`, `Priority`, `ActionId` — e non il resto: due istanze che differiscono solo per
	 * `Def.Effects` o `Def.RangeCells` restano a pari merito. La premessa che lo rende sufficiente, e il giorno
	 * in cui cade, stanno scritte in fondo a `InstanceLess`.
	 *
	 * 🔴 **Le prime cinque chiavi da sole non sono un ordine totale** (#2970). `FRTActionInstance` porta altri
	 * tre campi che DISTINGUONO due istanze — `TargetUnitId`, `TargetCell`, `bInterrupted` — e senza di loro
	 * due azioni della stessa unita', stessa `ActionId`, stessa fase, pari priorita' e stesso `EventSequence`
	 * ma bersaglio diverso risponderebbero `false` nei DUE versi. A deciderle resterebbe `TArray::Sort`, che
	 * inoltra ad `Algo::Sort` — introsort, NON stabile — cioe' l'ordine d'arrivo nel container. E' la stessa
	 * classe di difetto che `TurnLog.CanonicalOrderCoversSerializedFields` ferma sui campi serializzati del
	 * TurnLog.
	 *
	 * 🔑 **Le tre chiavi in coda sono spareggi TECNICI, non una priorita' di gioco**, e stanno DOPO fase e
	 * priorita' apposta: dove le chiavi di gioco non pareggiano, le tre in coda non spostano l'ordine di una
	 * posizione — ed e' `Actions.GameplayKeysStillBeatTechnicalTieBreaks` a dirlo, non questo commento. Cio'
	 * che stabiliscono e' soltanto che l'esito non dipenda dall'ordine d'inserimento (`CLAUDE.md` §11).
	 *
	 * ⚠️ **Il gate che tiene le chiavi complete e' `Actions.CanonicalOrderCoversInstanceFields`**, gemello di
	 * `TurnLog.CanonicalOrderCoversSerializedFields`: un campo discriminante lasciato fuori lo fa cadere.
	 *
	 * La macro-fase viene PRIMA della priorita': un `Action.Move` a priorita' 50 risolve dopo un attacco a
	 * priorita' 80, perche' il Move e' una fase successiva (ADR-0003 §1, che su questo punto corregge il
	 * catalogo v0.1). La priorita' ordina DENTRO la fase, non fra le fasi.
	 *
	 * E' l'UNICO ordine di risoluzione del gioco. Non c'e' una regola APNAP da estendere: [D-293] ritira
	 * quella di `piano-canonico-mvp.md` §5.1, perche' presuppone un'unita' attiva che un gioco a turni
	 * simultanei non ha. Non esiste un secondo ordine da estendere, e non va costruito.
	 *
	 * Nessuna chiave e' un float; nessuna dipende dall'ordine di una `TMap`.
	 */
	static bool InstanceLess(const FRTActionInstance& A, const FRTActionInstance& B);

	/** Ordina in place con `InstanceLess`: permutare l'ingresso non cambia la sequenza risolta. */
	static void SortActionInstances(TArray<FRTActionInstance>& Instances);

	/**
	 * **Numera per contenuto le istanze di UNA unita'** (E38 CP 38.13, #4114): le ordina con `InstanceLess` a
	 * `EventSequence` pari, cosi' fra due copie della stessa azione decidono le chiavi che lo seguono (`TargetUnitId`,
	 * `TargetCell`, `bInterrupted`), e assegna `EventSequence` da `Counter` in quell'ordine. L'ultimo spareggio, fra copie
	 * uguali anche nel contenuto, e' `DeclarationIndex`: li' l'ordine non e' osservabile, e serve solo a rendere la
	 * numerazione totale.
	 *
	 * 🔑 **Perche' cosi'** ([D-615] (5); la sua lettura per le copie): dove le chiavi di gioco decidono, la dichiarazione
	 * non entra; fra due copie `EventSequence` dice cio' che direbbe il contenuto, e la precedenza di ADR-0003 §2, pinnata
	 * da `Actions.KeyPrecedenceIsPinned`, non cambia. ⛔ Il chiamante passa le istanze di una sola unita'.
	 */
	static void NumberInstancesByContent(TArray<FRTActionInstance>& OfOneUnit, int32& Counter);

	/**
	 * Le sole istanze che risolvono nella macro-fase indicata, nell'ordine di risoluzione.
	 * Il chiamante lavora una fase per volta senza rifiltrare a mano (e senza sbagliare la rimappatura).
	 */
	static TArray<FRTActionInstance> InstancesForPhase(const TArray<FRTActionInstance>& Instances,
		ERTMatchPhase Phase);

	/**
	 * **L'ordine delle visite fra le voci principali di UNA unita'** (E38 CP 38.14): vero se A si visita prima di B.
	 *
	 * Chiavi, in ordine: macro-fase -> `Priority` -> `ActionId` -> bersaglio-unita' -> cella di mira (`StableLess`) -> bordo
	 * -> posizione nel piano. L'ultima decide solo fra copie identiche in tutto il contenuto, dove l'ordine non e'
	 * osservabile: mai per dichiarazione dove il contenuto differisce ([D-615] (5)).
	 *
	 * ⚠️ **Non e' `InstanceLess`**, e non va riscritta come tale: confronta il bersaglio per `StableUnitId`, non per indice
	 * nello snapshot, e conta il bordo, che `FRTActionInstance` non porta. La usano `ARTTurnManager::MainTurnsOf` e la
	 * timeline del piano (`URTPlanPreviewLibrary::MakePlanPreview`, HUD-AP.5b), che deve impilare le principali come il
	 * resolver le visita.
	 */
	static bool MainVisitLess(const FRTMainVisitKey& A, const FRTMainVisitKey& B);

	// --- Ordine delle UNITA' (#2922) --------------------------------------------------------------------

	/**
	 * Ordine TOTALE fra due unita' nella risoluzione. Vero se A entra prima di B.
	 *
	 * Chiavi, in ordine: **cella** (`URTHexLibrary::StableLess`) -> **`StableUnitId`** -> **nome dell'Actor**.
	 *
	 * 🔴 **La cella da sola non e' un ordine totale**, benche' lo sembri: la premessa *«due unita' vive non
	 * condividono una cella»* (`#990`) e' smentita da `#1733`/`#1970`. La sovrapposizione esiste,
	 * `URTHexSimLibrary::MakeSnapshot` la **registra** in `FRTHexSnapshot::Overlaps` e
	 * `ARTTurnManager::ReportSnapshotOverlaps` la segnala a runtime. L'invariante e' un rilevatore di difetto,
	 * non una garanzia, e un comparatore non puo' poggiarci sopra.
	 *
	 * ⚠️ **Sulla sola cella, a un pareggio deciderebbe `GetAllActorsOfClass`**: `TArray::Sort` inoltra ad
	 * `Algo::Sort` — introsort, NON stabile — quindi l'ordine d'ingresso sopravvive. Cioe' esattamente l'input
	 * che `#990` toglie dalla decisione, rientrato da un anello piu' in la': l'indice in `CollectLivingUnits`
	 * **e'** `FRTHexSimUnit::UnitId`, e `MakeSnapshot` tiene come occupante l'`UnitId` minore.
	 *
	 * 🔑 **La cella e' la PRIMA chiave**: dove le celle differiscono decide solo lei. Le due chiavi in coda
	 * sono spareggi TECNICI, non una priorita' di gioco: chi vince una sovrapposizione resta l'errore
	 * strutturale che `ReportSnapshotOverlaps` segnala, e qui si stabilisce soltanto che l'esito non dipenda
	 * dall'ordine di registrazione degli Actor (`CLAUDE.md` §11).
	 *
	 * ⚠️ **Dove le celle pareggiano decidono le chiavi in coda**, e il caso e' raggiungibile senza
	 * patologie: una vittima uccisa nel Blast resta nel mondo fino a `DestroyDefeatedUnits`, e `MakeSnapshot`
	 * conta occupante solo chi e' VIVO, quindi nel Move un'altra unita' puo' salire sulla sua cella.
	 *
	 * `StableUnitId` e' il tie-break **gia' disponibile e gia' corretto** ([D-063]): lo assegna
	 * `ARTTurnManager::EnsureMatchRoster()` una volta per partita, con `MatchRosterLess` che e' gia' un ordine
	 * totale. Il nome dell'Actor chiude il caso in cui vale ancora `0`, ed e' **lo stesso ultimo confronto**
	 * che `MatchRosterLess` usa gia' — `GetName().Compare(...)`, case-sensitive: i due restano allineati.
	 *
	 * ⚠️ **`EnsureMatchRoster` non garantisce che `StableUnitId` sia sempre assegnato.** Esce subito quando
	 * `bMatchRosterBuilt`, e il campo vale `0` di default: ogni unita' che compare **dopo** il congelamento
	 * porta `0` nella risoluzione. ∴ il terzo confronto non serve solo alle anteprime di pianificazione.
	 *
	 * ⛔ **E il nome NON e' riproducibile fra processi diversi, dove decide.** Un'unita' spawnata senza nome
	 * esplicito lo riceve da `MakeUniqueObjectName`, che appende un contatore per-classe vivo quanto il
	 * processo: due partite nello stesso Editor danno `..._0..3` e `..._4..7`, e l'ordine lessicale mette
	 * `_10` prima di `_2`. Non e' un difetto introdotto qui — `MatchRosterLess` ha la stessa proprieta' — ma
	 * va detto che la terza chiave rende l'ordine totale e ripetibile **dentro una esecuzione**, non oltre.
	 */
	static bool UnitOrderLess(const FRTUnitOrderKey& A, const FRTUnitOrderKey& B);

	/**
	 * La chiave d'ordine di un'unita' viva o morta. L'unico punto che legge i tre campi dall'Actor.
	 *
	 * ⚠️ Alloca una `FString` per chiamata (`GetName()` passa da `FName::ToString()`), ed e' per questo che
	 * `SortUnitsForResolution` la chiama O(N) volte e **non** dentro il comparatore.
	 */
	static FRTUnitOrderKey MakeUnitOrderKey(const ARTUnit& Unit);

	/**
	 * Ordina in place con `UnitOrderLess`: permutare l'ingresso non cambia la sequenza risolta, nemmeno
	 * quando due unita' condividono una cella.
	 *
	 * Chiamanti, per nome invece che per conteggio (`AGENTS.md` §14): `ARTGameMode::AssignUnitControlGroups`,
	 * `ARTTurnManager::ConcludeResolution`, `::ResolveEnvironment`, `::ResolvePrep`, `::CollectLivingUnits`,
	 * `::GatherBlastUnits`. Nessuno ha una copia propria del comparatore (#2922).
	 *
	 * ⚠️ **Precondizione: nessun `nullptr` nell'array** — la stessa di un `Sort` scritto a mano su
	 * `TArray<ARTUnit*>` (`TDereferenceWrapper` dereferenzia comunque). I chiamanti riempiono l'array da un
	 * `Cast<ARTUnit>`, quindi la condizione e' vera per costruzione. Un ripiego silenzioso sarebbe peggio del
	 * crash: una chiave di default ordinerebbe il `nullptr` **in mezzo** alle unita' vere, come se stesse
	 * sulla cella `(0,0,0)`.
	 *
	 * ⛔ **Ordina IN PLACE, e non si riscrive l'array del chiamante.** Un `Units = MoveTemp(Sorted)` butterebbe
	 * via il buffer che `CollectLivingUnits` riusa con `Reset()`+`Reserve()` — e che `FRTScenarioSession`
	 * tiene per tutta la partita — riallocandolo a ogni turno.
	 */
	static void SortUnitsForResolution(TArray<ARTUnit*>& Units);
};
