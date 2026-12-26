#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Turn/Resolution/RTTurnRules.h"
#include "Ability/RTActionDef.h" // ERTActionSlot: la vista dei cooldown raggruppa per slot
// `FRTPlannedIntent` serve COMPLETO, non in forward declaration: `BuildAuthoritativeIntents` lo
// restituisce dentro un `TArray` per valore, e il distruttore del container pretende il tipo definito.
#include "Turn/Actions/RTIntentPrivacyLibrary.h"
// FRTDamageTokenView: vive in un header PROPRIO perche' `RTUnit.h` possa includerlo senza tirarsi
// dietro il view-model — e' incluso quasi ovunque, e ogni dipendenza aggiunta li' si paga in tutto il modulo.
#include "UI/Feed/RTDamageTokenView.h"
// FRTSkillCalloutView: stesso schema di FRTDamageTokenView, un header proprio, cosi' chi porta la vista non deve includere il view-model (#4025).
#include "UI/Feed/RTSkillCalloutView.h"
#include "Combat/RTHexCombatLibrary.h" // FRTBlastPreviewPlan: il piano dell'anteprima si traduce qui (#3620)
// FRTPlayerEvent: la vista del feed ne porta l'importanza per valore, e la composizione consuma il tipo.
#include "UI/Feed/RTPlayerEvent.h"
#include "Turn/Playback/RTActivationLine.h" // FRTActivationLine: la riga d'attivazione che il feed fonde fra gli esiti (#4033)
#include "Player/RTPointerInteraction.h" // ERTPointerContext/ERTPointerTargetKind: il prompt li LEGGE, non li sceglie
#include "RTHudViewModel.generated.h"

// `#3499`: i motivi del tooltip. I tipi vivono nei loro header, che questo non deve tirarsi dietro: i campi che li
// portano sono solo C++, e chi li legge include l'header.
enum class ERTActionInvalidReason : uint8;
enum class ERTTargetRefusal : uint8;

struct FRTTurnLogEntry;
struct FRTPlannedAction;

class AActor;
class ARTTurnManager;
class ARTUnit;

/**
 * Lo stato dell'intestazione di partita: round, fase, tempo.
 *
 * Esiste perche' il §4.1 di `progettazione-hud.md` vieta ai widget di ricalcolare, e senza una vista
 * dichiarata l'unica alternativa e' che `WBP_RT_TurnHeader` legga `ARTTurnManager` da solo — cioe' che la
 * regola resti una disciplina da ricordare invece di una proprieta' della firma.
 */
USTRUCT(BlueprintType)
struct FRTMatchHeaderView
{
	GENERATED_BODY()

	/** Round corrente, 1-based come lo mostra il gioco. */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	int32 Round = 0;

	/**
	 * Limite di round del **formato in vigore**, mai una costante.
	 *
	 * `0` significa «nessun limite dichiarato» e NON va mostrato come «su 0»: una partita senza formato non
	 * e' una partita gia' scaduta. E' la stessa distinzione che `ARTHUD` fa oggi in Canvas.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	int32 RoundLimit = 0;

	/** La fase LOGICA del turno, `ARTTurnManager::GetPhase()`. In Risoluzione l'header mostra `PlaybackPhase`. */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	ERTMatchPhase Phase = ERTMatchPhase::Planning;

	/**
	 * La fase che il playback **sta mostrando** ([D-479], #3612): Prep, Dash, Blast, Move e, da #4059, Cleanup, quando una
	 * sua reazione e' visibile a chi guarda ([D-605] (3); l'header non ha una cella per lei, limite dichiarato).
	 * `Planning` fuori dal playback. E' la cella attiva dell'header in Risoluzione.
	 *
	 * 🔑 **Due campi, perche' sono due domande.** Senza sospensioni `RunPhaseLoop` risolve tutte le fasi prima
	 * che il playback cominci e riporta `Phase` a `Planning`: un header su `Phase` direbbe PIANIFICAZIONE per
	 * tutta la riproduzione. Con una sospensione le due coincidono solo quando il playback raggiunge la fase
	 * dove la risoluzione si e' fermata.
	 *
	 * ⛔ Viene da `ARTTurnManager::GetPlaybackPhase()`, la stessa sorgente di `GetPlaybackPhaseName()`. La vista
	 * legge il playback, non lo guida.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	ERTMatchPhase PlaybackPhase = ERTMatchPhase::Planning;

	/**
	 * Secondi che restano al Planning. **Negativo** quando la domanda non si applica — fuori dal Planning,
	 * o senza timer. Un `0.f` direbbe «scaduto adesso», che e' un'altra cosa.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	float PlanningSecondsRemaining = -1.f;

	/**
	 * Secondi che restano al **commit** dopo un Ready anticipato (`#2193`). **Negativo** quando il countdown
	 * non e' armato — cioe' quasi sempre.
	 *
	 * ⚠️ **Eredita la convenzione di `PlanningSecondsRemaining`, ma con un caso in MENO.** Quel campo ha una
	 * tripla guardia perche' `GetPlanningTimeRemaining()` risponde `0.f` in due situazioni diverse — scaduto
	 * e **mai armato** — e c'e' un varco reale di ~350 ms a inizio partita in cui pubblicherebbe uno zero.
	 * Il countdown non ha quel varco: si arma **solo** su input esplicito, e `IsReadyCountdownActive()`
	 * risponde sulla presenza del timer invece che sul suo residuo. ⛔ Copiare qui la tripla guardia
	 * aggiungerebbe due condizioni che non possono essere false.
	 *
	 * 🔴 **Questo campo NON e' «quanto manca al commit», ed e' la distinzione che vale per ogni orologio mostrato.**
	 * Il tetto vince sul countdown (`#2193`): con 1,5 s di `PlanningSecondsRemaining` e 3 s qui, il commit
	 * arriva fra 1,5 s. Un countdown che annuncia 3 e committa a 1,5 insegna una durata sbagliata proprio
	 * mentre il giocatore decide se annullare.
	 *
	 * ∴ chi MOSTRA un numero non lo calcola qui: lo chiede a `ComputeSecondsUntilCommit`, che e' la sede
	 * unica della regola, o legge `SecondsUntilCommit` che il produttore ha gia' riempito.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	float ReadyCountdownSecondsRemaining = -1.f;

	/**
	 * La finestra di preparazione dell'autobattle (`#2386`). Negativo quando non e' armata.
	 *
	 * 🔑 **E' il terzo orologio, e non compete con gli altri due**: vive DOPO la scadenza del Planning —
	 * `OnPlanningTimeout` la arma — quindi quando questo e' positivo `PlanningSecondsRemaining` e'
	 * gia' esaurito e `ReadyCountdownSecondsRemaining` non e' mai stato armato (in autobattle nessuno
	 * preme Ready). I tre sono mutuamente esclusivi **per costruzione**, non per convenzione.
	 *
	 * ⚠️ **In pausa resta positivo e fermo.** Chi mostra questo numero deve leggere anche
	 * `bPrepWindowPaused`: un residuo che non scende senza un'etichetta che dica perche' sembra un HUD
	 * bloccato.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	float PrepWindowSecondsRemaining = -1.f;

	/** La finestra di preparazione e' armata ma ferma (`#2386`). */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	bool bPrepWindowPaused = false;

	/**
	 * 🔑 **Il numero da MOSTRARE: quanti secondi mancano al commit del piano.** Negativo quando la domanda
	 * non si applica — nessun orologio in corsa.
	 *
	 * Esiste perche' i due campi qui sopra sono **due orologi e una regola**, e la regola non stava nel
	 * tipo: viveva dentro `ARTHUD::ComposeMatchStatusLine` (ritirata con D-539), cioe' dentro **un** consumatore. Finche' il
	 * consumatore era uno solo la cosa reggeva; con lo Screen HUD in UMG (`#613`) i consumatori diventano
	 * due, e il secondo non passa da quella riga. Un `WBP_RT_TurnHeader` che leggesse
	 * `ReadyCountdownSecondsRemaining` e lo stampasse sarebbe **corretto secondo il tipo e sbagliato
	 * secondo il gioco**, e nessun test lo direbbe.
	 *
	 * ⚠️ **E' un valore DERIVATO, non un terzo orologio**: lo calcola `ComputeSecondsUntilCommit` dai due
	 * campi sopra, e chi costruisce una `FRTMatchHeaderView` a mano — i test, il viewer di replay — lo
	 * trova a `-1.f` finche' non chiama quella funzione. Per questo l'autorita' resta la **funzione**, e
	 * questo campo e' cio' che il produttore ha gia' calcolato per chi riceve la vista intera.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	float SecondsUntilCommit = -1.f;

	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	bool bResolving = false;

	/**
	 * Il progresso sull'OBIETTIVO contendibile, una voce per squadra — `CP 10.2`, `#75`.
	 *
	 * Il punteggio esiste e si registra nel Cleanup da quando `RTTurnManager` valuta l'obiettivo, ma fino a
	 * `#75` non aveva NESSUN lettore di interfaccia: `GetTeamScore` era letto solo dallo Scenario Harness e
	 * dall'hash di stato. La DoD chiedeva che il progresso comparisse «nell'HUD **e** nel TurnLog», e la
	 * metà nel TurnLog era l'unica soddisfatta.
	 *
	 * ⚠️ **Interi, come nel resolver.** Il tipo qui non e' una scelta di presentazione: un `float`
	 * renderebbe il punteggio mostrato dipendente dall'ordine delle somme, e la vista smetterebbe di poter
	 * dire la stessa cosa che dice il TurnLog. `int32` a entrambe le estremita' è cio' che rende la vista
	 * verificabile contro il log invece che solo simile.
	 *
	 * 🔴 **Significa qualcosa solo se la MAPPA dichiara un obiettivo**, e il tipo non lo dice: chi legge
	 * questo campo deve saperlo da fuori. Su una mappa che non ne ha, `0-0` non e' una parita' — e' un
	 * punteggio inventato per una gara che nessuno sta correndo, e il resolver lo evita gia': non scrive la
	 * voce di TurnLog senza `HasObjectiveCell()`, e `Objectives.SilentWithoutObjectiveCell` lo misura.
	 *
	 * La condizione si chiede a `URTHexMapAsset::HasObjectiveCell()`, che si raggiunge da
	 * `ARTHexMapActor::FindInWorld(World)`. L'header UMG la rispetta — `RefreshLook` mostra il riquadro solo con
	 * `MapDeclaresObjective` — e `RefactorTactics.ScreenHud.TurnHeaderObjectiveReticences` la misura (la riga
	 * `ARTHUD::ComposeMatchStatusLine`, che la riceveva come parametro, e' ritirata con D-539). ⚠️ **Un binding Blueprint su questo campo NON e' protetto da niente**: misurato il
	 * 2026-09-04, oggi nessun `WBP_*` lo lega, e portare la condizione dentro il tipo e' **#2281**.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	int32 Team0Score = 0;

	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	int32 Team1Score = 0;

	/**
	 * Punti che servono per vincere, dal **formato in vigore** — mai una costante, come `RoundLimit`.
	 *
	 * `0` significa «via per obiettivo **disattivata**», che è il valore della v0.1, e NON va mostrato come
	 * «su 0»: una partita che non si vince per obiettivo non è una partita già vinta. È la stessa
	 * distinzione che `RoundLimit` fa qui sopra, e il motivo per cui questo campo esiste separato dai due
	 * punteggi: senza di lui un widget non può sapere se `1` sia molto o niente.
	 *
	 * 🔴 **Stessa precondizione dei due punteggi qui sopra**: senza un obiettivo dichiarato dalla mappa
	 * questa soglia non ha soggetto, e mostrarla scriverebbe un traguardo per una gara che nessuno corre.
	 * E' una reticenza in piu' rispetto a `RoundLimit`, che invece dipende dal solo formato. Vedi **#2281**.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	int32 ScoreToWin = 0;
};

/**
 * Una unita' come la vede il pannello: salute, scudo, identita'.
 *
 * Non contiene intenti ne' piani: quelli hanno gia' `FRTIntentView` e la loro privacy e' verificata la'
 * (invariante #6). Duplicarli qui significherebbe due filtri da tenere allineati.
 */
USTRUCT(BlueprintType)
struct FRTUnitCardView
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	FName HeroId;

	/**
	 * Il nome da leggere, «Gadget»: `ARTUnit::DisplayLabel` ([D-120]), lo stesso dell'etichetta sopra l'unita'
	 * (#3636). ⛔ Mai `HeroId`: `WBP_RT_UnitCard` stampava l'id grezzo, «Hero.Gadget».
	 */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	FText DisplayName;

	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	int32 Health = 0;

	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	int32 MaxHealth = 0;

	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	int32 Shield = 0;

	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	bool bIsAlly = false;

	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	bool bAlive = false;

	/**
	 * Quanta salute resta, in `[0,1]`, pronta per una progress bar.
	 *
	 * 🔴 **Esiste perche' il grafo la calcolava, e su una card VUOTA divideva per zero.** Misurato in PIE
	 * il 2026-09-10 durante `U49` (`PIE-V01-SCREENHUD`, `#613`): `Script Msg: Divide by zero:
	 * Divide_DoubleDouble` da `WBP_RT_UnitCard_C`, dentro `WBP_RT_SelectedUnitPanelBottom`.
	 * `BuildUnitCard(nullptr)` rende una card con `MaxHealth = 0`, e quello **e' il caso normale**: e' cio'
	 * che il pannello mostra quando non c'e' selezione, non un errore da correggere altrove.
	 *
	 * 🔑 **Stessa cura di `ChargeFraction`, per la stessa ragione (`#1896`)**: la divisione e la sua guardia
	 * sullo zero vivono in un posto solo e testato. Un widget che legge questo campo non puo' sbagliare,
	 * perche' non c'e' niente da dividere.
	 *
	 * ⚠️ **Card vuota -> `0`, e qui e' l'OPPOSTO di `ChargeFraction`**, che senza ricarica vale `1`. Non e'
	 * un'incoerenza: un'abilita' senza ricarica **e'** pronta, mentre un'unita' che non c'e' non ha salute
	 * da mostrare. Chi distingue «vuota» da «ferita» guarda `MaxHealth`, che per la prima e' `0`.
	 *
	 * ⚠️ `Health` e `MaxHealth` restano esposti: un testo «7/12» li vuole entrambi. E' la DIVISIONE che non
	 * appartiene al grafo, non i due addendi — la riga del DoD di `#613` e' *«i widget non ricalcolano
	 * formula, visibilita' o reason code»*.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	float HealthFraction = 0.f;
};

/**
 * Uno dei tre slot del turno, come lo vede il pannello: occupato o libero, e **da cosa**.
 *
 * «Occupato» e «da cosa» sono due dati distinti perche' non coincidono sempre: un movimento normale occupa
 * lo slot movimento e **non ha un `ActionId`** — il piano lo rappresenta come una lista di waypoint
 * (`PlannedWaypoints`), non come un'azione scelta. Uno scatto invece e' un'azione, e si puo' nominare.
 * Un widget che avesse solo `ActionId` mostrerebbe lo slot movimento vuoto per chi ha appena tracciato un
 * percorso, che e' il caso piu' comune del gioco.
 */
USTRUCT(BlueprintType)
struct FRTPlannedSlotView
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	bool bOccupied = false;

	/** `None` quando lo slot e' libero **o** quando cio' che lo occupa non e' un'azione (un percorso). */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	FName ActionId;

	/** Vuoto quando `ActionId` e' `None`: il widget mette l'etichetta generica dello slot. */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	FText DisplayName;
};

/**
 * I tre slot di un turno: movimento, azione principale, reazione.
 *
 * ⚠️ **Non sono tre booleani indipendenti.** Un'azione che dichiara `MovementAndMain` ne occupa **due**,
 * ed e' il caso che rende sbagliata la mappatura ovvia «un'azione, uno slot» - nessuna lo dichiara oggi
 * (`Action.Sprint` lo faceva fino a [D-028]), ma una vista non puo' assumerlo. Chi decide resta
 * `URTCatalogLibrary::TakesMovementSlot`/`TakesMainSlot`, gli stessi predicati che usa il validatore del
 * piano: qui non si riscrive la regola, la si interroga.
 */
