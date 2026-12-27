#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "RTStartupReport.generated.h"

/**
 * La **fase** dell'allestimento, mentre il caricamento e' in corso.
 *
 * ⚠️ **Esiste perche' il DoD di CP 46.2 chiede una fase che qualcuno produca.** Il DoD nomina i messaggi
 * *«Loading map…», «Initializing scenario…», «Preparing bots…»*: stringhe scelte a mano nel widget
 * sarebbero **percentuali con un nome**, cioe' lo stesso dato inventato che il DoD vieta quando parla
 * della barra di avanzamento.
 *
 * Qui la fase e' un **dato**: il widget la legge, non la compone.
 */
UENUM(BlueprintType)
enum class ERTLoadPhase : uint8
{
	/** Nessun caricamento in corso. */
	Idle,
	/** Si sta costruendo la mappa esagonale (`ApplyMapSource`). */
	Map,
	/** Si stanno applicando formato e regole (`ApplyMatchFormat`). */
	Scenario,
	/** Si stanno schierando le unita' e i profili bot. */
	Bots,
	/** Allestimento concluso: la partita e' giocabile. */
	Ready
};

/**
 * L'esito dell'**avvio della partita**. Elenco **chiuso**, come `ERTNavResult` (CP 46.1) e come gli esiti
 * del contratto del puntatore: se un avvio non produce uno di questi, il caso non e' descritto e si
 * dichiara qui prima di scriverlo.
 *
 * ## Perche' un vocabolario proprio, e perche' istruito prima di scrivere
 *
 * Gli altri vocabolari di esito del repository — `ERTHexTargetReason`, `ERTActionInvalidReason`,
 * `ERTHexWaypointReason`, `ERTDisplacementBlockReason`, `ERTMatchEndReason`, `ERTMoveOutcome`,
 * `ERTNavResult` — **non coprono l'avvio**. L'alternativa non e' «nessun vocabolario»: e' un motivo che
 * nasce come `FString` composta dentro il widget, e allora la UI diventerebbe la sorgente della
 * spiegazione — una seconda autorita' su *perche'* qualcosa non e' partito, libera di divergere dal log.
 * Ogni valore qui sotto corrisponde a un punto di uscita reale — in `RTMatchBootstrapper.cpp` e, per
 * l'avvio dal menu e il ritorno al menu, nel navigatore — non immaginato.
 *
 * ## La divisione che conta: fatale contro degradato
 *
 * Il DoD di CP 46.2 descrive un mondo binario — o parte, o `SCENARIO COULD NOT START`. Il codice non si
 * comporta cosi': diversi esiti sono **ripieghi** che fanno partire una partita normale — l'arena di
 * PROVA o demo al posto della mappa d'autore, il formato di RIPIEGO.
 *
 * Da qui le due forme, e `IsFatal()` e' cio' che le separa:
 *
 * - **fatale** → la partita non e' allestita → **modale**, e il giocatore deve uscire;
 * - **degradato** → la partita parte, ma non e' quella che si crede → **banner** persistente.
 */
UENUM(BlueprintType)
enum class ERTStartupOutcome : uint8
{
	/** Allestita come dichiarato: mappa d'autore, formato dichiarato. Nessun banner. */
	Ok,

	// ── Fatali: `ApplyMatchFormat` restituisce `false` e la partita NON viene allestita ──────────────

	/** Il `MatchFormat` assegnato non passa il proprio validator. Contenuto sbagliato: si rifiuta. */
	FormatAssetInvalid,
	/** Il formato **spedito** non e' valido: difetto di codice, non di dato. */
	ShippedFormatInvalid,
	/** Formato e mappa non combaciano (CP 19.1): un 3v3 su una mappa 2v2 non e' una partita piu' stretta. */
	FormatMapMismatch,
	/**
	 * Un eroe della formazione non e' nel catalogo (`#1069`): l'allestimento si ferma.
	 *
	 * ⚠️ **Fatale, non un Warning**: una guardia che facesse `continue` farebbe partire la partita con le
	 * unita' risolte e senza le altre. E' lo stesso dato che `FormatMapMismatch` protegge dall'altro lato —
	 * quanti ne schiera il formato — e riceve lo stesso trattamento.
	 */
	RosterHeroMissing,

	// ── Degradati: la partita parte, ma non e' quella che si crede ──────────────────────────────────

