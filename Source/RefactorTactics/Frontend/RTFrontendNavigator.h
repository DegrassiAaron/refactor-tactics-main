#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Frontend/RTScreenStack.h"
#include "Frontend/RTMatchResultViewModel.h"
// Per `ERTLoadPhase`, che `BackFromError` prende come parametro. E' l'unico punto in cui la navigazione
// tocca un tipo d'avvio, e la direzione della dipendenza e' voluta: il flow legge un dato dello startup,
// mai il contrario — `RTStartupReport.h` non sa che esista un navigatore.
#include "Frontend/RTStartupReport.h"
#include "RTFrontendNavigator.generated.h"

class UUserWidget;

/**
 * Una schermata dichiarata in configurazione: **il nome, e cosa disegnarlo** (CP 46.3, `#938`).
 *
 * ⚠️ **Esiste perche' ha un lettore**: `RegisterScreensFromConfig`, che senza questo tipo non avrebbe
 * niente da leggere — `UPROPERTY(Config)` sa deserializzare un array di `USTRUCT`, non una `TMap`. Un tipo
 * come questo senza consumatori sarebbe un'esposizione da togliere.
 *
 * ⚠️ **Niente `EditAnywhere`**: questi campi si scrivono in `DefaultGame.ini`, non in un pannello.
 * Esporli all'editor li farebbe sembrare il modo previsto di dichiarare le schermate senza esserlo.
 */
USTRUCT()
struct FRTScreenBinding
{
	GENERATED_BODY()

	/** Il nome della schermata. Vuoto significa **scartata**: un id assente non e' indirizzabile. */
	UPROPERTY()
	FName ScreenId;

	/**
	 * La classe del widget da presentare.
	 *
	 * ⚠️ `TSoftClassPtr` e non `TSubclassOf`: registrare una schermata **non deve caricare** il suo
	 * `.uasset`. E' cio' che permette a `RegisterScreens` di girare in un test headless senza i `WBP_RT_*`:
	 * i binari sono lavoro d'editor, e un test di navigazione non deve dipenderne.
	 */
	UPROPERTY()
	TSoftClassPtr<UUserWidget> WidgetClass;
};

/**
 * `PLAY` e' stato premuto e la richiesta e' PENDENTE: chi ha il mondo la consuma e apre il livello.
 *
 * ⚠️ **L'ordine e' parte del contratto**: il broadcast avviene DOPO che `PendingMatchLevel` e' scritto,
 * cosi' un ascoltatore che consuma dentro il callback la trova. E' verificato, perche' l'ordine inverso
 * darebbe un consumatore che non trova nulla e una richiesta che resta li' — cioe' il difetto che la
 * guardia di `StartMatch` segnala al `PLAY` successivo.
 *
 * ⛔ **Serve perche' il consumatore non puo' SAPERE quando.** Senza annuncio dovrebbe interrogare lo stato
 * a ogni frame, e `CLAUDE.md` vieta il Tick per decidere sequencing.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FRTOnMatchRequested, const FString&, LevelName);

/**
 * `RETURN TO MAIN MENU` e' stato premuto e lo smontaggio e' PENDENTE: chi ha il mondo lo consuma e apre il
 * livello del frontend (CP 46.6, `#941`).
 *
 * ⚠️ **Gemello di `FRTOnMatchRequested`, e la simmetria e' voluta**: sono i due versi dello stesso confine
 * — il navigatore decide, chi ha un mondo esegue. Un solo delegate per entrambi avrebbe fatto decidere al
 * consumatore *quale* dei due versi stesse guardando, in base al nome del livello ricevuto.
 *
 * ⛔ **I due consumatori non sono lo stesso Actor.** `PLAY` lo raccoglie `ARTFrontendGameMode`, che vive
 * sulla mappa del menu; il ritorno lo raccoglie `ARTGameMode`, che vive sulla mappa di partita. Sono due
 * mondi, e ciascuno ha bisogno del proprio consumatore.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FRTOnReturnToFrontendRequested, const FString&, LevelName);

/**
 * **L'unico owner del flow del frontend** (CP 46.1, #936).
 *
 * Possiede lo stack logico (`FRTScreenStack`) e ne traduce le transizioni in widget. E' l'unico punto che
 * crea, mette a schermo e smonta le **schermate del frontend** — ed e' il criterio **verificabile** del
 * DoD, non un'intenzione:
 *
 *     grep -rn "AddToViewport\|RemoveFromParent\|CreateWidget" Source/
 *
 * ⚠️ **Il comando trova anche widget fuori dal navigatore** — del HUD di partita, delle console di debug,
 * dell'overlay del verdetto PIE — e nessuno e' una schermata del frontend. Il criterio e' che nessuno di quei
 * punti crei un `WBP_RT_*` del frontend: si legge sulle schermate, non su ogni widget del codebase.
 *
 * ## Perche' un `UGameInstanceSubsystem`
 *
 * Perche' il frontend deve **sopravvivere al cambio di livello**: `Main Menu -> partita -> Main Menu` e' il
 * ciclo di E46, e un owner del flow che muore col livello perderebbe lo stack proprio nel momento in cui
 * serve a tornare indietro. Un `AHUD` o un `APlayerController` non vanno bene per la stessa ragione — sono
 * per-livello e per-giocatore, mentre il back stack e' del **gioco**.
 *
 * ## Cosa NON fa
 *
 * - **Non decide la precedenza dell'input.** `ERTPointerContext::Modal` e la precedenza
 *   `Modal/Reaction UI > HUD > world tactical hit` sono di **CP 11.8**, e questo navigatore non li tocca:
 *   e' il vincolo esplicito di #936. Qui si decide *quale schermata e' visibile*, li' *chi consuma un
 *   click in partita*.
 * - **Non contiene regole di gioco.** Nessuna schermata legge o scrive lo stato del resolver.
 */