USTRUCT(BlueprintType)
struct FRTUnitSlotsView
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	FRTPlannedSlotView Movement;

	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	FRTPlannedSlotView Main;

	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	FRTPlannedSlotView Reaction;

	/**
	 * 🔴 **Il TERZO stato: «non ti e' dato saperlo», che non e' «non ha pianificato».**
	 *
	 * Falso quando il soggetto del pannello non e' comandato dal giocatore — un'unita' **ispezionata**.
	 * I tre slot restano ai loro default, e chi disegna **deve** distinguere questo caso dal piano vuoto.
	 *
	 * ⛔ **Un'area slot mostrata vuota per un'avversaria direbbe «non ha pianificato»**, che e' una lettura
	 * del suo piano. La regola non nasce qui: `#2757` la scrive gia' in forma piu' forte — *«nessun conteggio
	 * o metadato da cui dedurre che un dato privato esiste»* — e un vuoto e' precisamente quel metadato.
	 *
	 * 🔑 **La difesa vera sta a monte di questo flag**: `URTSelectedUnitPanelWidget::GetSlots()` non
	 * COSTRUISCE gli slot per un soggetto non comandato, quindi il dato non lascia il core e non c'e' niente
	 * da nascondere a valle. Questo campo esiste perche' chi disegna sappia **quale delle due assenze** ha
	 * davanti, non perche' sia lui a doverla creare.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	bool bAuthorized = false;

	/**
	 * Il piano ARMA UNA REAZIONE ([D-478] punto 2, #3618): lo slot `Reaction` e' occupato da un'azione, oppure la
	 * principale e' un'azione per cui `URTCatalogLibrary::ArmsReaction` e' vera (l'Overwatch). E' il chip `REAZ.`
	 * del roster.
	 *
	 * ⛔ **Falso quando `bAuthorized` e' falso, e non e' un default qualunque**: dire che un'avversaria ha armato
	 * una reazione e' un pezzo del suo piano (D-478 punto 4). Come per gli slot, la difesa vera sta a monte:
	 * `URTTeamRosterWidget::IsReactionArmed` non costruisce gli slot per un'unita' non comandata.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	bool bReactionArmed = false;

	/**
	 * Il profilo con cui lo slot movimento sara' speso: `MovementProfile.Still` · `.Move` · `.Sprint`
	 * · `.Withdraw` (`#1410` `AC-1`, [D-015]).
	 *
	 * 🔑 **E' la seconda decisione di movimento del giocatore, dopo la destinazione**, e finche' non
	 * arriva qui il gesto esiste senza che si veda che cosa ha prodotto: `AC-1` chiede che il profilo
	 * attivo sia visibile **prima del lock-in**, che e' l'unico momento in cui cambiarlo serve ancora.
	 *
	 * ⛔ **Si RICAVA dal piano, non dal campo dichiarato sull'unita'.** `ProfileForPlan` e' la stessa
	 * autorita' che `MakeSimUnit` interroga per i due budget: leggere `PlannedMovementProfileId` qui
	 * darebbe una seconda derivazione, e il giorno in cui le due divergessero la HUD mostrerebbe un
	 * profilo con cui il turno non si risolve. → chi non ha mai toccato il selettore legge `Move` con
	 * un percorso e `Still` senza, che e' cio' che il resolver fara'.
	 *
	 * ⚠️ **`None` quando `bAuthorized` e' falso**, e non e' un caso degenere: il profilo dichiarato e'
	 * planning privato — `ARTUnit::PlannedMovementProfileId` non e' replicato apposta — e dire a un
	 * avversario *«questa sprinta»* prima del lock-in gli anticipa la distanza che la simultaneita'
	 * esiste per nascondere.
	 *
	 * ⛔ **Porta l'`FName` e nessuna etichetta.** I profili non dichiarano un nome leggibile, e
	 * inventarne uno qui sarebbe il numero nuovo che `AC-6` vieta: quando una sede per le etichette
	 * esistera', questo campo restera' la chiave con cui interrogarla.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	FName MovementProfileId;
};

/**
 * La LETTURA del movimento all'estremita' destra della barra dei comandi (`#3470`, [D-456] punto 3).
 *
 * 🔑 **E' una lettura, non un selettore**: il profilo si deriva dalla distanza e dalla riserva, e si dichiara
 * soltanto `Sneak` col suo tasto ([D-425]). Il selettore a quattro pulsanti del mockup del 2026-10-04
 * contraddirebbe quella decisione.
 *
 * ⛔ **Privacy**: si costruisce solo per l'unita' COMANDATA. Il default — `bAuthorized == false`, tutto vuoto —
 * e' la sola risposta che non racconta niente del piano di un'unita' che non si comanda, e chi disegna
 * nasconde l'indicatore invece di mostrarne uno spento che dica «fermo».
 */
USTRUCT(BlueprintType)
struct FRTMovementReadoutView
{
	GENERATED_BODY()

	/**
	 * Falso senza soggetto: tutto il resto e' allora vuoto.
	 * ⚠️ **Non garantisce da solo la privacy**: `BuildMovementReadout` autorizza qualunque unita' non nulla,
	 * come `BuildUnitSlots`. A decidere e' il CHIAMANTE, e la dock passa soltanto l'unita' comandata
	 * (`GetSelectedUnit()`, mai `GetInspectedUnit()`): e' li' che `MovementReadoutReadsTheProfileOfThePlan`,
	 * blocco D, pinna il confine (revisione di #3470).
	 */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	bool bAuthorized = false;

	/** Il profilo che il piano spende: la stessa autorita' di `FRTUnitSlotsView::MovementProfileId`. */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	FName ProfileId;

	/** Nome e moltiplicatore, pronti da legare — `Move ×1`, `Sprint ×2`, `Withdraw ×0,25`. */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	FText Label;

	/** Il giocatore ha DICHIARATO `Sneak`: il badge del tasto si mostra acceso. */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	bool bSneakDeclared = false;

	/** Il tasto che dichiara `Sneak`, da `RTInputKeys::SneakHotkey()`: mai scritto nel grafo. */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	FText SneakKeyLabel;
};

/**
 * Gli Action Point dell'unita' COMANDATA: il budget del turno, quanto il piano ne spende, quanti ne restano (#4150,
 * `progettazione-hud.md` §19-bis.1).
 *
 * 🔑 **Il widget non somma mai: legge.** `Committed` viene da `URTPlanValidationLibrary::ActionPointsSpent` sul piano di
 * `MakePlanFor`, lo stesso compositore che il validatore e il lock-in leggono: una somma rifatta qui potrebbe dire un
 * residuo con cui il piano non si valida.
 *
 * ⛔ **Privacy** (§19-bis.5): si costruisce solo per l'unita' comandata. La somma spesa rivelerebbe quanto e' grande il
 * piano, e il default — `bAuthorized == false`, tutto a zero — e' la sola risposta che non racconta niente. Per questo i
 * numeri stanno qui e non in `FRTUnitCardView`, che serve anche all'osservato: la prova si fa sul tipo.
 */
USTRUCT(BlueprintType)
struct FRTActionPointView
{
	GENERATED_BODY()

	/**
	 * Falso senza soggetto: tutto il resto e' allora a zero.
	 * ⚠️ **Non garantisce da solo la privacy**: `BuildActionPoints` autorizza qualunque unita' non nulla, come
	 * `BuildMovementReadout`. A decidere e' il CHIAMANTE, e la dock passa soltanto l'unita' comandata.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	bool bAuthorized = false;

	/** Il budget dell'unita' per il turno, `ARTUnit::GetActionPointBudget` ([D-613] (1), E38 CP 38.11). */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	int32 Budget = 0;

	/** La somma dei costi del piano: `ActionPointsSpent(MakePlanFor(Unit))`. Puo' superare `Budget`: il piano e' allora illegale. */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	int32 Committed = 0;

	/**
	 * Il costo del gesto in corso (#4155, §19-bis.1): quanto la spesa cambierebbe col waypoint o lo slot sotto il cursore. 0 senza
	 * un gesto. Puo' essere negativo, quando il gesto sostituisce una voce che costa di piu' [LETTURA].
	 */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	int32 Preview = 0;

	/**
	 * Il residuo DOPO il gesto, `Budget - Committed - Preview` (il «risorsa dopo» del Cost Preview di §19), negativo quando il piano
	 * sfora: il widget non sottrae. Senza un gesto e' `Budget - Committed`.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	int32 Residual = 0;

	/**
	 * Il budget del turno non e' quello di base (`RTActionPoints::DefaultBudget`): i pip portano il tratto «modificato».
	 * ⏳ La CAUSA nel tooltip (§19-bis.1, «+1: Magnetic Bastion») non c'e': nessun dato la porta oggi, e l'unica fonte di
	 * un budget diverso da 6 e' `actionPointBudget` negli scenari (#4150, fuori scope).
	 */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	bool bModified = false;
};

/** Lo stato di un pip degli Action Point (§19-bis.1). */
UENUM(BlueprintType)
enum class ERTActionPointPip : uint8
{
	/** Speso dal piano, entro il budget. */
	Committed,
	/** Ancora disponibile. */
	Free,
	/** Speso oltre il budget: il piano non si valida, e il pip sta fuori dalla cornice. */
	Over,
	/** Lo spenderebbe il gesto in corso, entro il budget (#4155). Oltre il budget e' `Over`. In coda: l'indice e' il dato. */
	Preview,
};

/**
 * Uno stato temporaneo da mostrare sopra un'unita': quale, con che icona, per quanto ancora (`#2274`).
 *
 * 🔑 **Porta l'`IconId` e non lascia che sia chi disegna a comporlo.** La chiave si deriva dal tag con
 * `URTIconLibrary::MakeIconId`, che e' l'owner della regola; comporla nel widget significherebbe una
 * seconda derivazione, e un widget in Blueprint e' il posto con **meno** copertura del progetto.
 */
USTRUCT(BlueprintType)
struct FRTStatusBadgeView
{
	GENERATED_BODY()

	/** Il tag dello stato (`Status.Burning`, …). */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	FName Tag;

	/** La chiave dell'icona nel catalogo (`UI.Icon.Status.Burning`), gia' derivata. */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	FName IconId;

	/**
	 * Turni residui, `> 0`.
	 *
	 * 🔴 **Vale `0` quando lo stato e' legato alla cella**, e li' **non c'e' un conteggio da mostrare**:
	 * dura finche' l'unita' resta dov'e'. Chi disegna guarda `bCellBound` PRIMA di stampare un numero — il
	 * `-1` di `ARTUnit::PersistentWhileOnCell` non arriva mai fin qui, proprio perche' scritto sopra la
	 * testa di un'unita' si leggerebbe come «meno un turno».
	 */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	int32 RemainingTurns = 0;

	/** Vero se lo stato dura finche' l'unita' resta sulla cella: allora `RemainingTurns` non significa nulla. */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	bool bCellBound = false;

	/**
	 * Vero se e' uno stato di CONTROLLO (`Root`, `Slow`): la famiglia che
	 * `URTReactionLibrary::ControlStatusesBySeverity` ordina per gravita', e che questa vista mette per prima.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	bool bIsControl = false;
};

/**
 * La sovrapposizione sopra un'unita', come un widget la riceve gia' composta (`#2288`, `D-320`).
 *
 * 🔴 **Esiste perche' il widget non debba comporre nulla.** Un `UserWidget` in Blueprint ha copertura
 * headless **zero**: ogni `if` scritto li' dentro e' un `if` che nessun test vede. Qui invece tutto e' un
 * campo, e chi disegna sceglie solo *dove* metterlo.
 */
USTRUCT(BlueprintType)
struct FRTUnitOverlayView
{
	GENERATED_BODY()

	/** Il nome da mostrare, gia' risolto (`ARTUnit::DisplayLabel`): il nome canonico del catalogo, non l'ID. */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	FString DisplayName;

	/** Vita e scudo: la stessa vista che il pannello di squadra usa gia'. */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	FRTUnitCardView Card;

	/** Gli stati attivi, gia' ordinati e con la durata (`#2274`). */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	TArray<FRTStatusBadgeView> Statuses;

	/**
	 * Il colore di squadra **dal punto di vista di chi guarda**: alleato o avversario, non «team 0/team 1».
	 *
	 * ⚠️ Deriva da `Card.bIsAlly`, quindi da `PlayerTeamId`: la stessa unita' e' due colori diversi per due
	 * osservatori, ed e' voluto.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	FLinearColor TeamColor = FLinearColor::White;

	/**
	 * Questa unita' e' dentro l'area di un piano d'attacco della PROPRIA squadra: **fuoco amico**.
	 *
	 * 🔴 **La cosa piu' importante che questa vista porta, e per poco andava persa.** L'avviso nasce da
	 * un'osservazione in PIE del 2026-08-08 — *«non capisco se sto facendo un tiro e se nel tiro si
	 * interseca con un cilindro»* — e vive sull'UNITA' e non solo sulla cella, perche' la domanda che ci si
	 * fa guardando lo schermo e' «questo cilindro lo prendo o no?».
	 *
	 * ⚠️ Si calcola dai PIANI e non dall'anteprima dell'unita' selezionata: l'avviso deve restare acceso
	 * anche mentre si seleziona qualcun altro per muoverlo — cioe' proprio mentre si finisce il turno.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	bool bFriendlyFire = false;

	/** Questa unita' e' dentro l'area di un piano d'attacco: e' un bersaglio. */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	bool bTargeted = false;
};


/**
 * Il SEGNO di fase che uno slot della dock porta (`#3465`): la chiave a cui lo slot lega striscia e colore.
 *
 * 🔑 **Non e' `ERTMatchPhase`, e la differenza sono due casi decisi in sessione dall'autore il 2026-10-04.**
 * La macro-fase onesta la porta gia' `FRTAbilityCooldownView::Phase`; questo enum risponde a un'altra domanda —
 * *che cosa lo slot dice al giocatore* — e su due voci le risposte divergono:
 *
 *  - una **reazione** eredita la fase della propria core, ma non si gioca in una fase: si arma, e scatta quando
 *    il suo trigger lo chiede. `URTIconLibrary::RequiredIconIds` lo dichiara gia' — *«Reaction non e' una
 *    fase»* — e lo slot dice `REAZ.`;
 *  - un'azione che **non occupa slot** (`Action.Wait`) risolve in `NormalMovement`, ma non si gioca in nessuna
 *    fase: lo slot dice `—`.
 *
 * ⛔ **Il colore non vive in questo enum.** La palette e' di [D-233] e di `progettazione-hud.md` §32. La mappa
 * segno -> tinta e' `URTActionSlotWidget::PhaseColors`, `EditDefaultsOnly`, coi valori di [D-233] come default
 * (`#3489`). ⌫ *Qui stava «la tiene il Blueprint: in C++ sarebbe una seconda copia degli HEX che nessun gate
 * rilegge».* La copia c'e', e il gate c'e' anche: `ScreenHud.SlotPhaseStripReadsThePhaseMark` confronta i
 * default con gli HEX letterali della decisione. Cio' che il C++ garantisce resta lo stesso: chi disegna non
 * RICOMPONE la regola.
 *
 * ⚠️ **`Cleanup` ha un valore e NON ha un colore**: [D-232] §1 e [D-233] lo lasciano senza tinta finche' una
 * reazione non avra' una card, e l'autore lo ha confermato il 2026-10-04. Il segno esiste perche' l'etichetta
 * `CLEANUP` deve comparire comunque — e' il canale che non dipende dal colore.
 */
UENUM(BlueprintType)
enum class ERTActionPhaseMark : uint8
{
	/** Nessun segno: posizione di kit vuota, azione che non occupa slot, o macro-fase in cui non si agisce. */
	None,
	Prep,
	Dash,
	Blast,
	Move,
	/** Ha un'etichetta e non un colore ([D-232], [D-233]). */
	Cleanup,
	/** Non e' una fase: l'azione dichiara `Slot == Reaction`. */
	Reaction
};

/**
 * Il GRUPPO di lettura a cui una voce della dock appartiene (`#3468`, [D-455]): Comuni · Base · Kit.
 *
 * 🔑 **Si DERIVA da dati che esistono, non si dichiara.** La regola sta in `URTHudViewModel::GroupFor` e
 * legge il `Def`: le generiche di `URTCatalogLibrary::GetGenericActionIds()`, e l'attacco base come dato
 * (`BaseActionId`, [D-033]). Un campo di gruppo su `FRTActionDef` metterebbe un dato di presentazione dentro
 * la definizione di gioco, ed e' la scelta che D-455 scarta.
 *
 * ⛔ **Il raggruppamento LEGGE questo campo e non riordina la lista**: l'ordine di `GetActions()` resta
 * identita' ([D-397] punto 2).
 *
 * 🔴 **E i gruppi NON sono contigui nella lista**, quindi chi disegna non puo' mettere un separatore «dove il
 * gruppo cambia». L'attacco base sta all'indice 0, le generiche sono accodate al kit (`ConfigureFromHeroData`),
 * e in partita `EquipLoadout` accoda DOPO di loro le azioni dell'equipaggiamento — che sono Kit. L'ordine di
 * kit e' quindi Base · Kit · Comuni · Kit, mentre la barra legge Comuni · Base · Kit. Chi disegna dispone le
 * voci con una **partizione stabile per `Group`**, che conserva l'ordine di kit dentro ogni gruppo, e ogni
 * slot porta il proprio `AbilityIndex` e `HotkeyLabel`: la posizione a schermo non e' mai un indice
 * ([D-397] punti 2 e 4, [D-455] punto 2). Misurato da `HudViewModel.ActionSlotCarriesItsGroup`, blocco D.
 *
 * ⚠️ **Non e' una seconda economia d'azione** (`progettazione-hud.md` §6.7): sono corsie di lettura. Lo slot
 * del turno che una voce consuma lo dice `Slot`, e i due campi rispondono a domande diverse.
 */
UENUM(BlueprintType)
enum class ERTActionGroup : uint8
{
	/** Posizione di kit vuota: non c'e' un'azione da raggruppare. */
	None,
	/** Le generiche di D-025 che entrano nel kit, con il loro tasto a lettera. */
	Common,
	/**
	 * L'attacco base dell'eroe: `Action.BasicAttack` o un suo profilo.
	 *
	 * ⚠️ **La difesa caratteristica del mockup NON ci entra oggi**: `ERTActionSlot::SignatureDefense` non
	 * esiste (#3130), e quando esistera' la regola di [D-455] andra' estesa, non si estendera' da sola.
	 */
	Base,
	/** Tutto il resto: le abilita' del kit dell'eroe, reazioni comprese, e le azioni dell'equipaggiamento. */
	Kit
};

/** La ricarica residua di una singola azione del kit, in TURNI INTERI. */
USTRUCT(BlueprintType)
struct FRTAbilityCooldownView
{
	GENERATED_BODY()

	/**
	 * L'azione, o `None` quando la posizione di kit **e' vuota**.
	 *
	 * 🔑 **`None` e' uno stato dichiarato, non un dato mancante** (`#2987`). Fino a quel punto
	 * `BuildAbilityCooldowns` **saltava** le posizioni senza azione, e l'array usciva piu' corto del kit:
	 * la posizione visiva si scollava da quella di kit, mentre `SelectAbilityForCurrent(5)` continuava a
	 * significare *«la posizione 5»*. Il tasto e il riquadro smettevano di essere la stessa cosa, in
	 * silenzio.
	 *
	 * ∴ **una riga per ogni posizione del kit, sempre**: `Cooldowns.Num() == Unit->NumAbilities()` e
	 * `Cooldowns[i].AbilityIndex == i` valgono per costruzione, non solo sui kit che non hanno buchi. Chi
	 * disegna riconosce la posizione vuota da questo campo.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	FName ActionId;

	/** La chiave icona PREFERITA: porta il nome dell'abilita' (`Hero.Gadget.Overload` -> `UI.Icon.Action.Overload`).
	 *
	 * 🔑 **Derivata nel ViewModel e non nel widget**, per la stessa ragione dei badge di stato:
	 * `URTIconLibrary` e' l'owner della regola, e comporla in chi disegna sarebbe una seconda verita'.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	FName IconId;

	/** Il RIPIEGO: l'icona della core da cui l'azione deriva, finche' l'asset proprio non esiste.
	 *
	 * ⚠️ **`None` per un'abilita' PROPRIA**, che non deriva da nessuna core — e non e' un difetto di questa
	 * vista: e' un asset da disegnare, e il vuoto qui e' il modo in cui resta visibile (`#2963`).
	 */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	FName FallbackIconId;

	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	FText DisplayName;