	/**
	 * `MapSource=GeneratedTestArena`: si gioca sulla mappa di PROVA.
	 *
	 * Senza questo valore il caso resterebbe solo una riga di log.
	 */
	UsingTestArena,
	/** `MapSource=GeneratedDemoArena`: arena di ripiego per scelta esplicita. */
	UsingDemoArena,
	/**
	 * Il livello non porta **nessun** `MapAsset`: si ripiega sull'arena demo.
	 *
	 * ⚠️ **Non copre l'asset presente e vuoto**, che e' `LevelMapEmpty` (#1921): i due casi mandano a
	 * correggere cose diverse, e una frase sola li confonderebbe.
	 */
	LevelMapMissing,
	/**
	 * Il livello porta un `MapAsset` che ha **zero celle**: si ripiega sull'arena demo (#1921).
	 *
	 * 🔑 **E' il caso osservato dei due**, documentato in `RTMatchBootstrapper`: *«un asset assegnato ma
	 * VUOTO non allestisce nulla e premere Play mostra una schermata nera senza spiegazione (osservato in
	 * PIE su `L_DevSandbox`, il cui asset si e' ritrovato a 0 celle)»*. Ha un esito proprio per la stessa
	 * ragione di `MatchRequestNotConsumed`: la causa e la correzione sono diverse da quelle del fratello, e
	 * dire «il livello non porta una mappa» a chi l'actor **l'ha posato** lo manda a cercare un difetto che
	 * non ha.
	 *
	 * Degradato come `LevelMapMissing`: il ripiego e' lo stesso, cambia solo cio' che viene detto.
	 */
	LevelMapEmpty,
	/**
	 * `MatchLevel` non e' configurato: `PLAY` non sa quale livello aprire (CP 46.4, #939).
	 *
	 * 🔴 **Fatale, a differenza di `LevelMapMissing`**, e la differenza e' il ripiego: li' la mappa manca ma
	 * l'arena demo la sostituisce, qui non c'e' niente da aprire e la partita non parte. Un esito senza
	 * ripiego che non fosse fatale lascerebbe il modale disarmato, cioe' un fallimento invisibile.
	 */
	MatchLevelUnset,
	/**
	 * `MatchLevel` e' configurato ma la richiesta precedente non e' stata consumata (CP 46.4, #939).
	 *
	 * ⚠️ Non e' un errore di configurazione: e' un aggancio mancante nel codice — nessuno chiama
	 * `ConsumePendingMatchLevel`. Ha un esito proprio perche' la causa e la correzione sono diverse da
	 * quelle di `MatchLevelUnset`, e un modale che le confondesse manderebbe a controllare il file sbagliato.
	 */
	MatchRequestNotConsumed,
	/**
	 * Nessun formato assegnato **ne' spedito**: regole di ripiego.
	 *
	 * ⚠️ **Ramo raro**: `Format.Skirmish2v2` e' spedito da C++ (`9f44570d`), quindi in una build normale
	 * non ci si arriva.
	 */
	UsingFallbackFormat,
	/** Nessun `ARTTurnManager` nel livello: il formato non ha destinatario e non e' stato applicato. */
	NoTurnManager,

	/**
	 * `FrontendLevel` non e' configurato: `RETURN TO MAIN MENU` non sa quale livello aprire (CP 46.6, #941).
	 *
	 * 🔴 **Fatale, e senza ripiego.** Non si puo' «tornare al menu approssimativamente»: se il livello non
	 * e' dichiarato, l'unica alternativa a un errore rumoroso e' un pulsante che non fa niente — cioe' il
	 * soft-lock che il DoD di CP 46.1 chiama dead-end. Stessa forma e stessa ragione di `MatchLevelUnset`.
	 */
	FrontendLevelUnset,

	/**
	 * `RETURN TO MAIN MENU` e' gia' stato chiesto e nessuno ha raccolto la richiesta (CP 46.6, #941).
	 *
	 * ⚠️ Gemello di `MatchRequestNotConsumed`, e per lo stesso motivo ha un esito proprio: la causa non e'
	 * nel `.ini` ma nel codice — nessuno chiama `ConsumePendingFrontendLevel`. Nel ciclo di partita il
	 * consumatore e' `ARTGameMode`, non `ARTFrontendGameMode`: sono due mondi diversi, e ciascun lato del
	 * confine ha bisogno del proprio.
	 */
	FrontendReturnNotConsumed,

	/**
	 * La formazione di una squadra non ha tante voci quante il formato ne schiera (`#2748`): l'allestimento
	 * si ferma.
	 *
	 * ⚠️ **Il rifiuto porta una nota nel rapporto, non solo un `Error` nel log.** La formazione si scrive
	 * anche da riga di comando, quindi anche su un pacchetto, dove quel log non lo legge nessuno: con il solo
	 * `Error` e un `return` resterebbero un campo vuoto e nessun modale.
	 *
	 * In coda all'enum come ogni esito nuovo: e' `BlueprintType`, e cio' che un asset serializza e' l'indice.
	 */
	RosterCountMismatch,