UCLASS(Config = Game)
class REFACTORTACTICS_API URTFrontendNavigator : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	/**
	 * **L'unica cosa che il GameMode del frontend deve sapere** (CP 46.3): registra i binding dichiarati
	 * in configurazione e apre la radice.
	 *
	 * ⚠️ **L'ordine e' la ragione per cui questa funzione esiste**, invece di lasciare due chiamate dentro
	 * un `BeginPlay`. `InitializeFrontend` presenta la radice **subito**: se i binding non fossero ancora
	 * arrivati, `SyncPresentation` uscirebbe alla prima riga e lascerebbe lo stack corretto sopra uno
	 * schermo vuoto — di nuovo un fallimento indistinguibile dal successo. Dentro un `BeginPlay`
	 * quell'ordine sarebbe una convenzione da ricordare; qui e' una riga sola e un test lo verifica.
	 *
	 * ⚠️ **Non la chiama il subsystem da se'.** Un `UGameInstanceSubsystem` nasce con la `GameInstance`,
	 * cioe' su **ogni** mappa: auto-avviarsi metterebbe il Main Menu sopra una partita in corso. Chi apre
	 * il frontend e' la mappa del frontend, tramite `ARTFrontendGameMode`.
	 */
	UFUNCTION(BlueprintCallable, Category = "Frontend")
	bool StartFrontend();

	/**
	 * Avvia il frontend da un **elenco esplicito** invece che dalla configurazione. E' il corpo di
	 * `StartFrontend`, separato dalla lettura del `.ini`.
	 *
	 * ⚠️ **Non e' `BlueprintCallable`.** La via Blueprint **esiste gia'**: `RegisterScreen` e' esposta da
	 * CP 46.1. UHT rifiuta la firma (`TArray<FRTScreenBinding>` non e' un tipo Blueprint), e marcare la
	 * struct `BlueprintType` per farla passare sarebbe un'esposizione senza consumatori.
	 *
	 * Resta C++ puro perche' e' cio' che rende **verificabile** il contratto di `StartFrontend`: senza un
	 * modo di passare un elenco vuoto, il ramo «zero schermate» si proverebbe solo manomettendo `GConfig`.
	 */
	bool StartFrontendFrom(const TArray<FRTScreenBinding>& InScreens);

	/**
	 * Registra i binding dichiarati in `DefaultGame.ini`, e restituisce **quanti ne sono entrati davvero**.
	 *
	 * Sezione `[/Script/RefactorTactics.RTFrontendNavigator]`, una riga `+Screens=(...)` per schermata.
	 */
	UFUNCTION(BlueprintCallable, Category = "Frontend")
	int32 RegisterScreensFromConfig();

	/**
	 * Registra un elenco di binding, e restituisce **quanti ne sono entrati**.
	 *
	 * ⚠️ **Il valore di ritorno non e' una comodita'.** Le voci incomplete vengono scartate in silenzio —
	 * e' l'unico comportamento sensato per un `.ini`, dove un refuso non deve impedire l'avvio — quindi il
	 * conteggio e' l'unico segnale che distingue «registrate tutte» da «registrate alcune». Un chiamante
	 * che lo ignora non si accorge di un frontend senza schermate finche' non guarda lo schermo.
	 */
	int32 RegisterScreens(const TArray<FRTScreenBinding>& InScreens);

	/**
	 * Le schermate che hanno un binding, per i test e per la diagnostica.
	 *
	 * Stesso ruolo di `GetStack()`, e stessa scelta: accessor C++ semplice e **non** `UFUNCTION`, perche'
	 * la superficie Blueprint del navigatore descrive la navigazione, non il suo inventario.
	 */
	TArray<FName> GetRegisteredScreenIds() const;

	/**
	 * Dichiara la radice e apre la prima schermata. **Va chiamata prima di ogni altra cosa**: senza radice
	 * lo stack non ha uno stato legale, e `ReturnMain` non avrebbe dove tornare.
	 *
	 * ⚠️ **Smonta e dimentica i widget della sessione precedente.** Non e' una navigazione: e' l'inizio di
	 * una sessione nuova, e i widget vivi appartengono al mondo in cui sono stati costruiti. Chi la chiama
	 * come un «assicurati di essere alla radice» idempotente paga una ricostruzione completa e **perde
	 * scroll, selezione e campi di testo** di ogni schermata gia' aperta — vedi `FindLiveWidget`.
	 * `Bindings` invece sopravvive: `StartFrontendFrom` registra e *poi* inizializza.
	 *
	 * ⚠️ **Restituisce l'esito.** Con un `RootScreenId` vuoto non inizializza niente e risponde
	 * `InvalidScreen`: un `void` lascerebbe il navigatore muto — ogni `PushScreen` successivo risponderebbe
	 * `Ok`, lo stack si muoverebbe, ma nessun widget comparirebbe mai, perche' `SyncPresentation` esce
	 * subito. Un fallimento indistinguibile dal successo e' esattamente cio' che `ERTNavResult` esiste per
	 * impedire.
	 */
	UFUNCTION(BlueprintCallable, Category = "Frontend")
	ERTNavResult InitializeFrontend(FName RootScreenId);

	UFUNCTION(BlueprintCallable, Category = "Frontend")
	ERTNavResult PushScreen(FName ScreenId);

	UFUNCTION(BlueprintCallable, Category = "Frontend")
	ERTNavResult PopScreen();

	UFUNCTION(BlueprintCallable, Category = "Frontend")
	ERTNavResult ShowModal(FName ModalId);

	UFUNCTION(BlueprintCallable, Category = "Frontend")
	ERTNavResult CloseModal();

	UFUNCTION(BlueprintCallable, Category = "Frontend")
	ERTNavResult ReturnMain();

	/**
	 * Il `BACK` di un modale d'errore d'avvio: **due esiti, e la fase decide quale**.
	 *
	 * - errore **durante il loading** (`Phase` diversa da `Ready`): non e' stato costruito niente, quindi
	 *   si chiude il modale e si torna alla schermata precedente;
	 * - errore **a partita gia' viva** (`Phase == Ready`): `ReturnMain`, che **smonta**. Un `PopScreen`
	 *   lascerebbe una partita viva **sotto** il menu, ed e' lo stato che CP 46.6 vieta.
	 *
	 * ⚠️ **Il modale si chiude prima del pop, e non e' un dettaglio d'ordine**: `PopScreen` con un modale
	 * aperto risponde `BlockedByModal` — la schermata sotto e' disabilitata. Chiamarlo direttamente
	 * lascerebbe il giocatore dentro il modale, cioe' il dead-end che il DoD di CP 46.1 vieta.
	 *
	 * ⚠️ **Il parametro e' un dato d'avvio, non una scelta gia' presa.** Chi chiama passa la fase in cui
	 * il modale e' stato armato — `URTErrorModalWidgetBase::GetPhaseWhenArmed()` — e la regola di *dove*
	 * si torna vive qui, perche' il navigatore e' l'unico owner del flow (invariante 1 di CP 46.1). Un
	 * widget che scegliesse fra `PopScreen` e `ReturnMain` sarebbe la seconda autorita' sulla navigazione.
	 */
	UFUNCTION(BlueprintCallable, Category = "Frontend")
	ERTNavResult BackFromError(ERTLoadPhase PhaseWhenArmed);

	/**
	 * `PLAY`: chiede di avviare il vertical slice (CP 46.4, #939).
	 *
	 * ⛔ **Non apre il livello, lo CHIEDE.** Questo subsystem non ha un mondo — vive sulla `GameInstance` e
	 * per contratto non tocca la scena — quindi decide *cosa* e *quando*, e l'apertura resta a chi il mondo
	 * ce l'ha, via `ConsumePendingMatchLevel`. Non e' un secondo percorso di avvio: e' lo stesso percorso
	 * in due meta', e la partita resta allestita da `ARTGameMode` col formato spedito da C++.
	 *
	 * Su `MatchLevel` vuoto **fallisce rumorosamente**: modale d'errore con la causa, non un ritorno
	 * silenzioso al menu. E' il primo punto del DoD, e il progetto ha gia' la famiglia di difetti che
	 * quel silenzio produce — un percorso che non risolve e' «un fallimento indistinguibile dal successo».
	 */
	UFUNCTION(BlueprintCallable, Category = "RefactorTactics|Frontend")
	ERTNavResult StartMatch();

	/** Annuncio di `StartMatch`: la richiesta e' pendente e attende chi la consuma. */
	UPROPERTY(BlueprintAssignable, Category = "RefactorTactics|Frontend")
	FRTOnMatchRequested OnMatchRequested;

	/**
	 * Il livello che `StartMatch` ha chiesto di aprire, e lo AZZERA.
	 *
	 * ⚠️ `Consume` e non `Get`: una richiesta letta due volte aprirebbe il livello due volte.
	 */
	UFUNCTION(BlueprintCallable, Category = "RefactorTactics|Frontend")
	FString ConsumePendingMatchLevel();

	/**
	 * Apre la schermata di fine partita con il risultato **canonico** (CP 46.5, `#940`).
	 *
	 * ⛔ **Non calcola niente.** Prende il verdetto già dato — la condizione di fine partita è di E10 e il
	 * TurnLog ne è il registro — e lo traduce nella vista che il widget legge. Il DoD lo chiede alla UI:
	 * *«un secondo calcolo nel widget sarebbe una seconda autorità che può divergere»*, e la regola vale
	 * uguale un livello più in basso: se il navigatore ricalcolasse, il widget leggerebbe comunque un
	 * secondo numero.
	 *
	 * ⚠️ **Il risultato si scrive prima del push, e si annulla se il push fallisce.** L'ordine è lo stesso
	 * di `StartMatch` e per la stessa ragione: `PushScreen` presenta il widget in modo *sincrono*, e
	 * `AddToViewport` esegue `Construct` — che è dove un widget legge `GetMatchResult()` per popolare i
	 * testi. Scrivere dopo il push gli mostrerebbe `InProgress` e round 0 alla prima apertura.
	 * Il rollback tiene la garanzia opposta: un risultato non resta dietro una schermata mai aperta.
	 */
	UFUNCTION(BlueprintCallable, Category = "RefactorTactics|Frontend")
	ERTNavResult ShowResult(const FRTMatchResult& InResult, const FRTMatchState& InState);

	/**
	 * Ciò che la schermata di fine partita mostra.
	 *
	 * ⚠️ Vuoto finché una partita non è finita, **e di nuovo vuoto appena si torna al menu**: non è un
	 * archivio dell'ultima partita, è ciò che il Result sta mostrando adesso.
	 */
	UFUNCTION(BlueprintPure, Category = "RefactorTactics|Frontend")
	const FRTMatchResultViewModel& GetMatchResult() const { return MatchResult; }

	/**
	 * `PLAY AGAIN`: ripercorre CP 46.4.
	 *
	 * ⚠️ **Passa dallo stesso `StartMatch`**, non da una seconda via d'avvio. Due percorsi che chiedono una
	 * partita sarebbero due posti in cui la guardia `MatchRequestNotConsumed` può mancare, e la ragione per
	 * cui quella guardia esiste è che una richiesta non consumata è un avvio silenziosamente perduto.
	 *
	 * Svuota lo stack **prima** di ripartire: un `Result` lasciato sotto sarebbe raggiungibile col `Back`
	 * dalla partita nuova, che è il dead-end vietato da CP 46.1.
	 */
	UFUNCTION(BlueprintCallable, Category = "RefactorTactics|Frontend")
	ERTNavResult PlayAgain();

	// ---- CP 46.6 · Pause e smontaggio (`#941`) --------------------------------------------------------

	/**
	 * `ESC` in partita: apre il menu di pausa.
	 *
	 * ⛔ **Non sospende niente, ed e' il vincolo del DoD reso codice.** Nessun `SetPause`, nessun
	 * `SetGlobalTimeDilation`, nessun flag nel `TurnManager`: il turno simultaneo non avanza da solo —
	 * `CLAUDE.md` vieta il Tick per decidere sequencing — quindi «in pausa» significa *soltanto* che una
	 * schermata copre la partita e le toglie il puntatore.
	 *
	 * E' cosi' che *«la differenza va preservata nell'architettura, non scoperta in v0.5»* diventa
	 * verificabile invece che promessa: cio' che in rete non potra' esistere e' **fermare il tempo di
	 * tutti**, e qui non si ferma alcun tempo. `Surrender`/`Leave Match` saranno un'altra cosa perche'
	 * toccheranno la simulazione; questa no. Il criterio e' un comando, e cerca la CHIAMATA:
	 *
	 *     git grep -n "SetPause(\|SetGlobalTimeDilation(" -- Source/ \
	 *       | grep -vE "^[^:]+:[0-9]+:[[:space:]]*(//|\*|/\*)"        ->  zero righe
	 *
	 * ⚠️ **Il filtro sui commenti non e' un vezzo.** Senza la parentesi il pattern troverebbe i commenti
	 * che nominano il token in prosa; senza il filtro troverebbe **se stesso**, perche' il comando
	 * documentato contiene il proprio pattern. Un criterio che si auto-invalida appena qualcuno lo scrive
	 * non e' un criterio: qui si confrontano le *chiamate*, e le righe di commento escono dal conteggio.
	 *
	 * ⚠️ **Chi toglie l'input al mondo non e' questo subsystem**: `ARTPlayerController::GetPointerContext`
	 * raccoglie `IsPauseOpen()` fra i fatti, e `URTPointerLibrary::DeriveContext` ne deriva
	 * `ERTPointerContext::Modal`. La precedenza dell'input e' di CP 11.8. Il navigatore espone uno stato;
	 * non decide chi consuma un click.
	 */
	/**
	 * **La partita e' cominciata**: la radice del flow diventa `RTScreenIds::Match`, e a schermo non c'e'
	 * niente (quell'id non ha un widget, per definizione).
	 *
	 * 🔴 **Senza questa chiamata la pausa avrebbe due dead-end** — vedi la nota su `RTScreenIds::Match`,
	 * che li descrive entrambi. In breve: lo stack resterebbe quello del menu (`[Main]`) o vuoto, quindi
	 * `RESUME` ripresenterebbe il Main Menu **sopra la partita**, e su stack vuoto la pausa diventerebbe una
	 * radice da cui non si esce.
	 *
	 * ⚠️ **La chiama `ARTGameMode::BeginPlay`, non il navigatore da se'.** Chi sa che una partita e'
	 * cominciata e' chi ha il mondo, ed e' la stessa direzione di dipendenza di `InitializeFrontend`: il
	 * subsystem non indovina in che livello si trova.
	 *
	 * ⚠️ **Vale anche quando il frontend non e' MAI partito** — PIE direttamente su `L_HexArena` — ed e'
	 * anzi il caso che la rende necessaria: li' non esiste alcuno stack, e senza di lei `ESC` ne creerebbe
	 * uno storto.
	 */
	UFUNCTION(BlueprintCallable, Category = "RefactorTactics|Frontend")
	ERTNavResult EnterMatch();

	UFUNCTION(BlueprintCallable, Category = "RefactorTactics|Frontend")
	ERTNavResult ShowPause();

	/**
	 * `RESUME`: chiude la pausa e restituisce la partita.
	 *
	 * ⚠️ **Non c'e' stato da ripristinare, ed e' il motivo per cui il criterio del DoD e' soddisfatto per
	 * costruzione.** *«`RESUME` restituisce l'input alla partita nello stato esatto in cui era»*: selezione,
	 * waypoint e abilita' armata vivono in `ARTPlayerController` e **la pausa non li tocca** — il contesto
	 * `Modal` e' *derivato*, non memorizzato, quindi appena la pausa si chiude `GetPointerContext()` torna a
	 * calcolare da quei tre come prima. Una pausa che salvasse e ripristinasse lo stato creerebbe la copia
	 * che puo' divergere; qui non esiste copia.
	 *
	 * ⚠️ **Chiude anche il `SETTINGS` aperto dalla pausa**, se e' in cima: la pausa e' la schermata a cui
	 * il `RESUME` appartiene, e ripristina il mondo da qualunque profondita' sopra di essa. Senza, `RESUME`
	 * premuto da dentro Settings sarebbe un `Back` travestito.
	 */
	UFUNCTION(BlueprintCallable, Category = "RefactorTactics|Frontend")
	ERTNavResult ResumeMatch();

	/**
	 * Il HUD tattico della partita (CP 11.7, #613): presente per tutto il match, **sotto** le schermate.
	 *
	 * ⛔ **Non e' una schermata, e non puo' esserlo.** `SyncPresentation` smonta ogni widget di
	 * `LiveWidgets` che non sia la cima dello stack o un modale: un HUD registrato li' sparirebbe
	 * all'apertura della pausa, e il sintomo — la partita nuda sotto un menu — si leggerebbe come un
	 * difetto del menu. Vive quindi in un campo suo, fuori dalla mappa, con `ZOrder` negativo.
	 *
	 * ⛔ **Ne' puo' essere un binding di `RTScreenIds::Match`**: «nessun widget» e' la definizione di quella
	 * schermata, e dargliene uno rimetterebbe qualcosa sopra il gioco a ogni `RESUME`.
	 *
	 * ⚠️ Resta dentro questo subsystem, e non in una classe nuova, perche' l'invariante «un solo posto
	 * crea i widget del frontend» e' il criterio con cui il frontend si verifica con un `grep`.
	 */
	UFUNCTION(BlueprintCallable, Category = "RefactorTactics|Frontend")
	void PresentMatchHud();

	/** Smonta il HUD e **azzera** il puntatore: l'istanza appartiene al mondo che se ne va (PR #1264). */
	UFUNCTION(BlueprintCallable, Category = "RefactorTactics|Frontend")
	void DismissMatchHud();

	/**
	 * Il widget del HUD, o `nullptr` fuori dalla partita.
	 *
	 * Accessor C++ semplice e **non** `UFUNCTION`, per la stessa ragione di `FindLiveWidget`: e' il modo in
	 * cui i test guardano *cosa c'e' a schermo*, non una porta per i Blueprint.
	 */
	UUserWidget* GetMatchHudWidget() const { return MatchHudWidget; }

	/** Inietta la classe del HUD senza `.ini`: e' il modo in cui i test la dichiarano. */
	void SetMatchHudWidgetClassForTest(TSoftClassPtr<UUserWidget> InClass) { MatchHudWidgetClass = InClass; }

	/**
	 * La pausa e' nello stack? **`true` anche quando `SETTINGS` le sta sopra.**
	 *
	 * ⚠️ Non e' `GetCurrentScreen() == Pause`, e la differenza e' osservabile: da `Pause` si apre
	 * `Settings`, e in quel momento la partita sotto deve restare ugualmente non interattiva. Con il
	 * confronto sulla cima, aprire le impostazioni restituirebbe il puntatore al mondo.
	 */
	UFUNCTION(BlueprintPure, Category = "RefactorTactics|Frontend")
	bool IsPauseOpen() const;

	/**
	 * `SETTINGS`: apre **lo stesso pannello di CP 46.3**, dal menu principale come dalla pausa.
	 *
	 * ⛔ **Esiste per il «non una seconda copia» del DoD.** Senza, un widget dovrebbe chiamare
	 * `PushScreen("Settings")` scrivendo l'id a mano — e `RTFrontendScreenIds.h` dice cosa costa: un
	 * `PushScreen(TEXT("Setings"))` risponde `Ok`, non disegna niente, e nessun compilatore lo vede. Da
	 * Blueprint le costanti C++ non sono raggiungibili, quindi il posto giusto per il nome e' dietro una
	 * funzione invece che dentro un nodo.
	 *
	 * ⚠️ **Non deduplica, e non deve**: `Settings` aperto dal Main e `Settings` aperto dalla Pause sono
	 * la stessa schermata con due ritorni diversi, ed e' `FRTScreenStack` a tenerli distinti — collassarli
	 * manderebbe il `Back` nel posto sbagliato.
	 */
	UFUNCTION(BlueprintCallable, Category = "RefactorTactics|Frontend")
	ERTNavResult OpenSettings();

	/**
	 * `RETURN TO MAIN MENU`: **smonta la partita** e chiede il livello del frontend.
	 *
	 * ⛔ **Non e' `ReturnMain()`, e la differenza e' l'intero checkpoint.** `ReturnMain` muove lo stack e
	 * azzera il risultato, ma la partita resta **viva**: a smontarla e' il cambio di livello che questa
	 * funzione chiede. Un menu sopra una partita ancora viva e' esattamente lo stato che CP 46.2 dichiara
	 * *«vietato da CP 46.6»* (`#941`).
	 *
	 * ⚠️ **Chiede, non apre**, per la stessa ragione di `StartMatch`: questo subsystem non ha un mondo. Il
	 * consumatore e' `ARTGameMode` via `ConsumePendingFrontendLevel`.
	 *
	 * ⚠️ **Passa da `ReturnMain()` prima di chiedere**, cosi' che «tornare alla radice» abbia un solo
	 * significato e un solo posto — azzeramento del risultato compreso. In partita quella radice e'
	 * `Match`, che **non ha un widget**: tornarci smonta la pausa e non disegna nulla, e a ricostruire il
	 * menu e' `ARTFrontendGameMode::BeginPlay` nel mondo nuovo.
	 *
	 * 🔴 **La radice in partita e' `Match`, non `Main`**: con `Main` quella chiamata presenterebbe il Main
	 * Menu SOPRA la partita viva, ed e' la ragione per cui esiste `EnterMatch` (PR #1304). Il rimedio sta
	 * li', non qui: smontare a mano da questa funzione produrrebbe un blocco dell'input senza schermate e
	 * un rifiuto d'errore muto.
	 */
	UFUNCTION(BlueprintCallable, Category = "RefactorTactics|Frontend")
	ERTNavResult RequestReturnToMainMenu();

	/** Annuncio di `RequestReturnToMainMenu`: lo smontaggio e' pendente e attende chi lo esegue. */
	UPROPERTY(BlueprintAssignable, Category = "RefactorTactics|Frontend")
	FRTOnReturnToFrontendRequested OnReturnToFrontendRequested;

	/**
	 * Il livello del frontend che il ritorno ha chiesto di aprire, e lo AZZERA.
	 *
	 * ⚠️ `Consume` e non `Get`, come per la partita: una richiesta letta due volte aprirebbe il livello
	 * due volte.
	 */
	UFUNCTION(BlueprintCallable, Category = "RefactorTactics|Frontend")
	FString ConsumePendingFrontendLevel();

	/**
	 * Il livello del menu, da `DefaultGame.ini`.
	 *
	 * ⚠️ **Non si legge `GameDefaultMap`**, benche' oggi punti allo stesso `.umap`. Quella chiave e' di
	 * `GameMapsSettings` e dichiara **da dove il pacchetto avvia**: farne dipendere il ritorno al menu
	 * legherebbe una transizione di gioco a un'impostazione di packaging, e le due smetterebbero di
	 * coincidere il primo giorno in cui una build di test avvia altrove. E' la stessa separazione gia'
	 * scelta per `MatchLevel`, applicata all'altro verso.
	 */
	UPROPERTY(Config)
	FString FrontendLevel;

	/**
	 * Il livello del vertical slice, da `DefaultGame.ini`.
	 *
	 * ⚠️ **Sta qui e non in `DefaultEngine.ini`**: `GameDefaultMap` dichiara da dove il PACCHETTO avvia —
	 * il menu — e non quale partita il menu apre. Sono due dati diversi, e nello stesso posto ne resterebbe
	 * uno solo.
	 *
	 * ⛔ **Niente `EditAnywhere` ne' `BlueprintReadWrite`**, per la stessa ragione scritta su
	 * `FRTScreenBinding`: questo campo si scrive in `DefaultGame.ini`, non in un pannello. Esporlo
	 * sembrerebbe il modo previsto di dichiararlo senza esserlo — e un valore scritto da Blueprint verrebbe
	 * comunque sovrascritto dal `LoadConfig()` del prossimo `StartFrontend`.
	 */
	UPROPERTY(Config)
	FString MatchLevel;

	/** La schermata in cima. */
	UFUNCTION(BlueprintPure, Category = "Frontend")
	FName GetCurrentScreen() const { return Stack.CurrentScreen(); }

	/** `false` sulla radice: la UI lo legge per **non disegnare** il pulsante Back invece di disegnarlo inerte. */
	UFUNCTION(BlueprintPure, Category = "Frontend")
	bool CanGoBack() const { return Stack.CanGoBack(); }

	UFUNCTION(BlueprintPure, Category = "Frontend")
	bool IsModalOpen() const { return Stack.IsModalOpen(); }

	/** La schermata sotto riceve input? `false` mentre un modale la copre. */
	UFUNCTION(BlueprintPure, Category = "Frontend")
	bool IsScreenInteractive() const { return Stack.IsScreenInteractive(); }

	UFUNCTION(BlueprintPure, Category = "Frontend")
	int32 GetDepth() const { return Stack.Depth(); }

	/** Lo stack, per i test e per la diagnostica. */
	const FRTScreenStack& GetStack() const { return Stack; }

	/**
	 * Le associazioni nome -> widget. Popolate da configurazione o da Blueprint all'avvio.
	 *
	 * ⚠️ Una schermata **senza binding non e' un errore di navigazione**: lo stack si muove lo stesso e
	 * `GetCurrentScreen()` risponde. Manca solo cosa disegnare, e in un test headless e' il caso normale.
	 * Confondere le due cose legherebbe la logica agli asset, che e' cio' che questa divisione evita.
	 */
	UFUNCTION(BlueprintCallable, Category = "Frontend")
	void RegisterScreen(FName ScreenId, TSoftClassPtr<UUserWidget> WidgetClass);

	/**
	 * Il widget **istanziato** per quella schermata, `nullptr` se non ne e' mai stato creato uno.
	 *
	 * ⚠️ **Non dice se e' a schermo**: l'implementazione legge solo la mappa, per la ragione sotto.
	 *
	 * I widget **restano istanziati** dopo un `Pop`: `DismissWidget` chiama `RemoveFromParent` e lascia la
	 * voce. E' **cache voluta**, non una perdita: ricrearli a ogni navigazione costerebbe un caricamento
	 * per ogni Back. ⚠️ Ha pero' una conseguenza osservabile che va saputa: una schermata ri-mostrata
	 * conserva scroll, selezione e campi di testo, perche' e' **la stessa istanza**. Se una schermata deve
	 * ripartire pulita, e' lei a doversi azzerare in `NativeConstruct` — il navigatore non lo fa e non deve
	 * indovinarlo.
	 *
	 * Chi vuole sapere se un widget e' visibile chiede `IsInViewport()` al widget.
	 *
	 * ⚠️ **La cache muore a `InitializeFrontend`**, e il paragrafo qui sopra vale **dentro** una sessione.
	 * Una sessione nuova ricostruisce tutto, perche' i widget vecchi appartengono a un mondo smontato.
	 *
	 * 🔴 **`ReturnMain`, `PushScreen` e `ShowModal` raggiungono `PresentWidget` senza passare da
	 * `InitializeFrontend`.** Se fra la costruzione di un widget e una di quelle chiamate il mondo cambiasse
	 * — per esempio `BackFromError(Ready)` dopo un cambio di livello — una cache legata al solo
	 * `InitializeFrontend` restituirebbe l'istanza vecchia (PR #1272). Per questo la cache muore anche al
	 * **confine del mondo**: vedi `Initialize` e `HandleWorldCleanup`.
	 */
	UFUNCTION(BlueprintPure, Category = "Frontend")
	UUserWidget* FindLiveWidget(FName ScreenId) const;

	// ~UGameInstanceSubsystem
	/**
	 * Si iscrive al **confine del mondo**, e non fa altro.
	 *
	 * 🔴 **Tiene la cache dei widget dentro il mondo che li ha costruiti**: e' il caso che `FindLiveWidget`
	 * descrive, in cui `ReturnMain`, `PushScreen` e `ShowModal` raggiungono `PresentWidget` senza passare da
	 * `InitializeFrontend`. CP 46.6 attraversa quel confine **per progetto**: `RETURN TO MAIN MENU` cambia
	 * mondo ogni volta che viene premuto.
	 *
	 * ⛔ **Non auto-avvia il frontend**: un subsystem nasce su *ogni* mappa, e aprire il Main Menu da qui lo
	 * metterebbe sopra una partita in corso. Chi apre il frontend resta `ARTFrontendGameMode`.
	 */
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