	/** Indice nel kit dell'unita': e' cio' che l'hotkey arma, quindi il widget ne ha bisogno. */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	int32 AbilityIndex = INDEX_NONE;

	/**
	 * L'etichetta del TASTO che arma questa posizione (`0`, `7`, …), **vuota** quando nessuno la raggiunge.
	 *
	 * 🔴 **Derivata qui e non da chi disegna, ed e' una CORREZIONE** (`#2987`). `ComposeAbilityLine`
	 * scriveva `AbilityIndex + 1`: per la posizione `9` diceva **«10.»**, mentre `AbilityHotkeys()` chiude
	 * con `EKeys::Zero` e il tasto e' **`0`**. L'aritmetica non interrogava la tabella, quindi le due
	 * divergevano — e divergevano sull'unica posizione che il giocatore non puo' verificare altrove.
	 *
	 * ⚠️ **Vuota e' un valore, non un dato mancante**: e' la risposta per una posizione che nessun tasto
	 * numerico preme — il caso che `GenericHotkeys()` dichiara, *«un eroe con sei azioni porta il kit a
	 * undici voci contro i dieci tasti numerici»*. Chi disegna mostra il tasto **solo** se c'e'.
	 *
	 * ✅ **Porta il tasto GENERICO** (`G` `B` `C` `X` `Z`) per le generiche: [D-397] punto 4 ha deciso che
	 * un'universale mostra la propria lettera, e `RTInputKeys::HotkeyLabelFor` risolve
	 * `GenericHotkeys()` per `ActionId` prima della fila dei numeri.
	 * ⌫ *Fino al 2026-10-04 questo commento diceva il contrario — «non porta il tasto generico, decisione
	 * aperta in `#2990`» — dopo che `#2990` era stata chiusa e il codice aveva gia' cambiato risposta.*
	 */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	FText HotkeyLabel;

	/**
	 * Questa posizione e' gia' nel PIANO del turno (`#2988`).
	 *
	 * 🔴 **Armata e pianificata sono due cose, e la vista non le distingueva.** `SelectedAbilityIndex` e'
	 * *«cosa sto per fare»* — sopravvive a un click a vuoto — mentre `PlannedAbilityIndex`,
	 * `PlannedReactionAbility` e `PlannedDashAbility` sono *«cosa ho gia' messo nel piano»*, cioe' cio' che
	 * il turno risolvera'. `progettazione-hud.md` §7 li elenca come due stati separati di uno slot
	 * (`Selected` e `Planned`) e fino a qui uno dei due non arrivava a chi disegna.
	 *
	 * 🔑 **E' `PlannedCount > 0`, sulle voci del piano di ogni classe** (HUD-AP.5a, #4159). ⏱️ *Fino a HUD-AP.5a guardava i tre campi
	 * della prima voce* (la principale, la reazione, lo scatto), perche' leggerne uno solo avrebbe detto «non pianificata» di una
	 * reazione (`#601`); da E38 il piano e' una lista, e la prima voce non basta piu'.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	bool bPlanned = false;

	/**
	 * Quante voci del piano portano questa posizione del kit, in ogni classe: principale, Prep, scatto, reazione (HUD-AP.5a, #4159;
	 * `progettazione-hud.md` §19-bis.7, «lo stato `Planned` diventa un contatore»). `bPlanned` e' `PlannedCount > 0`. Lo slot mostra il
	 * numero da 2 in su (`URTActionSlotWidget`).
	 *
	 * ⏱️ *Fino a HUD-AP.5a `bPlanned` guardava la prima voce di tre classi*, e una Guard aggiunta come voce di Prep, o una seconda
	 * reazione, non risultavano pianificate.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	int32 PlannedCount = 0;

	/**
	 * Quale slot del turno consuma questa azione.
	 *
	 * ⌫ **Questo commento diceva *«il pannello raggruppa per slot, non per ordine nel kit»*, e non era
	 * vero** (`#2988`). Nessun pannello raggruppa: `URTActionDockWidget::GetActions()` documenta l'ordine
	 * opposto — *«nell'ordine del kit: l'indice e' quello che l'hotkey arma»* — e
	 * `URTSelectedUnitPanelWidget::GetSlots()` mostra i tre slot **del piano**, che sono un'altra cosa dal
	 * raggruppamento di una palette. Le due frasi si contraddicevano dentro lo stesso modulo.
	 *
	 * 🔑 **Il campo resta, ed e' il ponte fra la palette e l'economia**: `1..N` sono le voci, `3` sono gli
	 * slot, e questo dice quale voce ne consuma quale. ⛔ **Se la barra debba mostrarlo e' layout**, e il
	 * layout e' di `#613` ([D-397], che ha chiuso `#2990`, al punto 2): deciderlo qui lo deciderebbe di fatto.
	 * E' anche la fonte del caso reazione di `PhaseMark` (`#3465`): nessun flag la duplica.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	ERTActionSlot Slot = ERTActionSlot::None;

	/**
	 * In quale MACRO-FASE del round questa azione risolve (`#3465`): `URTCatalogLibrary::MapResolutionPhase`
	 * applicata alla `ResolutionPhase` che il catalogo dichiara.
	 *
	 * 🔑 **E' il valore onesto, anche quando lo slot dice altro.** Per una reazione e' la fase della sua core,
	 * per `Action.Wait` e' `Move`: cio' che lo slot MOSTRA lo dice `PhaseMark`. I due campi restano separati
	 * perche' rispondono a due domande — *quando risolve* e *che cosa si vede* — e fonderli farebbe mentire
	 * uno dei due.
	 *
	 * ⚠️ `Planning` per una posizione di kit vuota: e' il default dell'enum e la macro-fase in cui nessuna
	 * azione risolve. Chi riconosce il vuoto guarda `ActionId`, non questo.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	ERTMatchPhase Phase = ERTMatchPhase::Planning;

	/** Il segno di fase che lo slot porta, ed e' la chiave del colore: la regola sta su `ERTActionPhaseMark`. */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	ERTActionPhaseMark PhaseMark = ERTActionPhaseMark::None;

	/**
	 * L'etichetta di `PhaseMark` — `PREP`, `BLAST`, `CLEANUP`, `REAZ.`, `—` — composta in C++ (`#3465`).
	 *
	 * 🔴 **E' il canale che `progettazione-hud.md` §47-bis.1 rende obbligatorio**: il colore della striscia lo
	 * RINFORZA e non lo sostituisce ([D-232] punto 3). Uno slot che mostrasse la sola tinta perderebbe la fase
	 * in scala di grigi — e per `Cleanup` non ci sarebbe nemmeno una tinta da perdere.
	 *
	 * ⚠️ **Vuota per una posizione di kit vuota, `—` per un'azione senza slot.** Non sono lo stesso caso: la
	 * prima non ha un'azione, la seconda ne ha una che non si gioca in nessuna fase.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	FText PhaseLabel;

	/**
	 * Il gruppo di lettura della voce (`#3468`): la regola sta su `ERTActionGroup` e in `GroupFor`.
	 *
	 * ⚠️ `None` per una posizione di kit vuota, come `PhaseMark`: chi riconosce il vuoto guarda `ActionId`.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	ERTActionGroup Group = ERTActionGroup::None;

	/**
	 * Questa voce APRE un gruppo di lettura diverso da quello della voce prima (`#3489`, [D-455] punto 2).
	 *
	 * ⚠️ **Lo scrive solo `OrderForReading`**, ed e' vero solo in quella lista: lungo `GetActions()` i gruppi
	 * non sono contigui, e un separatore «dove `Group` cambia» ne metterebbe dove non c'e' un confine. Fuori
	 * dalla lista di lettura resta `false`. Lo slot lo traduce nel proprio padding (`GroupGap`).
	 */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	bool bGroupBreakBefore = false;

	/**
	 * Questa voce e' la PRIMA del proprio gruppo di lettura: porta l'intestazione `COMUNI` · `BASE` · `KIT`
	 * (`#3498`). Vera per la prima voce della lista e dove `bGroupBreakBefore` e' vero; la scrive solo
	 * `OrderForReading`, come il confine.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	bool bFirstOfGroup = false;

	/**
	 * Il piano e' ILLEGALE e quest'azione ne e' la colpevole (`ValidatePlan`, `OffendingActionId`): lettura B
	 * di [D-459], stato `Invalid`. Il motivo — `SlotOccupied`, `OnCooldown` — resta del validatore.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	bool bPlanInvalid = false;

	/**
	 * Il piano non paga quest'azione: armarla lo porterebbe oltre il budget del turno (`ARTUnit::CanAffordArming`, #4153,
	 * [D-625] (3)). Stato `Unavailable`, «si spegne come in ricarica», col motivo `OverBudget` nel tooltip; non e' un terzo
	 * caso di `Invalid`, e D-459 resta intera.
	 * ⛔ Lo scrive solo `BuildAbilityCooldowns`, per l'unita' comandata: la spesa e' un pezzo del piano, e la barra pubblica
	 * dell'osservato lascia il default.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	bool bOverBudget = false;

	/**
	 * L'azione e' pianificata su un bersaglio che, misurato dall'ORIGINE DEL BLAST (`BlastOriginCell`: la cella
	 * dello scatto, se si applica) e allo stato NOTO all'osservatore, il click rifiuterebbe: in risoluzione
	 * prenderebbe il ripiego. Lettura B di [D-459], stato `Warning`. ⛔ Un bersaglio ignoto (`Nothing`) non
	 * accende niente.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	bool bPlanDegraded = false;

	/**
	 * Quest'azione e' ARMATA e la cella sotto il puntatore la rifiuterebbe: lettura A di [D-459], stato
	 * `Invalid`. ⚠️ **Lo scrive la dock**, non `BuildAbilityCooldowns`: dipende dal puntatore, che il
	 * ViewModel non conosce. Viene da `ARTPlayerController::RefusalUnderPointerForArmed`.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	bool bTargetRefused = false;

	// ── Il tooltip (`#3499`): la frase e i numeri del catalogo, e il motivo di uno stato spento ──────────────
	// Li scrive `BuildAbilityCooldowns` nello stesso passo in cui scrive gli stati, cosi' il tooltip li compone
	// senza risalire all'unita' — la stessa porta che questa vista esiste per chiudere.

	/** La frase d'autore (`URTActionData::Description`). Vuota se l'azione non ne ha una. */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	FText Description;

	/** La portata in celle, quella che il click misura (`URTActionData::RangeCells`). */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	int32 RangeCells = 0;

	/** L'azione agisce su chi la usa: la portata non si dice in celle. */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	bool bSelfTarget = false;

	/** Il danno del primo effetto di danno del catalogo; `0` se l'azione non ne fa. */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	int32 Damage = 0;

	/**
	 * La ricarica DI CATALOGO, in turni: la riga «Ricarica» del tooltip.
	 *
	 * ⚠️ **Non e' `TotalTurns`, anche se oggi vale lo stesso.** Quello e' il denominatore della carica, e nella
	 * barra senza unita' resta `0` per [D-460] (`HudViewModel.IdleBarCarriesNothingOfThePlan`); questo e' un fatto
	 * dell'azione, uguale per chiunque la porti, e la barra senza unita' lo copia.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	int32 CooldownTurns = 0;

	/**
	 * Il costo in Action Point dell'azione, dal catalogo e mai negativo (#4207, [D-640]): la colonna `FRTActionDef::ActionPointCost`,
	 * la stessa che `MakePlanFor` mette nella voce del piano e che `ARTUnit::ActionPointsAfterArming` somma. Nessuna seconda somma.
	 *
	 * E' un fatto dell'azione, uguale per chiunque la porti: lo scrive `BuildCatalogActionRow`, e lo portano anche la barra senza
	 * unita' ([D-460]) e quella di un'unita' osservata (`progettazione-hud.md` §19-bis.5).
	 * ⛔ Non dice se il piano la paga: quello e' `bOverBudget`, che resta dell'unita' comandata.
	 *
	 * ⚠️ Lo `0` di una posizione vuota non e' un costo: il vuoto si riconosce da `ActionId`. `Action.Wait` costa davvero 0.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	int32 ActionPointCost = 0;

	/** La forma dell'impronta, quella che leggono il click e l'anteprima (`URTActionData::Shape`) — #3419. */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	ERTAbilityShape Shape = ERTAbilityShape::Single;

	/** Il raggio dell'area, quando `Shape` e' `Area`. */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	int32 AreaRadius = 0;

	/**
	 * La variante ATTIVA su quest'azione (`ARTUnit::ActiveVariantId`), col suo compromesso
	 * (`FRTAbilityVariant::Tradeoff`, scritto in `RTHeroCatalogLibrary.cpp`) — #3419. Vuoti senza variante.
	 *
	 * ⛔ **Non e' `FRTHeroProfileView::Tradeoffs`**, l'omonimo del profilo dell'EROE: quello dice «Fragile se
	 * accerchiato», questo dice cosa cambia in quest'abilita'.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	FText VariantName;

	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	FText VariantTradeoff;

	/** Il motivo del validatore quando `bPlanInvalid` e' vero. ⚠️ Solo C++: il tipo resta nel suo header. */
	ERTActionInvalidReason PlanInvalidReason{};

	/**
	 * Quale copia il validatore accusa, contata da 1 nell'ordine di dichiarazione fra le voci con lo stesso `ActionId`; 0 quando il
	 * piano ne porta una sola (HUD-AP.5a, #4159: «il rifiuto nomina l'occorrenza»). Viene da `FRTPlanValidation::OffendingDeclarationIndex`.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	int32 PlanInvalidOccurrence = 0;

	/**
	 * Il rifiuto che accende `bPlanDegraded`, dalla stessa domanda (`RefusalForKnownTarget`). ⛔ Un bersaglio
	 * ignoto da' `Nothing`, che non accende lo stato e quindi qui non si scrive. ⚠️ Solo C++.
	 */
	ERTTargetRefusal PlanDegradedRefusal{};

	/** La portata APPLICATA quando il rifiuto e' `Range`: il testo la mostra sempre (`#2800`). */
	int32 PlanDegradedRange = INDEX_NONE;

	/** Turni interi che mancano. `0` = ricarica finita. **Mai negativo.** */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	int32 TurnsRemaining = 0;

	/**
	 * La ricarica DICHIARATA dall'azione. `0` = l'azione non ne ha una.
	 *
	 * 🔴 **Esiste perche' `TurnsRemaining` da solo e' un numeratore senza denominatore** (`#1896`). Un
	 * widget che voglia disegnare una barra proporzionale deve pur prendere il totale da qualche parte, e
	 * l'unica fonte a portata di Blueprint era `URTActionData::CooldownTurns` — il cui default e' **`0`**
	 * per la maggioranza del kit (attacco base, `Move`, `Guard`, `Brace`). Il risultato misurato in PIE e'
	 * un `Divide by zero: Divide_DoubleDouble` a ogni selezione: in Blueprint non interrompe nulla,
	 * restituisce **0**, e la barra dice «scarica» di un'abilita' pronta.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	int32 TotalTurns = 0;

	/**
	 * Quanto la ricarica e' completa, in `[0,1]`. `1` = pronta.
	 *
	 * 🔑 **La divisione la fa il C++, ed e' il punto di `#1896`.** Un widget che divide `TurnsRemaining`
	 * per `TotalTurns` deve ricordarsi della guardia sullo zero; uno che legge questo campo non puo'
	 * sbagliare, perche' non c'e' niente da dividere. La guardia vive in un posto solo, testato.
	 *
	 * ⚠️ **Un'azione SENZA ricarica vale `1`, non `0`**: e' pronta per definizione, e zero si leggerebbe
	 * come «scarica» — cioe' esattamente il difetto che questo campo esiste per togliere. Chi vuole
	 * distinguere «non ha ricarica» da «ricarica completa» guarda `TotalTurns`, che per la prima e' `0`:
	 * sono due domande diverse e restano due campi.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	float ChargeFraction = 1.f;

	/**
	 * Usabile **adesso**.
	 *
	 * ⚠️ Non era `TurnsRemaining == 0`: serviva anche l'energia. Da
	 * [D-324](../../../docs/decisions/RT_PDR_00_Decision_Log.md) le due condizioni **coincidono**, perche' il
	 * cooldown e' rimasto l'unico gate. Il campo resta perche' dichiara l'intenzione — *usabile* — invece di
	 * far dedurre a ogni lettore che uno zero in un contatore significhi permesso.
	 *
	 * I due dati restano separati perche' rispondono a domande diverse — «quanto manca?» e «posso adesso?»
	 * — anche ora che una implica l'altra: e' il contratto della vista a doverle distinguere, cosi' una
	 * seconda clausola futura entra in un campo che gia' esiste invece di doverne creare uno.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	bool bUsableNow = false;
};

/**
 * Una riga del feed di chi gioca, pronta da disegnare — `#1936` §F, `#2697`.
 *
 * 🔑 **Il testo e' composto qui e il DOVE viaggia come cella**, e la separazione e' il confine di `#1936`
 * §A. Una riga che stampasse `(q=-1,r=0,L=0) -> (q=1,r=0,L=0)` sarebbe diagnostica — resta a `#79` e al
 * `TurnLog`, che questa vista non tocca. Il riferimento nel mondo lo dà `BlockerCell`, che chi disegna puo'
 * marcare dove il giocatore sta gia' guardando.
 *
 * ⛔ **Nessun puntatore, nessun Actor.** Come ogni vista di questo file: un widget che potesse risalire
 * all'unita' o al manager avrebbe il modo di ricalcolare, ed e' la porta che §4.1 chiude.
 */
USTRUCT(BlueprintType)
struct FRTPlayerEventLineView
{
	GENERATED_BODY()