	/**
	 * Lo stesso eroe compare due volte nelle formazioni, nella stessa squadra o fra le due (`#2748`,
	 * decisione d'autore): l'allestimento si ferma.
	 *
	 * 🔴 **Fatale, non un `Warning` che salta la copia**: saltarla farebbe partire la partita con un'unita'
	 * in meno — una partita che sembra normale e non e' quella dichiarata. Dalla console basta un refuso per
	 * scrivere due volte lo stesso nome. E' la stessa regola di `RosterHeroMissing` (`#1069`): una formazione
	 * che nessuno puo' onorare non e' una partita piu' piccola.
	 */
	RosterHeroRepeated
};

/**
 * Una nota d'avvio: **la categoria** piu' il dettaglio gia' prodotto dal codice.
 *
 * ⚠️ Il `Detail` non e' il motivo — e' il suo *dettaglio*. Il motivo e' `Outcome`, ed e' quello che decide
 * la forma (modale o banner) e che un test puo' asserire. `ResolveRules` e `ValidateAgainstMap` producono
 * gia' quelle stringhe: qui vengono **trasportate**, non ricomposte. E' lo stesso rapporto che il TurnLog
 * ha fra un reason code e i suoi parametri.
 */
USTRUCT(BlueprintType)
struct REFACTORTACTICS_API FRTStartupNote
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Frontend")
	ERTStartupOutcome Outcome = ERTStartupOutcome::Ok;

	/** Dettaglio leggibile, prodotto da chi ha rilevato la condizione. Puo' essere vuoto. */
	UPROPERTY(BlueprintReadOnly, Category = "Frontend")
	FString Detail;

	FRTStartupNote() = default;
	FRTStartupNote(ERTStartupOutcome InOutcome, FString InDetail = FString())
		: Outcome(InOutcome), Detail(MoveTemp(InDetail))
	{
	}
};

/**
 * Cosa e' successo all'avvio, in una forma che un widget puo' leggere **senza interpretare testo**.
 *
 * ⚠️ **Le note sono una LISTA, non una sola.** Un avvio accumula piu' condizioni insieme — mappa di
 * ripiego **e** nessun `TurnManager`, per esempio, che e' il caso provato end-to-end da
 * `BothFallbacksAreReportedTogether`. Mostrarne una sola nasconderebbe l'altra, e le ridurrebbe a cio' che
 * sono senza report: due righe di log **separate**, nessuna delle quali qualcuno ha motivo di andare a
 * cercare.
 */
USTRUCT(BlueprintType)
struct REFACTORTACTICS_API FRTStartupReport
{
	GENERATED_BODY()

	/** Ogni condizione rilevata durante l'allestimento, nell'ordine in cui si e' presentata. */
	UPROPERTY(BlueprintReadOnly, Category = "Frontend")
	TArray<FRTStartupNote> Notes;

	/** La fase raggiunta. `Ready` solo se l'allestimento e' arrivato in fondo. */
	UPROPERTY(BlueprintReadOnly, Category = "Frontend")
	ERTLoadPhase Phase = ERTLoadPhase::Idle;

	void Add(ERTStartupOutcome Outcome, FString Detail = FString())
	{
		if (Outcome != ERTStartupOutcome::Ok)
		{
			Notes.Emplace(Outcome, MoveTemp(Detail));
		}
	}

	void Reset()
	{
		Notes.Reset();
		Phase = ERTLoadPhase::Idle;
	}
};

/** Funzioni pure sugli esiti d'avvio. Nessuno stato: si possono provare senza mondo. */
UCLASS()
class REFACTORTACTICS_API URTStartupReportLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * `true` se l'esito **impedisce** la partita. E' la funzione che sceglie fra modale e banner, ed e' il
	 * solo posto in cui quella divisione e' scritta: un widget che la ridecidesse sarebbe la seconda
	 * autorita' che questo tipo esiste per evitare.
	 */
	UFUNCTION(BlueprintPure, Category = "Frontend")
	static bool IsFatal(ERTStartupOutcome Outcome);

	/** `true` se la partita e' partita ma non e' quella dichiarata: e' il dominio del banner. */
	UFUNCTION(BlueprintPure, Category = "Frontend")
	static bool IsDegraded(ERTStartupOutcome Outcome);

	/** L'esito fatale del report, `Ok` se non ce n'e' nessuno. Un avvio ne ha al massimo uno: si ferma li'. */
	UFUNCTION(BlueprintPure, Category = "Frontend")
	static ERTStartupOutcome FindFatal(const FRTStartupReport& Report);

	/** `true` se il report porta almeno una condizione degradata da mostrare nel banner. */
	UFUNCTION(BlueprintPure, Category = "Frontend")
	static bool HasDegradation(const FRTStartupReport& Report);

	/** Riga breve e leggibile per una nota: e' il **testo del banner**, e nasce qui, non nel widget. */
	UFUNCTION(BlueprintPure, Category = "Frontend")
	static FText DescribeOutcome(ERTStartupOutcome Outcome);
};