private:
	/** Crea (o riusa) il widget di `ScreenId` e lo mette a schermo. No-op senza binding. */
	void PresentWidget(FName ScreenId, int32 ZOrder);

	/** Toglie dallo schermo il widget di `ScreenId`, se c'e'. */
	void DismissWidget(FName ScreenId);

	/**
	 * Smonta e **dimentica** tutti i widget istanziati.
	 *
	 * Chiamata da `InitializeFrontend` — una sessione nuova non eredita i widget della precedente, che
	 * appartengono a un mondo ormai smontato — e da `Deinitialize`. In un posto solo perche' le due sedi
	 * divergerebbero al primo widget che richiede un passo di pulizia in piu'.
	 */
	void DismissAllWidgets();

	/** Riallinea cio' che e' a schermo con lo stack: e' l'unico punto in cui la presentazione cambia. */
	void SyncPresentation();

	UPROPERTY()
	FRTScreenStack Stack;

	UPROPERTY()
	TMap<FName, TSoftClassPtr<UUserWidget>> Bindings;

	/**
	 * Le schermate dichiarate in `DefaultGame.ini`. **Non sono i binding**: sono cio' che
	 * `RegisterScreensFromConfig` legge per produrli, e restano com'erano scritte anche dopo che una voce
	 * incompleta e' stata scartata. Tenerle separate e' cio' che permette di rileggere la configurazione
	 * senza perdere le registrazioni fatte a mano da un Blueprint.
	 */
	UPROPERTY(Config)
	TArray<FRTScreenBinding> Screens;

	/**
	 * Rifiuta un avvio partita: log, modale ARMATO con l'esito, e il valore di ritorno per chi ha chiesto.
	 *
	 * Il motivo e' un `ERTStartupOutcome`, non una stringa: il testo lo compone `DescribeOutcome`, che e'
	 * localizzato e filtra i non-fatali.
	 */
	ERTNavResult RejectMatchStart(ERTStartupOutcome Outcome, const FString& Detail);

	/** Richiesta pendente di apertura livello: la produce `StartMatch`, la consuma chi ha il mondo. */
	UPROPERTY()
	FString PendingMatchLevel;

	/** Rifiuta un ritorno al menu: log, modale ARMATO con l'esito, e il valore di ritorno per chi ha chiesto. */
	ERTNavResult RejectReturnToMain(ERTStartupOutcome Outcome, const FString& Detail);

	/**
	 * Apre il modale d'errore e lo ARMA con l'esito: la meta' comune ai due rifiuti.
	 *
	 * ⚠️ **Estratta, non riscritta**: i due chiamanti differiscono solo per la riga di log, e sono proprio
	 * i passi *dopo* — il modale che non si apre, il binding che non e' un modale d'errore — quelli che una
	 * seconda copia lascerebbe indietro, e lasciarli indietro vale un soft-lock.
	 */
	ERTNavResult ArmErrorModal(ERTStartupOutcome Outcome, const FString& Detail);

	/** Richiesta pendente di ritorno al menu: la produce `RequestReturnToMainMenu`, la consuma `ARTGameMode`. */
	UPROPERTY()
	FString PendingFrontendLevel;

	/**
	 * Il mondo sta per essere distrutto: la cache dei widget muore con lui.
	 *
	 * ⚠️ **Filtra sulla `GameInstance`**: `OnWorldCleanup` e' globale e in editor scatta anche per mondi
	 * che non hanno niente a che fare con questa sessione — un mondo di test, una preview. Smontare su tutti
	 * cancellerebbe il menu vivo perche' qualcun altro ha chiuso una finestra.
	 */
	void HandleWorldCleanup(UWorld* World, bool bSessionEnded, bool bCleanupResources);

	/** Handle dell'iscrizione a `FWorldDelegates::OnWorldCleanup`, per disiscriversi in `Deinitialize`. */
	FDelegateHandle WorldCleanupHandle;

	/**
	 * L'ultimo risultato mostrato.
	 *
	 * ⚠️ **Azzerato da `ReturnMain`**, che è il punto comune alle due uscite del Result: `MAIN MENU` lo è
	 * direttamente, `PLAY AGAIN` ci passa attraverso. Azzerarlo solo in `PlayAgain` non basterebbe:
	 * `MAIN MENU` seguito da `PLAY` lascerebbe il risultato vecchio leggibile per tutta la partita nuova.
	 */
	UPROPERTY()
	FRTMatchResultViewModel MatchResult;


	/** I widget istanziati, per nome. Sopravvivono al pop finche' `SyncPresentation` non li smonta. */
	UPROPERTY()
	TMap<FName, TObjectPtr<UUserWidget>> LiveWidgets;

	/**
	 * La classe del HUD di partita, dichiarata in `DefaultGame.ini`.
	 *
	 * ⚠️ `TSoftClassPtr` per la stessa ragione di `FRTScreenBinding::WidgetClass`: dichiararlo non deve
	 * **caricare** il `.uasset`, cosi' i test headless girano senza il Blueprint, che e' lavoro d'editor.
	 */
	UPROPERTY(Config)
	TSoftClassPtr<UUserWidget> MatchHudWidgetClass;

	/**
	 * Il HUD vivo, **fuori** da `LiveWidgets` di proposito: quella mappa e' cio' che `SyncPresentation`
	 * smonta quando lo stack cambia, e il HUD deve sopravvivere a ogni cambio di schermata dentro la
	 * partita.
	 */
	UPROPERTY()
	TObjectPtr<UUserWidget> MatchHudWidget;

	/** `true` dopo `InitializeFrontend`: prima, le transizioni non hanno una radice a cui riferirsi. */
	bool bInitialized = false;
};