	/** La frase che il giocatore legge. Mai vuota per una riga che arriva al feed. */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	FText Text;

	/** Quanto in alto deve arrivare: il widget la usa per lo stile, non per decidere se mostrarla. */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	ERTPlayerEventImportance Importance = ERTPlayerEventImportance::Important;

	/**
	 * Di CHI parla la riga, come `StableUnitId`.
	 *
	 * ⚠️ Si conserva l'id invece di risolvere un nome, ed e' la convenzione gia' scelta da
	 * `FRTDamageTokenView`: chi disegna confronta con lo `StableUnitId` della propria unita'. `INDEX_NONE`
	 * e' «nessuno» — le voci di mondo non hanno un soggetto.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	int32 PrimaryStableUnitId = INDEX_NONE;

	/**
	 * L'ostacolo da marcare nel mondo, quando la riga ne ha uno.
	 *
	 * ⚠️ **Va letta insieme a `bHasBlocker`, mai da sola**: la sentinella e' `Layer == INDEX_NONE`, e
	 * nessuna proprieta' della cella la riconosce — la cella «vuota» `(0,0,0)` e' una cella vera, e un
	 * binding ingenuo marcherebbe l'origine dell'arena a ogni riga senza ostacolo.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	FRTCellId BlockerCell = FRTCellId(0, 0, INDEX_NONE);

	/**
	 * Vero se `BlockerCell` va disegnata.
	 *
	 * Esiste come **campo** e non come metodo perche' un binding di proprieta' UMG legge proprieta', non
	 * chiama funzioni: senza, la decisione «e' una sentinella?» tornerebbe dentro il Blueprint, che e'
	 * esattamente dove non deve stare.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	bool bHasBlocker = false;

	/** La fase dell'evento (`FRTPlayerEvent::Phase`): la striscia e la sigla della riga del registro (#3637). */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	ERTMatchPhase Phase = ERTMatchPhase::Planning;

	/**
	 * Il numero della riga, «#3», da 1 (#3637).
	 *
	 * 🔴 **E' la posizione nel feed GIA' FILTRATO per chi guarda, non l'indice della voce nel TurnLog.** Un indice
	 * globale avrebbe dei buchi dove stanno gli eventi che chi guarda non vede, e i buchi direbbero quanti sono: un
	 * conteggio di dati privati, lo stesso genere di metadato che #2757 vieta per gli slot. Le righe tagliate da
	 * `MaxFeedLines` tengono il loro numero.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	int32 Sequence = 0;

	/** Vero se la riga e' una reazione scattata: il chip `REAZ.` (#3637). La frase lo dice gia'. */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	bool bReaction = false;

	/**
	 * Il turno a cui appartiene la riga (`FRTTurnLogEntry::TurnNumber`) (#3860, [D-548]).
	 *
	 * Il feed e' di un turno solo — l'ultimo del log — quindi e' lo stesso per tutte le righe. Serve all'intestazione del
	 * registro in Pianificazione, che mostra il turno appena risolto e deve dire QUALE: «round corrente meno uno»
	 * sbaglierebbe dove un turno non ha voci.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	int32 TurnNumber = 0;
};

/**
 * Con che occhi sono state proiettate le righe che il registro ricorda (#3860, [D-548] (4)): il manager della partita,
 * l'insieme degli osservatori e la squadra di chi gioca. Due chiavi uguali = lo stesso sguardo sulla stessa partita.
 *
 * ⛔ **Un'altra chiave non e' un'altra proiezione da rifare: e' una memoria da buttare.** Le righe proiettate per uno
 * sguardo non si mostrano a un altro, ne' per un frame.
 */
struct FRTEventLogKey
{
	FWeakObjectPtr Manager;
	TArray<int32> Observers;
	int32 PlayerTeamId = INDEX_NONE;

	bool operator==(const FRTEventLogKey& Other) const;
};

/** Le ultime righe NON vuote del registro e la chiave con cui erano state proiettate (#3860, [D-548] (2)). */
struct FRTEventLogMemory
{
	TArray<FRTPlayerEventLineView> Lines;
	FRTEventLogKey Key;
};

/**
 * Come si presenta il registro di turno (#3860, [D-548]; prima era [D-496] (2): «solo in Risoluzione»).
 *
 * Una funzione sola decide, perche' la distinzione fra Risoluzione e Pianificazione e' la trappola: durante il playback
 * `FRTMatchHeaderView::Phase` resta `Planning`, e chi si ferma a `Phase` etichetta «PRECEDENTE» le righe correnti.
 */
enum class ERTEventLogMode : uint8
{
	/** Niente da mostrare: nessuna partita, o partita finita. */
	Hidden,
	/** Risoluzione (`bResolving`): le righe del turno che si risolve, intestazione «ROUND nn». */
	Current,
	/** Pianificazione: le righe del turno appena risolto, «ROUND nn · PRECEDENTE». Visibile solo se il feed ha righe. */
	Previous
};


/**
 * Lo STATO di uno slot della barra, in un valore solo (`#2988`).
 *
 * 🔴 **Esiste perche' lo stato non era un dato: erano quattro campi da cui dedurlo.**
 * `progettazione-hud.md` §7 elenca gli stati che uno slot deve poter rappresentare, e la vista ne portava i
 * **materiali** — `bUsableNow`, `TurnsRemaining`, `ActionId`, piu' `GetArmedActionIndex()` che sta su un
 * altro widget. Ogni `WBP_` che volesse distinguere `Planned` da `Selected` doveva ricomporlo da se', e un
 * grafo Blueprint e' il posto del progetto con meno copertura.
 *
 * ## La precedenza e' DERIVATA, non inventata qui
 *
 * 🔑 **`Selected` batte `Cooldown`, ed e' la regola che `ARTHUD::ComposeAbilityLine` gia' applica**:
 * *«Armata batte inutilizzabile. "Cosa sto per fare" e "posso farlo" sono due domande, e il bianco risponde
 * alla prima»*. Questo enum la scrive una volta invece di lasciarla al colore, e
 * `HudViewModel.SlotStatePrefersTheArmedOne` la pinna.
 *
 * ⏱️ *Qui l'esempio era «un'ultimate armata e ancora in ricarica», come coppia che l'input forma armando.* Da [D-531]
 * (`#3830`) l'input non la forma piu': la forma la RISOLUZIONE, perche' per un'unita' viva un'azione consumata resta armata,
 * e in ricarica, fino al Cleanup, e la vista del dock la risolve `Selected` mentre una finestra di reazione e' aperta nel Move
 * (`Reactions.AConsumedArmedActionReachesTheDockAsSelectedWhileAWindowIsOpen`, che non passa dal widget). La precedenza risponde `Selected`, ma fu pensata per la coppia da input: che cosa
 * mostrare per un'azione appena spesa non l'ha deciso nessuno, e resta com'e'.
 *
 * ⚠️ **`Selected` batte anche `Planned`** per la stessa ragione e nella stessa direzione: una posizione puo'
 * essere entrambe — si arma un'abilita' e la si pianifica su un bersaglio — e la domanda a cui uno slot
 * acceso risponde per prima resta *«cosa sto per fare»*.
 *
 * ## ⛔ Tre stati di §7 NON sono qui, e ciascuno ha un motivo e un owner
 *
 *  - **`Hover` e `Pressed`** appartengono al WIDGET, non al modello: nascono da un puntatore sopra un
 *    riquadro, e nessun dato della simulazione li conosce. Dedurli qui richiederebbe che il ViewModel
 *    sapesse dove sta il mouse — cioe' la porta che §4.1 chiude.
 *  - **`Disabled by phase`** ha un produttore, ma non raggiungibile da questa firma:
 *    `ARTPlayerController::IsPlanningInputInert()` e `IsGameplayInputBlocked()` stanno sul **controller**, e
 *    `BuildAbilityCooldowns` riceve un `ARTUnit*`. ⚠️ Aggiungerlo qui significherebbe cambiare la firma di
 *    tutti i chiamanti per un valore che oggi nessuno disegna: resta **dichiarato mancante**, e l'owner e'
 *    `#2988` stessa quando un widget lo chiedera'.
 *  - ⌫ *Qui stava «**`Invalid` e `Warning`** riguardano il BERSAGLIO, non l'azione»*: era vero del rifiuto, e
 *    [D-459] (#3483) li ha resi stati DELLO SLOT senza duplicare il rifiuto. Vedi la sezione sotto.
 *
 * ## `Invalid` e `Warning` ([D-459]): due letture, nessun secondo vocabolario
 *
 *  - **`Invalid` — il gesto sarebbe RIFIUTATO.** Lo slot armato col bersaglio sotto il puntatore rifiutato
 *    (`bTargetRefused`, lettura A), oppure lo slot che porta l'azione colpevole di un piano illegale
 *    (`bPlanInvalid`, lettura B).
 *  - **`Warning` — il piano e' ACCETTATO ma degradato**: l'azione pianificata il cui bersaglio, allo stato
 *    noto, prenderebbe il ripiego (`bPlanDegraded`).
 *
 * 🔑 Il rifiuto resta di `ERTTargetRefusal`: i campi si calcolano con le porte del click — `RefusalForKnownTarget`
 * per un'unita', `DescribeCellTargetRefusal` per una cella — e lo stato lo LEGGE. ⚠️ **La precedenza**: `Invalid` batte `Selected` e `Planned` — «non lo potrai fare» e'
 * la prima cosa che uno slot acceso deve dire — e `Warning` batte `Planned`, ma non `Selected`.
 */
UENUM(BlueprintType)
enum class ERTActionSlotState : uint8
{
	/** Nessuna azione in questa posizione di kit: `ActionId` e' `None` (`#2987`). */
	Empty,

	/** Armata adesso: e' cio' che il prossimo click sul mondo eseguira'. */
	Selected,

	/** Gia' nel piano del turno — principale, reazione o scatto. */
	Planned,

	/** In ricarica: `TurnsRemaining > 0`, e il numero dice quanto manca. */
	Cooldown,

	/** Non usabile adesso per un motivo che non e' la ricarica. */
	Unavailable,

	/** Pronta. */
	Available,

	/** Il gesto sarebbe RIFIUTATO ([D-459]): bersaglio rifiutato sotto il puntatore, o piano illegale. */
	Invalid,

	/** Il piano e' accettato ma DEGRADATO ([D-459]): il bersaglio pianificato prenderebbe il ripiego. */
	Warning
};

/**
 * Perche' il dock chiede — o NON chiede — un bersaglio (`#2826` scope 5).
 *
 * 🔴 **Esiste perche' `ERTPointerTargetKind` da solo collassa tre situazioni opposte in `None`.** La DoD di
 * `#2826` elenca cinque prompt — *«scegli un'unita' · scegli una cella · scegli un bordo · scegli
 * l'orientamento · azione su di se', confermata»* — e l'enum del puntatore ne distingue quattro valori, di
 * cui uno solo (`None`) dovrebbe portare l'ultimo. Misurato su `ARTPlayerController::GetPointerTargetKind`:
 * risponde `None` quando non c'e' unita' selezionata, quando non c'e' niente di armato, **e** quando
 * l'azione armata e' su se' stessi. Un prompt scritto come funzione del solo `Kind` direbbe la stessa cosa
 * nei tre casi.
 *
 * 🔑 **La coppia `(Context, Kind)` invece li separa**, e non serve un campo nuovo per ottenerlo: un
 * self-target armato produce `Targeting` + `None` (`GetPointerContext` entra in `Targeting` appena
 * `SelectedAbilityIndex != INDEX_NONE`), il neutro di [D-128] produce `Planning` + `None`, e l'assenza di
 * selezione produce `IdleSelection` + `None`. Sono i tre casi che la missione §4.1 chiede di distinguere:
 * *dato non disponibile*, *widget non applicabile*, *dato disponibile il cui valore e' «nessuno»*.
 *
 * ⛔ **Non e' un reason code di dominio e non ne crea uno**: nomina lo stato di una domanda gia' decisa
 * altrove. Chi decide la forma del bersaglio resta `URTPointerLibrary::TargetKindForAction` ([D-128]).
 */
UENUM(BlueprintType)
enum class ERTTargetPromptKind : uint8
{
	/**
	 * Il mondo e' in sola lettura: playback, modale, finestra di reazione. Non c'e' niente da chiedere e il
	 * prompt **non si mostra** — non e' «vuoto», e' fuori fase.
	 */
	NotApplicable,

	/** Nessuna unita' selezionata: la domanda non ha soggetto. */
	NoSelection,

	/**
	 * Unita' selezionata, niente armato — il NEUTRO di [D-128], dove un click ispeziona.
	 *
	 * ⚠️ Distinto da `NotApplicable`: qui il dock **e' applicabile**, e sta aspettando che si scelga
	 * un'azione. Comprimerli direbbe al giocatore che l'interfaccia e' spenta mentre e' pronta.
	 */
	Neutral,

	/**
	 * Un'azione e' armata e **non chiede nessun bersaglio**: si pianifica alla pressione.
	 *
	 * 🔑 E' il `None` che significa *«dato disponibile, e il suo valore e' nessuno»* — l'opposto di
	 * `NoSelection`, che significa *«non c'e' dato»*. Sono lo stesso valore di `ERTPointerTargetKind` e due
	 * risposte diverse al giocatore.
	 */
	SelfTargetConfirmed,

	ChooseUnit,
	ChooseCell,
	ChooseEdge,

	/** Si dichiara la rotazione finale: `ERTPointerContext::Facing`, che **non e'** un `TargetKind`. */
	ChooseFacing,

	/**
	 * Una forma di bersaglio che nessuno produce oggi — `ERTPointerTargetKind::Object`.
	 *
	 * ⚠️ **Dichiarata invece che silenziosa, ed e' il punto.** `TargetKindForAction` non restituisce mai
	 * `Object`: farlo cadere su un prompt qualsiasi mostrerebbe una frase sbagliata il giorno in cui un
	 * owner lo produrra', e farlo cadere su una stringa vuota lo farebbe **sparire**. Cosi' invece il gap ha
	 * un nome e un test che lo pinna.
	 */
	Unsupported
};

/** La domanda che il dock pone al giocatore, gia' decisa: il widget la mostra e non la deduce (`#2826`). */
USTRUCT(BlueprintType)
struct FRTTargetPromptView
{
	GENERATED_BODY()

	/** Perche' si sta chiedendo, o perche' non si chiede. Vedi `ERTTargetPromptKind`. */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	ERTTargetPromptKind Kind = ERTTargetPromptKind::NoSelection;

	/**
	 * La frase da mostrare. **Vuota quando `Kind == NotApplicable`**, e solo allora.
	 *
	 * ⚠️ Un testo vuoto non e' un dato mancante: e' il caso «fuori fase», che `Kind` nomina. Chi disegna
	 * guarda `Kind`, non la lunghezza della stringa — la stessa disciplina per cui
	 * `FRTMatchHeaderView::RoundLimit == 0` non si stampa come «su 0».
	 */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	FText Text;

	/**
	 * Il puntatore sta aspettando un bersaglio dal giocatore.
	 *
	 * Esiste come **campo** e non come metodo per la stessa ragione dichiarata da
	 * `FRTUnitOverlayView::bHasBlocker`: un binding di proprieta' UMG legge proprieta' e non chiama
	 * funzioni, quindi senza questo campo la domanda «devo evidenziare il cursore?» tornerebbe a essere un
	 * confronto fra enum dentro il Blueprint.
	 *
	 * ⛔ **Non e' `Kind != NotApplicable`**: `Neutral` e `SelfTargetConfirmed` mostrano un prompt e **non**
	 * aspettano niente. Comprimere le due domande e' esattamente cio' che `#2757` chiama confondere
	 * *visibile* con *in attesa*.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	bool bIsAwaitingTarget = false;
};

/** Una riga di numeri del tooltip: un'etichetta e il suo valore, gia' scritti (`#3499`). */
USTRUCT(BlueprintType)
struct FRTActionTooltipLine
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	FText Label;

	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	FText Value;
};

/**
 * Il TOOLTIP di uno slot (`#3499`): la frase d'autore, i numeri composti dal gioco e, se lo slot e' spento, il
 * perche'. Decisione d'autore del 2026-10-05: *«testo d'autore piu' numeri dal gioco»*.
 *
 * ⛔ **Sola presentazione**: la compone `URTHudViewModel::BuildActionTooltip` da `FRTAbilityCooldownView`, e non
 * decide niente — lo stato e' quello di `ResolveSlotState`, i motivi sono quelli che la riga gia' porta.
 */
USTRUCT(BlueprintType)
struct FRTActionTooltipView
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	FText Title;

	/** La frase d'autore. Vuota per un'azione che non ne ha: il tooltip resta di soli numeri. */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	FText Description;

	/** Fase, slot, portata, ricarica, danno: solo le righe che per quest'azione hanno un valore. */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	TArray<FRTActionTooltipLine> Lines;

	/** Il perche' di uno stato spento, uno solo; vuoto se non c'e' niente da spiegare. */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	FText Reason;

	/** «Variante: compromesso», quando una variante e' attiva su quest'azione (#3419). Vuoto altrimenti. */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	FText Variant;

	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	ERTActionSlotState State = ERTActionSlotState::Empty;

