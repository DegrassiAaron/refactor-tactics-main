#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Map/RTCellId.h"
#include "Map/RTHexCellData.h"
#include "RTHexCoverLibrary.generated.h"

class URTHexMapAsset;

/**
 * Danno RACCOLTO contro la struttura su un bordo, gia' sommato per bordo (invariante #3: l'ordine dei colpi
 * non cambia l'esito). La coppia di celle identifica il bordo senza bisogno di una direzione: e' la stessa
 * convenzione con cui il TurnLog lo scrivera' in `SrcCell`/`TgtCell`.
 */
USTRUCT(BlueprintType)
struct FRTStructureHit
{
	GENERATED_BODY()

	/** Cella dal lato di chi colpisce. */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|Hex")
	FRTCellId From;

	/** Cella oltre il bordo colpito. */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|Hex")
	FRTCellId To;

	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|Hex")
	int32 Amount = 0;

	/** Chi ha colpito per primo in ordine canonico: serve al TurnLog, non al calcolo. */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|Hex")
	int32 AttackerId = INDEX_NONE;

	/**
	 * GLI INTENTI che hanno prodotto questo colpo, in ordine canonico — `#3281`, [D-437].
	 *
	 * 🔑 **TUTTI e non il primo, ed e' la differenza con `AttackerId` qui sopra.** Quel campo dichiara di
	 * portare *«chi ha colpito per primo»*: un **rappresentante**, scelto perche' al TurnLog basta un nome.
	 * All'identita' dell'AZIONE un rappresentante non basta: nominarne una su un bordo colpito da due
	 * sarebbe un confine d'atto che racconta meta' della causa.
	 *
	 * ⛔ **Serve al TurnLog, non al calcolo**, come `FRTAttackFootprint::IntentIndex` dichiara per se'. Il
	 * danno lo decide `Amount`; questi indici dicono soltanto **chi lo ha chiesto**.
	 *
	 * ⚠️ **Indici e non `FName`, e non e' una comodita'.** `URTHexCombatLibrary` non conosce le
	 * `FRTActionDef` e `FRTHexAttackIntent` non porta l'identita' dell'azione: farla entrare qui creerebbe
	 * la **seconda fonte** che [D-098] vieta. La regola *«azioni uguali si nomina, diverse si tace»* si
	 * applica dove `IntentDefs` e' gia' l'unica fonte — `ApplyEnvironmentChanges`, con la stessa forma che
	 * il rifiuto di posa usa qualche riga piu' su.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|Hex")
	TArray<int32> IntentIndices;

	FRTStructureHit() = default;
	FRTStructureHit(const FRTCellId& InFrom, const FRTCellId& InTo, int32 InAmount, int32 InAttackerId)
		: From(InFrom), To(InTo), Amount(InAmount), AttackerId(InAttackerId) {}
};

/** Cosa e' successo a una struttura dopo il danno: quanto le resta, e se e' caduta. */
USTRUCT(BlueprintType)
struct FRTCoverDamageResult
{
	GENERATED_BODY()

	/** Cella che PORTA la voce di copertura (puo' essere una delle due facce del bordo). */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|Hex")
	FRTCellId Cell;

	/** Cella oltre il bordo: con `Cell` identifica la barriera in modo leggibile nel log. */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|Hex")
	FRTCellId Toward;

	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|Hex")
	ERTHexCoverType Type = ERTHexCoverType::None;

	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|Hex")
	int32 RemainingIntegrity = 0;

	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|Hex")
	bool bDestroyed = false;

	/**
	 * Chi ha colpito, propagato da `FRTStructureHit` (#405). Serve al TurnLog e non al calcolo, come nell'hit
	 * da cui viene: senza, l'informazione esiste in ingresso e si perde in uscita, e la voce di copertura
	 * danneggiata resta l'unica del combattimento che non sa dire chi l'ha prodotta.
	 *
	 * E' un INDICE, non un Actor: lo strato resta puro (stessa disciplina di `AttackerId`).
	 */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|Hex")
	int32 AttackerId = INDEX_NONE;

	/**
	 * Gli intenti che hanno prodotto il colpo, propagati da `FRTStructureHit` — `#3281`, [D-437].
	 *
	 * ⚠️ **Le due facce di un bordo ridondante ricevono gli STESSI indici**, ed e' corretto: sono lo stesso
	 * colpo letto dai due lati (`#3279`), non due colpi. ∴ i due eventi porteranno la **stessa** azione e
	 * `Next Action` li leggera' come **un** atto — che e' cio' che lega le due decisioni.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|Hex")
	TArray<int32> IntentIndices;
};

/**
 * Semantica del BORDO fra due celle adiacenti: che copertura c'e', e se nega l'attraversamento.
 *
 * Esiste come libreria propria perche' la stessa domanda la fanno tre aree che non devono dipendere l'una
 * dall'altra — la vista (`URTHexVisionLibrary`), il grafo di traversata (`URTHexPathLibrary`) e il combat
 * (`URTHexCombatLibrary`). Con la regola in un solo posto non possono divergere: una copertura che blocca la
 * vista ma non il passo sarebbe un difetto invisibile finche' qualcuno non ci cammina attraverso.
 */
UCLASS()
class REFACTORTACTICS_API URTHexCoverLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Direzione esagonale da `From` a `To` se le due celle sono adiacenti sullo STESSO layer.
	 * Falso altrimenti (celle lontane, uguali, o su layer diversi: quelle si collegano con archi espliciti).
	 */
	static bool EdgeDirection(const FRTCellId& From, const FRTCellId& To, ERTHexDirection& OutDirection);

