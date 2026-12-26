#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Map/RTCellId.h"
#include "RTMatchStateHash.generated.h"

class URTHexMapAsset;
class ARTUnit;

/**
 * Stato di un'unità al termine della partita, nella forma che entra nel checksum.
 *
 * È una struttura di DATI e non `ARTUnit` perché il checksum non deve dipendere da un Actor: così si calcola
 * headless, si verifica con un test diretto, e chi lo legge vede esattamente cosa ci finisce dentro.
 */
USTRUCT()
struct FRTUnitStateDigest
{
	GENERATED_BODY()

	/**
	 * Identità dell'unità: **`ARTUnit::StableUnitId`**, lo stesso intero che il TurnLog porta in
	 * `FRTTurnLogEntry::UnitId` ([D-063](../../../docs/decisions/RT_PDR_00_Decision_Log.md)).
	 *
	 * ⚠️ **Era una `FString` presa dal file di scenario**, e cambiarla è stata una decisione
	 * ([D-084](../../../docs/decisions/RT_PDR_00_Decision_Log.md), issue `#490`): quell'identità **entra
	 * nell'hash**, e una partita vera non ha un file di scenario da cui prenderla. Con due sorgenti diverse
	 * lo stesso identico stato di fine partita dava **due hash diversi**, e il corpus golden non sarebbe mai
	 * stato confrontabile con una partita reale — che è precisamente ciò per cui il checksum finisce
	 * nell'archivio replay.
	 *
	 * Regge perché `StableUnitId` **non è l'ordine di spawn**: `ARTTurnManager::EnsureMatchRoster` lo deriva
	 * da `TeamId → cella iniziale → nome`, e l'ultimo criterio interviene solo fra due unità della stessa
	 * squadra sulla stessa cella, che una partita legale non produce. È funzione dello **stato iniziale**,
	 * quindi due mondi che allestiscono la stessa situazione assegnano gli stessi id.
	 *
	 * ⚠️ **Qui l'identità ENTRA nell'hash, mentre nel TurnLog resta fuori (D-063) — e non è una
	 * contraddizione**: è lo stesso criterio applicato a due oggetti diversi. Un campo entra nell'hash *se e
	 * solo se* due oggetti possono differire **solo** per quello. Due **tracce** non possono: l'unità che ha
	 * agito è già determinata dagli eventi, e `UnitId` serve a renderli spiegabili. Due **stati finali** sì:
	 * «l'unità 3 viva con 40 HP e la 7 caduta» e «la 7 viva con 40 HP e la 3 caduta» sono finali diversi, e
	 * l'unica cosa che li distingue è l'identità. Toglierla renderebbe indistinguibili due partite finite in
	 * modo opposto.
	 *
	 * ⚠️ Vale `0` finché `EnsureMatchRoster` non ha girato, cioè prima della **prima risoluzione**. Uno
	 * scenario che finisce senza risolvere nemmeno un turno ha tutti gli id a `0`: l'hash resta definito, ma
	 * perde il potere di distinguere le unità fra loro. Non è un caso da difendere qui — è un caso in cui
	 * non è ancora successo niente.
	 */
	UPROPERTY() int32 UnitId = 0;

	UPROPERTY() FRTCellId Cell;
	UPROPERTY() int32 Health = 0;
	UPROPERTY() int32 Shield = 0;
	UPROPERTY() bool bAlive = true;

	/**
	 * Stati attivi (tag). Arrivano da `TMap`/`TSet`, la cui iterazione non è deterministica: `HashMatchState`
	 * li **ordina** prima di mescolarli, quindi il chiamante può passarli come li trova.
	 */
	/**
	 * L'ORIENTAMENTO, che e' stato LOGICO e non presentazione — `D-261`, `#1800`.
	 *
	 * 🔴 **Senza, due stati che differiscono solo per dove guarda un'unita' davano lo stesso digest**,
	 * pur potendo produrre esiti futuri diversi: `Combat/`, `Perception/` e le reazioni il facing lo
	 * consumano. E' la stessa classe di difetto che `D-245` ha corretto per `ReactionResponse` — un hash
	 * che non discrimina cio' che il gioco legge.
	 *
	 * ⚠️ **E' il facing REALE, non `PlannedFacing`.** Quello e' un intento, vive nella pianificazione
	 * ed e' privato della squadra che lo dichiara: metterlo in un checksum di stato lo renderebbe
	 * confrontabile da chi non deve conoscerlo.
	 *
	 * ⛔ Non introduce un secondo sistema di facing: `D-243` resta l'owner delle sei direzioni di gioco, e
	 * i dodici spicchi restano presentazione e occupazione.
	 */
	UPROPERTY() ERTHexDirection Facing = ERTHexDirection::E;