	/** Una posizione di kit vuota non ha un tooltip. */
	bool IsValid() const { return !Title.IsEmpty(); }
};

/**
 * Le viste che alimentano lo Screen HUD (§4.1 di `progettazione-hud.md`, CP 11.7).
 *
 * Statiche e pure per la stessa ragione per cui lo e' `ARTHUD::ComputePlannedHitMarks`: l'indipendenza dallo
 * stato del widget diventa una proprieta' della **firma**, non una regola che qualcuno deve ricordare. Un
 * widget che chiama queste funzioni non puo' sbagliare filtro, perche' il filtro non e' suo.
 *
 * ⚠️ Non e' il layer §4.2. Path, AoE, fuoco amico e le barre ancorate alle unita' restano in `ARTHUD`, dove
 * la spec li vuole — «non devono essere realizzati come grandi widget HUD statici».
 *
 * ⚠️ **`BlueprintPure` e non `BlueprintCallable`, e la differenza si vede nel widget.** Un nodo
 * `BlueprintCallable` porta gli exec pin, che in un **binding di proprieta'** UMG non si possono collegare:
 * il widget sarebbe costretto a chiamare la funzione in un evento e a **tenerne una copia** in una variabile
 * — cioe' esattamente la seconda verita' che questo view model esiste per non far nascere. Stesso motivo per
 * cui sono `BlueprintPure` `URTIntentPrivacyLibrary::FilterForTeam` e `URTIconLibrary::MakeIconId`.
 */
/**
 * Il livello di un avviso di piano ([D-480] punto 3): tre livelli, tre forme. Il colore e' il secondo canale
 * (§47-bis.1): la forma e il testo bastano da soli.
 */
UENUM(BlueprintType)
enum class ERTPlanWarningLevel : uint8
{
	/** Cerchio «i». Oggi nessun produttore: si aggiunge una condizione alla volta, col suo test (D-480 punto 6). */
	Info,
	/** Triangolo «!»: un piano ACCETTATO ma degradato. */
	Warning,
	/** Ottagono «✕»: un piano che il validatore RIFIUTA. L'avviso lo dice, non lo decide. */
	Critical,
};

/**
 * Un avviso di piano ([D-480], #3622): **cosa · perche' · costo**, la terna di Z8.
 *
 * 🔑 **Lo produce `URTHudViewModel::BuildPlanWarnings`, che RIPORTA fonti esistenti e non decide niente.** La
 * legalita' resta del validatore, il ripiego del resolver, il fuoco amico dell'anteprima per piano ([D-492]).
 *
 * ⛔ Mai per un'unita' non comandata: e' un pezzo del suo piano (D-480 punto 5).
 */
USTRUCT(BlueprintType)
struct FRTPlanWarningView
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	ERTPlanWarningLevel Level = ERTPlanWarningLevel::Info;

	/** Che cosa: il nome dell'azione del piano che causa l'avviso. */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	FText What;

	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	FText Why;

	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	FText Cost;

	/** L'azione del piano a cui l'avviso e' ATTRIBUITO ([D-480] punto 4). */
	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	FName SourceActionId;
};

/** I tre chip del pannello dell'unita' (#3636). Solo C++: lo usa `ChipForWarning`. */
enum class ERTPlanChip : uint8
{
	None,
	Main,
	Movement,
	Reaction,
};

/** Il contatore accanto a `Conferma`: un numero per livello, per tutte le unita' comandate ([D-494]). */
USTRUCT(BlueprintType)
struct FRTPlanWarningCounts
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	int32 Critical = 0;

	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	int32 Warning = 0;

	UPROPERTY(BlueprintReadOnly, Category = "RefactorTactics|HUD")
	int32 Info = 0;
};

/**
 * Quali gesti di riproduzione FANNO QUALCOSA adesso (D-538, #2764): l'etichetta dei tasti non deve annunciarne uno
 * inerte.
 *
 * Struct semplice, NON `USTRUCT`: e' presentazione che viaggia fra il widget e il compositore di testo, e non ha
 * motivo di raggiungere un Blueprint. Il default e' **tutto spento**: senza una lettura nessun tasto si nomina.
 *
 *  - `bSkip`     `Spazio` salta la riproduzione. Spento in sessione non presidiata: `OnLockIn` esce prima, per non
 *                tagliare la registrazione.
 *  - `bUnready`  `RMB` annulla il Ready. Spento in sessione non presidiata: non c'e' un umano che possa disdire.
 *  - `bSpeed`    `V` cambia la velocita'. Spento se chi guarda comanda un'unita' viva ([D-350]): la manopola e' di
 *                chi osserva.
 *
 * `P` (pausa della preparazione) non ha un campo: e' vivo SEMPRE, anche in autobattle, per scelta esplicita del
 * controller (`OnTogglePrepWindowPause`).
 */
struct FRTLiveGestures
{
	bool bSkip = false;
	bool bUnready = false;
	bool bSpeed = false;
};