	/**
	 * Copertura sul bordo fra due celle ADIACENTI, vista dai due lati: vale la PIU' ALTA delle due voci.
	 *
	 * Il dato sta su un bordo di una cella sola, ma una barriera e' fisica: chi la disegna ne mette una, e la
	 * regola non deve dipendere da quale delle due celle l'ha ricevuta (decisione sulla issue #70, 2026-08-07).
	 * `None` se le celle non sono adiacenti, se una manca dalla mappa o se `Map` e' nullo.
	 */
	UFUNCTION(BlueprintPure, Category = "RefactorTactics|Hex")
	static ERTHexCoverType CoverBetween(const URTHexMapAsset* Map, const FRTCellId& From, const FRTCellId& To);

	/**
	 * Vero se il bordo fra due celle adiacenti NEGA l'attraversamento — vista, passo e proiettili.
	 * Lo fanno la copertura ALTA (la bassa ripara chi ci sta dietro, non chiude il passaggio) e una PORTA
	 * chiusa o bloccata (CP 9.3). E' l'unico punto che risponde alla domanda: cambiarlo aggiorna insieme
	 * `URTHexVisionLibrary`, `URTHexPathLibrary` e il combat, che non hanno una risposta propria.
	 */
	UFUNCTION(BlueprintPure, Category = "RefactorTactics|Hex")
	static bool BlocksTraversal(const URTHexMapAsset* Map, const FRTCellId& From, const FRTCellId& To);

	/**
	 * Vero se sul lato fra `Cell` e il suo vicino in `Edge` sta un pannello di bordo, una copertura o una porta,
	 * da una parte o dall'altra.
	 *
	 * E' cio' che `RebuildInstances` posa con `AddEdgePanel`, che legge `Covers` e `Doors` della cella che li porta.
	 * Il velo mostra quel pannello se e' accesa una delle due celle (#3691), quindi chi guarda una cella vista lo
	 * vede gia': chiederlo qui non rivela niente. Una copertura di tipo `None` non e' un pannello; una porta si'.
	 *
	 * ⚠️ **Precondizione**: chi chiama chiede solo di celle che la squadra vede o ricorda. La funzione legge la mappa autorevole e non
	 * guarda il velo: chiesta di una cella mai vista, direbbe un pannello che chi guarda non puo' conoscere.
	 */
	static bool EdgeHasPanel(const URTHexMapAsset* Map, const FRTCellId& Cell, ERTHexDirection Edge);

	/**
	 * Applica alla mappa il danno raccolto contro le strutture: scala l'integrita' e RIMUOVE la copertura che
	 * arriva a zero. Ritorna solo cio' che e' cambiato davvero, in ordine canonico, cosi' il chiamante ha
	 * esattamente le voci da scrivere nel TurnLog.
	 *
	 * Muta la mappa (la copia di lavoro della partita, non l'asset su disco: la duplica `ARTGameMode`), quindi
	 * va chiamata a FASE CONCLUSA — non colpo per colpo. Ogni modifica passa da `AddOrUpdateCell`, che
	 * incrementa la revisione: e' il segnale che invalida cache di lookup e percorsi.
	 *
	 * Un bordo su cui non c'e' nessuna copertura non produce nulla e non tocca ne' hash ne' revisione.
	 */
	static TArray<FRTCoverDamageResult> ApplyStructureDamage(URTHexMapAsset* Map,
		const TArray<FRTStructureHit>& Hits);

	/**
	 * ERIGE una copertura sul bordo `Edge` della cella `Cell` (CP 9.5). Vero solo se e' nata davvero.
	 *
	 * Rifiuta — senza toccare ne' hash ne' revisione — la mappa nulla, la cella che non esiste, un tipo `None`,
	 * un'integrita' non positiva e un bordo GIA' occupato. «Non sovrapponibile» e' del catalogo
	 * (`Action.CreateCover`), e qui il controllo guarda ENTRAMBE le facce del bordo: una copertura dichiarata
	 * dal vicino e' la stessa barriera, e aggiungerne una seconda produrrebbe un muro che regge il doppio.
	 *
	 * **Piu' severo di `ValidateMap`, e va detto**: la validazione dell'asset rifiuta due coperture sullo
	 * stesso bordo della STESSA cella (CP 9.1), ma non ha mai guardato la faccia opposta del vicino — quindi
	 * una mappa disegnata a mano puo' ancora contenere il doppione che qui si rifiuta di creare. E'
	 * un'asimmetria fra dato d'autore e dato di partita, non un'invariante gia' esistente che questa funzione
	 * si limita a far valere.
	 *
	 * Passa da `AddOrUpdateCell`, che incrementa la revisione: e' il canale con cui cache di lookup e percorsi
	 * si accorgono del cambiamento. La DURATA non e' qui: una libreria di mappa non conosce i turni — la tiene
	 * `ARTTurnManager`, come per superfici e archi temporanei.
	 */
	static bool AddCover(URTHexMapAsset* Map, const FRTCellId& Cell, ERTHexDirection Edge, ERTHexCoverType Type,
		int32 Integrity);

	/**
	 * TOGLIE la copertura dal bordo `Edge` della cella `Cell`. Vero solo se ce n'era una.
	 *
	 * Toglie la faccia dichiarata da `Cell`: e' quella che `AddCover` ha creato, ed e' l'unica che puo'
	 * esistere per una copertura eretta in partita. Una barriera disegnata a mano su entrambe le facce resta
	 * dato di mappa, e non la si smonta da qui.
	 */
	static bool RemoveCover(URTHexMapAsset* Map, const FRTCellId& Cell, ERTHexDirection Edge);
};