	UPROPERTY() TArray<FName> Statuses;

	/**
	 * I turni che restano a ciascuno stato, nello stesso ordine di `Statuses` — `D-641` (2), `#4212`. Il valore e'
	 * quello di `ARTUnit::GetStatusRemainingTurns`: i turni residui, oppure `ARTUnit::PersistentWhileOnCell` per uno
	 * stato legato alla cella.
	 *
	 * Due unita' con gli stessi stati e durate diverse sono stati diversi: lo stesso stato a uno o a due turni dalla
	 * fine pesa su turni futuri diversi. `HashMatchState` mescola ogni durata insieme al nome del suo stato, quindi
	 * l'ordine in cui il chiamante li passa non conta; una voce mancante vale 0.
	 *
	 * ⚠️ Un tag attivo a tempo E legato alla cella porta la sola durata a tempo, come risponde
	 * `GetStatusRemainingTurns`: il digest non distingue quel caso dallo stesso stato soltanto a tempo.
	 */
	UPROPERTY() TArray<int32> StatusTurns;

	/**
	 * I COOLDOWN delle abilita', per slot — `D-333`, `#2366`.
	 *
	 * 🔴 **Senza, due stati che differiscono solo per cosa un'unita' PUO' FARE davano lo stesso digest.**
	 * Misurato sullo showcase: il turno del *whiff* — Ivrin arma `Hero.Ivrin.InterceptShot` su una cella
	 * che nessuno attraversa — non muove nessuno, non fa danno e non cambia stato, quindi dei sette campi
	 * precedenti non ne toccava **nessuno**; ma paga `Cooldown 2`, e il catalogo eroi scrive che e' *«la meta'
	 * del costo che rende il whiff una scelta»*. T1 e T2 dello showcase avevano lo stesso `StateHash`.
	 *
	 * E' la stessa classe di difetto che `D-261` ha corretto per il `Facing` e `D-245` per `ReactionResponse`:
	 * uno stato che le regole leggono e il checksum non vede.
	 *
	 * ⚠️ **Era mascherato da `Energy`**, che cresceva di `EnergyPerTurn` a ogni Cleanup di ogni unita' viva:
	 * un contatore monotono rende ogni turno distinto **qualunque cosa accada nella partita**, cioe' faceva da
	 * marca temporale e non da stato. `D-324` l'ha tolta e la lacuna e' diventata visibile (`#610`).
	 *
	 * ⚠️ **E' l'array intero, non un aggregato.** Un digest scalare distinguerebbe gli stessi casi, ma il diff
	 * di `RTScenarioSession` smetterebbe di poter dire QUALE slot e' cambiato — e l'ordine e' gia'
	 * deterministico, perche' `AbilityCooldowns` e' indicizzato per slot e `SyncAbilityCooldowns` lo tiene
	 * allineato ad `Abilities`. Non serve l'ordinamento che `Statuses` richiede.
	 *
	 * ⛔ **Non e' il piano.** Qui c'e' il cooldown REALE, cioe' quanto manca; l'intento di usare un'abilita'
	 * vive nella pianificazione ed e' privato della squadra che lo dichiara — la stessa distinzione che
	 * `D-261` fa fra `Facing` e `PlannedFacing`.
	 */
	UPROPERTY() TArray<int32> AbilityCooldowns;
	/**
	 * Il budget di Action Point di base del turno ([D-615] (2); E38 CP 38.11). E' stato, nato da risoluzioni passate come la
	 * ricarica di [D-333]; il modificatore scelto nel piano (l'overclock) e' un intento e qui non entra.
	 */
	UPROPERTY() int32 ActionPointBudget = 0;