UCLASS()
class REFACTORTACTICS_API URTHudViewModel : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * L'intestazione. `TurnManager` nullo da' una vista neutra (round 0, nessun limite, timer negativo):
	 * un widget che parte prima del manager mostra «—», non un «Turno 0/0» che sembra un dato.
	 */
	UFUNCTION(BlueprintPure, Category = "RefactorTactics|HUD")
	static FRTMatchHeaderView BuildMatchHeader(const ARTTurnManager* TurnManager);

	/**
	 * Il feed di chi gioca, dal `TurnLog` canonico — `#1936` §C, e il consumatore che `#2697` misurava
	 * mancante.
	 *
	 * 🔴 **Non c'e' un parametro «mostra tutto», e non e' una svista.** `ObserverTeamId` e' l'unica porta:
	 * la funzione chiama `URTPlayerEventProjector::Project`, che applica l'autorizzazione come **primo**
	 * passo. Un widget non ha modo di chiedere le righe non filtrate, perche' la firma non gliene offre
	 * uno — la stessa proprieta' per cui `BuildTeamRoster` non puo' mostrare gli avversari.
	 *
	 * ⛔ **Non fa parsing di stringhe diagnostiche.** Consuma il `TurnLog` tipizzato e compone; il canale
	 * testuale `GetRecentEventsForTeam` non entra in questa catena, e non deve — la sua riga porta
	 * coordinate assiali e reason code, che `#1936` §A tiene fuori dallo schermo del giocatore.
	 *
	 * ⚠️ **Il perimetro e' il TURNO piu' recente del log, non la partita** — vedi `MaxFeedLines` per il
	 * perche' non e' una scelta di comodo ma la condizione che la dominanza pretende.
	 *
	 * @param TurnLog          il log canonico, completo e non modificato.
	 * @param ObserverTeamId   chi guarda. Fuori intervallo -> nessuna riga (fail-closed di `AllowsTeam`).
	 */
	static TArray<FRTPlayerEventLineView> BuildPlayerEventFeed(const TArray<FRTTurnLogEntry>& TurnLog,
		int32 ObserverTeamId);

	/**
	 * Quante righe il feed mostra al massimo, prendendo le **ultime** del turno.
	 *
	 * 🔑 **Il tetto e' la rete, non il rimedio.** Il rimedio e' il perimetro: `URTPlayerEventProjector`
	 * applica la **dominanza** — una riga per unita', dove il KO prende il posto del danno e il danno
	 * quello del colpo — e il suo stesso commento la descrive *«in questo turno»*. Ricevendo la partita
	 * intera quella regola cambia significato: l'unita' andata KO al round 3 tiene la propria riga fino
	 * alla fine, perche' nessun evento successivo ha rango piu' alto, e cio' che le e' accaduto dopo
	 * **non si vede**. Non e' un problema di ingombro: e' il feed che nasconde.
	 *
	 * ⚠️ Le voci di **mondo** (`UnitId == INDEX_NONE`) sfuggono alla dominanza e si accodano: sono quelle
	 * che, senza perimetro, crescerebbero davvero senza limite.
	 *
	 * ⛔ **Il taglio vive nella VISTA e non nel `TurnLog`**, che e' la fonte del replay ([`#469`]): un
	 * troncamento li' cambierebbe cio' che si puo' rigiocare.
	 *
	 * Dodici e' un numero **scritto**, non sacro: a ~20px di riga occupa 240 dei 1080 px della colonna
	 * destra e la lascia leggibile invece che piena. Si discute in una issue, non in un playtest.
	 */
	static constexpr int32 MaxFeedLines = 12;

	/**
	 * Il modo del registro per questo header (#3860, [D-548]). Vedi `ERTEventLogMode`.
	 *
	 * @param bHasMatchContext  il widget ha un `TurnManager` e una squadra. Senza, `Hidden`.
	 */
	static ERTEventLogMode EventLogModeFor(const FRTMatchHeaderView& Header, bool bHasMatchContext);

	/**
	 * L'intestazione del registro (#3860, [D-548] (3)): «ROUND 04» per le righe del round corrente, «ROUND 03 · PRECEDENTE» per
	 * righe di un turno ANTERIORE. Il numero e' quello delle righe, mai «round corrente meno uno».
	 *
	 * ⚠️ **Decide il confronto fra i turni e non il modo del registro**: righe vive di un turno piu' vecchio del round corrente
	 * sono passate anche in Risoluzione, e il modo non lo sa. @param LinesTurn  il turno delle righe, o `0` se non ce ne sono.
	 */
	static FText ComposeEventLogTitle(int32 Round, int32 LinesTurn);

	/** La chiave dello sguardo di questo registro. Vedi `FRTEventLogKey`. */
	static FRTEventLogKey MakeEventLogKey(const ARTTurnManager* TurnManager, const TArray<int32>& ObserverTeamIds,
		int32 PlayerTeamId);

	/**
	 * Le righe che il registro mostra (#3860, [D-548] (2)): quelle vive se ce ne sono; altrimenti le ultime non vuote, **se
	 * la chiave e' la stessa**. Un turno senza eventi visibili (il proiettore scarta i movimenti) non spegne il registro:
	 * le righe del turno prima restano fino al primo evento che ne ha.
	 *
	 * @param InOutMemory      aggiornata a ogni feed vivo non vuoto; **azzerata** quando la chiave non coincide.
	 * @param bOutRemembered   vero se le righe restituite sono quelle ricordate, e il loro turno e' passato.
	 */
	static TArray<FRTPlayerEventLineView> PickEventLogLines(const TArray<FRTPlayerEventLineView>& Live,
		const FRTEventLogKey& Key, FRTEventLogMemory& InOutMemory, bool& bOutRemembered);

	/**
	 * Il feed preso dal manager. `TurnManager` nullo -> nessuna riga.
	 *
	 * ⚠️ **Non e' identico a quello del solo `TurnLog`** (`#3734`): il manager sa se la sessione e' presidiata, e
	 * passa la squadra di chi guarda (`OwnTeamForFeed`) — per le sue unita' cio' che hanno subito vince su cio' che
	 * hanno fatto. Chi legge il `TurnLog` da se' e vuole la stessa regola la passa con `OwnTeamId`.
	 *
	 * 🔑 **Esiste per non far pagare a `RTScreenHudWidgets.cpp` l'header dell'orchestratore**, che `#2257`
	 * ne ha tolto: leggere `GetTurnLog()` da li' pretenderebbe il tipo completo, e la dipendenza tornerebbe
	 * dentro il file dei widget. Qui l'header c'e' gia', e l'estrazione costa una riga.
	 */
	/**
	 * PERCHE' il feed e' vuoto: la domanda che un vuoto a schermo non sa rispondere da solo.
	 *
	 * 🔑 **Tre cause diverse producono lo stesso sintomo**, e senza questa riga si distinguono solo aprendo
	 * l'Editor: il manager non e' stato acquisito, il TurnLog non ha ancora voci, oppure le voci ci sono ma
	 * l'osservatore non e' autorizzato a vederle. La prima e' un difetto di cablaggio, la seconda e' lo stato
	 * normale prima della prima risoluzione, la terza e' privacy che funziona. Chiamarle tutte «feed rotto»
	 * e' precisamente cio' che e' successo nella seduta `U49` (`#2964`).
	 *
	 * ⚠️ **Descrive, non giudica**: nessuno di questi stati e' un errore per se stesso. La riga dice cosa si
	 * osserva e lascia il verdetto a chi legge — che e' la stessa disciplina del mount report del §4.1.
	 *
	 * ⛔ **Va chiamata su EVENTO o da console, mai da un binding**: attraversa il TurnLog, e a ogni frame
	 * sarebbe un costo per una diagnostica che nessuno sta leggendo.
	 */
	static TArray<FString> DescribeFeedState(const ARTTurnManager* TurnManager,
		const TArray<int32>& ObserverTeamIds);

	static TArray<FRTPlayerEventLineView> BuildPlayerEventFeed(const ARTTurnManager* TurnManager,
		int32 ObserverTeamId);

	/**
	 * Gli stessi due, per un INSIEME di osservatori autorizzati — la sessione non presidiata (`#2744`).
	 *
	 * 🔴 **Non e' «mostra tutto» con un altro nome.** L'insieme lo decide `ResolveObserverTeamIds` da un
	 * DATO — `ARTTurnManager::IsUnattendedSession()` — e ogni squadra dentro l'insieme passa comunque da
	 * `AllowsTeam`, una volta per voce. Un insieme **vuoto** da' un feed **vuoto**: il fail-closed non si
	 * allenta passando per un contenitore.
	 *
	 * ⛔ Le due firme a un solo `int32` delegano a queste con un insieme di un elemento, e rispondono come loro.
	 * Non esiste un parametro che significhi «ignora l'osservatore».
	 *
	 * ➕ **`OwnTeamId`** (`#3734`): la squadra di chi guarda, per cui cio' che le sue unita' hanno subito vince su
	 * cio' che hanno fatto — vedi `URTPlayerEventProjector::Project`. `INDEX_NONE` per default: la scala di sempre.
	 * ✅ **Le firme col manager la passano da sole** quando la sessione e' presidiata e chi guarda e' una squadra
	 * sola; in sessione non presidiata (`IsUnattendedSession`) nessuna unita' e' «di chi guarda». Lo decide il
	 * manager e non la taglia dell'insieme, che a fine autobattle puo' restringersi alla squadra rimasta in campo.
	 *
	 * ➕ **`AllowsTeam` qui sopra vale per le righe d'ESITO, quelle del TurnLog.** Le firme col manager fondono anche le righe
	 * d'attivazione (`ARTTurnManager::GetActivationLines`, #4033, [D-600] (1)), che non ci ripassano: il loro pubblico e'
	 * `ViewerTeamId`, la squadra per cui il playback le ha mostrate (R7b), e la loro privacy e' quella del playback, che a chi
	 * guarda non mostra una sorgente non osservata (R2). Vedi `MergeActivationLines`.
	 */
	static TArray<FRTPlayerEventLineView> BuildPlayerEventFeed(const TArray<FRTTurnLogEntry>& TurnLog,
		const TArray<int32>& ObserverTeamIds, int32 OwnTeamId = INDEX_NONE);

	/** La squadra di chi guarda per la regola di `#3734`, o `INDEX_NONE`: vedi `BuildPlayerEventFeed`. */
	static int32 OwnTeamForFeed(const ARTTurnManager* TurnManager, const TArray<int32>& ObserverTeamIds);

	/** Le righe d'esito del TurnLog come qui sopra, piu' le righe d'attivazione del playback: vedi il ➕ di #4033 qui sopra. */
	static TArray<FRTPlayerEventLineView> BuildPlayerEventFeed(const ARTTurnManager* TurnManager,
		const TArray<int32>& ObserverTeamIds);

	/**
	 * 🔑 **Chi guarda questa partita.** La sede UNICA della domanda, e il motivo per cui vive qui.
	 *
	 * Sessione presidiata → `{ PlayerTeamId }`, cioe' il comportamento di sempre.
	 * Sessione **non presidiata** → tutte le squadre in campo: nessuno gioca, e con l'osservatore di sempre
	 * si vedrebbe meta' della partita che si e' venuti a guardare (`#2386`, `ARTHUD::DrawHUD`).
	 *
	 * 🔴 **Sta nel view model e NON nel widget**, e non e' una preferenza di collocazione.
	 * `IsUnattendedSession()` e' inline in `RTTurnManager.h`; chiamarla da `RTScreenHudWidgets.cpp`
	 * ritirerebbe dentro quel file l'header dell'orchestratore che `#2257` ha tolto di proposito — lo
	 * dichiara il commento del suo `#include "Turn/RTTurnManagerAccess.h"`. Qui l'header c'e' gia'.
	 *
	 * ⛔ **Nessun `bIsSpectator`.** `ARTPlayerState::TeamIdOf` resta l'unica porta per «di chi e' la vista»
	 * ([D-242], `#1730`): questa funzione non risponde a quella domanda, risponde a «chi e' **autorizzato**
	 * a guardare», e la risposta viene da un dato della sessione.
	 *
	 * @param Units  le unita' in campo. Servono a **scoprire** le squadre invece di assumerne due: un
	 *               letterale reggerebbe fino al primo 3v3 (`E24`, `#325`). Vuote in sessione non presidiata
	 *               → resta la sola `PlayerTeamId`, mai un insieme vuoto.
	 */
	static TArray<int32> ResolveObserverTeamIds(const ARTTurnManager* TurnManager, int32 PlayerTeamId,
		const TArray<ARTUnit*>& Units);

	/**
	 * La VISTA DI CONOSCENZA di chi guarda, dai soggetti che le unita' vive e morte dichiarano (`#3750`: era un helper locale
	 * dell'HUD, e il controller ha bisogno dello stesso cancello `Live`). La motivazione e le guardie stanno sul corpo.
	 *
	 * ⚠️ **Una sede sola**: il velo, lo sguardo e il cancello del fuoco la chiamano tutti, perche' due costruttori della stessa
	 * vista divergerebbero alla prima correzione. Non e' una `UFUNCTION`: porta puntatori ad attori.
	 */
	static struct FRTKnowledgeView BuildObserverKnowledgeView(const ARTTurnManager* TurnManager,
		const TArray<ARTUnit*>& Units, int32 PlayerTeamId);

	/**
	 * La frase di un singolo evento, esposta perche' e' la decisione che si sbaglia una volta sola.
	 *
	 * ⚠️ **Una tabella, non un `if` per sito.** Un tipo nuovo dell'enum non tradotto qui produce una riga
	 * **vuota** nel feed, non un errore di compilazione: il `default` esiste per non far sparire la riga, e
	 * il test `EventFeedShowsOnlyWhatTheObserverMaySee` verifica che il testo non sia mai vuoto.
	 */
	static FText ComposePlayerEventText(const FRTPlayerEvent& Event);

	/**
	 * La frase di una riga d'attivazione, «<unita'> — <azione>» (#4033, R5), col trattino lungo come «Colpita — 13».
	 *
	 * L'azione e' il nome del kit; senza un nome leggibile (vuoto o di soli spazi) e' l'ultimo segmento dell'id **cosi'
	 * com'e'**: il ripiego di `BuildSkillCallout`, ma senza maiuscolo, perche' il Registro non grida.
	 */
	static FText ComposeActivationLineText(const FString& UnitLabel, const FText& KitName, FName ActionId);

	/**
	 * La riga di un'azione BLOCCATA (`#4043`, [D-623] (3)): «Eroe: Azione bloccato» e, sotto, il motivo in parole, senza prefisso.
	 * L'azione col ripiego di `ComposeActivationLineText`. Il motivo e' quello di `BlockedReasonWords`.
	 */
	static FText ComposeBlockedLineText(const FString& UnitLabel, const FText& KitName, FName ActionId, int32 Reason,
		const FString& InterrupterLabel = FString());

	/** Il motivo di un blocco in parole, per il Registro (`#4043`): una parola o due, mai vuoto. */
	static FText BlockedReasonWords(int32 Reason);

	/**
	 * Fonde le righe d'attivazione nelle righe d'esito del feed (#4033, R6 e R7b). Pura: non legge il mondo.
	 *
	 * 🔑 **Le righe d'esito restano intere, nel loro ordine e con il loro numero**: sono gia' tagliate come oggi, e
	 * nessuna attivazione le spinge fuori. Le attivazioni occupano lo spazio che resta fino a `MaxLines` (mai negativo);
	 * quando non basta escono le **piu' vecchie**, cioe' le prime della lista.
	 *
	 * ⛔ **Nessun secondo giudizio di conoscenza**: si tengono le attivazioni la cui `ViewerTeamId` e' fra gli osservatori
	 * e basta. La squadra e' la chiave del pubblico, come quella della memoria del Registro; il verdetto lo ha gia' dato il
	 * playback, a monte. Il pubblico si sceglie PRIMA dello spazio: un'attivazione altrui non consuma un posto.
	 *
	 * L'ordine: un'attivazione sta subito prima della prima riga d'esito della propria unita' (`PrimaryStableUnitId`),
	 * nell'ordine della lista se sono piu' d'una. Senza una riga d'esito della sua unita' va in fondo alla sua fase, prima
	 * delle righe della fase dopo ([D-603] (2), #4052): subito dopo l'ultima riga d'esito la cui fase non viene dopo la sua,
	 * e in cima se non ce n'e' nessuna. ⚠️ «L'ultima» e non «prima della prima riga di una fase dopo»: le righe d'esito non
	 * sono sempre in ordine di fase, perche' una riga tiene il posto del primo evento della sua unita' e porta la fase della
	 * voce che la domina (`URTPlayerEventProjector::Project`); e' la lettura (4)(b) di D-603, ribaltabile. Piu' attivazioni
	 * nello stesso posto restano nell'ordine in cui sono nate.
	 *
	 * `Sequence` e' la posizione nella lista unita, con la convenzione di `BuildPlayerEventFeed`: dal numero della prima riga
	 * d'esito (1 se non ce ne sono). `TurnNumber` di ogni nuova riga e' quello della SUA attivazione
	 * (`FRTActivationLine::TurnNumber`, scritto quando e' nata): il widget legge il turno dalla prima riga, e un turno di
	 * sole attivazioni non ha una riga d'esito da cui copiarlo.
	 *
	 * @param ResultLines       le righe d'esito di `BuildPlayerEventFeed`, gia' tagliate a `MaxFeedLines`.
	 * @param Activations       le righe d'attivazione del turno, in ordine di nascita.
	 * @param ObserverTeamIds   chi guarda; vuoto -> nessuna attivazione (fail-closed).
	 * @param MaxLines          il tetto del feed unito, di solito `MaxFeedLines`.
	 */
	static TArray<FRTPlayerEventLineView> MergeActivationLines(const TArray<FRTPlayerEventLineView>& ResultLines,
		const TArray<FRTActivationLine>& Activations, const TArray<int32>& ObserverTeamIds, int32 MaxLines);

	/**
	 * Quante righe d'attivazione tiene il manager nel turno, di tutte le squadre (#4052, [D-603] (1)). Senza manager, 0.
	 *
	 * ⛔ **Non e' un dato da mostrare**: il Registro lo confronta con l'ultimo che ha visto, e quando cambia rilegge il feed
	 * nel giro stesso invece di aspettare i 5 Hz. Cio' che si vede passa ancora da `BuildPlayerEventFeed`, che filtra per chi
	 * guarda. La domanda sta qui perche' il widget non include l'header del manager (#2257).
	 */
	static int32 CountActivationLines(const ARTTurnManager* TurnManager);

	/**
	 * Il formato dichiara un limite di round? `RoundLimit == 0` significa «nessun limite dichiarato», e nominarlo
	 * direbbe che la partita e' gia' scaduta (`Round 3/0`).
	 *
	 * 🔑 **E' la sede UNICA di questa condizione** (#2764). La leggono `ComposeRoundCounter`, che compone il testo intero,
	 * e `URTTurnHeaderWidget::RefreshLook`, che scrive la porta `RoundLimitText` dalla tavola A (#3635): il contatore e'
	 * spezzato in due testi, quindi le due letture non possono condividere la stringa, ma possono e devono condividere
	 * la regola. Prima la riscrivevano entrambe, e un test verde su una delle due non diceva niente dell'altra.
	 */
	static bool DeclaresRoundLimit(const FRTMatchHeaderView& Header);

	/**
	 * Il contatore del round come si mostra: `Round N/L` con un formato in vigore, `Round N` senza.
	 *
	 * 🔴 **Una sola sede, e non e' una preferenza di stile.** `RoundLimit == 0` significa «nessun limite
	 * dichiarato», e un `Round 3/0` si legge come una partita gia' scaduta: e' il punto esatto in cui un
	 * consumatore sbaglia. Fino a #2184 la regola viveva in due implementazioni — il binding UMG di
	 * `URTTurnHeaderWidget::GetRoundCounterText` e il Canvas di `ARTHUD` — che potevano dissentire. Ora la
	 * decide questa funzione, e `GetRoundCounterText` la veste di `FText` (il Canvas che la concatenava e' uscito
	 * con #1936 e D-539).
	 */
	static FString ComposeRoundCounter(const FRTMatchHeaderView& Header);

	/**
	 * 🔴 **La sede UNICA della regola dei due orologi.** Quanti secondi mancano al commit del piano, o un
	 * negativo quando nessun orologio e' in corsa.
	 *
	 * La regola e' una sola riga e due trappole:
	 *
	 *  1. **Il tetto vince sul countdown** (`#2193`). Con 1,5 s di `PlanningSecondsRemaining` e 3 s di
	 *     `ReadyCountdownSecondsRemaining` il commit arriva fra **1,5 s**: mostrare `3s` insegnerebbe una
	 *     durata falsa proprio mentre il giocatore decide se annullare.
	 *  2. **Il tetto entra nel confronto solo se si applica.** `PlanningSecondsRemaining` e' negativo nelle
	 *     run headless (`SetPlanningSeconds(0)`), e un `Min` cieco restituirebbe quel negativo — cioe'
	 *     spegnerebbe il countdown proprio dove il countdown e' l'unico orologio.
	 *
	 * ⚠️ **Sta qui e non in un consumatore**, ed e' il punto: `ARTHUD::ComposeMatchStatusLine` (ritirata con D-539) la applicava
	 * per il Canvas, e un widget UMG che non passa da quella riga avrebbe dovuto riscriverla. Due copie
	 * della stessa regola sono due occasioni di scriverne una sbagliata, e la sbagliata non fallisce nessun
	 * test — mostra solo un numero plausibile.
	 *
	 * ⚠️ **Fuori dal Planning, o mentre la risoluzione scorre, risponde negativo** (revisione di #3849): non c'e'
	 * nessun commit in arrivo, qualunque residuo la vista porti. `Phase` resta `Planning` durante la riproduzione,
	 * quindi la distingue `bResolving`. Prima questa condizione stava solo nella riga di stato ritirata (D-539).
	 */
	UFUNCTION(BlueprintPure, Category = "RefactorTactics|HUD")
	static float ComputeSecondsUntilCommit(const FRTMatchHeaderView& Header);

	/**
	 * La parola della fase LOGICA, in italiano: «Pianificazione», «Ready», «Preparazione» (con «(in pausa)»),
	 * «Risoluzione», «Fine». Sede unica (#3635): la usa l'header UMG; la riga di stato del Canvas che la condivideva e' ritirata con D-539.
	 *
	 * 🔴 **Il countdown cambia la PAROLA, non solo il numero** (`#2358`, `#2386`): durante il Ready e la finestra
	 * di preparazione la fase e' ancora `Planning`, e una parola sola direbbe «Pianificazione» mentre il piano sta
	 * per partire. ⛔ Non nomina la fase RIPRODOTTA: quella e' `PlaybackPhase`, e in Risoluzione l'header la mostra
	 * nelle celle, non qui.
	 */
	static FString ComposePhaseWord(const FRTMatchHeaderView& Header);

	/**
	 * Vero se la mappa della partita dichiara un obiettivo (`URTHexMapAsset::HasObjectiveCell`). Falso senza
	 * manager o senza mappa.
	 *
	 * 🔴 **I punteggi di `FRTMatchHeaderView` significano qualcosa solo se questa e' vera** (vedi `Team0Score`):
	 * su una mappa senza obiettivo `0-0` sarebbe un punteggio inventato. Portare la condizione dentro il tipo e'
	 * #2281; fino ad allora chi mostra il punteggio la chiede qui.
	 */
	static bool MapDeclaresObjective(const ARTTurnManager* TurnManager);

	/**
	 * L'avanzamento del playback in `[0,1]`; `0` senza manager e fuori dal playback.
	 *
	 * Sola LETTURA di `ARTTurnManager::GetPlaybackProgress01()` (che clampa): esiste perche' i widget non includono
	 * `RTTurnManager.h` (#1821) e l'header UMG ne ha bisogno per il suggerimento dei gesti (D-538).
	 */
	static float ReadPlaybackProgress01(const ARTTurnManager* TurnManager);

	/**
	 * La velocita' di riproduzione scelta da chi guarda (`ARTTurnManager::ViewerPlaybackSpeed`). Non positiva =
	 * «non scelta», che `ARTHUD::ComposePlaybackSpeedLabel` legge come `x1`; `0` senza manager.
	 *
	 * Non e' un campo di `FRTMatchHeaderView`: #1821 lo tiene fuori dalla vista, ed e' presentazione, mai decisione.
	 */
	static float ReadViewerPlaybackSpeed(const ARTTurnManager* TurnManager);

	/**
	 * Quali gesti di riproduzione fanno qualcosa ADESSO per chi guarda ([D-538]). Senza manager nessuno e' vivo.
	 *
	 * Ogni campo ha UNA sede e questa funzione la LEGGE, non la ricalcola:
	 *  - sessione non presidiata -> `ARTTurnManager::IsUnattendedSession()`, che il bootstrapper latcha dallo stesso
	 *    valore di `ARTGameMode::IsAutobattleInEffect()` che `ARTPlayerController::IsPlanningInputInert()` interroga;
	 *  - `V` -> `ARTPlayerController::PlayerCommandsAnyLiveUnit`, la regola di [D-350].
	 *
	 * @param Units  le unita' del mondo (`GatherUnitsInWorld`): servono a sapere se chi guarda ne comanda una viva.
	 */
	static FRTLiveGestures ReadLiveGestures(const ARTTurnManager* TurnManager, int32 PlayerTeamId,
		const TArray<ARTUnit*>& Units);


	/** La carta di una singola unita', vista da `PlayerTeamId`. Unita' nulla da' una carta vuota e non viva. */
	UFUNCTION(BlueprintPure, Category = "RefactorTactics|HUD")
	static FRTUnitCardView BuildUnitCard(const ARTUnit* Unit, int32 PlayerTeamId);

	/**
	 * Il roster laterale: **solo le unita' di `PlayerTeamId`**, nell'ordine in cui arrivano.
	 *
	 * La squadra avversaria non entra, e non per privacy — gli HP nemici sono gia' pubblici sopra le teste in
	 * `ARTHUD` — ma perche' il roster risponde a «chi comando io». Un elenco che mescola le due squadre
	 * costringe a leggere un colore per sapere di chi e' una riga, e la spec vuole la relazione di squadra
	 * distinguibile per **forma** prima che per tinta.
	 *
	 * Le unita' morte restano, con `bAlive = false`: sparire dall'elenco e' peggio che comparire barrato —
	 * il giocatore perde il conto di quanti ne aveva.
	 */
	UFUNCTION(BlueprintPure, Category = "RefactorTactics|HUD")
	static TArray<FRTUnitCardView> BuildTeamRoster(const TArray<ARTUnit*>& Units, int32 PlayerTeamId);

	/**
	 * Gli slot occupati dal piano corrente dell'unita' (CP 11.1). Unita' nulla da' tre slot liberi.
	 *
	 * ⚠️ **Riporta, non arbitra.** Se un piano occupasse due volte lo stesso slot — cosa che
	 * `URTCatalogLibrary::ValidateActionSlots` dichiara errore — questa vista mostra cio' che c'e', non
	 * decide chi vince. La HUD non e' il posto dove si applica una regola di legalita': mostrarne una
	 * versione «pulita» nasconderebbe proprio il piano che il validatore rifiutera'.
	 */
	UFUNCTION(BlueprintPure, Category = "RefactorTactics|HUD")
	static FRTUnitSlotsView BuildUnitSlots(const ARTUnit* Unit);

	/**
	 * Il piano di `Unit` nella forma che `URTHexCombatLibrary::MakeBlastPreview` riceve ([D-492], #3620).
	 * `UnitId` e i bersagli sono indici in `Units`, gli stessi di `MakeHexCombatUnits(Units)`.
	 *
	 * 🔑 **E' la sola traduzione unita' -> anteprima, e ne passano due letture.** L'anteprima dell'unita'
	 * selezionata nel controller e i segni sulle unita' dell'HUD (`ARTHUD::ComputePlannedHitMarks`). Prima stava
	 * nel controller, e i segni ricalcolavano l'area per conto proprio: saltavano ogni attacco mirato a una CELLA,
	 * e l'alleato in un'area su un varco vuoto era segnato dall'anteprima e non dall'overlay.
	 *
	 * L'origine non e' `Unit.Cell` in ogni caso: lo scatto pianificato sposta da dove si mira ([D-464], [D-471]).
	 */
	static FRTBlastPreviewPlan MakeBlastPreviewPlan(const ARTUnit& Unit, int32 UnitId, const TArray<ARTUnit*>& Units);

	/**
	 * La stessa traduzione per UNA voce principale del piano (E38 CP 38.14; HUD-AP.5b, #4159): l'azione e la mira sono
	 * quelle di `MainEntry`, lo scatto e' dell'unita'. `nullptr` = nessuna principale, solo lo scatto. `MakeBlastPreviewPlan`
	 * la chiama con la principale a fuoco; la timeline del piano con ognuna, senza aprire un fuoco su un'unita' `const`.
	 */
	static FRTBlastPreviewPlan MakeBlastPreviewPlanForEntry(const ARTUnit& Unit, int32 UnitId, const TArray<ARTUnit*>& Units,
		const struct FRTPlanEntry* MainEntry);

	/** Le unita' nella forma che il Blast riceve, con `UnitId` uguale all'indice in `Units`. Vedi `MakeBlastPreviewPlan`. */
	static TArray<FRTHexCombatUnit> MakeHexCombatUnits(const TArray<ARTUnit*>& Units);

	/**
	 * La lettura del movimento dell'unita' COMANDATA (`#3470`). Il profilo viene da `BuildUnitSlots`, cioe' da
	 * `URTMovementProfileLibrary::ProfileForPlan`: nessuna seconda strada verso la stessa risposta.
	 *
	 * ⛔ **Il chiamante passa solo l'unita' comandata** — la dock passa `GetSelectedUnit()`, mai il soggetto
	 * ispezionato — e con `nullptr` torna il default non autorizzato.
	 */
	static FRTMovementReadoutView BuildMovementReadout(const ARTUnit* Unit);

	/**
	 * Gli Action Point dell'unita' COMANDATA (#4150, §19-bis.1). `Committed` e' `ActionPointsSpent(MakePlanFor(Unit))`:
	 * nessuna seconda somma. ⛔ Come `BuildMovementReadout`, il chiamante passa solo l'unita' comandata, e con `nullptr`
	 * torna il default non autorizzato.
	 *
	 * `SpentAfterGesture` e' la spesa del piano dopo il gesto in corso, come la dice l'unita' (`ActionPointsAfterMoving`,
	 * `ActionPointsAfterArming`), e `INDEX_NONE` senza un gesto: `Preview` ne e' la differenza da `Committed` (#4155).
	 */
	static FRTActionPointView BuildActionPoints(const ARTUnit* Unit, int32 SpentAfterGesture = INDEX_NONE);

	/**
	 * I pip, da sinistra: uno per AP del budget, impegnati prima e liberi poi, e dopo il budget uno per ogni AP speso oltre.
	 * Vuoto per una vista non autorizzata. La regola sta qui e non nel widget, che dipinge soltanto.
	 *
	 * ➕ Con un gesto in corso (#4155) i pip dicono lo stato DOPO il gesto: i suoi AP sono `Preview` fra gli impegnati e i liberi,
	 * e `Over` oltre il budget; un `Preview` negativo libera gli ultimi impegnati, che appaiono liberi [LETTURA].
	 */
	static TArray<ERTActionPointPip> ActionPointPips(const FRTActionPointView& View);

	/**
	 * Nome e moltiplicatore di un profilo: `Move ×1`, `Sprint ×2`, `Sneak ×0,5`, `Withdraw ×0,25`, e `Still`
	 * senza moltiplicatore. Vuoto per un id che il catalogo non conosce.
	 *
	 * 🔑 **Il moltiplicatore si LEGGE dal catalogo** (`MoveBudgetPercent`, [D-412]) e non si scrive qui: un
	 * profilo ritarato cambia l'etichetta da se'. ⚠️ **I nomi sono quelli canonici di [D-425]**, come nel
	 * mockup della barra: e' una scelta di presentazione, e questa e' la sua sede unica.
	 */
	static FText MovementReadoutLabel(FName ProfileId);

	/**
	 * La ricarica di **ogni** azione del kit, nell'ordine del kit (CP 11.1). Unita' nulla da' un elenco vuoto.
	 *
	 * I numeri si LEGGONO dal simulatore (`ARTUnit::GetAbilityCooldown`, `CanUseAbility`): il widget non ne
	 * tiene una copia, ed e' la voce di DoD che esiste per impedire la seconda verita' che si scollega al
	 * primo turno in cui qualcuno dimentica di aggiornarla.
	 */
	UFUNCTION(BlueprintPure, Category = "RefactorTactics|HUD")
	static TArray<FRTAbilityCooldownView> BuildAbilityCooldowns(const ARTUnit* Unit);

	/**
	 * Gli avvisi del piano di `Unit` ([D-480], #3622), in ordine: i `Critical`, poi i `Warning`. `Units` sono le
	 * unita' in campo, da cui l'anteprima del Blast ricava le alleate colpite.
	 *
	 * Tre produttori, e ognuno RIPORTA una fonte che esiste:
	 * - **Critical**: `URTPlanValidationLibrary::ValidatePlan`. Il perche' nomina entrambe le azioni di un conflitto
	 *   di slot, come il log di lock-in: l'azione che il validatore incontra per seconda non e' sempre quella da
	 *   correggere;
	 * - **Warning, degradato**: `FRTAbilityCooldownView::bPlanDegraded` di `BuildAbilityCooldowns`, la stessa
	 *   domanda che accende lo stato `Warning` dello slot ([D-459]);
	 * - **Warning, fuoco amico**: `MakeBlastPreview` sul piano di `Unit` ([D-492]). Sta nell'elenco
	 *   dell'ATTACCANTE, perche' e' il suo piano a causarlo ([D-494]).
	 *
	 * ⛔ **Non filtra il comando**: lo fanno i chiamanti, come per `BuildUnitSlots`. Chiamarla per un'unita' non
	 * comandata consegnerebbe il suo piano.
	 */
	static TArray<FRTPlanWarningView> BuildPlanWarnings(const ARTUnit* Unit, const TArray<ARTUnit*>& Units);

	/**
	 * Il nome con cui un avviso di piano chiama l'azione `ActionId`, in cascata, e mai l'id grezzo finche'
	 * c'e' un nome (review di `#3622`):
	 *   1. il nome del kit di `Unit`, che e' quello che lo slot mostra;
	 *   2. «Movimento», per la voce che `MakePlanFor` aggiunge dal core e che non sta nel kit: l'etichetta
	 *      dello slot che il tooltip gia' usa. E' il caso canonico del conflitto scatto + movimento;
	 *   3. l'ultimo segmento dell'id (`Action.Move` -> `Move`), la stessa cascata di `ARTUnit::DisplayLabel`.
	 *
	 * 🔑 **Il terzo passo e' una RETE, non un percorso** (`#3629`). Nel catalogo spedito non si raggiunge: ogni
	 * voce di un piano viene da un'azione del kit, che ha un nome, oppure e' il movimento. Lo tiene fermo
	 * `RefactorTactics.HudViewModel.EveryActionOfTheMatchKitHasAName`, che esegue questa funzione sul kit
	 * assemblato di ogni eroe col loadout di partita.
	 *
	 * ⚠️ **Non e' l'unico punto in cui un id puo' arrivare a schermo.** La riga del bersaglio degradato in
	 * `BuildPlanWarnings`, il titolo del tooltip e i chip di piano hanno ciascuno il proprio ripiego sull'id.
	 * Dipendono tutti dalla stessa proprieta' — ogni azione del kit ha un nome — e quel test la tiene dal lato
	 * del kit, non sito per sito.
	 *
	 * ⛔ Una tabella di nomi per le azioni del core non esiste (`GenericActionDisplayName` ne copre cinque), e
	 * non si scrive finche' non nasce un lettore che non ha un kit in mano — una riga che nomini l'azione di
	 * un avversario, per esempio (decisione d'autore del 2026-10-13, `#3740`).
	 *
	 * Statica e pubblica perche' la si possa provare: come lambda locale di `BuildPlanWarnings` un test poteva
	 * solo ricopiarne i passi, e una copia non cade quando l'originale cambia.
	 */
	static FText PlanActionDisplayName(const ARTUnit* Unit, const TArray<FRTPlannedAction>& Plan,
		const FName& ActionId);

	/** Aggiunge a `InOut` gli avvisi di `Warnings`, uno per livello ([D-494]). */
	static void AddPlanWarningCounts(const TArray<FRTPlanWarningView>& Warnings, FRTPlanWarningCounts& InOut);

	/**
	 * Il segno di fase di un'azione (`#3465`). La precedenza vive qui e in nessun altro posto:
	 *
	 * 1. `Slot == Reaction` -> `Reaction`: una reazione non e' una fase;
	 * 2. `Slot == None` -> `None`: un'azione che non occupa slot non si gioca in nessuna fase;
	 * 3. altrimenti la macro-fase di `URTCatalogLibrary::MapResolutionPhase`, con `Planning` e `MatchEnded`
	 *    -> `None`, perche' nessuna delle due ospita un'azione del giocatore.
	 *
	 * 🔑 **Legge il `Def`, mai una posizione** ([D-397] punto 2): lo stesso `ActionId` porta lo stesso segno in
	 * qualunque posizione di kit stia. `HudViewModel.ActionSlotPhaseIsReadNotDeduced` lo prova spostando le
	 * azioni e cambiando il dato.
	 */
	static ERTActionPhaseMark PhaseMarkFor(const FRTActionDef& Def);

	/**
	 * Il segno di fase di uno slot pianificato di `Unit` (#3636): quello dell'azione che lo occupa (`PhaseMarkFor`
	 * sul suo `Def`), `Move` per un percorso senza azione, `None` per uno slot libero o un'azione fuori dal kit.
	 *
	 * ⚠️ **Si chiede per un'unita' COMANDATA**, la stessa da cui vengono gli slot: chi ha uno slot autorizzato ha
	 * gia' il piano, e il segno non gli dice niente di piu'.
	 */
	static ERTActionPhaseMark SlotPhaseMark(const ARTUnit* Unit, const FRTPlannedSlotView& Slot);

	/**
	 * A quale chip del pannello appartiene un avviso (#3636): ogni avviso a uno solo.
	 *  - **principale** se nomina l'azione della principale;
	 *  - **reazione** se nomina quella della reazione;
	 *  - altrimenti **movimento**, se occupato: e' l'unica altra voce del piano, comprese quelle che `MakePlanFor`
	 *    aggiunge dal core e che lo slot non nomina (`Action.Move` per un percorso, il caso canonico del conflitto
	 *    scatto + movimento).
	 * `None` per una vista non autorizzata, o un avviso che non nomina un'azione.
	 */
	static ERTPlanChip ChipForWarning(const FRTUnitSlotsView& Slots, const FRTPlanWarningView& Warning);

	/**
	 * L'etichetta di un segno: `PREP` … `CLEANUP`, `REAZ.`, e `—` per `None`.
	 *
	 * ⚠️ **Non conosce la posizione di kit vuota**, che non ha un'azione e quindi non ha un segno da
	 * etichettare: quella riga la lascia vuota `BuildAbilityCooldowns`, che e' l'unico a saperlo.
	 */
	static FText PhaseMarkLabel(ERTActionPhaseMark Mark);

	/**
	 * Il gruppo di lettura di un'azione (`#3468`, [D-455]). La precedenza vive qui e in nessun altro posto:
	 *
	 * 1. `Common` se l'`ActionId` e' fra `URTCatalogLibrary::GetGenericActionIds()`;
	 * 2. `Base` se l'azione E' l'attacco base o ne e' un profilo — `ActionId` o `BaseActionId` uguale a
	 *    `Action.BasicAttack`. ⚠️ Servono entrambi: per [D-033] la generica stessa porta `BaseActionId`
	 *    vuoto, e con il solo profilo un attacco base nudo cadrebbe nel Kit;
	 * 3. altrimenti `Kit`.
	 *
	 * 🔑 **Legge il `Def`, mai una posizione** ([D-397] punto 2), come `PhaseMarkFor`: lo stesso `ActionId`
	 * porta lo stesso gruppo in qualunque posizione di kit stia. ⛔ In particolare **non** `AbilityIndex == 0`
	 * per la Base, che era la proposta del pacchetto del mockup: e' la deduzione dalla posizione che D-455
	 * scarta. `HudViewModel.ActionSlotGroupIsReadNotDeduced` lo prova spostando le azioni e cambiando il dato.
	 *
	 * ⚠️ **Non conosce la posizione vuota**, che non ha un `Def`: quella riga resta `None` in
	 * `BuildAbilityCooldowns`, che e' l'unico a saperlo.
	 */
	static ERTActionGroup GroupFor(const FRTActionDef& Def);

	/**
	 * Le stesse voci in ORDINE DI LETTURA della barra (`#3478`, [D-455] punto 2): Comuni, poi Base, poi Kit.
	 *
	 * 🔑 **Partizione STABILE**: dentro ogni gruppo resta l'ordine di kit. E **ogni voce resta intatta** —
	 * `AbilityIndex`, `HotkeyLabel`, tutto — perche' la posizione a schermo non e' mai un indice ([D-397]
	 * punti 2 e 4): chi arma legge l'indice dallo slot, non dalla sua posizione nella barra. L'unico campo
	 * che scrive e' `bGroupBreakBefore` (`#3489`), che ha senso solo in questa lista.
	 *
	 * ⛔ **Non riordina `GetActions()`**, che resta identita': restituisce una COPIA ordinata. Esiste perche'
	 * i gruppi non sono contigui nella lista — l'equipaggiamento e' accodato dopo le generiche, e in partita
	 * Riktor e Muiren leggono `B KKKKK CCCCC KK` — e un Blueprint che li riordinasse da se' ricomporrebbe una
	 * regola, cio' che `PhaseMark` (#3465) e' nato per evitare.
	 *
	 * ⚠️ **Una posizione vuota (`Group == None`) si legge come Kit**, al suo posto relativo: e' una posizione
	 * del kit dell'eroe senza azione, e il buco resta visibile dove il tasto lo preme (#2987).
	 */
	static TArray<FRTAbilityCooldownView> OrderForReading(const TArray<FRTAbilityCooldownView>& Actions);

	/**
	 * L'indice che porta uno slot della STRUTTURA della barra ([D-460], #3494): non e' una posizione di kit.
	 *
	 * ⚠️ **Non e' `INDEX_NONE`, e di proposito**: il grafo della dock accende lo slot il cui `AbilityIndex` e'
	 * uguale a `GetArmedActionIndex()`, che senza un'unita' vale proprio `INDEX_NONE`. Con quel valore la
	 * struttura risulterebbe tutta armata. Uno slot con un indice negativo non arma niente
	 * (`URTActionSlotWidget::Activate`).
	 */
	static constexpr int32 IdleSlotIndex = -2;

	/**
	 * La barra SENZA un'unita' comandata ([D-460], #3494): la propria struttura invece del vuoto.
	 *
	 *  - le **Comuni** come azioni vere ma spente (`bUsableNow` falso -> `Unavailable`): sono le stesse per
	 *    ogni eroe, quindi mostrarle non dice niente di un'unita' in particolare;
	 *  - la **Base** come uno slot vuoto;
	 *  - il **Kit** come slot vuoti, tanti quanti il kit piu' lungo fra `OwnUnits`.
	 *
	 * ⛔ **`OwnUnits` sono le unita' della PROPRIA squadra**, e solo quelle: il filtro lo fa il chiamante, e
	 * un'unita' avversaria nell'elenco renderebbe il numero dei vuoti un'informazione sul suo kit.
	 * 🔑 **Ogni campo che dipende da un piano resta al default**: delle Comuni si copiano solo identita' e
	 * presentazione, e nessuno slot porta un indice di kit. Senza unita' nella squadra, la barra resta vuota.
	 */
	static TArray<FRTAbilityCooldownView> BuildIdleBar(const TArray<const ARTUnit*>& OwnUnits);

	/**
	 * La barra di un'unita' che si OSSERVA e non si comanda (#3748): una riga per posizione di kit, nell'ordine del
	 * kit, come `BuildAbilityCooldowns` — e con la stessa regola sulla posizione vuota (`#2987`): una riga con
	 * l'indice e senza `ActionId`, che si legge `Empty`, non un salto. `Subject` nullo da' un elenco vuoto.
	 *
	 * 🔑 **Solo catalogo.** Ogni riga parte da `BuildCatalogActionRow` e porta quello che `URTActionData` dice:
	 * identita', icone, fase, gruppo, portata, forma, area, danno, ricarica di catalogo, costo in AP e frase. Il kit e
	 * l'equipaggiamento di un'unita' osservata sono pubblici (decisione d'autore del 2026-10-20).
	 *
	 * ⛔ **Nient'altro, ed e' un elenco POSITIVO**, come quello di `BuildIdleBar`: cio' che non e' scritto qui resta
	 * al default, quindi non c'e' un campo da dimenticare di spegnere. **La variante attiva non c'e'**: `VariantName` e
	 * `VariantTradeoff` restano vuoti su ogni riga, perche' la variante attiva e' stato di partita (`ARTUnit::ActiveVariantId`, una scelta per
	 * unita'), non catalogo, e la decisione del 2026-10-20 nomina kit ed equipaggiamento, non la variante ([D-562]). Nessun piano (`bPlanned`,
	 * `bPlanInvalid`, `bPlanDegraded`), nessuna ricarica vera (`TurnsRemaining`, `ChargeFraction`) e nessun totale di ricarica (`TotalTurns` a 0, come
	 * `BuildIdleBar`: l'anello di carica non ha un denominatore da disegnare; la ricarica di CATALOGO resta in `CooldownTurns`, ed e' quella che
	 * legge il tooltip), nessun bersaglio rifiutato (`bTargetRefused` lo scrive il dock, e per questa barra non lo scrive),
	 * nessun tasto (`HotkeyLabel` vuoto: i tasti sono di chi comanda), e niente dell'azione armata —
	 * `SelectedAbilityIndex` non si legge, e `ResolveSlotState` ne riceve l'esito da fuori (`bArmed`), che per questa
	 * barra deve restare falso. Sono le cose private di un nemico osservato.
	 *
	 * ⚠️ **`bUsableNow = true` vuol dire «niente stato», NON «pronta».** E' il valore che porta `ResolveSlotState`
	 * a `Available` invece che a `Unavailable`: lo slot non dice se l'azione si potrebbe usare adesso, perche' chi
	 * guarda non lo sa e non deve saperlo. Non va letto come permesso: la barra e' in sola lettura.
	 */
	static TArray<FRTAbilityCooldownView> BuildPublicBar(const ARTUnit* Subject);

	/**
	 * Lo STATO di uno slot, in un valore solo (`#2988`).
	 *
	 * 🔑 **La precedenza vive qui e in nessun altro posto.** Senza questa funzione ogni `WBP_` che voglia
	 * distinguere `Planned` da `Selected` ricompone lo stato da quattro campi nel proprio grafo, e due
	 * Blueprint possono ricomporlo in modo diverso — che e' la definizione di una seconda verita'.
	 *
	 * ⚠️ **`bArmed` arriva da FUORI, e non e' una dimenticanza**: l'armamento e' dell'UNITA'
	 * (`SelectedAbilityIndex`), non della singola voce di kit, e il dock lo legge gia' una volta sola con
	 * `GetArmedActionIndex()`. Passarlo qui evita che questa funzione debba risalire all'unita' — cioe' la
	 * stessa porta che la vista esiste per chiudere.
	 *
	 * ⛔ **Non risponde `Hover`, `Pressed` o `Disabled by phase`**, e le ragioni stanno sulla dichiarazione
	 * di `ERTActionSlotState`: i primi due sono del widget, il terzo ha un produttore che questa firma non
	 * raggiunge.
	 */
	UFUNCTION(BlueprintPure, Category = "RefactorTactics|HUD")
	static ERTActionSlotState ResolveSlotState(const FRTAbilityCooldownView& Action, bool bArmed);

	/**
	 * Il TOOLTIP di uno slot (`#3499`), composto dalla riga che lo slot gia' riceve.
	 *
	 * - **Le righe** (decisione d'autore del 2026-10-05): fase, slot, portata, forma, ricarica, danno. Una riga
	 *   senza valore non si scrive (#3419, 2026-10-06): niente «Danno 0», niente portata per un'azione su di se',
	 *   niente ricarica a zero, niente forma per un colpo puntuale.
	 * - **Il compromesso** della variante attiva, se c'e' (#3419). ⛔ **Niente costo in Energia**: e' uscita dal
	 *   gameplay con [D-324].
	 * - **Il motivo**, uno solo e in quest'ordine: piano illegale (il motivo del validatore), bersaglio degradato
	 *   (il rifiuto, con la portata applicata), ricarica (i turni che restano).
	 *
	 * ⚠️ **Il rifiuto sotto il puntatore non e' un motivo del tooltip.** Mentre il cursore sta sulla barra non
	 * punta nessuna cella del campo, e `bTargetRefused` direbbe di una cella che il giocatore non sta guardando.
	 * ⛔ **Privacy**: il motivo del bersaglio degradato e' gia' filtrato da `RefusalForKnownTarget`. Un ignoto da'
	 * `Nothing`, e qui non arriva niente da dire ([D-225]).
	 */
	UFUNCTION(BlueprintPure, Category = "RefactorTactics|HUD")
	static FRTActionTooltipView BuildActionTooltip(const FRTAbilityCooldownView& Action, bool bArmed);

	/**
	 * LA RIGA DI CATALOGO di un'azione (#3748): tutto cio' che `URTActionData` dice e niente di cio' che la partita
	 * aggiunge. Non prende un'unita': chi la compone per un'avversaria non ha modo di leggerne ricariche, piano o stato.
	 * `BuildAbilityCooldowns` parte da questa riga e le somma la partita (tasto, piano, ricarica vera, usabilita').
	 *
	 * @param ActiveVariantId  la variante di cui dire il compromesso; `NAME_None` per non dirne nessuna. ⛔ La variante attiva di
	 *                         un'unita' e' stato di partita (`ARTUnit::ActiveVariantId`): per un'unita' osservata si passa `NAME_None`
	 *                         (`BuildPublicBar`, la scheda), e la variante attiva si passa solo per l'unita' di chi guarda (`BuildAbilityCooldowns`).
	 */
	static FRTAbilityCooldownView BuildCatalogActionRow(const URTActionData* Action, int32 Index, FName ActiveVariantId);

	/**
	 * Il tooltip dal solo catalogo: titolo, frase, righe e variante. `State` e `Reason` restano ai default perche'
	 * dipendono dalla partita. `BuildActionTooltip` parte da questo e vi somma lo stato e il motivo.
	 */
	static FRTActionTooltipView BuildCatalogTooltip(const FRTAbilityCooldownView& CatalogRow);

	/**
	 * Il tooltip in TESTO SEMPLICE: titolo, frase, una riga per numero, motivo. Lo usa lo slot che non ha ancora
	 * un widget di tooltip (`URTActionSlotWidget::TooltipClass` vuota), cosi' il tooltip esiste prima della seduta
	 * che lo disegna.
	 */
	UFUNCTION(BlueprintPure, Category = "RefactorTactics|HUD")
	static FText ComposeTooltipText(const FRTActionTooltipView& Tooltip);

	/**
	 * Due tooltip dicono la stessa cosa: stesso stato, stesso titolo, stessa frase, stesse righe, stesso motivo.
	 * Lo slot consegna il tooltip a Slate solo quando questa risponde falso (`#3499`).
	 */
	static bool SameTooltip(const FRTActionTooltipView& A, const FRTActionTooltipView& B);

	/**
	 * Quali stati mostrare sopra un'unita', **in che ordine** e con quale durata residua (`#2274`, `D-320`).
	 *
	 * 🔴 **Esiste perche' il giudizio non nasca dentro il widget.** Un `UserWidget` in Blueprint ha copertura
	 * headless **zero**; senza questa funzione dovrebbe interrogare `HasStatus` dieci volte per unita' a ogni
	 * fotogramma e inventarsi ordine e durata — cioe' la presentazione che ricostruisce un fatto che il
	 * simulatore ha gia' stabilito. E' la stessa disciplina di `ShouldDrawUnitOverlay`.
	 *
	 * ## L'ordine, e perche' non ne inventa uno nuovo
	 *
	 * 1. **prima i controlli, per gravita'** — chiedendola a `URTReactionLibrary::ControlSeverityRank`, che
	 *    ne e' l'owner (`0` = il piu' grave);
	 * 2. **poi gli altri**, nell'ordine gia' deterministico di `ARTUnit::GetActiveStatusTags`.
	 *
	 * 🔴 **Chiude una duplicazione che esisteva**: `ARTHUD::DrawHUD` mostrava `ROOT` e poi `SLOW` in un
	 * `if`/`else if` — lo **stesso** ordine di `ControlStatusesBySeverity`, ricopiato a mano. Se quella lista
	 * cambiasse, o nascesse un terzo controllo, l'HUD sarebbe rimasto fermo e nessun test lo avrebbe detto:
	 * `Reaction.ControlStatusesAreThree` sorveglia la lista, non chi la copia.
	 *
	 * ⛔ **Non inventa una gravita' per gli stati che controlli non sono.** `ControlStatusesBySeverity` copre
	 * i soli che dichiara — `Stunned`, `Root`, `Slow` — e dichiara anche il proprio limite (*«e' una lista nel
	 * codice, non un dato del catalogo»*); una scala completa e'
	 * `E36`, **v0.2**. Inventarla qui creerebbe una seconda tassonomia che quell'epic dovrebbe riconciliare.
	 *
	 * ⚠️ **Non tronca.** Quante icone stiano sopra un cilindro e' una domanda di layout, e la risposta
	 * appartiene a chi disegna: la lista esce **ordinata** proprio perche' troncarla in coda sia una
	 * decisione del consumatore, cambiabile senza toccare il giudizio.
	 *
	 * ⚠️ **Non c'e' nessun filtro su `Status.Electrified`, e non deve essercene**: la funzione mostra cio' che
	 * l'unita' porta, e l'unita' non lo porta. L'inerzia (`#1324`) e' garantita **a monte** — nessun produttore
	 * lo applica con una durata, la scarica emette `AppliedInstantly` e non tocca `StatusTurns` — ed e'
	 * coperta da `RTElectricPropagationTests`, non da qui. 🔎 La prima stesura di questa riga prometteva un
	 * filtro, e il test scritto per pinnarlo e' diventato **rosso**: `ApplyStatus` con una durata positiva
	 * applica qualunque tag, quindi «Electrified non compare» e' una proprieta' del produttore, non di questa
	 * funzione.
	 *
	 * @return vuoto se `Unit` e' nullo o non ha stati attivi.
	 */
	static TArray<FRTStatusBadgeView> BuildStatusBadges(const ARTUnit* Unit);

	/**
	 * Tutto cio' che la sovrapposizione sopra un'unita' mostra, in **una** vista (`#2288`, `D-320`).
	 *
	 * 🔑 **Non calcola niente di nuovo: unisce due produttori che esistono gia'** — `BuildUnitCard` per vita,
	 * e scudo, `BuildStatusBadges` per gli stati — e aggiunge le sole due cose che nessuno dei due
	 * possiede: il **nome** da mostrare e il **colore di squadra**, che dipendono da chi guarda.
	 *
	 * ⚠️ **`PlayerTeamId` non e' un parametro decorativo**: decide `bIsAlly`, quindi il colore. La stessa
	 * unita' vista da due osservatori e' due viste diverse — ed e' la ragione per cui il driver di questa
	 * vista sta sull'HUD, che un osservatore ce l'ha, e non su un attore condiviso.
	 *
	 * ⛔ **Non decide se mostrarla.** Quello lo dice `ARTUnit::IsKnownToObserver()`, scritto dal velo
	 * (`#2246`): un secondo giudizio qui sarebbe la divergenza che quella issue ha appena tolto.
	 */
	static FRTUnitOverlayView BuildUnitOverlay(const ARTUnit* Unit, int32 PlayerTeamId,
		const TSet<FRTCellId>& PlannedHitCells, const TSet<FRTCellId>& PlannedAllyHitCells);


	/**
	 * Il token di danno per un colpo appena rivelato dal playback (`#2455`).
	 *
	 * 🔴 **E' qui l'owner del giudizio, e non nel widget.** `URTUnitOverlayWidget` e' un `UUserWidget`:
	 * copertura headless **zero**, come [D-320] punto (5) dichiara. Ogni `if` scritto la' dentro e' un `if`
	 * che nessun test vede. Questa funzione e' statica e pura per la stessa ragione per cui lo sono
	 * `ComposeHealthLabel` e `ComposeStatusDurationLabel`: un test la chiama senza costruire un widget.
	 *
	 * 🔑 **Riceve due interi e non l'evento intero, ed e' deliberato.** `ARTTurnManager.cpp` non include
	 * **nessun** header di `UI/` — misurato: zero occorrenze su 48 include — e questa firma tiene quel
	 * confine dov'e'. Il chiamante e' `ARTUnit::ShowDamageToken`, che gia' vive dalla parte della
	 * presentazione. Il simulatore passa un numero, come gia' fa con `OnAttackResolved`.
	 *
	 * 🔴 **Il caso `Amount <= 0` e' una DECISIONE, non il ramo `else` di un `if`.** Un colpo che toglie zero
	 * non e' un colpo che non e' successo: `URTHexCombatLibrary::CollectHexAttacks` lo dichiara per esteso —
	 * *«Il danno si ferma a 0: il colpo resta avvenuto (trigger e marchi contano lo stesso)»* — e lo aggiunge
	 * comunque a `Plan.Hits`. Mostrarlo come «niente» sarebbe la stessa perdita di informazione che
	 * `PIE-VIS-DEFLECT` descrive: *«resta la sola barra che scende poco»*, cioe' un attacco debole al posto
	 * di una difesa riuscita. Si sceglie quindi l'uscita **(a)** di `#2455`: una cue neutra, distinta dalla
	 * cifra.
	 *
	 * ⛔ **E la CAUSA dello zero non si indovina.** Ne esistono almeno due, e l'evento non porta quale sia:
	 *  - la copertura ha assorbito tutto — `FMath::Max(0, Intent.Power - Reduction)` con
	 *    `URTCombatLibrary::LowCoverDamageReduction` a 10;
	 *  - l'azione non dichiara nessun effetto `Damage`, e il catalogo la lascia a `Power = 0`
	 *    (`URTCatalogLibrary::MakeGenericActions`, `MakeEquipmentAction`, `URTHeroCatalogLibrary`).
	 *
	 * Scrivere «parato» o «coperto» attribuirebbe una causa che il dato non contiene: e' la seconda verita'
	 * nella presentazione che [D-278] vieta. L'etichetta dice **quanto**, e tace sul **perche'**.
	 *
	 * @param Amount               il valore dell'evento, cosi' com'e'. Vedi `FRTDamageTokenView`.
	 * @param TargetStableUnitId   chi subisce. `0` = nessuno ([D-063]), e il token non nomina nessuno.
	 */
	static FRTDamageTokenView BuildDamageToken(int32 Amount, int32 TargetStableUnitId);

	/**
	 * Il token di una CURA ([D-505], `#3600`): `+N` sul curato, e la barra che pulsa se la vita e' salita.
	 *
	 * 🔑 **Lo stesso token del colpo, non un secondo canale**: stessa struttura, stesso widget, stesso velo. Cambia
	 * il segno, e `bIsHeal` dice a chi disegna che e' una cura. A salute piena `Amount` e' zero e l'etichetta lo
	 * dichiara («0 curati»), senza pulsazione: la barra non ha nulla da raccontare.
	 *
	 * @param Amount               i punti vita restituiti davvero (`FRTResolvedEvent::Amount` di un `Healed`).
	 * @param TargetStableUnitId   chi e' curato. `0` = nessuno ([D-063]).
	 */
	static FRTDamageTokenView BuildHealToken(int32 Amount, int32 TargetStableUnitId);

	/**
	 * Se un'azione GRIDA (#4059, [D-604]): sempre, tranne il movimento e l'interazione — `Action.Move`, `Action.Sprint`,
	 * `Action.Withdraw` e `Action.Interact`. Grida l'attacco base, ogni azione generica, l'equipaggiamento, le azioni di
	 * sola mobilita' (`Action.Dodge`, `Action.Leap`, `Action.Reposition`), le reazioni che scattano e le skill del kit.
	 *
	 * 🔑 **Il criterio e' l'`ActionId`, non la base**: una skill del kit costruita su `Action.Sprint` e' una skill, e grida
	 * ([D-604] (1), l'opzione scelta: «Una skill del kit che sposta (uno scatto, una carica) grida»).
	 * ⚠️ `Action.Wait` qui risponderebbe vero, ma non arriva mai al fumetto: non e' un'attivazione del playback
	 * (`EmitAttackIntentActivation` salta la fase di movimento).
	 * ⌫ *Fino a #4059 gridava solo una skill di firma del kit (A7 e R1b della spec del fumetto): `BaseActionId` vuoto, e
	 * ne' generica del catalogo core ne' equipaggiamento, con un secondo argomento che il chiamante calcolava.*
	 */
	static bool ActionShouts(const FName& ActionId);

	/**
	 * Il fumetto di una skill attivata: chi grida, che parola compare e da quando (`#4025`).
	 *
	 * 🔑 **Il testo viene dal kit.** `KitDisplayName` e' il nome che il kit da' alla skill, e compare cosi' com'e'.
	 * Se manca (vuoto o di soli spazi, R3) il fumetto ripiega sull'ultimo segmento dell'id
	 * (`Hero.Muiren.CircularTide` diventa `CircularTide`) e alza `bFromFallback`: una bolla vuota sopra la testa
	 * di chi ha lanciato sarebbe peggio di un nome tecnico.
	 *
	 * ⚠️ **Non cerca un secondo nome da `BaseActionId`**: il nome e' quello che il kit da' all'AZIONE, come nella riga del
	 * Registro (R2 della spec di #4059). ⏱️ *Fino a #4059 la ragione era che una skill che grida non ha base; con [D-604]
	 * grida anche una variante dell'attacco base, e la regola resta per R2.*
	 *
	 * ⛔ **Non decide SE gridare** (`ActionShouts`) **ne' SE mostrarlo** a chi guarda: il velo spegne l'overlay,
	 * e un secondo giudizio qui sarebbe la divergenza che `#2246` ha appena tolto.
	 *
	 * @param KitDisplayName     il nome della skill nel kit; vuoto = ripiego.
	 * @param ActionId           l'azione che grida.
	 * @param SourceStableUnitId chi la lancia. `0` = nessuno ([D-063]).
	 * @param StartAt            `ARTTurnManager::SkillCalloutClock` alla comparsa.
	 */
	static FRTSkillCalloutView BuildSkillCallout(const FText& KitDisplayName, const FName& ActionId,
		int32 SourceStableUnitId, float StartAt);

	/**
	 * L'opacita' del fumetto a `Elapsed` secondi dalla comparsa: piena, poi una coda lineare, poi finita.
	 *
	 * 🔑 **Pura sul tempo che riceve**: `Elapsed` e' `SkillCalloutClock - StartAt`, mai un `DeltaTime` locale
	 * (R4). La coda sono gli ultimi `FadeSeconds` di `Seconds`; prima e' 1, da `Seconds` in poi e' 0.
	 *
	 * ⚠️ **Due valori speciali, entrambi voluti.** `Seconds <= 0` e' 0: la durata zero e' il modo del designer
	 * di spegnere il fumetto, non un fumetto «sempre pieno». `Elapsed < 0` e' 1: un fumetto registrato un attimo
	 * prima che il tempo del playback lo raggiunga non deve nascere spento.
	 */
	static float SkillCalloutAlpha(float Elapsed, float Seconds, float FadeSeconds = 0.4f);

	/**
	 * La scala del fumetto a `Elapsed` secondi dalla comparsa: nasce ingrandito a 1,15 e si assesta a 1 in
	 * `PopSeconds`, poi resta a 1 (`#4025`). Un `PopSeconds <= 0` e' nessun pop: scala 1 sempre.
	 */
	static float SkillCalloutScale(float Elapsed, float PopSeconds = 0.1f);

	/**
	 * I piani **autorevoli** di tutte le unita' vive, non filtrati per nessun osservatore.
	 *
	 * 🔴 **Il valore di ritorno non si mostra a nessuno cosi' com'e'**: passa da
	 * `URTIntentPrivacyLibrary::FilterForTeam`, che e' il punto in cui l'invariante #6 diventa vera. Il
	 * nome dice `Authoritative` per questo — in rete (M10) e' lo stato lato server.
	 *
	 * ⚠️ **Estratta da `ARTHUD::DrawHUD` il 2026-08-24 (CP 11.4, `#80`), e la ragione vale piu' del
	 * refactoring**: `rt.Debug.DrawIntent` deve mostrare *gli stessi* intenti che la HUD disegna. Con due
	 * costruzioni separate, il giorno in cui un campo si aggiunge a `FRTPlannedIntent` — com'e' successo a
	 * `bDeclaresRotation` con #291 — una delle due lo dimentica, e lo strumento di debug mente proprio
	 * sulla cosa che si sta debuggando. Una sola sede, due chiamanti.
	 */
	static TArray<FRTPlannedIntent> BuildAuthoritativeIntents(const TArray<AActor*>& Actors);

	/**
	 * La domanda di targeting da mostrare accanto al dock (`#2826` scope 5, DoD *«il prompt contestuale
	 * nomina la forma di bersaglio che l'azione dichiara»*).
	 *
	 * 🔴 **Prende DUE ingressi e non uno, ed e' il reperto che ha deciso la firma.** Lo scope della issue
	 * dice *«alimentato da `GetPointerTargetKind()`, che gia' esiste»* — ma quella funzione da sola non
	 * basta a scrivere i cinque prompt che la stessa DoD elenca: `None` copre *«azione su di se',
	 * confermata»*, *«nessuna azione armata»* e *«nessuna unita' selezionata»*, e `Facing` non e' affatto un
	 * `TargetKind`. Entrambi gli ingressi sono gia' `BlueprintPure` sul controller
	 * (`GetPointerContext` · `GetPointerTargetKind`): non nasce nessuno stato nuovo, si legge quello che
	 * c'e'.
	 *
	 * ⛔ **Non decide niente di gioco.** Non consulta il catalogo, non guarda cooldown, non stabilisce se
	 * un'azione sia usabile: traduce in una frase due valori che il core ha gia' prodotto. E' la stessa
	 * disciplina di `ComposePlayerEventText`, che nomina un evento senza ricalcolarlo.
	 *
	 * ⚠️ **La precedenza e' quella del contratto puntatore, non una nuova**: `NotApplicable` viene prima di
	 * tutto perche' `GetPointerContext()` mette gia' `Modal` e `ResolutionPlayback` davanti a ogni altro
	 * ramo. Se qui si guardasse il `Kind` per primo, un'azione armata mostrerebbe *«scegli un'unita'»* a
	 * partita in pausa.
	 */
	UFUNCTION(BlueprintPure, Category = "RefactorTactics|HUD")
	static FRTTargetPromptView BuildTargetPrompt(ERTPointerContext Context, ERTPointerTargetKind Kind);
};