	/**
	 * La squadra che ha marcato l'unita', `INDEX_NONE` se non e' marcata — `D-641` (2), `#4212`. Il marchio vale per
	 * gli attacchi della squadra che l'ha posto (`ARTUnit::ApplyMarkedBy`), quindi lo stesso `Status.Marked` posto da
	 * due squadre diverse sono due stati diversi.
	 */
	UPROPERTY() int32 MarkedByTeam = INDEX_NONE;
};

/**
 * Checksum dello stato di fine partita (CP 12.1, issue #81).
 *
 * Copre unità, **stati**, **terreni modificati**, **strutture** e **progresso degli obiettivi**: prima
 * copriva le sole unità, e due finali che differivano solo per il campo — una cella in fiamme, una copertura
 * eretta, un obiettivo conquistato — davano lo stesso hash.
 *
 * ⚠️ **Cosa NON copre, e va saputo prima di fidarsene** (trovato in code review): copre il *valore corrente*
 * di terreni e strutture, non la loro **scadenza**. `ARTTurnManager` tiene separati `DynamicSurfaces`,
 * `DynamicArcs` e `DynamicCovers` — e' li' che vivono `TurnsRemaining` e, per le coperture, `FreeRotations`,
 * che decide se la prossima `Reconfigure` e' gratis. Due finali con la stessa copertura ma diversa durata
 * residua, o diverse rotazioni gratuite, danno oggi lo **stesso** hash: sono stati di gioco diversi che questo
 * digest non distingue. Non e' ricostruibile dalla mappa, perche' quei dati per scelta non ci stanno.
 *
 * Perché conta oltre al DoD: il corpus golden di CP 12.6 (#178) confronta TurnLog **e** checksum. Un checksum
 * cieco all'ambiente avrebbe delegato tutta la copertura ambientale al solo TurnLog, senza dirlo.
 */
UCLASS()
class REFACTORTACTICS_API URTMatchStateHashLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Digest FNV-1a dello stato finale: stesso idioma di `URTTurnLogLibrary::HashTurnLog`, e come quello
	 * mescola **solo interi** (invariante #4).
	 *
	 * Ordine totale e stabile: le unità per `Id`, le celle nell'ordine canonico dell'asset (`SortCells`), gli
	 * stati ordinati per nome, ciascuno con la sua durata (a parità di nome decide la durata). Permutare gli ingressi non cambia il risultato — è la proprietà che rende il
	 * checksum una prova di determinismo invece di una sua vittima.
	 *
	 * @param Map        mappa a fine partita: superfici, coperture, bordi, archi e revisione.
	 * @param Units      stato delle unità (l'ordine dell'array è irrilevante).
	 * @param TeamScores progresso obiettivo per squadra, indicizzato per `TeamId`.
	 */
	static uint32 HashMatchState(const URTHexMapAsset* Map, const TArray<FRTUnitStateDigest>& Units,
		const TArray<int32>& TeamScores);

	/**
	 * Costruisce i digest dalle unità. **Una sola implementazione, usata sia dall'harness sia dalla
	 * partita** ([D-084](../../../docs/decisions/RT_PDR_00_Decision_Log.md)).
	 *
	 * Duplicarla sarebbe il difetto che questa funzione esiste per evitare: due costruzioni che divergono
	 * anche di un campo producono hash diversi per lo stesso stato, e nessuno se ne accorge finché qualcuno
	 * non prova a confrontare un corpus con una partita.
	 *
	 * ⚠️ **Include le unità morte**, con `bAlive = false`. È il motivo per cui quel campo esiste: filtrarle
	 * renderebbe indistinguibili «tre vivi e un caduto» da «tre vivi e basta». Chi chiama deve quindi
	 * passare le unità **prima** che vengano distrutte — in `ARTTurnManager` significa prima di
	 * `DestroyDefeatedUnits`.
	 */
	static TArray<FRTUnitStateDigest> BuildUnitDigests(const TArray<ARTUnit*>& Units);
};
