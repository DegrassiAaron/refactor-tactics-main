#include "UI/HUD/RTScreenHudWidgets.h"

#include "RefactorTactics.h"
#include "Player/RTPlayerController.h"
#include "Player/Input/RTInputKeys.h"
#include "Player/RTPlayerState.h"
#include "Turn/RTTurnManagerAccess.h" // FindTurnManagerInWorld: la ricerca senza l'header dell'orchestratore
// 🔴 **`Turn/RTTurnManager.h` NON serve piu', e la storia va tenuta perche' il difetto era vero.**
// #2257 l'ha rimesso il 2026-09-04 con questa diagnosi, esatta: `TurnManager` e' un
// `TWeakObjectPtr<ARTTurnManager>`, assegnarci un puntatore nudo vuole la definizione — il compilatore deve
// sapere che deriva da `UObject` — e il file **compilava solo grazie alla UNITY BUILD**, che il tipo glielo
// offriva di rimbalzo da un vicino di blob. Difetto latente reale, trovato per due strade indipendenti lo
// stesso giorno: #2257 dall'Adaptive Build che ha ricomposto i blob, #2184 toccando il file per altro.
//
// ✅ **Ma la premessa e' caduta: qui non si ASSEGNA piu' un puntatore nudo.** Dal #2184
// `FindTurnManagerInWorld` rende un `TWeakObjectPtr<ARTTurnManager>` costruito dentro
// `RTTurnManagerAccess.cpp`, l'unico posto che paga l'header, e `SetMatchContextForTest` ne prende uno: la
// copia weak → weak non tocca `T` e non chiede la definizione. Restava solo il costo.
//
// ⚠️ **Toglierlo non e' un ripristino di comodo: e' cio' che rende VERO il distacco di #1821.** Con
// l'include, la prova strutturale di quella issue — «un file che non include piu' l'header non ne aveva
// bisogno» — resta soddisfatta a vuoto. Verificato compilando questo file FUORI dal blob unity.
#include "Unit/RTUnit.h"
#include "UI/Inspect/RTIconLibrary.h"
#include "UI/HUD/RTUIPalette.h" // i colori dello slot vengono dai token di §32 (#3610)
#include "UI/HUD/RTHUD.h" // ComposeAbilityLine: lo slot la INOLTRA, non ne scrive una seconda
#include "UI/Inspect/RTInspect.h" // URTInspectLibrary::LiveEntry: il cancello `Live` che il dock applica a ogni lettura della barra (#3748)
#include "UI/Reaction/RTReactionWindowViewModel.h" // il view model si INTERROGA: qui non si costruisce e non si lega
#include "UI/Reaction/RTReactionResponseText.h"    // nome e frase delle opzioni della finestra (#3615)
#include "Combat/RTCombatLibrary.h" // ERTTargetRefusal: la dock scrive la lettura A di D-459 sull'azione armata
#include "UI/HUD/Hover/RTTargetRefusalBadge.h" // Shows: quali rifiuti lo slot armato mostra (#3512)
#include "Kismet/GameplayStatics.h"
#include "Components/Image.h" // ApplyResolvedIconTo imposta il brush: serve il tipo completo
#include "Blueprint/WidgetTree.h" // ComposeMountReport cammina l'albero COSTRUITO, non quello progettato
#include "Components/Border.h"            // #3489: striscia di fase e bordo di stato
#include "Components/Button.h"            // #3489: badge e pulsanti collegati per nome
#include "Components/TextBlock.h"         // #3489: etichette scritte dal C++
#include "Components/HorizontalBoxSlot.h" // #3489: il separatore dei gruppi e' padding, non un widget
#include "Components/ProgressBar.h"       // #3634: la barra del countdown della finestra di reazione
#include "Components/PanelWidget.h"       // #3636: roster e pannello costruiscono carte e voci dentro un pannello
#include "Components/CanvasPanelSlot.h"   // #3661: le zone si posano dal dato delle fasce
#include "Components/OverlaySlot.h"       // HUD-AP.5a (#4159): il contatore del piano in alto a destra dello slot
#include "UI/HUD/RTHudLayout.h"               // #3661: il dato delle fasce (D-497)
#include "UI/HUD/RTHudZoneWidget.h"           // #3661: le zone si riconoscono per classe e ZoneId
#include "UI/HUD/RTGameViewportClient.h"      // #3661: l'HUD montato chiede il rettangolo della scena
#include "Components/HorizontalBox.h"     // #3680: l'indicatore del piano, costruito dal C++ dentro il dock

// =====================================================================================================
// Base: il contesto, e nient'altro
// =====================================================================================================

void URTScreenHudWidgetBase::NativeConstruct()
{
	Super::NativeConstruct();
	AcquireMatchContext();
}

void URTScreenHudWidgetBase::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	// 🔴 **Il contesto puo' non esserci ancora al `NativeConstruct`, e nel percorso normale non c'e'.**
	// `ARTGameMode::BeginPlay` presenta il HUD (`EnterMatch`, riga 295) **prima** di spawnare il
	// `ARTTurnManager` (riga 337): il widget cerca un actor che non esiste, e senza questo retry resta
	// senza contesto per tutta la partita — «—» al posto di «Round 1/12», con la riga di `ARTHUD` accanto
	// che invece il numero ce l'ha, perche' legge il manager ogni frame.
	//
	// ⚠️ **Non e' un tick di gameplay e non decide nulla**: e' presentazione che si aggancia al proprio
	// dato. Il vincolo del progetto — niente `DeltaTime` per il sequencing competitivo — resta intatto:
	// `InDeltaTime` qui non viene nemmeno letto.
	//
	// ⚠️ La ricerca smette da sola: `IsValid()` diventa vero al primo frame in cui il manager esiste, e da
	// li' in poi questo corpo esce sulla prima riga.
	if (!HasMatchContext())
	{
		AcquireMatchContext();
	}
}

void URTScreenHudWidgetBase::AcquireMatchContext()
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// La ricerca vive in `Turn/RTTurnManagerAccess.h` da `#1821`: questo file non chiama **nessun** metodo
	// del manager — lo cerca, lo tiene in un weak pointer e lo passa alla view model — quindi non ha
	// ragione di includerne l'header da 1 856 righe. Il retry qui sotto resta dov'era: la ricerca cambia
	// indirizzo, non momento.
	TurnManager = FindTurnManagerInWorld(World);

	// 🔴 **Il HUD di partita puo' nascere SENZA owning player, e senza di esso non esiste una selezione.**
	// `URTFrontendNavigator::PresentMatchHud` lo crea con `CreateWidget(GameInstance, ...)` dentro
	// `EnterMatch()`, cioe' nel `BeginPlay` del GameMode: se in quel momento il `PlayerController` locale
	// non c'e' ancora, il widget resta senza proprietario **per sempre**.
	//
	// La conseguenza non e' cosmetica: `GetSelectedUnit()` passa da `GetOwningPlayer()`, quindi
	// `URTSelectedUnitPanelWidget::HasSelection()` risponde sempre `false` e il pannello resta `Collapsed`
	// anche con un'unita' selezionata. Header e roster invece funzionano — leggono il `TurnManager` dal
	// mondo e non il controller — ed e' la ragione per cui il sintomo sembra riguardare un widget solo.
	//
	// ⚠️ Difensivo, non correttivo: se il proprietario c'e' gia' questo blocco non fa nulla. Il `Log` scatta
	// una volta sola per widget, e serve a sapere **se** il caso si verifica davvero in partita.
	if (!GetOwningPlayer())
	{
		if (APlayerController* PC = World->GetFirstPlayerController())
		{
			SetOwningPlayer(PC);
			UE_LOG(LogRT, Log,
				TEXT("Screen HUD: '%s' era senza owning player, agganciato ora. "
					 "Senza, la selezione sarebbe rimasta invisibile al pannello."),
				*GetClass()->GetName());
		}
	}

	// La squadra viene dal controller che POSSIEDE il widget, non da un default: in split-screen o in una
	// futura sessione a due controller, un `PlayerTeamId` costante mostrerebbe a entrambi lo stesso roster.
	if (ARTPlayerController* PC = Cast<ARTPlayerController>(GetOwningPlayer()))
	{
		PlayerTeamId = ARTPlayerState::TeamIdOf(PC);
		// Il gruppo di controllo dallo stesso controller della squadra (#3618): insieme dicono chi e' comandato.
		PlayerControlGroup = ARTPlayerState::ControlGroupOf(PC);

		// ⚠️ **Dallo STESSO controller da cui viene la squadra, e non dal primo del mondo** (CP 14.6, `#166`).
		// La finestra e' una domanda posta a **un** giocatore: risolverla su `GetFirstPlayerController()`
		// sarebbe corretto oggi — un umano solo, [D-155] — e sbagliato al primo split-screen, mostrando a
		// entrambi la finestra di uno.
		//
		// ⚠️ `GetReactionWindowViewModel()` COSTRUISCE il view model se non c'e' ancora, e va bene: e'
		// l'oggetto del controller, non una copia di questo widget, e chi lo lega al manager resta
		// `ARTGameMode::HookReactionWindow`. Qui si prende un riferimento, non si accende niente.
		ReactionWindow = PC->GetReactionWindowViewModel();
	}
}

TArray<ARTUnit*> URTScreenHudWidgetBase::GatherUnitsInWorld() const
{
	TArray<ARTUnit*> Units;

	const UWorld* World = GetWorld();
	if (!World)
	{
		return Units;
	}

	TArray<AActor*> Found;
	// ⛔ **Non puo' passare dal confine di [#1500], e la ragione e' scritta nella porta stessa**:
	// `FRTKnowledgeView` **rifiuta la condizione per decisione** — «Non porta la CONDIZIONE (HP, scudo). La
	// squadra conosce l'identita', non lo stato» (`Perception/RTKnowledgeView.h:53-55`) — e i due consumatori
	// di questo roster hanno bisogno esattamente di HP e scudo: `BuildTeamRoster` (`UI/HUD/RTHudViewModel.cpp:465`)
	// chiama `BuildUnitCard`, che legge `Health`, `MaxHealth` e `Shield` (`:123-125`). La porta non e'
	// incompleta per distrazione: quel dato lo rifiuta.
	//
	// 🔑 **Seconda ragione, indipendente**: `ResolveObserverTeamIds` SCOPRE l'insieme degli osservatori dai
	// `TeamId` in campo (`UI/HUD/RTHudViewModel.cpp:752-760`), deliberatamente, per non fissare un letterale `2` e
	// rompersi al primo 3v3. Ricavarlo da una vista costruita PER osservatore sarebbe circolare.
	//
	// ✅ **E questa funzione e' gia' meta' del confine**, non un difetto da riparare: e' `protected`, non e' una
	// `UFUNCTION`, e il docstring lo dichiara come regola (`RTScreenHudWidgets.h:176-177`) — «restituisce
	// `ARTUnit*`, cioe' esattamente la porta da cui un widget potrebbe ricalcolare. La superficie pubblica resta
	// fatta di VISTE». ⚠️ Il debito che [#1500] nomina e non chiude e' l'altra meta': una porta del roster che
	// consegni la condizione gia' filtrata, cosi' che `BuildUnitCard` smetta di prendere `const ARTUnit*` in
	// firma. Finche' non esiste, il filtro vive nel CHIAMANTE e non nella porta.
	UGameplayStatics::GetAllActorsOfClass(const_cast<UWorld*>(World), ARTUnit::StaticClass(), Found);

	Units.Reserve(Found.Num());
	for (AActor* Actor : Found)
	{
		if (ARTUnit* Unit = Cast<ARTUnit>(Actor))
		{
			Units.Add(Unit);
		}
	}

	// ⚠️ L'ordine di `GetAllActorsOfClass` non e' dichiarato, e un roster che cambia ordine fra due frame e'
	// illeggibile. Si ordina per un criterio STABILE e indipendente dal mondo: l'id dell'eroe. Non e' una
	// preferenza estetica — e' la stessa disciplina per cui il resolver non si affida all'ordine di `TMap`.
	//
	// ⚠️ **Sta qui e non nel roster** da `#2744`: anche la scoperta delle squadre legge questo elenco, e due
	// ordini diversi per lo stesso mondo renderebbero l'ordine delle liste dipendente da chi ha chiesto.
	Units.Sort([](const ARTUnit& A, const ARTUnit& B)
	{
		return A.HeroId.LexicalLess(B.HeroId);
	});

	return Units;
}

TArray<int32> URTScreenHudWidgetBase::ResolveObserverTeamIds() const
{
	// Il puntatore si PASSA: `IsUnattendedSession()` e' inline nell'header dell'orchestratore, e leggerla qui
	// riporterebbe dentro questo file la dipendenza che `#2257` ha tolto. Vedi la dichiarazione nell'header.
	return URTHudViewModel::ResolveObserverTeamIds(GetTurnManager(), GetPlayerTeamId(), GatherUnitsInWorld());
}

void URTScreenHudWidgetBase::SetMatchContextForTest(TWeakObjectPtr<ARTTurnManager> InTurnManager, int32 InPlayerTeamId)
{
	TurnManager = InTurnManager;
	PlayerTeamId = InPlayerTeamId;
}

void URTScreenHudWidgetBase::SetSelectedUnitForTest(ARTUnit* InUnit)
{
	SelectedUnitForTest = InUnit;
}

void URTScreenHudWidgetBase::SetInspectedUnitForTest(ARTUnit* InUnit)
{
	InspectedUnitForTest = InUnit;
}

void URTScreenHudWidgetBase::SetReactionWindowForTest(URTReactionWindowViewModel* InViewModel)
{
	ReactionWindow = InViewModel;
}

URTReactionWindowViewModel* URTScreenHudWidgetBase::GetReactionWindow() const
{
	// ⚠️ **Nessun ripiego su `GetFirstPlayerController()` qui.** `AcquireMatchContext` risolve dal
	// proprietario e basta: un ripiego renderebbe questo accessore l'unico posto dell'HUD in cui «la mia
	// finestra» significa «la finestra di qualcuno», e il difetto si vedrebbe solo con due controller.
	return ReactionWindow.Get();
}

bool URTScreenHudWidgetBase::HasMatchContext() const
{
	return TurnManager.IsValid();
}

void URTScreenHudWidgetBase::SetCommandControllerForTest(ARTPlayerController* InController)
{
	CommandControllerForTest = InController;
}

ARTPlayerController* URTScreenHudWidgetBase::ResolveCommandController() const
{
	if (ARTPlayerController* Iniettato = CommandControllerForTest.Get())
	{
		return Iniettato;
	}
	return Cast<ARTPlayerController>(GetOwningPlayer());
}

const ARTUnit* URTScreenHudWidgetBase::GetSelectedUnit() const
{
	// L'iniezione dei test viene PRIMA, e solo perche' in gioco e' sempre nulla: senza un `ULocalPlayer`
	// — che una run headless non ha — `GetOwningPlayer()` resta nullo e i widget che dipendono dalla
	// selezione non sarebbero verificabili. Vedi `SetSelectedUnitForTest`.
	if (const ARTUnit* Injected = SelectedUnitForTest.Get())
	{
		return Injected;
	}

	const ARTPlayerController* PC = Cast<ARTPlayerController>(GetOwningPlayer());
	return PC ? PC->GetSelectedUnit() : nullptr;
}

const ARTUnit* URTScreenHudWidgetBase::FindLiveReadOnlyDockSubject() const
{
	// 🔑 **Il controller dice SE la barra e' in sola lettura, il dock dice se lo e' ANCORA.** `ARTPlayerController::IsDockReadOnly` non e' un
	// cancello `Live` (la scheda si rilascia al tick dell'HUD, e fino ad allora un nemico uscito di vista tiene il soggetto), e un nemico non
	// osservato non ha una barra: il cancello e' di chi la legge, a ogni lettura.
	const ARTPlayerController* PC = ResolveCommandController();
	if (PC == nullptr || !PC->IsDockReadOnly())
	{
		return nullptr; // il percorso normale: nessuna vista, nessun costo
	}

	const ARTUnit* Subject = PC->GetDockUnit();
	const ARTTurnManager* TM = GetTurnManager();
	if (Subject == nullptr || TM == nullptr)
	{
		return nullptr; // senza una partita non c'e' una vista che dica `Live`: chiuso, la barra e' della selezione
	}

	// La squadra del cancello e' quella del CONTROLLER, riletta a ogni lettura come fanno la scheda, il velo e il fuoco: `GetPlayerTeamId()` e' una
	// cache scritta all'acquisizione del contesto, e un client che acquisisce prima che il PlayerState abbia la squadra lascerebbe il cancello su
	// quella sbagliata. ⚠️ Una vista FRESCA e non una tenuta in un campo: un campo sarebbe un secondo stato, che diverge dalla conoscenza.
	// `ARTUnit::IsKnownToObserver()` nasce vero e non decide niente: il cancello e' una voce `Live`, e `LiveEntry` lo decide in un posto solo.
	const FRTKnowledgeView View =
		URTHudViewModel::BuildObserverKnowledgeView(TM, GatherUnitsInWorld(), ARTPlayerState::TeamIdOf(PC));
	return URTInspectLibrary::LiveEntry(View, Subject->StableUnitId) != nullptr ? Subject : nullptr;
}

const ARTUnit* URTScreenHudWidgetBase::GetDockUnit() const
{
	// Il soggetto in sola lettura se c'e' e si vede; altrimenti la selezione, che ha anche l'iniezione dei test (`SetSelectedUnitForTest`).
	if (const ARTUnit* Subject = FindLiveReadOnlyDockSubject())
	{
		return Subject;
	}
	return GetSelectedUnit();
}

bool URTScreenHudWidgetBase::IsDockReadOnly() const
{
	return FindLiveReadOnlyDockSubject() != nullptr;
}

const ARTUnit* URTScreenHudWidgetBase::GetInspectedUnit() const
{
	// Stessa forma della sorella, e per la stessa ragione headless: vedi `SetInspectedUnitForTest`.
	if (const ARTUnit* Injected = InspectedUnitForTest.Get())
	{
		return Injected;
	}

	const ARTPlayerController* PC = Cast<ARTPlayerController>(GetOwningPlayer());
	return PC ? PC->GetInspectedUnit() : nullptr;
}

const URTIconCatalogData* URTScreenHudWidgetBase::GetIconCatalog() const
{
	// La radice PUO' essere questo stesso widget: `URTTacticalHUDWidget` deriva da questa base, e
	// `GetTypedOuter` cerca fra gli OUTER — non guarda `this`. Senza questo ramo il contenitore sarebbe
	// l'unico widget dell'HUD incapace di leggere il proprio catalogo, che e' il difetto piu' facile da non
	// notare: funziona ovunque tranne dove il dato vive.
	if (const URTTacticalHUDWidget* Self = Cast<URTTacticalHUDWidget>(this))
	{
		return Self->IconCatalog;
	}

	// Un `UUserWidget` innestato nel Designer ha per outer il `UWidgetTree` del padre, il cui outer e' il
	// `UUserWidget` padre: la catena arriva alla radice. Vale anche per un widget creato a runtime con
	// `CreateWidget(this, ...)` da un figlio dell'HUD, perche' l'outer e' allora il chiamante.
	if (const URTTacticalHUDWidget* Root = GetTypedOuter<URTTacticalHUDWidget>())
	{
		return Root->IconCatalog;
	}

	// ⚠️ `nullptr` e' un esito legittimo, non un errore da segnalare qui: il widget puo' vivere fuori
	// dall'HUD (un test, un'anteprima d'editor). Chi consuma passa da `ResolveIcon`, che con catalogo nullo
	// da' il missing-icon e logga la chiave — la diagnostica sta li', in un posto solo.
	return nullptr;
}

// =====================================================================================================
// Turn header
// =====================================================================================================

TArray<FRTPlayerEventLineView> URTPlayerEventLogWidget::GetFeed() const
{
	// ⚠️ **Il manager si passa, non si dereferenzia qui.** Leggere `GetTurnLog()` da questo file
	// pretenderebbe il tipo completo di `ARTTurnManager`, e `#2257` ne ha tolto l'header di proposito:
	// l'overload del view model paga la dipendenza dove gia' esiste. Il manager nullo lo gestisce li'.
	// ⛔ **`GetPlayerTeamId()` e non un letterale**, ed e' la ragione per cui [D-242] ha centralizzato la
	// domanda «di chi e' la vista?»: le copie divergenti che c'erano prima comprendevano un `PlayerTeamId = 0`
	// scritto a mano che alimentava quattro filtri di privacy.
	//
	// ⚠️ **L'insieme e non il singolo** (`#2744`): in sessione presidiata contiene la sola `PlayerTeamId` e
	// questa riga risponde come rispondeva; in autobattle contiene le squadre in campo, e la decisione
	// resta una per voce dentro `Project` — non due proiezioni concatenate, che produrrebbero doppioni.
	return URTHudViewModel::BuildPlayerEventFeed(GetTurnManager(), ResolveObserverTeamIds());
}

TArray<FString> URTPlayerEventLogWidget::DescribeFeedState() const
{
	return URTHudViewModel::DescribeFeedState(GetTurnManager(), ResolveObserverTeamIds());
}


FRTMatchHeaderView URTTurnHeaderWidget::GetHeader() const
{
	// `BuildMatchHeader` gestisce gia' il manager nullo con una vista neutra: qui non serve una seconda
	// guardia, e averla significherebbe due posti che decidono cosa vuol dire «nessun contesto».
	return URTHudViewModel::BuildMatchHeader(GetTurnManager());
}

FText URTTurnHeaderWidget::GetRoundCounterText() const
{
	const FRTMatchHeaderView Header = GetHeader();

	if (!HasMatchContext())
	{
		return FText::FromString(TEXT("—"));
	}

	// La regola — `RoundLimit == 0` = «nessun limite», mai `Round 3/0` — vive in una sede sola da #2184:
	// il Canvas di `ARTHUD` ne aveva una seconda copia, e con `rt.HUD.CanvasPanels` attivo i due contatori
	// rendono nello stesso fotogramma, quindi potevano dissentire. Qui resta il solo vestito `FText`, che e'
	// cio' che il binding vuole; la decisione la fa `URTHudViewModel::ComposeRoundCounter`.
	return FText::FromString(URTHudViewModel::ComposeRoundCounter(Header));
}

// =====================================================================================================
// Team roster
// =====================================================================================================

TArray<FRTUnitCardView> URTTeamRosterWidget::GetRoster() const
{
	return URTHudViewModel::BuildTeamRoster(GatherUnitsInWorld(), GetPlayerTeamId());
}

bool URTTeamRosterWidget::IsReactionArmed(FName HeroId) const
{
	// Senza contesto la squadra e il gruppo sono i default (0, 0), non quelli di chi guarda: nessun chip.
	if (!HasMatchContext())
	{
		return false;
	}

	for (const ARTUnit* Unit : GatherUnitsInWorld())
	{
		if (!Unit || Unit->HeroId != HeroId || !Unit->IsAlive())
		{
			continue;
		}
		// ⛔ **La barriera PRIMA di costruire**: per un'unita' non comandata il piano non si legge affatto.
		if (!URTCombatLibrary::CanPlayerControlUnitInGroup(Unit->TeamId, Unit->ControlGroup, GetPlayerTeamId(),
			GetPlayerControlGroup(), Unit->bIsBotControlled))
		{
			// `continue` e non `return false` (review di #3618): con lo stesso eroe in due squadre — un mirror —
			// l'avversaria puo' venire prima nell'ordine, e fermarsi qui spegnerebbe l'alleata. Il piano
			// dell'avversaria resta non letto: la barriera e' questa riga, non l'uscita.
			continue;
		}
		return URTHudViewModel::BuildUnitSlots(Unit).bReactionArmed;
	}
	return false;
}

TArray<FRTUnitCardView> URTTeamRosterWidget::GetOpposingRoster() const
{
	const TArray<ARTUnit*> Units = GatherUnitsInWorld();
	const int32 OwnTeamId = GetPlayerTeamId();

	TArray<FRTUnitCardView> Roster;
	for (const int32 TeamId : ResolveObserverTeamIds())
	{
		// La propria squadra e' gia' in `GetRoster()`: qui si aggiungono le ALTRE. In sessione presidiata
		// l'insieme contiene solo la propria, quindi questo ciclo non aggiunge niente — ed e' cosi' che la
		// regola «vuoto quando qualcuno gioca» esiste senza essere scritta una seconda volta.
		if (TeamId == OwnTeamId)
		{
			continue;
		}

		// Il filtro e' `TeamId ==`, come in `BuildTeamRoster`: due squadre diverse danno insiemi DISGIUNTI, quindi
		// le carte non possono duplicarsi. Con un filtro che autorizza per voce — il feed — questa stessa forma
		// sarebbe sbagliata.
		//
		// 🔴 **La carta si fa dal punto di vista di chi guarda, non della squadra elencata** (#3636). `BuildTeamRoster`
		// usa il suo secondo argomento sia come filtro sia come `PlayerTeamId`, e da li' viene `bIsAlly`: chiamata
		// con `TeamId` diceva «alleata» per ogni avversaria, e il pallino della carta usciva `Cyan`. Finche' la
		// carta non aveva il pallino, l'errore non si vedeva.
		for (const ARTUnit* Unit : Units)
		{
			if (Unit && Unit->TeamId == TeamId)
			{
				Roster.Add(URTHudViewModel::BuildUnitCard(Unit, OwnTeamId));
			}
		}
	}
	return Roster;
}

// =====================================================================================================
// Selected unit panel
// =====================================================================================================

bool URTSelectedUnitPanelWidget::HasSelection() const
{
	return GetSelectedUnit() != nullptr;
}

bool URTSelectedUnitPanelWidget::HasSubject() const
{
	// Il pannello ha qualcosa da mostrare se comanda un'unita' **oppure** ne sta guardando una.
	return GetSubject() != nullptr;
}

const ARTUnit* URTSelectedUnitPanelWidget::GetSubject() const
{
	// 🔑 **Il comando VINCE sull'ispezione, e l'ordine e' la regola.** Se l'ispezione vincesse, guardare un
	// nemico nasconderebbe l'unita' che stai comandando — cioe' ispezionare costerebbe qualcosa, che e'
	// esattamente cio' che la decisione del 2026-09-11 ha escluso dicendo *«convive»*.
	if (const ARTUnit* Commanded = GetSelectedUnit())
	{
		return Commanded;
	}
	return GetInspectedUnit();
}

FRTUnitCardView URTSelectedUnitPanelWidget::GetCard() const
{
	// La carta segue il soggetto, comandato o ispezionato: identita', salute e scudo sono cio' che
	// `ARTHUD::ShouldDrawUnitOverlay` gia' autorizza sopra la testa di un'unita' osservata. `bIsAlly` lo
	// deriva `BuildUnitCard` dalla squadra, quindi chi disegna sa gia' di chi sta guardando la carta.
	return URTHudViewModel::BuildUnitCard(GetSubject(), GetPlayerTeamId());
}

FRTUnitSlotsView URTSelectedUnitPanelWidget::GetSlots() const
{
	// 🔴 **Gli slot seguono il COMANDO, non il soggetto — e questa e' la barriera di privacy.**
	//
	// `FRTUnitSlotsView` e' `{ Movement, Main, Reaction }`: il **piano del turno**. Costruirlo per un'unita'
	// ispezionata significherebbe consegnare al giocatore il piano avversario, ed e' la ragione per cui
	// `ARTPlayerController` tiene `InspectedUnit` separato da `SelectedActor` invece di riusarne uno solo.
	//
	// ⛔ **E non si costruisce-e-poi-nasconde**: per un soggetto non comandato `BuildUnitSlots` **non viene
	// chiamata**. Il dato non lascia il core, quindi non c'e' niente da filtrare a valle e nessun filtro da
	// dimenticare. Cio' che torna e' il default, con `bAuthorized` falso.
	//
	// ⚠️ **Chi disegna deve distinguere `bAuthorized == false` da un piano vuoto**: un'area slot mostrata
	// vuota per un'avversaria direbbe *«non ha pianificato»*, che e' una lettura del suo piano. `#2757` lo
	// vieta gia' in forma piu' forte — *«nessun conteggio o metadato da cui dedurre che un dato privato
	// esiste»*.
	if (const ARTUnit* Commanded = GetSelectedUnit())
	{
		return URTHudViewModel::BuildUnitSlots(Commanded);
	}
	return FRTUnitSlotsView{};
}

TArray<FRTPlanWarningView> URTSelectedUnitPanelWidget::GetPlanWarnings() const
{
	// La risoluzione si chiede alla vista dell'header, non al manager: questo file non include `RTTurnManager.h`, ed e'
	// la condizione del distacco di #1821 (vedi la testa del file). Trovato da una build fuori dal blob unity (#3622).
	if (!HasMatchContext() || URTHudViewModel::BuildMatchHeader(GetTurnManager()).bResolving)
	{
		return {}; // senza contesto non c'e' una partita; in Risoluzione l'elenco si nasconde (D-480 punto 1)
	}
	// Segue il COMANDO, come `GetSlots()`: per un'unita' ispezionata `BuildPlanWarnings` non viene chiamata.
	if (const ARTUnit* Commanded = GetSelectedUnit())
	{
		return URTHudViewModel::BuildPlanWarnings(Commanded, GatherUnitsInWorld());
	}
	return {};
}

FText URTSelectedUnitPanelWidget::GetMovementProfileText() const
{
	// Nessuna regola qui: la sede e' `ARTHUD::DescribeMovementProfile`, e questa e' la porta per UMG.
	return ARTHUD::DescribeMovementProfile(GetSlots().MovementProfileId);
}

FText URTSelectedUnitPanelWidget::GetMovementSlotText() const
{
	const FRTUnitSlotsView Slots = GetSlots();

	// 🔴 **LA BARRIERA DI PRIVACY, e sta qui perche' qui i test la raggiungono.**
	//
	// `GetSlots()` non costruisce il piano di un soggetto non comandato: torna il **default**, con
	// `bAuthorized` falso e gli slot vuoti. ⛔ Passarlo a `DescribeMovementSlot` renderebbe **«libero»**,
	// cioe' *«quell'unita' non ha pianificato movimento»* — una lettura del piano avversario. Il docstring
	// di `GetSlots()` lo dichiara come obbligo di chi disegna: *«chi disegna deve distinguere
	// `bAuthorized == false` da un piano vuoto»*, e `#2757` lo vieta in forma piu' forte.
	//
	// 🔑 **L'obbligo si sposta dal grafo del widget al C++**, ed e' la ragione per cui questa funzione
	// esiste invece di far comporre il `Select` al binding: in un grafo di Blueprint nessun test lo
	// raggiunge, qui `ScreenHud.MovementSlotSaysNothingWhenUnauthorized` lo pianta. Il binding diventa una
	// chiamata sola, e cio' che puo' sbagliare sta dove qualcosa lo guarda.
	//
	// ⚠️ **Il segnaposto e' il trattino, come il binding faceva prima**: non e' un testo nuovo, e' quello
	// che il pannello ha sempre mostrato per chi non si comanda.
	if (!Slots.bAuthorized)
	{
		return NSLOCTEXT("RTHud", "SlotUnauthorized", "-");
	}

	// Da qui in giu' nessuna regola: la sede e' `ARTHUD::DescribeMovementSlot`, la stessa da cui il Canvas
	// compone. ⛔ La guardia NON sta li' dentro: quella funzione e' pura e la usano anche i test del
	// Canvas, che costruiscono viste con `bAuthorized` al proprio default — spostarcela dentro renderebbe
	// «-» ogni loro caso e trasformerebbe una regola di privacy in un difetto di composizione.
	return ARTHUD::DescribeMovementSlot(Slots);
}

// =====================================================================================================
// Action dock
// =====================================================================================================

TArray<FRTAbilityCooldownView> URTActionDockWidget::GetActions() const
{
	// 🔴 **La barra di un'unita' che si osserva e non si comanda e' il CATALOGO, e il ramo si sceglie PRIMA di costruire qualsiasi riga** (`#3748`).
	// `BuildAbilityCooldowns` mescola catalogo e partita — ricariche vere, piano, azione armata, tasti — e puntata su un nemico li consegnerebbe a chi
	// guarda. `BuildPublicBar` non li ha: non c'e' un campo da dimenticare di spegnere. Il soggetto e il discrimine vengono dalle due letture della
	// base (`GetDockUnit`, `IsDockReadOnly`), le sole che applicano il cancello `Live`.
	//
	// ⛔ **Ritorna QUI, prima della lettura A di D-459 qui sotto**: il rifiuto sotto il puntatore e' dell'azione ARMATA di chi comanda, e una barra
	// che non porta nessuna azione armata non ha a chi appartenere. `GetArmedActionIndex` vale `INDEX_NONE` in sola lettura, quindi la lettura
	// sarebbe comunque un no-op: ma lo sarebbe per il valore di un'altra funzione, e il ramo non dipende da quello.
	if (IsDockReadOnly())
	{
		return URTHudViewModel::BuildPublicBar(GetDockUnit());
	}

	TArray<FRTAbilityCooldownView> Azioni = URTHudViewModel::BuildAbilityCooldowns(GetSelectedUnit());

	// [D-459] lettura A: il rifiuto sotto il puntatore va sull'azione ARMATA. Lo scrive la dock perche' dipende
	// dal puntatore, che il ViewModel non conosce; la domanda la pone il controller con la coppia canonica.
	const int32 Armata = GetArmedActionIndex();
	if (Azioni.IsValidIndex(Armata))
	{
		if (const ARTPlayerController* PC = ResolveCommandController())
		{
			const ERTTargetRefusal Rifiuto = PC->RefusalUnderPointerForArmed();
			Azioni[Armata].bTargetRefused = RTTargetRefusalBadge::Shows(Rifiuto); // la stessa regola del segno accanto al cursore (#3512)
		}
	}
	return Azioni;
}

TArray<FRTAbilityCooldownView> URTActionDockWidget::GetActionsInReadingOrder() const
{
	// La regola sta in `OrderForReading`; qui c'e' solo la scelta della sorgente. Con un'unita' comandata e' la
	// stessa di `GetActions()` — due liste da due sorgenti potrebbero divergere sotto gli occhi del giocatore.
	// Senza, e' la struttura di [D-460], che `GetActions()` non conosce.
	//
	// ➕ `#3748`: **la sola lettura PRECEDE il ramo «nessuna unita' comandata»**. Il primo click del giocatore puo' essere su un nemico, con la
	// selezione ancora vuota, e la barra e' allora quella del nemico — non la struttura. La lista resta quella di `GetActions()`.
	if (!IsDockReadOnly() && GetSelectedUnit() == nullptr)
	{
		// ➕ [D-460], #3494: senza un'unita' comandata, la STRUTTURA dalle unita' della PROPRIA squadra.
		// ⛔ Il filtro sta qui e non nel ViewModel perche' e' qui che si sa chi guarda: un avversario
		// nell'elenco direbbe la lunghezza del suo kit.
		TArray<const ARTUnit*> Proprie;
		for (const ARTUnit* Unit : GatherUnitsInWorld())
		{
			if (Unit && Unit->TeamId == GetPlayerTeamId())
			{
				Proprie.Add(Unit);
			}
		}
		return URTHudViewModel::BuildIdleBar(Proprie);
	}
	return URTHudViewModel::OrderForReading(GetActions());
}

FRTMovementReadoutView URTActionDockWidget::GetMovementReadout() const
{
	// `GetSelectedUnit()` e NON `GetSubject()`: la barra comanda, non ispeziona. E' la stessa sorgente di
	// `GetActions()`, quindi azioni e movimento parlano sempre della stessa unita'.
	//
	// ➕ `#3748`: **con la barra in sola lettura il default, non autorizzato.** Il movimento e' un PIANO (`PlannedMovementProfileId`, il profilo
	// scelto), e quello di un'unita' osservata e' privato: l'indicatore si nasconde, come per un soggetto ispezionato senza barra. Non e' la
	// lettura dell'unita' che si comanda, che resta la selezione ma che la barra non sta mostrando.
	if (IsDockReadOnly())
	{
		return FRTMovementReadoutView();
	}
	return URTHudViewModel::BuildMovementReadout(GetSelectedUnit());
}

void URTActionDockWidget::ToggleSneak()
{
	// Nessuna regola qui ([D-457]): riserva dello slot, tetto e waypoint li decide il corpo del tasto `M`.
	if (ARTPlayerController* PC = ResolveCommandController())
	{
		PC->ToggleSneakDeclaration();
	}
}

FRTLayerIndicatorView URTActionDockWidget::GetLayerIndicator() const
{
	// Piano attivo e limiti dallo STESSO controller che i tasti comandano: la vista non puo' dire un piano che
	// `StepActiveLayer` non raggiunge.
	const ARTPlayerController* PC = ResolveCommandController();
	int32 Min = 0;
	int32 Max = 0;
	const bool bHasRange = PC != nullptr && PC->GetMapLayerRange(Min, Max);
	return RTLayerIndicator::Build(bHasRange, PC ? PC->GetActiveLayer() : 0, Min, Max);
}

void URTActionDockWidget::StepLayerUp()
{
	if (ARTPlayerController* PC = ResolveCommandController())
	{
		PC->StepActiveLayer(+1);
	}
}

void URTActionDockWidget::StepLayerDown()
{
	if (ARTPlayerController* PC = ResolveCommandController())
	{
		PC->StepActiveLayer(-1);
	}
}

void URTActionDockWidget::EnsureLayerIndicator()
{
	if (LayerIndicator)
	{
		return; // dichiarato dall'asset, o gia' costruito: le porte ci sono
	}
	if (WidgetTree == nullptr)
	{
		// Un dock creato con `NewObject` e mai inizializzato non ha albero: e' cio' che fa `UUserWidget::Initialize`.
		WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"), RF_Transient);
	}

	// Dove posarlo: accanto alla lettura del movimento, nello stesso pannello (la riga `BarRow` di `U63`). Senza
	// quella porta, alla radice se e' un pannello; un dock senza radice prende l'indicatore come radice.
	UPanelWidget* Pannello = MovementReadout ? MovementReadout->GetParent() : nullptr;
	if (Pannello == nullptr)
	{
		Pannello = Cast<UPanelWidget>(WidgetTree->RootWidget);
	}
	if (Pannello == nullptr && WidgetTree->RootWidget != nullptr)
	{
		UE_LOG(LogRT, Warning, TEXT("[RT] Dock: nessun pannello per l'indicatore del piano (la radice e' un %s): non montato"),
			*WidgetTree->RootWidget->GetClass()->GetName());
		return;
	}

	UHorizontalBox* Riga = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("LayerIndicator"));
	UTextBlock* Testo = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("LayerIndicatorText"));
	UButton* Su = WidgetTree->ConstructWidget<URTMouseOnlyButton>(URTMouseOnlyButton::StaticClass(), TEXT("LayerUpButton"));
	UButton* Giu = WidgetTree->ConstructWidget<URTMouseOnlyButton>(URTMouseOnlyButton::StaticClass(), TEXT("LayerDownButton"));

	// Il testo prende il carattere della lettura del movimento, che gli sta accanto: due misure diverse nella stessa
	// riga si leggerebbero come due gerarchie. Senza quella porta, la Roboto dell'engine, che ha anche ▲ e ▼.
	FSlateFontInfo Carattere = MovementReadoutText ? MovementReadoutText->GetFont() : Testo->GetFont();
	if (MovementReadoutText == nullptr)
	{
		Carattere.Size = 16;
	}
	const FSlateColor Colore(URTUIPalette::ColorFor(ERTUIToken::Text_Primary));
	Testo->SetFont(Carattere);
	Testo->SetColorAndOpacity(Colore);

	auto Glifo = [&](UButton* Tasto, const TCHAR* Nome, const TCHAR* Segno)
	{
		UTextBlock* Etichetta = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Nome);
		Etichetta->SetText(FText::FromString(Segno));
		Etichetta->SetFont(Carattere);
		Etichetta->SetColorAndOpacity(Colore);
		Tasto->SetBackgroundColor(URTUIPalette::ColorFor(ERTUIToken::BG_Raised));
		Tasto->AddChild(Etichetta);
	};
	Glifo(Su, TEXT("LayerUpGlyph"), TEXT("▲"));
	Glifo(Giu, TEXT("LayerDownGlyph"), TEXT("▼"));

	auto Posa = [Riga](UWidget* Figlio, float Sinistra)
	{
		if (UHorizontalBoxSlot* Posto = Riga->AddChildToHorizontalBox(Figlio))
		{
			Posto->SetVerticalAlignment(VAlign_Center);
			Posto->SetPadding(FMargin(Sinistra, 0.f, 0.f, 0.f));
		}
	};
	Posa(Testo, 0.f);
	Posa(Su, 8.f);
	Posa(Giu, 4.f);

	if (Pannello)
	{
		// `AddChild` e non `InsertChildAt`: la seconda non aggiorna uno Slate gia' costruito. Nella riga del dock la
		// lettura del movimento e' l'ultima, quindi in coda vuol dire accanto a lei.
		UPanelSlot* Posto = Pannello->AddChild(Riga);
		if (Posto == nullptr)
		{
			// Un pannello a figlio singolo gia' occupato (`Border`, `SizeBox`) rifiuta il secondo: lo si dice, e le porte
			// restano vuote invece di puntare a un indicatore che non sta da nessuna parte (rilievo della review di #3693).
			UE_LOG(LogRT, Warning, TEXT("[RT] Dock: %s non accetta l'indicatore del piano: non montato"),
				*Pannello->GetClass()->GetName());
			return;
		}
		if (UHorizontalBoxSlot* Orizzontale = Cast<UHorizontalBoxSlot>(Posto))
		{
			Orizzontale->SetVerticalAlignment(VAlign_Center);
			Orizzontale->SetPadding(FMargin(22.f, 0.f, 0.f, 0.f)); // il separatore dei gruppi della barra (`GroupGap`)
		}
	}
	else
	{
		WidgetTree->RootWidget = Riga;
	}

	LayerIndicator = Riga;
	LayerIndicatorText = Testo;
	LayerUpButton = Su;
	LayerDownButton = Giu;
}

void URTActionDockWidget::RefreshLayerIndicator()
{
	const FRTLayerIndicatorView Vista = GetLayerIndicator();
	if (LayerIndicator)
	{
		LayerIndicator->SetVisibility(Vista.bVisible ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	}
	if (LayerIndicatorText)
	{
		LayerIndicatorText->SetText(Vista.Label);
	}
	// Disattivati ai limiti, non nascosti: il giocatore vede che il piano non sale piu', e non dove era il tasto.
	if (LayerUpButton)
	{
		LayerUpButton->SetIsEnabled(Vista.bCanGoUp);
	}
	if (LayerDownButton)
	{
		LayerDownButton->SetIsEnabled(Vista.bCanGoDown);
	}
}

FRTActionPointView URTActionDockWidget::GetActionPoints() const
{
	// La stessa sorgente di `GetMovementReadout()`: la barra comanda, non ispeziona, e in sola lettura non e' la barra di
	// chi comanda (#3748). Il default non autorizzato e' la sola risposta che non dice quanto e' grande il piano.
	if (IsDockReadOnly())
	{
		return FRTActionPointView();
	}
	// Il gesto in corso lo dichiara il controller, che sa dov'e' il cursore (#4155): senza controller nessun gesto.
	const ARTUnit* Unit = GetSelectedUnit();
	const ARTPlayerController* PC = ResolveCommandController();
	return URTHudViewModel::BuildActionPoints(Unit, PC ? PC->ActionPointsAfterGestureNow(Unit) : INDEX_NONE);
}

void URTActionDockWidget::EnsureActionPointPips()
{
	if (ActionPoints)
	{
		return; // dichiarato dall'asset, o gia' costruito
	}
	if (WidgetTree == nullptr)
	{
		WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"), RF_Transient);
	}

	// Dove posarli: nel pannello della lettura del movimento, come l'indicatore del piano.
	UPanelWidget* Pannello = MovementReadout ? MovementReadout->GetParent() : nullptr;
	// ⚠️ Su una dock senza quel pannello l'indicatore del piano diventa la radice (`EnsureLayerIndicator`), ed e' una riga: appesi a lei,
	// gli AP sparirebbero col suo `Collapsed` su una mappa a un piano solo. Non e' il pannello di nessuno (revisione di #4150).
	if (Pannello == nullptr && WidgetTree->RootWidget != LayerIndicator)
	{
		Pannello = Cast<UPanelWidget>(WidgetTree->RootWidget);
	}
	if (Pannello == nullptr && WidgetTree->RootWidget != nullptr)
	{
		UE_LOG(LogRT, Warning, TEXT("[RT] Dock: nessun pannello per gli Action Point (la radice e' un %s): non montati"),
			*WidgetTree->RootWidget->GetClass()->GetName());
		return;
	}

	UHorizontalBox* Riga = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("ActionPoints"));
	UTextBlock* Etichetta = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ActionPointsLabel"));
	UHorizontalBox* Pips = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("ActionPointPips"));

	// Il carattere della lettura del movimento, che gli sta accanto, come l'indicatore del piano.
	FSlateFontInfo Carattere = MovementReadoutText ? MovementReadoutText->GetFont() : Etichetta->GetFont();
	if (MovementReadoutText == nullptr)
	{
		Carattere.Size = 16;
	}
	Etichetta->SetFont(Carattere);
	Etichetta->SetText(FText::FromString(TEXT("AP")));

	if (UHorizontalBoxSlot* Posto = Riga->AddChildToHorizontalBox(Etichetta))
	{
		Posto->SetVerticalAlignment(VAlign_Center);
	}
	if (UHorizontalBoxSlot* Posto = Riga->AddChildToHorizontalBox(Pips))
	{
		Posto->SetVerticalAlignment(VAlign_Center);
		Posto->SetPadding(FMargin(6.f, 0.f, 0.f, 0.f));
	}

	if (Pannello)
	{
		UPanelSlot* Posto = Pannello->AddChild(Riga);
		if (Posto == nullptr)
		{
			UE_LOG(LogRT, Warning, TEXT("[RT] Dock: %s non accetta gli Action Point: non montati"),
				*Pannello->GetClass()->GetName());
			return;
		}
		if (UHorizontalBoxSlot* Orizzontale = Cast<UHorizontalBoxSlot>(Posto))
		{
			Orizzontale->SetVerticalAlignment(VAlign_Center);
			Orizzontale->SetPadding(FMargin(22.f, 0.f, 0.f, 0.f)); // il separatore dei gruppi della barra (`GroupGap`)
		}
	}
	else
	{
		WidgetTree->RootWidget = Riga;
	}

	ActionPoints = Riga;
	ActionPointsLabel = Etichetta;
	ActionPointPips = Pips;
	PaintedActionPointPips.Reset();
}

void URTActionDockWidget::RefreshActionPoints()
{
	const FRTActionPointView Vista = GetActionPoints();
	if (ActionPoints)
	{
		ActionPoints->SetVisibility(Vista.bAuthorized ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	}
	if (ActionPointsLabel)
	{
		using T = ERTUIToken;
		ActionPointsLabel->SetColorAndOpacity(FSlateColor(URTUIPalette::ColorFor(Vista.bModified ? T::Cyan : T::Text_Secondary)));
	}

	const TArray<ERTActionPointPip> Stati = URTHudViewModel::ActionPointPips(Vista);
	if (ActionPointPips == nullptr || (Stati == PaintedActionPointPips && ActionPointPips->GetChildrenCount() == Stati.Num()))
	{
		return; // niente e' cambiato: la fila resta quella dipinta
	}

	ActionPointPips->ClearChildren();
	UHorizontalBox* Fila = Cast<UHorizontalBox>(ActionPointPips);
	for (int32 i = 0; i < Stati.Num(); ++i)
	{
		using T = ERTUIToken;
		// L'anteprima del gesto (#4155) in bianco, accanto all'ambra dell'impegnato [LETTURA, da giudicare in PIE].
		const T Colore = Stati[i] == ERTActionPointPip::Committed ? T::Amber
			: Stati[i] == ERTActionPointPip::Over ? T::Red
			: Stati[i] == ERTActionPointPip::Preview ? T::White
			: T::Frame_Off;
		UBorder* Pip = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Pip->SetVisibility(ESlateVisibility::HitTestInvisible); // si legge, non si clicca: non ruba il puntatore alla barra
		Pip->SetBrushColor(URTUIPalette::ColorFor(Colore));
		Pip->SetPadding(FMargin(5.f, 7.f)); // un segmento 10×14 senza contenuto: la misura e' il padding del bordo

		// Il primo AP sforato si stacca dalla fila: sta «fuori dalla cornice» (§19-bis.1).
		const bool bPrimoOltre = Stati[i] == ERTActionPointPip::Over && (i == 0 || Stati[i - 1] != ERTActionPointPip::Over);
		const float Sinistra = i == 0 ? 0.f : (bPrimoOltre ? 8.f : 2.f);
		if (Fila)
		{
			if (UHorizontalBoxSlot* Posto = Fila->AddChildToHorizontalBox(Pip))
			{
				Posto->SetVerticalAlignment(VAlign_Center);
				Posto->SetPadding(FMargin(Sinistra, 0.f, 0.f, 0.f));
			}
		}
		else
		{
			ActionPointPips->AddChild(Pip);
		}
	}
	PaintedActionPointPips = Stati;
}

// =====================================================================================================
// Conferma e Annulla
// =====================================================================================================

void URTPlanCommitWidget::Confirm()
{
	if (ARTPlayerController* PC = ResolveCommandController())
	{
		PC->TogglePlanDeclaration();
	}
}

void URTPlanCommitWidget::Undo()
{
	if (ARTPlayerController* PC = ResolveCommandController())
	{
		PC->UndoStep();
	}
}

FRTPlanWarningCounts URTPlanCommitWidget::GetPlanWarningCounts() const
{
	FRTPlanWarningCounts Conteggi;
	// Come in `GetPlanWarnings`: la risoluzione dalla vista dell'header, senza il tipo completo del manager (#1821).
	if (!HasMatchContext() || URTHudViewModel::BuildMatchHeader(GetTurnManager()).bResolving)
	{
		return Conteggi; // D-480 punto 1: in Risoluzione il piano non si conferma, e il contatore tace
	}
	const TArray<ARTUnit*> Units = GatherUnitsInWorld();
	for (const ARTUnit* Unit : Units)
	{
		// ⛔ La barriera PRIMA di costruire: per un'unita' non comandata il piano non si legge (D-480 punto 5).
		if (!Unit || !Unit->IsAlive() || !URTCombatLibrary::CanPlayerControlUnitInGroup(Unit->TeamId,
			Unit->ControlGroup, GetPlayerTeamId(), GetPlayerControlGroup(), Unit->bIsBotControlled))
		{
			continue;
		}
		URTHudViewModel::AddPlanWarningCounts(URTHudViewModel::BuildPlanWarnings(Unit, Units), Conteggi);
	}
	return Conteggi;
}

bool URTPlanCommitWidget::HasCommandedUnit() const
{
	return GetSelectedUnit() != nullptr;
}

bool URTPlanCommitWidget::IsPlanDeclared() const
{
	const ARTUnit* Unit = GetSelectedUnit();
	return Unit && Unit->bTurnPlanDeclared;
}

FText URTPlanCommitWidget::GetConfirmKeyLabel() const
{
	// [D-496]: il nome del badge, dal tasto vero della mappatura.
	return RTInputKeys::KeyBadgeLabel(RTInputKeys::DeclarePlanHotkey());
}

FText URTPlanCommitWidget::GetUndoKeyLabel() const
{
	return RTInputKeys::KeyBadgeLabel(RTInputKeys::UndoKeyboardHotkey());
}

void URTPlanCommitWidget::BindNamedButtons()
{
	if (ConfirmButton)
	{
		ConfirmButton->OnClicked.AddUniqueDynamic(this, &URTPlanCommitWidget::Confirm);
	}
	if (UndoButton)
	{
		UndoButton->OnClicked.AddUniqueDynamic(this, &URTPlanCommitWidget::Undo);
	}
}

namespace
{
	/** Fondo e contorno di una cornice, come lo slot (#3498): con un `RoundedBox` il fondo e' il colore del brush e il
	 *  contorno sta nelle sue `OutlineSettings`; con un `Border` a texture c'e' un colore solo, quello del bordo. */
	void RTPaintFrame(UBorder* Frame, const FLinearColor& Fill, const FLinearColor& Outline, float Width)
	{
		if (!Frame)
		{
			return;
		}
		if (Frame->Background.DrawAs == ESlateBrushDrawType::RoundedBox)
		{
			FSlateBrush Brush = Frame->Background;
			Brush.OutlineSettings.Color = FSlateColor(Outline);
			Brush.OutlineSettings.Width = Width;
			Frame->SetBrush(Brush);
			Frame->SetBrushColor(Fill);
		}
		else
		{
			Frame->SetBrushColor(Outline);
		}
	}

	void RTShowIf(UWidget* Widget, bool bShow)
	{
		if (Widget)
		{
			Widget->SetVisibility(bShow ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
		}
	}
}

// La resa dell'header (#3635): sta qui e non accanto a `GetRoundCounterText` perche' usa `RTPaintFrame` e
// `RTShowIf`, definiti nel namespace qui sopra.

FText URTTurnHeaderWidget::GetTimerText() const
{
	if (!HasMatchContext())
	{
		return FText::GetEmpty();
	}
	// Il numero del COMMIT, non del Planning: lo calcola `ComputeSecondsUntilCommit` (il tetto vince sul countdown).
	return FormatCommitTimer(GetHeader().SecondsUntilCommit);
}

FText URTTurnHeaderWidget::FormatCommitTimer(float Seconds)
{
	if (!(Seconds > 0.f)) // anche NaN: un timer che non si sa leggere non si mostra
	{
		return FText::GetEmpty();
	}
	const int32 Totale = FMath::CeilToInt(Seconds);
	return FText::FromString(FString::Printf(TEXT("%02d:%02d"), Totale / 60, Totale % 60));
}

FText URTTurnHeaderWidget::GetPhaseText() const
{
	if (!HasMatchContext())
	{
		return FText::GetEmpty();
	}
	return FText::FromString(URTHudViewModel::ComposePhaseWord(GetHeader()).ToUpper());
}

FString URTTurnHeaderWidget::ControlLabelFor(const FRTMatchHeaderView& Header) const
{
	// Inoltro puro (D-538): avanzamento e velocita' si LEGGONO dal manager attraverso il view model, il testo lo
	// compone `ARTHUD::ComposeControlLabel` - l'unica sede del testo. Quali
	// tasti fanno qualcosa lo dice `ReadLiveGestures`, che li legge dalle sedi dei tasti: l'etichetta non decide.
	return ARTHUD::ComposeControlLabel(Header,
		URTHudViewModel::ReadPlaybackProgress01(GetTurnManager()),
		URTHudViewModel::ReadViewerPlaybackSpeed(GetTurnManager()),
		URTHudViewModel::ReadLiveGestures(GetTurnManager(), GetPlayerTeamId(), GatherUnitsInWorld()));
}

FText URTTurnHeaderWidget::GetControlHintText() const
{
	if (!HasMatchContext())
	{
		return FText::GetEmpty();
	}
	return FText::FromString(ControlLabelFor(GetHeader()));
}

void URTTurnHeaderWidget::RefreshLook(bool bRecheckObjective)
{
	using T = ERTUIToken;
	const auto C = [](const ERTUIToken Token) { return URTUIPalette::ColorFor(Token); };

	const FRTMatchHeaderView Header = GetHeader();
	const bool bContesto = HasMatchContext();

	RTPaintFrame(HeaderFrame, C(T::BG_Panel).CopyWithNewOpacity(0.92f), C(T::Frame_Deep), 1.f);

	// Il round: due cifre, e il limite solo se il formato lo dichiara (`DeclaresRoundLimit`, la stessa condizione di `ComposeRoundCounter`).
	if (RoundValueText)
	{
		FNumberFormattingOptions DueCifre;
		DueCifre.MinimumIntegralDigits = 2;
		DueCifre.UseGrouping = false;
		RoundValueText->SetText(bContesto ? FText::AsNumber(Header.Round, &DueCifre) : FText::FromString(TEXT("—")));
		RoundValueText->SetColorAndOpacity(FSlateColor(C(T::White)));
	}
	if (RoundLimitText)
	{
		RoundLimitText->SetText(FText::FromString(FString::Printf(TEXT("/ %d"), Header.RoundLimit)));
		RoundLimitText->SetColorAndOpacity(FSlateColor(C(T::Text_Secondary)));
	}
	RTShowIf(RoundLimitText, bContesto && URTHudViewModel::DeclaresRoundLimit(Header));

	// Pianificazione o Risoluzione: due gruppi, mai entrambi.
	RTShowIf(PlanningGroup, !Header.bResolving);
	RTShowIf(ResolutionGroup, Header.bResolving);

	if (PhaseText)
	{
		// La vista e' gia' in mano: niente seconda `BuildMatchHeader` per tick (review di #3635).
		PhaseText->SetText(bContesto ? FText::FromString(URTHudViewModel::ComposePhaseWord(Header).ToUpper()) : FText::GetEmpty());
		PhaseText->SetColorAndOpacity(FSlateColor(C(T::Cyan)));
	}
	RTPaintFrame(PhaseMark, FLinearColor::Transparent, C(T::Cyan), 2.f);
	if (TimerText)
	{
		TimerText->SetText(bContesto ? FormatCommitTimer(Header.SecondsUntilCommit) : FText::GetEmpty());
		TimerText->SetColorAndOpacity(FSlateColor(C(T::White)));
	}

	// I gesti che valgono adesso e la velocita' (D-538, #2764): una riga, una sede (`ComposeControlLabel`).
	if (ControlHintText)
	{
		// Si riscrive solo se il testo e' cambiato: cambia di rado (la percentuale, la velocita', lo stato), e un `FText`
		// nuovo a ogni tick invaliderebbe il layout anche per la stessa stringa.
		const FString Etichetta = bContesto ? ControlLabelFor(Header) : FString();
		if (!ControlHintText->GetText().ToString().Equals(Etichetta, ESearchCase::CaseSensitive))
		{
			ControlHintText->SetText(FText::FromString(Etichetta));
		}
		ControlHintText->SetColorAndOpacity(FSlateColor(C(T::Text_Secondary)));
	}

	// Le quattro celle: attiva e' la fase RIPRODOTTA ([D-479]). Fuori dalla Risoluzione nessuna e' attiva.
	struct FCella
	{
		ERTMatchPhase Fase;
		ERTActionPhaseMark Segno;
		ERTUIToken Colore;
		UBorder* Cornice;
		UBorder* Marca;
		UTextBlock* Sigla;
	};
	const FCella Celle[] = {
		{ ERTMatchPhase::Prep,  ERTActionPhaseMark::Prep,  T::Phase_Prep,  PhaseCell_Prep,  PhaseCellMark_Prep,  PhaseCellText_Prep },
		{ ERTMatchPhase::Dash,  ERTActionPhaseMark::Dash,  T::Phase_Dash,  PhaseCell_Dash,  PhaseCellMark_Dash,  PhaseCellText_Dash },
		{ ERTMatchPhase::Blast, ERTActionPhaseMark::Blast, T::Phase_Blast, PhaseCell_Blast, PhaseCellMark_Blast, PhaseCellText_Blast },
		{ ERTMatchPhase::Move,  ERTActionPhaseMark::Move,  T::Phase_Move,  PhaseCell_Move,  PhaseCellMark_Move,  PhaseCellText_Move },
	};
	for (const FCella& Cella : Celle)
	{
		const bool bAttiva = Header.bResolving && Header.PlaybackPhase == Cella.Fase;
		const FLinearColor ColoreFase = C(Cella.Colore);
		RTPaintFrame(Cella.Cornice, bAttiva ? ColoreFase.CopyWithNewOpacity(0.2f) : FLinearColor::Transparent,
			bAttiva ? ColoreFase : C(T::Frame_Off), bAttiva ? 2.f : 1.f);
		if (Cella.Marca)
		{
			// Il segno cambia FORMA, non solo colore: pieno e quadrato se attiva, vuoto e tondo se spenta. In scala
			// di grigi la forma e' cio' che resta.
			FSlateBrush Pennello = Cella.Marca->Background;
			Pennello.DrawAs = ESlateBrushDrawType::RoundedBox;
			Pennello.OutlineSettings.RoundingType = bAttiva ? ESlateBrushRoundingType::FixedRadius : ESlateBrushRoundingType::HalfHeightRadius;
			Pennello.OutlineSettings.CornerRadii = FVector4(0.f, 0.f, 0.f, 0.f);
			Pennello.OutlineSettings.Color = FSlateColor(bAttiva ? C(T::White) : C(T::Text_Disabled));
			Pennello.OutlineSettings.Width = bAttiva ? 1.f : 1.5f;
			Cella.Marca->SetBrush(Pennello);
			Cella.Marca->SetBrushColor(bAttiva ? ColoreFase : FLinearColor::Transparent);
			// Il segno spento e' piu' piccolo (6 px contro 11 nella tavola): una scala, che non sposta il layout.
			Cella.Marca->SetRenderScale(bAttiva ? FVector2D(1.f, 1.f) : FVector2D(0.55f, 0.55f));
		}
		if (Cella.Sigla)
		{
			Cella.Sigla->SetText(URTHudViewModel::PhaseMarkLabel(Cella.Segno));
			Cella.Sigla->SetColorAndOpacity(FSlateColor(bAttiva ? C(T::White) : C(T::Text_Disabled)));
		}
	}

	// L'obiettivo ([D-481]): solo se la mappa ne dichiara uno.
	if (bRecheckObjective)
	{
		bMapDeclaresObjective = URTHudViewModel::MapDeclaresObjective(GetTurnManager());
	}
	RTShowIf(ObjectiveBox, bContesto && bMapDeclaresObjective);
	if (ObjectiveScoreText)
	{
		ObjectiveScoreText->SetText(FText::FromString(FString::Printf(TEXT("%d\u2013%d"), Header.Team0Score, Header.Team1Score)));
		ObjectiveScoreText->SetColorAndOpacity(FSlateColor(C(T::White)));
	}
	if (ObjectiveThresholdText)
	{
		ObjectiveThresholdText->SetText(FText::FromString(FString::Printf(TEXT("(a %d)"), Header.ScoreToWin)));
		ObjectiveThresholdText->SetColorAndOpacity(FSlateColor(C(T::Text_Secondary)));
	}
	// La soglia tace anche senza obiettivo dichiarato, e lo decide il C++: non dipende da dove l'asset monta il
	// testo (revisione di #3849). Senza questa condizione `(a 3)` si vedrebbe su una mappa senza obiettivo se il
	// widget non stesse dentro `ObjectiveBox`.
	RTShowIf(ObjectiveThresholdText, bContesto && bMapDeclaresObjective && Header.ScoreToWin > 0);
}

void URTTurnHeaderWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	SecondsSinceObjectiveCheck += InDeltaTime;
	const bool bRileggi = SecondsSinceObjectiveCheck >= 1.f;
	if (bRileggi)
	{
		SecondsSinceObjectiveCheck = 0.f;
	}
	RefreshLook(bRileggi);
}

void URTPlanCommitWidget::RefreshButtons(bool bRecountWarnings)
{
	using T = ERTUIToken;
	const auto C = [](const ERTUIToken Token) { return URTUIPalette::ColorFor(Token); };

	// [D-480] punto 1: in Risoluzione il piano non si conferma, e il riquadro si nasconde. La risoluzione si chiede
	// alla vista dell'header: questo file non include `RTTurnManager.h` (#1821).
	const bool bRisoluzione = HasMatchContext() && URTHudViewModel::BuildMatchHeader(GetTurnManager()).bResolving;
	RTShowIf(CommitRoot, !bRisoluzione);
	// Si esce solo se la radice c'e' e ha chiuso il riquadro: senza, i pulsanti restano a schermo e vanno aggiornati.
	if (bRisoluzione && CommitRoot)
	{
		LastWarningCounts = FRTPlanWarningCounts();
		return; // il riquadro e' chiuso: niente da scrivere, e niente avvisi da contare
	}

	const bool bUnita = HasCommandedUnit();
	// 🔴 **`#3748` (decisione d'autore del 2026-10-31): `Conferma` NON dipende dalla barra.** Dichiarare il piano non lo scrive, e con la barra su un
	// nemico il controller lascia passare la dichiarazione dell'unita' selezionata (`ToggleTurnPlanDeclared` guarda solo il mondo). Un pulsante spento
	// qui nasconderebbe un gesto che funziona. Rovescia il ruling R10 del piano `2026-10-30-barra-in-sola-lettura`. Durante la risoluzione il riquadro
	// e' chiuso (sopra): li' il pulsante non si vede e non c'e' niente da spegnere. ⚠️ Non e' cosi' in una finestra di reazione e in un modale: il
	// pulsante resta acceso e il rifiuto, se c'e', e' del controller, non di questa riga. ⛔ Rimettere `&& !IsDockReadOnly()` fa cadere
	// `ConfirmStaysEnabledWhileTheBarIsReadOnly`.
	if (ConfirmButton)
	{
		ConfirmButton->SetIsEnabled(bUnita);
	}
	const FText Verbo = IsPlanDeclared()
		? NSLOCTEXT("RTPlanCommit", "Withdraw", "Ritira")
		: NSLOCTEXT("RTPlanCommit", "Confirm", "Conferma");
	const FText VerboAnnulla = NSLOCTEXT("RTPlanCommit", "Undo", "Annulla");

	// Il tasto sta nel suo badge quando il badge c'e'; altrimenti accanto al verbo, come prima della tavola.
	if (ConfirmText)
	{
		ConfirmText->SetText(ConfirmKeyText ? Verbo
			: FText::Format(NSLOCTEXT("RTPlanCommit", "WithKey", "{0}  {1}"), Verbo, GetConfirmKeyLabel()));
		ConfirmText->SetColorAndOpacity(FSlateColor(C(bUnita ? T::White : T::Text_Disabled)));
	}
	if (ConfirmKeyText)
	{
		ConfirmKeyText->SetText(GetConfirmKeyLabel());
		ConfirmKeyText->SetColorAndOpacity(FSlateColor(C(T::Text_Primary)));
	}
	if (UndoText)
	{
		UndoText->SetText(UndoKeyText ? VerboAnnulla
			: FText::Format(NSLOCTEXT("RTPlanCommit", "WithKey", "{0}  {1}"), VerboAnnulla, GetUndoKeyLabel()));
		UndoText->SetColorAndOpacity(FSlateColor(C(T::Text_Primary)));
	}
	if (UndoKeyText)
	{
		UndoKeyText->SetText(GetUndoKeyLabel());
		UndoKeyText->SetColorAndOpacity(FSlateColor(C(T::Text_Primary)));
	}

	// La tavola: `Conferma` accesa ha il fondo della lettura attiva e il contorno ciano; spenta torna neutra. Il
	// contorno e' di 1 px in entrambi i casi, come nel sorgente della tavola: a distinguerle sono fondo e colore.
	RTPaintFrame(ConfirmFrame, C(bUnita ? T::BG_ProfileActive : T::BG_Panel), C(bUnita ? T::Cyan : T::Frame_Off), 1.f);
	RTPaintFrame(UndoFrame, C(T::BG_Panel), C(T::Frame_Mid), 1.f);
	if (ConfirmIcon)
	{
		ConfirmIcon->SetColorAndOpacity(FSlateColor(C(bUnita ? T::Cyan : T::Text_Disabled)));
	}

	// Il contatore ([D-494]): un numero per livello, e un livello a zero non occupa posto.
	if (bRecountWarnings)
	{
		LastWarningCounts = GetPlanWarningCounts();
	}
	const FRTPlanWarningCounts& Conteggi = LastWarningCounts;
	RTShowIf(WarningCounter, Conteggi.Critical + Conteggi.Warning + Conteggi.Info > 0);
	const auto Livello = [&C](UTextBlock* Testo, UWidget* Badge, int32 N, ERTUIToken Colore)
	{
		if (Testo)
		{
			Testo->SetText(FText::AsNumber(N));
			Testo->SetColorAndOpacity(FSlateColor(C(Colore)));
		}
		RTShowIf(Badge, N > 0);
	};
	Livello(CriticalCountText, CriticalBadge, Conteggi.Critical, T::Red);
	Livello(WarningCountText, WarningBadge, Conteggi.Warning, T::Amber);
	Livello(InfoCountText, InfoBadge, Conteggi.Info, T::Cyan);
}

void URTPlanCommitWidget::NativeConstruct()
{
	Super::NativeConstruct();
	BindNamedButtons();
}

void URTPlanCommitWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	SecondsSinceWarningRecount += InDeltaTime;
	const bool bRiconta = SecondsSinceWarningRecount >= 0.2f;
	if (bRiconta)
	{
		SecondsSinceWarningRecount = 0.f;
	}
	RefreshButtons(bRiconta);
}

void URTActionDockWidget::BindNamedButtons()
{
	if (SneakBadge)
	{
		SneakBadge->OnClicked.AddUniqueDynamic(this, &URTActionDockWidget::ToggleSneak);
	}
	if (LayerUpButton)
	{
		LayerUpButton->OnClicked.AddUniqueDynamic(this, &URTActionDockWidget::StepLayerUp);
	}
	if (LayerDownButton)
	{
		LayerDownButton->OnClicked.AddUniqueDynamic(this, &URTActionDockWidget::StepLayerDown);
	}
}

void URTActionDockWidget::RefreshMovementReadout()
{
	const FRTMovementReadoutView Vista = GetMovementReadout();
	const ESlateVisibility Visibilita = Vista.bAuthorized
		? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed;

	// ⛔ Mai spento: un'unita' di cui non si sa niente non e' «ferma». Senza autorizzazione si CHIUDE tutto,
	// il contenitore se c'e', altrimenti testo e badge uno per uno.
	if (MovementReadout)
	{
		MovementReadout->SetVisibility(Visibilita);
	}
	else
	{
		if (MovementReadoutText) { MovementReadoutText->SetVisibility(Visibilita); }
		if (SneakBadge) { SneakBadge->SetVisibility(Vista.bAuthorized ? ESlateVisibility::Visible : Visibilita); }
	}
	if (MovementReadoutText)
	{
		MovementReadoutText->SetText(Vista.Label);
	}
	if (SneakBadgeText)
	{
		SneakBadgeText->SetText(Vista.SneakKeyLabel);
	}
	if (SneakBadge)
	{
		SneakBadge->SetRenderOpacity(Vista.bSneakDeclared ? 1.f : SneakBadgeIdleOpacity);
	}
}

void URTActionDockWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	// Qui e non in `NativeConstruct`: l'albero si completa prima che Slate costruisca il dock, quindi l'indicatore
	// entra nello Slate con il resto, al suo posto (#3680).
	EnsureLayerIndicator();
	EnsureActionPointPips();
}

void URTActionDockWidget::NativeConstruct()
{
	Super::NativeConstruct();
	BindNamedButtons();
}

void URTActionDockWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	RefreshMovementReadout();
	RefreshLayerIndicator();
	RefreshActionPoints();
}

int32 URTActionDockWidget::GetArmedActionIndex() const
{
	// ➕ `#3748`: **l'azione armata e' di chi comanda, e la barra in sola lettura non e' sua.** `SelectedAbilityIndex` dell'unita' selezionata e' una
	// posizione del SUO kit: su una barra che mostra il kit di un altro accenderebbe lo slot con quell'indice, cioe' un'azione di un'altra unita'. Con
	// `INDEX_NONE` nessuno slot e' acceso, e l'azione armata non si e' persa: la ritrova la barra propria.
	if (IsDockReadOnly())
	{
		return INDEX_NONE;
	}

	const ARTUnit* Unit = GetSelectedUnit();

	// `INDEX_NONE` anche senza selezione, e le due cose coincidono di proposito: «nessuna unita'» e «nessuna
	// azione armata» danno lo stesso dock spento, che e' cio' che il giocatore deve vedere in entrambi i casi.
	return Unit ? Unit->SelectedAbilityIndex : INDEX_NONE;
}

// =====================================================================================================
// Action slot
// =====================================================================================================

void URTActionSlotWidget::SetAction(const FRTAbilityCooldownView& InAction, bool bInArmed,
	const URTIconCatalogData* InCatalog)
{
	Action = InAction;
	bArmed = bInArmed;
	ReceivedCatalog = InCatalog;

	// `#2989`: lo slot dichiara per quale unita' e' stato costruito — quella selezionata ORA, mentre il dock
	// gli assegna l'azione. `Activate()` la confronta con la selezione del momento del click.
	//
	// ➕ `#3748`: **quella di cui la barra e' ORA, che non e' sempre la selezione** (`GetDockUnit`): con la barra in sola lettura e' il nemico
	// fissato, e la posizione di kit che lo slot porta e' del SUO kit. `Activate()` e `HoverBegin()` confrontano con lo stesso soggetto.
	//
	// ⚠️ **Il controller e non la base del dock**: lo slot e' uno `UUserWidget` e non conosce il manager, quindi non puo' applicare il cancello
	// `Live` che il dock applica (`URTScreenHudWidgetBase::GetDockUnit`). Il divario dura al piu' un fotogramma — la scheda si rilascia al tick
	// dell'HUD e il dock riassegna lo slot a ogni frame — ed e' sicuro: nel frattempo il controller rifiuta di scrivere il piano, e l'hover di
	// un nemico senza voce `Live` lo scarta il suo stesso cancello (`FRTPlanningOverlayArbiter::GatherSkillHover`).
	//
	// ⛔ **Vincolo per chi cambia l'innesco del dock** (review di `#2989`): questa e' l'UNICA scrittura di
	// `BuiltForUnit`, quindi il dock deve richiamare `SetAction` dopo OGNI cambio di selezione. Oggi lo fa
	// a ogni frame. Un innesco a evento che scattasse solo quando cambia la VISTA non basterebbe: due unita'
	// con lo stesso kit hanno viste uguali, gli slot non verrebbero riassegnati, e ogni click legittimo
	// resterebbe rifiutato — con la sola riga di log a dirlo. Lo guardano `PIE-V01-DOCKTICK` e
	// `PIE-V01-DOCKREBUILD`.
	const ARTPlayerController* Proprietario = ResolveArmingController();
	BuiltForUnit = Proprietario ? Proprietario->GetDockUnit() : nullptr;

	// ⚠️ L'evento va per ULTIMO: e' il Blueprint che disegna, e disegna leggendo i tre campi qui sopra. Se
	// partisse prima, un'implementazione che chiama `GetResolvedIcon()` leggerebbe il catalogo del turno
	// PRECEDENTE — un difetto che a schermo somiglia a un ritardo di un frame invece che a un errore.
	// ── L'icona si risolve QUI, una volta per cambio azione, e non nel getter.
	//
	// 🔴 `ResolveIcon` logga le chiavi che non trova, ed e' cio' per cui esiste. Chiamarla da un property
	// binding la valuta a ogni frame: la seduta del 2026-09-11 ha prodotto 16 388 righe per quattro chiavi.
	// Il docstring di `GetResolvedIcon` prescriveva gia' «un evento, una volta per cambio azione» — questa
	// riga e' quella prescrizione resa vera, invece che affidata a chi scrive il grafo.
	//
	// 🔴 **Ma `SetAction` gira a OGNI FRAME** (il dock la chiama dal suo `Tick`: vedi il tooltip qui sotto), quindi
	// "qui" non basta a dire "una volta per cambio azione" — e' una volta per frame, e `ResolveIcon` loggava otto
	// avvisi per frame (`#3861`). Si ricalcola la RISOLUZIONE a ogni chiamata, senza log (un catalogo modificato mentre
	// si gioca si vede subito), e si scrive la warning UNA volta per chiave mancante.
	const FName IconId = GetIconId();
	CachedResolvedIcon = URTIconLibrary::ResolveIconQuiet(ReceivedCatalog, IconId);

	// Uno slot senza azione NON chiede un'icona: `GetIconId` restituisce `None` apposta, per non comporre una chiave a
	// vuoto, e dire "chiave sconosciuta" nominando `None` era l'altra meta' di `#3861`. Si mostra il missing-icon, come
	// prima, senza log. Risolta o senza azione, la prossima chiave mancante e' di nuovo una novita'.
	const URTIconCatalogData* Catalogo = ReceivedCatalog;
	if (CachedResolvedIcon.bResolved || IconId.IsNone())
	{
		bLoggedMissing = false;
	}
	else if (!bLoggedMissing || LoggedMissingIconId != IconId || LoggedMissingCatalog.Get() != Catalogo)
	{
		bLoggedMissing = true;
		LoggedMissingIconId = IconId;
		LoggedMissingCatalog = Catalogo;
		URTIconLibrary::LogUnresolvedIcon(IconId, TEXT("ActionSlot"));
	}

	// `#3499`: il tooltip si compone qui, ma si CONSEGNA solo quando cambia.
	// 🔴 **Il dock chiama `SetAction` a ogni frame**, dal suo grafo in `Tick`: consegnarlo ogni volta rifaceva
	// `SetToolTip`, cioe' un `SToolTip` nuovo a ogni frame, e Slate — che apre un tooltip solo se sotto il cursore
	// resta lo stesso per tutta l'attesa — non lo apriva mai. Visto in PIE il 2026-10-06: «non vedo tooltip».
	const FRTActionTooltipView Nuovo = URTHudViewModel::BuildActionTooltip(Action, bArmed);
	if (!URTHudViewModel::SameTooltip(Nuovo, TooltipView))
	{
		TooltipView = Nuovo;
		RefreshTooltip();
	}

	// Prima dell'evento: il Blueprint che volesse aggiungere qualcosa lo fa sopra cio' che il C++ ha gia' messo.
	RefreshLook();
	OnActionChanged();
}

void URTActionSlotWidget::RefreshTooltip()
{
	if (!TooltipView.IsValid())
	{
		SetToolTip(nullptr);
		SetToolTipText(FText::GetEmpty());
		++TooltipDeliveries;
		return;
	}
	if (TooltipClass)
	{
		if (!ActionTooltip || ActionTooltip->GetClass() != TooltipClass.Get())
		{
			// Col giocatore proprietario, o col mondo: e' l'idioma UMG di un tooltip. ⛔ Non con lo slot come
			// proprietario: richiede il suo `WidgetTree`, che uno slot senza Blueprint non ha (`ensure`).
			if (APlayerController* Proprietario = GetOwningPlayer())
			{
				ActionTooltip = CreateWidget<URTActionTooltipWidget>(Proprietario, TooltipClass);
			}
			else if (UWorld* Mondo = GetWorld())
			{
				ActionTooltip = CreateWidget<URTActionTooltipWidget>(Mondo, TooltipClass);
			}
		}
		if (ActionTooltip)
		{
			// Il widget si aggiorna SUL POSTO, e a Slate si consegna una volta sola: cosi' un tooltip gia' aperto
			// cambia testo senza chiudersi, per esempio quando la ricarica scala di un turno.
			ActionTooltip->SetView(TooltipView);
			if (GetToolTip() != ActionTooltip)
			{
				SetToolTip(ActionTooltip);
				++TooltipDeliveries;
			}
			return;
		}
	}
	// Il ripiego: senza un widget di tooltip, il testo semplice di UMG. ⚠️ Un widget gia' assegnato si toglie,
	// altrimenti vincerebbe sul testo e mostrerebbe la vista di prima.
	SetToolTip(nullptr);
	SetToolTipText(URTHudViewModel::ComposeTooltipText(TooltipView));
	++TooltipDeliveries;
}

void URTActionTooltipWidget::SetView(const FRTActionTooltipView& InView)
{
	View = InView;
	const auto Scrivi = [](UTextBlock* Porta, const FText& Testo, bool bCollassaSeVuoto)
	{
		if (!Porta)
		{
			return;
		}
		Porta->SetText(Testo);
		if (bCollassaSeVuoto)
		{
			Porta->SetVisibility(Testo.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
		}
	};
	Scrivi(TitleText, View.Title, /*bCollassaSeVuoto=*/ false);
	// Il compromesso della variante va sotto la frase, nello stesso testo: e' prosa come lei, e un widget senza una porta
	// sua lo mostra lo stesso (#3419).
	const FText Frase = View.Variant.IsEmpty() ? View.Description
		: (View.Description.IsEmpty() ? View.Variant
			: FText::Format(INVTEXT("{0}\n{1}"), View.Description, View.Variant));
	Scrivi(DescriptionText, Frase, /*bCollassaSeVuoto=*/ true);
	Scrivi(LinesText, GetLinesText(), /*bCollassaSeVuoto=*/ true);
	Scrivi(ReasonText, View.Reason, /*bCollassaSeVuoto=*/ true);
	OnViewChanged();
}

FText URTActionTooltipWidget::GetLinesText() const
{
	TArray<FString> Righe;
	for (const FRTActionTooltipLine& Line : View.Lines)
	{
		Righe.Add(FString::Printf(TEXT("%s  %s"), *Line.Label.ToString(), *Line.Value.ToString()));
	}
	return FText::FromString(FString::Join(Righe, TEXT("\n")));
}

URTActionSlotWidget::URTActionSlotWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	// I colori vengono dai token di §32 ([D-489], #3610), non da esadecimali scritti qui: prima di #3610 questo
	// costruttore era una copia a mano della palette, e un colore cambiato in §32 non lo raggiungeva.
	using T = ERTUIToken;
	const auto C = [](const ERTUIToken Token) { return URTUIPalette::ColorFor(Token); };

	// [D-233] per le macro-fasi, §32 per la reazione. ⛔ `Cleanup` NON ha una voce: ha un'etichetta e non un
	// colore ([D-232] §1), quindi la striscia si chiude e la fase la dice `PhaseLabelText`.
	PhaseColors.Add(ERTActionPhaseMark::Prep, C(T::Phase_Prep));
	PhaseColors.Add(ERTActionPhaseMark::Dash, C(T::Phase_Dash));
	PhaseColors.Add(ERTActionPhaseMark::Blast, C(T::Phase_Blast));
	PhaseColors.Add(ERTActionPhaseMark::Move, C(T::Phase_Move));
	PhaseColors.Add(ERTActionPhaseMark::Reaction, C(T::Violet));

	// `SPECIFICA-VISIVA.md` §3. Selected e Warning condividono l'ambra: li separa il secondo canale.
	const FLinearColor Neutro = C(T::Frame_Mid);
	const FLinearColor Ambra = C(T::Amber);
	// Lo slot vuoto del mockup (`Main.dc.html`, «Difesa caratteristica, non assegnata»): contorno neutro pieno,
	// fondo trasparente, glifo e testo grigi. Il tratteggio del contorno resta escluso.
	FrameColors.Add(ERTActionSlotState::Empty, Neutro);
	FrameColors.Add(ERTActionSlotState::Available, Neutro);
	FrameColors.Add(ERTActionSlotState::Selected, Ambra);
	FrameColors.Add(ERTActionSlotState::Planned, Ambra);
	// #3498 — `sorgente-mockup/Main.dc.html`: la ricarica ha un contorno piu' spento del neutro.
	FrameColors.Add(ERTActionSlotState::Cooldown, C(T::Frame_Off));
	FrameColors.Add(ERTActionSlotState::Unavailable, C(T::Frame_Off));
	FrameColors.Add(ERTActionSlotState::Invalid, C(T::Red));
	FrameColors.Add(ERTActionSlotState::Warning, Ambra);

	const FLinearColor FondoAlto = C(T::BG_Raised);
	const FLinearColor FondoBasso = C(T::BG_Panel);
	FillColors.Add(ERTActionSlotState::Empty, FLinearColor::Transparent);
	FillColors.Add(ERTActionSlotState::Available, FondoAlto);
	FillColors.Add(ERTActionSlotState::Selected, C(T::BG_Selected));
	FillColors.Add(ERTActionSlotState::Planned, FondoAlto);
	FillColors.Add(ERTActionSlotState::Cooldown, FondoBasso);
	FillColors.Add(ERTActionSlotState::Unavailable, FondoBasso);
	FillColors.Add(ERTActionSlotState::Invalid, C(T::BG_Invalid));
	FillColors.Add(ERTActionSlotState::Warning, FondoAlto);

	for (const ERTActionSlotState Spesso : { ERTActionSlotState::Selected, ERTActionSlotState::Planned,
		ERTActionSlotState::Invalid, ERTActionSlotState::Warning })
	{
		FrameWidths.Add(Spesso, 2.f);
	}
	for (const ERTActionSlotState Sottile : { ERTActionSlotState::Empty, ERTActionSlotState::Available,
		ERTActionSlotState::Cooldown, ERTActionSlotState::Unavailable })
	{
		FrameWidths.Add(Sottile, 1.f);
	}

	const FLinearColor Chiaro = C(T::Text_Primary);
	const FLinearColor Spento = C(T::Icon_Cooldown);
	const FLinearColor Grigio = C(T::Text_Secondary);
	IconTints.Add(ERTActionSlotState::Empty, Grigio);
	IconTints.Add(ERTActionSlotState::Available, Chiaro);
	IconTints.Add(ERTActionSlotState::Selected, Ambra);
	IconTints.Add(ERTActionSlotState::Planned, Chiaro);
	IconTints.Add(ERTActionSlotState::Cooldown, Spento);
	IconTints.Add(ERTActionSlotState::Unavailable, Neutro); // `Stati.dc.html`: piu' chiaro della ricarica
	IconTints.Add(ERTActionSlotState::Invalid, Chiaro);
	IconTints.Add(ERTActionSlotState::Warning, Chiaro);

	// Il nome si spegne dove lo slot non si puo' usare, e resta chiaro dove e' una scelta — armata o pianificata.
	const FLinearColor NomeSpento = C(T::Text_Disabled);
	for (const ERTActionSlotState Chiara : { ERTActionSlotState::Available, ERTActionSlotState::Selected,
		ERTActionSlotState::Planned, ERTActionSlotState::Invalid, ERTActionSlotState::Warning })
	{
		NameTints.Add(Chiara, Chiaro);
	}
	NameTints.Add(ERTActionSlotState::Cooldown, NomeSpento);
	NameTints.Add(ERTActionSlotState::Unavailable, NomeSpento);
	NameTints.Add(ERTActionSlotState::Empty, Grigio);

	UnavailableStripColor = Neutro;
	PhaseLabelColor = Grigio;
	ReactionLabelColor = C(T::Violet_Light);
	SelectedBarColor = Ambra;

	ReactionArmedFill = C(T::BG_Reaction);
	ReactionArmedFrame = C(T::Violet);
	ReactionArmedIcon = C(T::Violet_Light);
}

FText URTActionSlotWidget::GroupHeaderFor(ERTActionGroup Group)
{
	switch (Group)
	{
	case ERTActionGroup::Common: return NSLOCTEXT("RTActionSlot", "GroupCommon", "COMUNI");
	case ERTActionGroup::Base:   return NSLOCTEXT("RTActionSlot", "GroupBase", "BASE");
	case ERTActionGroup::Kit:
	case ERTActionGroup::None:   // una posizione vuota si legge col Kit (`OrderForReading`)
		break;
	}
	return NSLOCTEXT("RTActionSlot", "GroupKit", "KIT");
}

FName URTActionSlotWidget::IndicatorNameFor(ERTActionSlotState State)
{
	switch (State)
	{
	case ERTActionSlotState::Selected:    return TEXT("SelectedBar");
	case ERTActionSlotState::Planned:     return TEXT("PlannedCorner");
	case ERTActionSlotState::Cooldown:    return TEXT("CooldownText");
	case ERTActionSlotState::Unavailable: return TEXT("UnavailableHatch");
	case ERTActionSlotState::Invalid:     return TEXT("InvalidMark");
	case ERTActionSlotState::Warning:     return TEXT("WarningMark");
	case ERTActionSlotState::Empty:
	case ERTActionSlotState::Available:
		break;
	}
	return NAME_None;
}

void URTActionSlotWidget::EnsurePlannedCountText()
{
	if (PlannedCountText || bPlannedCountMountFailed)
	{
		return; // dichiarato dall'asset, gia' costruito, o senza un posto (detto una volta)
	}
	if (WidgetTree == nullptr)
	{
		WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"), RF_Transient);
	}
	UPanelWidget* Pannello = PlannedCorner ? PlannedCorner->GetParent() : nullptr;
	if (Pannello == nullptr && HotkeyText)
	{
		Pannello = HotkeyText->GetParent();
	}
	if (Pannello == nullptr)
	{
		Pannello = Cast<UPanelWidget>(WidgetTree->RootWidget);
	}
	if (Pannello == nullptr)
	{
		bPlannedCountMountFailed = true;
		if (WidgetTree->RootWidget != nullptr)
		{
			UE_LOG(LogRT, Warning, TEXT("[RT] Slot: nessun pannello per il contatore del piano (la radice e' un %s): non montato"),
				*WidgetTree->RootWidget->GetClass()->GetName());
		}
		return;
	}
	UTextBlock* Contatore = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("PlannedCountText"));
	FSlateFontInfo Carattere = HotkeyText ? HotkeyText->GetFont() : Contatore->GetFont();
	if (HotkeyText == nullptr)
	{
		Carattere.Size = 12;
	}
	Contatore->SetFont(Carattere);
	Contatore->SetVisibility(ESlateVisibility::Collapsed);
	UPanelSlot* Posto = Pannello->AddChild(Contatore);
	// ⚠️ Un pannello a un figlio solo (un `Border`, un `SizeBox`) gia' pieno rifiuta il secondo: senza il posto il contatore sarebbe un
	// orfano mai disegnato, con la visibilita' scritta a ogni `SetAction` (revisione di #4159).
	if (Posto == nullptr)
	{
		bPlannedCountMountFailed = true;
		UE_LOG(LogRT, Warning, TEXT("[RT] Slot: il pannello %s non accetta il contatore del piano: non montato"),
			*Pannello->GetClass()->GetName());
		return;
	}
	PlannedCountText = Contatore;
	// In alto a destra, ma A SINISTRA dell'angolo di `Planned` (18 px nell'asset) e delle marche di `Invalid` e `Warning`, che stanno
	// nello stesso angolo: sopra di loro il numero si confonderebbe con il segno dello stato (revisione di #4159).
	if (UOverlaySlot* InOverlay = Cast<UOverlaySlot>(Posto))
	{
		InOverlay->SetHorizontalAlignment(HAlign_Right);
		InOverlay->SetVerticalAlignment(VAlign_Top);
		InOverlay->SetPadding(FMargin(0.f, 0.f, PlannedCountRightInset, 0.f));
	}
	else if (UCanvasPanelSlot* InCanvas = Cast<UCanvasPanelSlot>(Posto))
	{
		InCanvas->SetAnchors(FAnchors(1.f, 0.f));
		InCanvas->SetAlignment(FVector2D(1.f, 0.f));
		InCanvas->SetPosition(FVector2D(-PlannedCountRightInset, 0.f));
		InCanvas->SetAutoSize(true);
	}
}

void URTActionSlotWidget::RefreshLook()
{
	const ERTActionSlotState Stato = URTHudViewModel::ResolveSlotState(Action, bArmed);

	if (PhaseStrip)
	{
		const FLinearColor* Colore = PhaseColors.Find(Action.PhaseMark);
		PhaseStrip->SetVisibility(Colore ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		if (Colore)
		{
			// `Stati.dc.html`: indisponibile perde il colore della fase, in ricarica lo tiene attenuato.
			FLinearColor Striscia = Stato == ERTActionSlotState::Unavailable ? UnavailableStripColor : *Colore;
			if (Stato == ERTActionSlotState::Cooldown)
			{
				Striscia.A *= CooldownStripOpacity;
			}
			PhaseStrip->SetBrushColor(Striscia);
		}
	}
	if (PhaseLabelText)
	{
		PhaseLabelText->SetText(Action.PhaseLabel);
		PhaseLabelText->SetColorAndOpacity(FSlateColor(
			Action.Slot == ERTActionSlot::Reaction ? ReactionLabelColor : PhaseLabelColor));
		PhaseLabelText->SetVisibility(Action.PhaseLabel.IsEmpty()
			? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}
	// 🔑 Una reazione armata ha la propria resa: lo stato e' lo stesso, il colore no (#3498).
	// ⚖️ **E' la resa dello SLOT `Reaction`, non `URTCatalogLibrary::ArmsReaction`** (`#3628`, decisione d'autore del
	// 2026-10-11): l'Overwatch occupa lo slot principale e ha la resa di una principale selezionata. Il viola della
	// reazione armata per qualunque canale e' il chip `REAZ.` del roster ([D-478]).
	const bool bReazioneArmata = Stato == ERTActionSlotState::Selected && Action.Slot == ERTActionSlot::Reaction;
	if (StateFrame)
	{
		const FLinearColor* Contorno = FrameColors.Find(Stato);
		if (StateFrame->Background.DrawAs == ESlateBrushDrawType::RoundedBox)
		{
			// #3498: il fondo e' il colore del brush, il contorno sta nelle sue OutlineSettings.
			FSlateBrush Brush = StateFrame->Background;
			if (Contorno)
			{
				Brush.OutlineSettings.Color = FSlateColor(bReazioneArmata ? ReactionArmedFrame : *Contorno);
			}
			if (const float* Spessore = FrameWidths.Find(Stato))
			{
				Brush.OutlineSettings.Width = *Spessore;
			}
			StateFrame->SetBrush(Brush);
			if (const FLinearColor* Fondo = FillColors.Find(Stato))
			{
				StateFrame->SetBrushColor(bReazioneArmata ? ReactionArmedFill : *Fondo);
			}
		}
		else if (Contorno)
		{
			// Un `Border` a texture: un colore solo, quello del bordo — la resa di prima di #3498.
			StateFrame->SetBrushColor(bReazioneArmata ? ReactionArmedFrame : *Contorno);
		}
	}

	if (HotkeyText)
	{
		HotkeyText->SetText(Action.HotkeyLabel);
	}
	if (HotkeyBadge)
	{
		HotkeyBadge->SetVisibility(Action.HotkeyLabel.IsEmpty()
			? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}
	if (ActionNameText)
	{
		ActionNameText->SetText(Action.DisplayName);
		if (const FLinearColor* Tinta = NameTints.Find(Stato))
		{
			ActionNameText->SetColorAndOpacity(FSlateColor(*Tinta));
		}
	}
	if (GroupHeaderText)
	{
		GroupHeaderText->SetText(GroupHeaderFor(Action.Group));
		// `Hidden` e non `Collapsed`: lo spazio resta, e la fila degli slot resta allineata.
		GroupHeaderText->SetVisibility(Action.bFirstOfGroup
			? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	}
	if (SelectedGlow)
	{
		SelectedGlow->SetVisibility(Stato == ERTActionSlotState::Selected && !bReazioneArmata
			? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
	if (GroupDivider)
	{
		GroupDivider->SetVisibility(Action.bGroupBreakBefore
			? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}

	// HUD-AP.5a (#4159): il contatore delle copie nel piano, da 2 in su, in qualunque stato (una seconda copia vietata e' `Invalid`, e il
	// numero dice quale e' la seconda). Ambra come il bordo di `Planned`.
	EnsurePlannedCountText();
	if (PlannedCountText)
	{
		const bool bConta = Action.PlannedCount >= 2;
		PlannedCountText->SetText(bConta
			? FText::Format(NSLOCTEXT("RTHud", "PlannedCount", "\u00d7{0}"), FText::AsNumber(Action.PlannedCount)) : FText::GetEmpty());
		PlannedCountText->SetVisibility(bConta ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		if (const FLinearColor* Ambra = FrameColors.Find(ERTActionSlotState::Planned))
		{
			PlannedCountText->SetColorAndOpacity(FSlateColor(*Ambra));
		}
	}

	// Un indicatore per stato, acceso solo nel proprio. `CooldownText` non e' qui: ha gia' il suo binding.
	const TPair<ERTActionSlotState, UWidget*> Indicatori[] = {
		{ ERTActionSlotState::Selected, SelectedBar },
		{ ERTActionSlotState::Planned, PlannedCorner },
		{ ERTActionSlotState::Unavailable, UnavailableHatch },
		{ ERTActionSlotState::Invalid, InvalidMark },
		{ ERTActionSlotState::Warning, WarningMark },
	};
	for (const TPair<ERTActionSlotState, UWidget*>& Voce : Indicatori)
	{
		if (Voce.Value)
		{
			Voce.Value->SetVisibility(Voce.Key == Stato
				? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		}
	}
	// La barra di Selected e' ambra, e viola su una reazione armata (`Main.dc.html`, `isReact`).
	const FLinearColor Barra = bReazioneArmata ? ReactionArmedFrame : SelectedBarColor;
	if (UBorder* BarraBordo = Cast<UBorder>(SelectedBar))
	{
		BarraBordo->SetBrushColor(Barra);
	}
	else if (UImage* BarraImmagine = Cast<UImage>(SelectedBar))
	{
		BarraImmagine->SetColorAndOpacity(Barra);
	}

	// Il separatore dei gruppi e' PADDING: un widget in piu' in `SlotBox` sposterebbe ogni `GetChildAt(i)`.
	// ⚠️ Si scrive SOLO il lato sinistro: gli altri tre restano quelli del Designer.
	if (UHorizontalBoxSlot* Posto = Cast<UHorizontalBoxSlot>(Slot))
	{
		FMargin Margine = Posto->GetPadding();
		Margine.Left = Action.bGroupBreakBefore ? GroupGap : ItemGap;
		Posto->SetPadding(Margine);
	}
}

void URTActionSlotWidget::SetArmingControllerForTest(ARTPlayerController* InController)
{
	ArmingControllerForTest = InController;
}

ARTPlayerController* URTActionSlotWidget::ResolveArmingController() const
{
	// L'iniezione dei test viene PRIMA, e solo perche' in gioco e' sempre nulla: senza un `ULocalPlayer`
	// — che una run headless non ha — `GetOwningPlayer()` resta nullo e il click non sarebbe verificabile
	// se non aprendo l'Editor. E' la stessa forma, con la stessa ragione misurata, di
	// `URTScreenHudWidgetBase::GetSelectedUnit()`.
	if (ARTPlayerController* Iniettato = ArmingControllerForTest.Get())
	{
		return Iniettato;
	}

	return Cast<ARTPlayerController>(GetOwningPlayer());
}

void URTActionSlotWidget::Activate()
{
	// ⛔ **Uno slot MAI assegnato porta `INDEX_NONE`, e `ArmKitAbility(INDEX_NONE)` DISARMA.** Senza questa
	// guardia un riquadro vuoto — o sopravvissuto alla ricostruzione della lista — spegnerebbe l'azione
	// armata da un altro. E' la guardia di `URTFastDecisionOptionWidget::Choose()` sul proprio proprietario,
	// tradotta sul dato che qui fa le veci del legame.
	//
	// ⚠️ Non e' un controllo di DISPONIBILITA': una posizione di kit vuota porta comunque il proprio indice
	// (`Cooldowns[i].AbilityIndex == i`, `#2987`) e passa di qui. A rifiutarla e' il core.
	//
	// ➕ **E nessun indice negativo arma niente** ([D-460], #3494): gli slot della struttura della barra senza
	// unita' portano `URTHudViewModel::IdleSlotIndex`, che non e' una posizione di kit.
	if (Action.AbilityIndex < 0)
	{
		return;
	}

	// 🔑 **L'indice, non l'azione, e la stessa porta del tasto.** `ArmKitAbility` prende un `int32` e delega
	// a `SelectAbilityForCurrent`: cooldown, slot reazione, self-target e input bloccato restano decisi in
	// un posto solo, e un click non puo' aggirare un controllo che il tasto rispetta.
	if (ARTPlayerController* PC = ResolveArmingController())
	{
		// 🔴 `#2989` — **uno slot costruito per un'altra unita' non arma, e non disarma.** L'indice che
		// questo slot porta e' una posizione del kit di `BuiltForUnit`: inoltrato dopo un cambio di
		// selezione armerebbe sulla nuova unita' un'azione che lo slot non ha mai mostrato, oppure — la
		// porta fa toggle — spegnerebbe quella che il giocatore aveva appena armato. Al frame dopo il dock
		// riassegna lo slot, e il click torna a valere.
		//
		// ⚠️ **Si dice, non si tace** (`#2986`): «ho cliccato e non e' successo niente» deve avere una riga.
		//
		// ➕ `#3748`: si confronta con il soggetto della BARRA, non con la selezione (`GetDockUnit`). Per lo slot del nemico fissato il confronto
		// passa, e a rifiutare l'armo e' il controller, con la sua riga e il suo perche' (`IsPlanningWriteBlocked`): **nessun rifiuto qui**, la
		// stessa porta del tasto e non una seconda. Il confronto serve all'altro verso: lo slot costruito per un nemico, con la barra tornata alla
		// selezione, cade qui e non arma l'unita' propria con una posizione di kit che non e' sua. ⚠️ Il testo della riga dice «la selezione»
		// anche quando l'unita' confrontata e' il soggetto della barra: e' la riga di `#2989`, invariata, e il nome fra apici e' quello vero.
		const ARTUnit* Selezionata = PC->GetDockUnit();
		if (BuiltForUnit.Get() != Selezionata)
		{
			UE_LOG(LogRT, Display,
				TEXT("[RT] click sullo slot %d ignorato: lo slot era stato costruito per '%s', la selezione e' '%s'"),
				Action.AbilityIndex, *GetNameSafe(BuiltForUnit.Get()), *GetNameSafe(Selezionata));
			return;
		}

		PC->ArmKitAbility(Action.AbilityIndex);
	}
}

void URTActionSlotWidget::HoverBegin()
{
	// Le stesse guardie di `Activate()`: uno slot mai assegnato, o con un indice che non e' una posizione di kit, non segnala.
	if (Action.AbilityIndex < 0)
	{
		return;
	}
	if (ARTPlayerController* PC = ResolveArmingController())
	{
		// Uno slot costruito per un'altra unita' non e' lo slot di chi si comanda: la posizione di kit di un'altra unita' e'
		// un'altra azione. Qui si TACE (a differenza del click): l'hover e' un passaggio del cursore, non un gesto, e una riga
		// di log a ogni slot attraversato sarebbe rumore.
		//
		// ➕ `#3748`: l'unita' dell'hover e' il soggetto della BARRA (`GetDockUnit`), che con la barra in sola lettura e' il nemico fissato. La
		// portata e il cancello `Live` li decide l'arbitro delle aree del controller (`FRTPlanningOverlayArbiter::GatherSkillHover`): lo slot dice quale skill di quale unita', e basta.
		const ARTUnit* Soggetto = PC->GetDockUnit();
		if (Soggetto != nullptr && BuiltForUnit.Get() == Soggetto)
		{
			PC->SetSkillHover(Soggetto, Action.AbilityIndex);
			HoverRegisteredUnit = Soggetto;
			HoverRegisteredIndex = Action.AbilityIndex;
		}
	}
}

void URTActionSlotWidget::HoverEnd()
{
	// Uno slot che non ha registrato niente non ha niente da spegnere: nemmeno l'hover di un altro slot.
	if (HoverRegisteredIndex == INDEX_NONE)
	{
		return;
	}
	const ARTUnit* RegisteredUnit = HoverRegisteredUnit.Get();
	const int32 RegisteredIndex = HoverRegisteredIndex;
	HoverRegisteredUnit.Reset();
	HoverRegisteredIndex = INDEX_NONE;
	if (ARTPlayerController* PC = ResolveArmingController())
	{
		// Spegne solo il PROPRIO hover, quello registrato all'ingresso: l'uscita da questo slot puo' arrivare dopo l'ingresso nel
		// successivo, e lo slot puo' essere stato riassegnato dal dock nel frattempo.
		PC->ClearSkillHover(RegisteredUnit, RegisteredIndex);
	}
}

void URTActionSlotWidget::NativeOnMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	Super::NativeOnMouseEnter(InGeometry, InMouseEvent);
	HoverBegin();
}

void URTActionSlotWidget::NativeOnMouseLeave(const FPointerEvent& InMouseEvent)
{
	Super::NativeOnMouseLeave(InMouseEvent);
	HoverEnd();
}

FRTIconResolution URTActionSlotWidget::GetResolvedIcon() const
{
	// ⚠️ **Rende la cache e non ricalcola**: e' sicuro chiamarla da un binding, che e' esattamente cio' che
	// il Blueprint fa. La risoluzione — e il suo log — avvengono in `SetAction`.
	return CachedResolvedIcon;
}

void URTActionSlotWidget::ApplyResolvedIconTo(UImage* Target)
{
	if (Target == nullptr)
	{
		// Il grafo puo' chiamarla prima che il widget sia costruito. Non e' un errore da segnalare: e'
		// l'ordine di montaggio, e `OnActionChanged` tornera' a passare quando l'`UImage` esiste.
		return;
	}

	// 🔴 **`LoadSynchronous` e non `Get`, ed e' TUTTO il difetto di `#3178`.** Il grafo usava
	// `Resolve Soft Reference`, che e' `Get()`: rende `nullptr` se l'asset non e' gia' in memoria, e a
	// schermo restava il brush di default. Nessuno caricava la texture, e nessuno se ne accorgeva perche'
	// la CHIAVE si risolveva: `ResolveIcon` non aveva niente da logare.
	// #3498: la tinta per stato, PRIMA dell'uscita sulla texture — uno slot senza glifo e' comunque tinto.
	{
		const ERTActionSlotState Stato = URTHudViewModel::ResolveSlotState(Action, bArmed);
		// Lo SLOT `Reaction`, come la cornice qui sopra (`#3628`).
		const bool bReazioneArmata = Stato == ERTActionSlotState::Selected && Action.Slot == ERTActionSlot::Reaction;
		if (const FLinearColor* Tinta = IconTints.Find(Stato))
		{
			Target->SetColorAndOpacity(bReazioneArmata ? ReactionArmedIcon : *Tinta);
		}
	}

	UTexture2D* Texture = CachedResolvedIcon.Asset.LoadSynchronous();

	if (Texture == nullptr)
	{
		// ⛔ **Questo ramo non e' il ripiego per una chiave sconosciuta** — quello lo decide `ResolveIcon`,
		// che logga e rende `MissingIcon`. Qui siamo oltre: il catalogo ha dato un asset e l'asset non si
		// carica. Va detto, perche' prima era silenzioso ed e' il motivo per cui `#3178` e' costata una
		// seduta a schermo per essere vista.
		UE_LOG(LogRT, Warning,
			TEXT("Icona non caricabile: '%s' richiesta da 'ActionSlot' — il catalogo la dichiara ma ")
			TEXT("l'asset non si carica. Lo slot resta senza glifo."),
			*CachedResolvedIcon.Asset.ToString());
		return;
	}

	// `bMatchSize = false`: la dimensione la decide il layout dello slot, non la texture. E' lo stesso
	// argomento che il grafo passava, e cambiarlo qui farebbe saltare il dock a schermo.
	Target->SetBrushFromTexture(Texture, /*bMatchSize=*/ false);
}

FName URTActionSlotWidget::GetIconId() const
{
	// Un'azione senza `ActionId` — quelle create in codice prima del motore azioni — non ha icona, e
	// restituire `None` e' meglio di comporre `UI.Icon.` a vuoto: la risoluzione direbbe «chiave sconosciuta»
	// nominando una chiave che nessuno ha mai dichiarato.
	if (Action.ActionId.IsNone())
	{
		return NAME_None;
	}

	// 🔑 **Le due chiavi arrivano dalla VISTA, non si compongono qui.** E' la disciplina gia' dichiarata per
	// i badge di stato (`RTHudViewModel.h`): *«porta l'`IconId` e non lascia che sia chi disegna a comporlo»*,
	// perche' comporla nel widget sarebbe una seconda verita' sulla stessa regola. Qui lo slot **sceglie**
	// fra due chiavi gia' derivate, e la derivazione resta in `URTIconLibrary`.
	// ⚠️ **La vista puo' non portarla**: una `FRTAbilityCooldownView` costruita fuori da
	// `BuildAbilityCooldowns` — un test, un grafo — avrebbe `IconId` vuoto, e leggere solo quel campo
	// toglierebbe l'icona a chiunque non passi dal costruttore canonico. La chiave PREFERITA dipende dal solo
	// `ActionId`, quindi si ricava lo stesso; e' il RIPIEGO che richiede il `Def`, e quello resta nella vista.
	const FName Preferred = Action.IconId.IsNone()
		? URTIconLibrary::MakeActionIconId(Action.ActionId)
		: Action.IconId;
	if (Preferred.IsNone())
	{
		return NAME_None;
	}

	// ── Ripiego, finche' l'asset proprio non e' disegnato: l'icona della core da cui l'azione deriva.
	//
	// ⚠️ **Si CHIEDE al catalogo con una query pura, e non si prova `ResolveIcon`**: quella logga, e provarla
	// emetterebbe una warning ogni volta che il ripiego funziona — rumore al posto della diagnostica.
	// ⛔ **`ReceivedCatalog` assente non e' «nessuna icona»**: e' un widget nato prima del catalogo, e allora
	// si torna la preferita — sara' `ResolveIcon` a dire che non c'e' nulla da risolvere, nominando il consumer.
	if (ReceivedCatalog != nullptr
		&& !URTIconLibrary::CatalogHasIcon(ReceivedCatalog, Preferred)
		&& !Action.FallbackIconId.IsNone())
	{
		return Action.FallbackIconId;
	}

	return Preferred;
}

FText URTActionSlotWidget::GetActionLine() const
{
	// Un inoltro, e la riga sopra e' il contratto: comporre qui sarebbe il secondo produttore della stessa
	// stringa. `ComposeAbilityLine` sa gia' che il numero e' 1-based perche' e' il TASTO che il giocatore
	// preme, e non l'indice del kit — e il dock mostra solo il kit numerato (`BuildAbilityCooldowns`), quindi
	// quel numero e' davvero il tasto che arma questo slot. I cinque generici — `G` `B` `C` `X` `Z` di
	// `RTInputKeys::GenericHotkeys` — non passano da qui e non hanno bisogno di un ramo.
	return FText::FromString(ARTHUD::ComposeAbilityLine(Action, bArmed).Text);
}

// =====================================================================================================
// Fast decision — la finestra di reazione (CP 14.6, #166)
//
// ⚠️ **Quattro corpi che INOLTRANO, e nessuno che decide.** E' il punto: se qui comparisse un ramo che
// sceglie, la DoD di questo checkpoint — «nessuna logica di gioco nel widget» — sarebbe falsa nel file che
// esiste per renderla vera.
// =====================================================================================================

bool URTFastDecisionWidget::IsWindowOpen() const
{
	const URTReactionWindowViewModel* ViewModel = GetReactionWindow();
	return ViewModel && ViewModel->IsWindowOpen();
}

FRTReactionWindowView URTFastDecisionWidget::GetWindow() const
{
	// Senza view model la vista e' ai default, non «vuota da nascondere in Blueprint»: e' la stessa forma che
	// `FilterWindowForTeam` da' a un avversario, e tenerne una sola significa che il widget non ha un ramo in
	// cui distinguere «non ho il contesto» da «non devo sapere».
	const URTReactionWindowViewModel* ViewModel = GetReactionWindow();
	return ViewModel ? ViewModel->GetWindow() : FRTReactionWindowView();
}

float URTFastDecisionWidget::GetRemainingSeconds() const
{
	// `-1.f` e non `0.f`, come il view model e come `FRTMatchHeaderView::PlanningSecondsRemaining`: zero
	// direbbe «scaduta adesso», che e' un'altra cosa da «non ce n'e' una».
	const URTReactionWindowViewModel* ViewModel = GetReactionWindow();
	return ViewModel ? ViewModel->GetRemainingSeconds() : -1.f;
}

void URTFastDecisionWidget::ChooseOption(int32 OptionIndex)
{
	// La scelta per indice vive nel view model ([D-491], #3615): ci passa anche il tasto del kit con la finestra
	// aperta, e il gate — vista riletta, indice fuori range che non inoltra niente — e' uno solo per i due canali.
	if (URTReactionWindowViewModel* ViewModel = GetReactionWindow())
	{
		ViewModel->ChooseOption(OptionIndex);
	}
}

int32 URTFastDecisionWidget::GetOptionCount() const
{
	return GetWindow().Options.Num();
}

URTFastDecisionOptionWidget* URTFastDecisionWidget::MakeOptionWidget(
	TSubclassOf<URTFastDecisionOptionWidget> OptionClass, int32 OptionIndex)
{
	if (!OptionClass)
	{
		UE_LOG(LogRT, Warning,
			TEXT("[RT] FastDecision: nessuna classe per il bottone dell'opzione %d — nessun widget creato."),
			OptionIndex);
		return nullptr;
	}

	// 🔑 **Si rilegge la vista invece di fidarsi di quella con cui il grafo ha iniziato il ciclo.**
	// `GetWindow()` rende i default appena l'identita' cambia, quindi un `ForEach` sopravvissuto alla
	// chiusura della finestra trova `Options` vuoto e cade nel ramo qui sotto invece di costruire bottoni
	// per una domanda che non c'e' piu'.
	const FRTReactionWindowView Window = GetWindow();
	if (!Window.Options.IsValidIndex(OptionIndex))
	{
		UE_LOG(LogRT, Warning,
			TEXT("[RT] FastDecision: opzione %d fuori range (%d disponibili) — nessun bottone creato."),
			OptionIndex, Window.Options.Num());
		return nullptr;
	}

	// 🔴 **NON `CreateWidget(this, ...)`, e la ragione e' misurata.** Quella forma pretende che il
	// genitore abbia un `WidgetTree` — `UUserWidget.cpp:2708`, `ensure(ParentUserWidget && ...->WidgetTree)`
	// — e un'istanza C++ costruita con `NewObject` non ce l'ha: l'albero arriva dalla classe generata dal
	// Blueprint. In partita l'ensure non scatta; in una run headless si', e la funzione sarebbe verificabile
	// solo aprendo l'Editor. Trovato dal test, non previsto.
	//
	// ⚠️ **Il proprietario resta quello giusto quando c'e'**: il bottone appartiene al giocatore che
	// possiede la finestra, e solo in sua assenza si ripiega sul mondo. Il ripiego non e' una scorciatoia di
	// test — e' anche il caso di un HUD creato prima che il `PlayerController` locale esista, che
	// `AcquireMatchContext` documenta come percorso normale per qualche frame.
	URTFastDecisionOptionWidget* Bottone = nullptr;
	if (APlayerController* Proprietario = GetOwningPlayer())
	{
		Bottone = CreateWidget<URTFastDecisionOptionWidget>(Proprietario, OptionClass);
	}
	else if (UWorld* Mondo = GetWorld())
	{
		Bottone = CreateWidget<URTFastDecisionOptionWidget>(Mondo, OptionClass);
	}
	if (!Bottone)
	{
		return nullptr;
	}

	// ⛔ **Qui, e non nel grafo, si decide quale opzione e' la SICURA.** `SafeResponse` la NOMINA; nel
	// `Brace` si chiama `Hold Ground`, non `HOLD`. Un grafo che cercasse la parola sarebbe corretto oggi e
	// sbagliato con la prima finestra che non e' un Overwatch.
	const bool bSicura = Window.Options[OptionIndex].Response == Window.SafeResponse;
	Bottone->SetOption(this, Window, OptionIndex, bSicura);
	return Bottone;
}

ESlateVisibility URTFastDecisionWidget::GetWindowVisibility() const
{
	// 🔑 **`IsWindowOpen()`, e non `GetRemainingSeconds() > 0`.** Sono due orologi: il residuo scorre col
	// `Tick` dell'Actor, il widget disegna col proprio, e il numero tocca lo zero PRIMA che la finestra si
	// chiuda. Un binding costruito sul numero farebbe sparire il prompt mentre il gioco aspetta ancora.
	return IsWindowOpen() ? ESlateVisibility::Visible : ESlateVisibility::Collapsed;
}

FText URTFastDecisionWidget::GetCountdownText() const
{
	const float Remaining = GetRemainingSeconds();

	// Negativo significa «nessuna finestra» — la convenzione di `FRTMatchHeaderView::PlanningSecondsRemaining`
	// — e non «scaduta». Vuoto, non «0.0»: un numero senza domanda si legge come una domanda scaduta.
	if (Remaining < 0.f)
	{
		return FText::GetEmpty();
	}

	// ⚠️ **Il clamp e' sul BASSO e non serve al numero: serve al segno.** Fra l'ultimo tick dell'orologio
	// autorevole e la chiusura il residuo puo' essere di poco negativo, e `-0.1` a schermo sarebbe l'unico
	// momento in cui questo widget mostra qualcosa che il gioco non ha mai detto.
	FNumberFormattingOptions Format;
	Format.MinimumFractionalDigits = 1;
	Format.MaximumFractionalDigits = 1;
	return FText::AsNumber(FMath::Max(0.f, Remaining), &Format);
}

FText URTFastDecisionWidget::GetPromptText() const
{
	// ⛔ **Qui non si risolve un indice, e non si e' mai potuto**: il DTO porta un `TargetSnapshotIndex`,
	// non un id stabile, e risolverlo nel widget nominerebbe l'unita' sbagliata in ogni partita in cui
	// qualcuno e' gia' caduto.
	//
	// ✅ **Da `#3667` i nomi arrivano gia' scritti**: li risolve il turn manager nell'istante in cui costruisce
	// la vista, contro l'array in cui l'indice vale. Qui si legge il titolo composto con cio' che la vista
	// porta — «Guardia reattiva — Gadget» — e senza nomi resta «Reazione», come prima.
	RefreshWindowTexts();
	return CachedTitle;
}

FText URTFastDecisionWidget::GetSubtitleText() const
{
	RefreshWindowTexts();
	return CachedSubtitle;
}

void URTFastDecisionWidget::RefreshWindowTexts() const
{
	// 🔑 **Una composizione per FINESTRA, non per fotogramma.** `GetPromptText` e' un binding, e `RefreshLook`
	// gira a ogni tick: comporre li' vorrebbe dire copiare la vista e formattare due testi sessanta volte al
	// secondo per dire la stessa cosa. I testi di una finestra non cambiano finche' la finestra e' quella.
	//
	// ⚠️ La chiave e' l'identita' che il view model CHIEDE al manager, come in `PollWindowChanged` — ma e' una
	// chiave propria: quella consuma il cambio per ricostruire i bottoni, questa deve valere anche quando
	// nessuno fa girare il tick, come in una run headless.
	const URTReactionWindowViewModel* ViewModel = GetReactionWindow();
	const FString Corrente = (ViewModel && ViewModel->IsWindowOpen()) ? ViewModel->GetWindowId() : FString();
	if (Corrente == TextsWindowId)
	{
		return;
	}
	TextsWindowId = Corrente;
	if (Corrente.IsEmpty())
	{
		CachedTitle = FText::GetEmpty();
		CachedSubtitle = FText::GetEmpty();
		return;
	}
	const FRTReactionWindowView Finestra = ViewModel->GetWindow();
	CachedTitle = RTReactionResponseText::TitleFor(Finestra);
	CachedSubtitle = RTReactionResponseText::SubtitleFor(Finestra);
}

float URTFastDecisionWidget::GetCountdownFraction() const
{
	// Il gate e' l'apertura, come per la visibilita': il residuo puo' toccare lo zero prima che la finestra si
	// chiuda, e in quel frame la barra vuota e' giusta — una barra che sparisse no.
	if (!IsWindowOpen())
	{
		return -1.f;
	}
	const float Durata = GetWindow().WindowSeconds;
	if (Durata <= 0.f)
	{
		return -1.f; // una finestra senza durata non ha una frazione: meglio nessuna barra che una barra piena
	}
	return FMath::Clamp(GetRemainingSeconds() / Durata, 0.f, 1.f);
}

FText URTFastDecisionWidget::GetSafeOutcomeText() const
{
	if (!IsWindowOpen())
	{
		return FText::GetEmpty();
	}
	const FString Sicura = GetWindow().SafeResponse;
	if (Sicura.IsEmpty())
	{
		return FText::GetEmpty();
	}
	// Il nome lo da' la tabella delle risposte, la stessa del bottone: «HOLD» qui e «HOLD» sull'opzione
	// non possono divergere.
	return FText::Format(NSLOCTEXT("RefactorTactics", "FastDecisionSafeOutcome", "Allo scadere: {0}"),
		RTReactionResponseText::NameFor(Sicura));
}

void URTFastDecisionWidget::RefreshLook()
{
	using T = ERTUIToken;
	const auto C = [](const ERTUIToken Token) { return URTUIPalette::ColorFor(Token); };

	// La tavola E: fondo profondo, contorno bianco di 2 px, striscia viola delle reazioni.
	RTPaintFrame(WindowFrame, C(T::BG_Deep), C(T::White), 2.f);
	if (AccentStrip)
	{
		AccentStrip->SetBrushColor(C(T::Violet));
	}
	if (CountdownBar)
	{
		// Senza finestra la frazione e' negativa; la barra non ha un «meno di vuoto».
		CountdownBar->SetPercent(FMath::Max(0.f, GetCountdownFraction()));
		CountdownBar->SetFillColorAndOpacity(C(T::White));
	}
	if (SafeOutcomeText)
	{
		SafeOutcomeText->SetText(GetSafeOutcomeText());
		SafeOutcomeText->SetColorAndOpacity(FSlateColor(C(T::Text_Primary)));
	}
	if (SubtitleText)
	{
		// Il sottotitolo (`#3667`): che cosa ha fatto scattare la finestra. Senza una frase la riga si
		// toglie, invece di lasciare uno spazio vuoto sotto il titolo.
		const FText Sottotitolo = GetSubtitleText();
		SubtitleText->SetText(Sottotitolo);
		SubtitleText->SetColorAndOpacity(FSlateColor(C(T::Text_Secondary)));
		RTShowIf(SubtitleText, !Sottotitolo.IsEmpty());
	}
}

void URTFastDecisionWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	// ⚠️ Non e' un tick di gameplay e non decide nulla: e' presentazione che si accorge di un cambio. Come
	// il retry del contesto sulla base, `InDeltaTime` qui non viene nemmeno letto.
	if (PollWindowChanged())
	{
		// L'evento va per ULTIMO: `PollWindowChanged` ha gia' aggiornato `LastWindowId`, quindi il grafo
		// che ricostruisce legge lo stato della finestra NUOVA.
		OnWindowChanged();
	}
	RefreshLook();
}

bool URTFastDecisionWidget::PollWindowChanged()
{
	// 🔑 **L'identita' si CHIEDE al view model, non si deriva dalla vista.** `DeriveOpportunityId` e' un
	// formato con un solo produttore: ricomporlo qui ne creerebbe un secondo, ed e' esattamente cio' che il
	// view model ha gia' rifiutato di fare per se'.
	const URTReactionWindowViewModel* ViewModel = GetReactionWindow();

	// ⚠️ **Senza view model l'identita' e' VUOTA, non «invariata».** Un HUD che perde il proprio
	// proprietario deve ricostruire — cioe' svuotare i bottoni — non restare con quelli dell'ultima
	// finestra: e' lo stesso caso della finestra che si chiude.
	//
	// ⛔ E si legge l'id solo quando la finestra e' APERTA: `WindowOpportunityId` resta valorizzato anche
	// dopo una scadenza — e' `IsWindowOpen()` a confrontarlo con l'orologio autorevole. Leggerlo senza quel
	// gate terrebbe i bottoni di una finestra che il core ha gia' chiuso.
	const FString Corrente =
		(ViewModel && ViewModel->IsWindowOpen()) ? ViewModel->GetWindowId() : FString();

	if (Corrente == LastWindowId)
	{
		return false;
	}

	LastWindowId = Corrente;
	return true;
}

// =====================================================================================================
// Fast decision option — un bottone, il suo indice, e nient'altro
// =====================================================================================================

void URTFastDecisionOptionWidget::SetOption(URTFastDecisionWidget* InOwner, const FRTReactionWindowView& InWindow,
	int32 InIndex, bool bInIsSafe)
{
	Owner = InOwner;
	Option = InWindow.Options.IsValidIndex(InIndex) ? InWindow.Options[InIndex] : FRTReactionWindowOptionView();
	OptionIndex = InIndex;
	bIsSafeChoice = bInIsSafe;
	// 🔑 **La frase si compone ADESSO, con la finestra che crea il bottone** (`#3788`, review della PR #3791): l'`HOLD`
	// dell'Overwatch dice chi lascia passare, e quei nomi stanno sulle altre opzioni di QUESTA finestra.
	Description = RTReactionResponseText::DescriptionFor(Option, InWindow);

	// La resa della tavola E (#3634): le porte prima dell'evento, perche' il grafo che disegna le trovi gia' scritte.
	using T = ERTUIToken;
	const auto C = [](const ERTUIToken Token) { return URTUIPalette::ColorFor(Token); };
	RTPaintFrame(OptionFrame, C(T::BG_Raised), C(bIsSafeChoice ? T::Text_Primary : T::Frame_Mid),
		bIsSafeChoice ? 2.f : 1.f);
	if (KeyText)
	{
		KeyText->SetText(GetKeyLabel());
		KeyText->SetColorAndOpacity(FSlateColor(C(T::Text_Primary)));
	}
	if (DescriptionText)
	{
		DescriptionText->SetText(GetOptionDescription());
		DescriptionText->SetColorAndOpacity(FSlateColor(C(T::Text_Secondary)));
	}
	RTShowIf(SafeChoiceBadge, bIsSafeChoice);

	// ⚠️ Per ULTIMO, come `URTActionSlotWidget::SetAction`: il Blueprint disegna leggendo i campi qui sopra.
	OnOptionChanged();
}

FText URTFastDecisionOptionWidget::GetOptionLabel() const
{
	// ⚠️ **La stringa di risposta diventa un'etichetta e non torna piu' indietro.** E' l'unico punto in cui
	// `Response` attraversa il confine verso la presentazione, e lo fa come `FText`: da li' non si puo'
	// rimandare al core, perche' `Choose()` spedisce l'INDICE.
	//
	// ⛔ Nessuna traduzione e nessun abbellimento qui: `Response` e' un vocabolario del core
	// (`FIRE:<indice>`, `HOLD`, `Hold Ground`, le maneuver del profilo) e mapparlo su nomi leggibili e'
	// lavoro di contenuto, con una tabella e un owner. ✅ La tabella e' `RTReactionResponseText` ([D-491],
	// #3615): qui la si interroga, non la si ripete.
	return RTReactionResponseText::NameFor(Option.Response);
}

FText URTFastDecisionOptionWidget::GetOptionDescription() const
{
	// L'opzione INTERA e non la sola risposta (`#3667`): un `FIRE` porta il nome del bersaglio che il core
	// ha risolto, e la frase diventa «Attacca Ivrin». Le altre restano quelle della tabella.
	//
	// ➕ **E letta dentro la SUA finestra** (`#3788`, [D-411]): l'`HOLD` dell'Overwatch dice chi lascia passare per il
	// resto del turno. La frase l'ha composta `SetOption` con la finestra che ha creato il bottone; qui si restituisce.
	return Description;
}

FText URTFastDecisionOptionWidget::GetKeyLabel() const
{
	return RTInputKeys::ReactionOptionKeyLabel(OptionIndex);
}

void URTFastDecisionOptionWidget::Choose()
{
	// ⛔ **Fail-closed sul proprietario**: un'opzione staccata dalla propria finestra non risponde per
	// nessuno. Il caso non e' teorico — il grafo puo' tenere in vita un bottone oltre la ricostruzione.
	if (URTFastDecisionWidget* Finestra = Owner.Get())
	{
		// L'indice, non la risposta. Il gate della validita' resta in `ChooseOption`, che rilegge la vista.
		Finestra->ChooseOption(OptionIndex);
	}
}

// =====================================================================================================
// Chi e' stato costruito, e chi no
// =====================================================================================================

namespace
{
	/**
	 * Scende RICORSIVAMENTE. Ogni `UUserWidget` ha un `WidgetTree` suo e `ForEachWidget` non ci entra:
	 * senza questa discesa un `WBP_RT_ActionSlot` dentro il dock resterebbe invisibile, ed e' esattamente
	 * il caso che si voleva vedere.
	 *
	 * 🔴 **Ma due strade portano allo stesso widget, e senza la guardia qui sotto il rapporto CONTA
	 * DOPPIO.** Misurato in PIE il 2026-09-16: `ActionSlot: 20` con dieci slot in campo (`_23`..`_32`,
	 * elencati due volte ciascuno), `EventLog: 2` con un solo feed.
	 *
	 * La causa e' `UWidgetTree::ForWidgetAndChildren`, che **scende gia' da se'** nei named slot del widget
	 * che incontra: una `WBP_RT_HudZone` e' un `UUserWidget` con un `NamedSlot Content`, quindi camminare
	 * l'albero della RADICE emette gia' il suo inquilino. Poi questa ricorsione entra anche nel
	 * `WidgetTree` della zona e lo emette una seconda volta. Si vede nella forma dell'output: le `Zone_*`
	 * compaiono una volta, i loro inquilini due.
	 *
	 * ⚠️ **Non e' cosmesi.** Un diagnostico che dice «20» quando sono dieci manda a cercare widget che non
	 * esistono, ed e' il contrario di cio' per cui il rapporto esiste. Ha gia' prodotto un dato da
	 * rileggere: la seduta `U49` annoto' `EventLog: 1` e oggi si legge `2` — stesso widget, non uno in piu'.
	 *
	 * ⚠️ `Contains` e non un `TSet` parallelo: l'albero del §4.1 sono decine di widget, e una seconda
	 * struttura da tenere allineata a `Fuori` e' un modo in piu' di sbagliare per un guadagno che qui non
	 * si misura. L'ordine di prima visita resta quello del rapporto.
	 */
	void RTRaccogliWidgetInnestati(const UUserWidget* Radice, TArray<const UUserWidget*>& Fuori)
	{
		if (Radice == nullptr || Radice->WidgetTree == nullptr)
		{
			return;
		}

		Radice->WidgetTree->ForEachWidget([&Fuori](UWidget* Widget)
		{
			if (const UUserWidget* Innestato = Cast<UUserWidget>(Widget))
			{
				// La guardia copre anche la RICORSIONE, non solo la riga: reincamminare l'albero di un
				// widget gia' visto rifarebbe lo stesso giro un livello piu' sotto.
				if (Fuori.Contains(Innestato))
				{
					return;
				}

				Fuori.Add(Innestato);
				RTRaccogliWidgetInnestati(Innestato, Fuori);
			}
		});
	}
}

TArray<FString> URTTacticalHUDWidget::ComposeMountReport(const UUserWidget* Radice)
{
	TArray<FString> Righe;

	if (Radice == nullptr)
	{
		Righe.Add(TEXT("Screen HUD 4.1: nessuna radice, non c'e' albero da camminare"));
		return Righe;
	}

	TArray<const UUserWidget*> Innestati;
	RTRaccogliWidgetInnestati(Radice, Innestati);

	Righe.Add(FString::Printf(TEXT("Screen HUD 4.1 - albero costruito di '%s': %d widget innestati"),
		*Radice->GetName(), Innestati.Num()));

	for (const UUserWidget* Widget : Innestati)
	{
		Righe.Add(FString::Printf(TEXT("  costruito: '%s' (%s)"),
			*Widget->GetName(), *Widget->GetClass()->GetName()));
	}

	// ⚠️ **Gli attesi sono le CLASSI C++, non i nomi degli asset.** Un `.uasset` rinominato continuerebbe a
	// rispondere; un widget sostituito da un segnaposto che ne porta il nome, no. E' la stessa distinzione
	// che `NoNodeWearsTheNameOfAWidgetWithoutBeingOne` fa sull'albero progettato.
	struct FAtteso
	{
		const TCHAR* Nome;
		UClass* Classe;
	};

	const FAtteso Attesi[] =
	{
		{ TEXT("TurnHeader"),        URTTurnHeaderWidget::StaticClass() },
		{ TEXT("TeamRoster"),        URTTeamRosterWidget::StaticClass() },
		{ TEXT("SelectedUnitPanel"), URTSelectedUnitPanelWidget::StaticClass() },
		{ TEXT("ActionDock"),        URTActionDockWidget::StaticClass() },
		{ TEXT("ActionSlot"),        URTActionSlotWidget::StaticClass() },
		{ TEXT("EventLog"),          URTPlayerEventLogWidget::StaticClass() },
	};

	for (const FAtteso& Atteso : Attesi)
	{
		int32 Quanti = 0;
		for (const UUserWidget* Widget : Innestati)
		{
			if (Widget && Widget->IsA(Atteso.Classe))
			{
				++Quanti;
			}
		}

		Righe.Add(FString::Printf(TEXT("  %s %s: %d"),
			Quanti > 0 ? TEXT("[ok]   ") : TEXT("[MANCA]"), Atteso.Nome, Quanti));
	}

	return Righe;
}

void URTTacticalHUDWidget::NativeConstruct()
{
	Super::NativeConstruct();

	// ⚠️ **Fotografia AL MONTAGGIO: non e' l'albero a regime**, e le due cose possono divergere. Per
	// l'albero vivo, a partita avviata: `rt.Debug.ScreenHud`.
	//
	// 🔴 **La distinzione e' costata un equivoco, e va raccontata perche' era nel verso opposto a quello
	// che sembrava.** Durante `U49`, il 2026-09-10, questo dump ha detto `[MANCA] ActionSlot: 0` e la prima
	// spiegazione fu «li crea il grafo del dock DOPO la radice, e' solo il timing». **Falsa**: il `.uasset`
	// di allora non li costruiva affatto, ed e' il difetto che `#2297` ha chiuso facendo costruire al dock
	// i propri slot. La prova che sembrava smentirlo — migliaia di `Icona non risolta` firmate
	// `'ActionSlot'` — veniva da una sessione con un asset diverso.
	//
	// ⚠️ Quindi uno zero su questa riga vuole una **seconda misura**, non una spiegazione: eseguire
	// `rt.Debug.ScreenHud` prima di concludere in un verso o nell'altro.
	UE_LOG(LogRT, Display,
		TEXT("Screen HUD 4.1 - fotografia AL MONTAGGIO; per l'albero a regime usa 'rt.Debug.ScreenHud'"));

	for (const FString& Riga : ComposeMountReport(this))
	{
		UE_LOG(LogRT, Display, TEXT("%s"), *Riga);
	}

	// #3661, D-497: le zone dal dato delle fasce, e la 3D solo nel rettangolo che lasciano libero.
	const int32 Posate = ApplyBandLayout(WidgetTree, RTHudLayout::Bands());
	URTGameViewportClient* Client = URTGameViewportClient::Get(this);
	if (Client && !bSceneInsetRequested)
	{
		Client->SetSceneInsetRequested(true);
		bSceneInsetRequested = true;
	}
	UE_LOG(LogRT, Display, TEXT("Screen HUD - fasce posate su %d zone; scena fra le fasce: %s"), Posate,
		Client ? TEXT("si'") : TEXT("no (nessun URTGameViewportClient)"));
}

void URTTacticalHUDWidget::NativeDestruct()
{
	if (bSceneInsetRequested)
	{
		if (URTGameViewportClient* Client = URTGameViewportClient::Get(this))
		{
			Client->SetSceneInsetRequested(false);
		}
		bSceneInsetRequested = false;
	}
	Super::NativeDestruct();
}

int32 URTTacticalHUDWidget::ApplyBandLayout(UWidgetTree* Albero, const FRTHudBands& Fasce)
{
	if (Albero == nullptr)
	{
		return 0;
	}

	int32 Posate = 0;
	Albero->ForEachWidget([Albero, &Fasce, &Posate](UWidget* Widget)
	{
		UCanvasPanelSlot* Slot = Widget ? Cast<UCanvasPanelSlot>(Widget->Slot) : nullptr;
		if (Slot == nullptr || Slot->Parent != Albero->RootWidget)
		{
			return; // solo i figli diretti del Canvas radice: il posto degli altri lo decide chi li contiene
		}

		if (const URTHudZoneWidget* Zona = Cast<URTHudZoneWidget>(Widget))
		{
			Slot->SetAutoSize(false);
			Slot->SetLayout(RTHudLayout::ZoneLayout(Zona->ZoneId, Fasce));
			++Posate;
		}
		else if (Widget->IsA<URTFastDecisionWidget>())
		{
			// Ancorata al centro dello schermo, spostata sul centro della scena. La misura resta quella
			// dell'asset: per un anchor a punto `Right`/`Bottom` sono la larghezza e l'altezza.
			FAnchorData Layout = Slot->GetLayout();
			const FVector2D Spostamento = RTHudLayout::SceneCenterOffsetSlate(Fasce);
			Layout.Anchors = FAnchors(0.5f, 0.5f);
			Layout.Alignment = FVector2D(0.5, 0.5);
			Layout.Offsets.Left = static_cast<float>(Spostamento.X);
			Layout.Offsets.Top = static_cast<float>(Spostamento.Y);
			Slot->SetLayout(Layout);
		}
	});
	return Posate;
}

// =====================================================================================================
// La resa delle tavole A, B ed E per roster e pannello (#3636, T8)
// =====================================================================================================

namespace
{
	bool RTSameWarning(const FRTPlanWarningView& A, const FRTPlanWarningView& B)
	{
		return A.Level == B.Level && A.SourceActionId == B.SourceActionId && A.What.EqualTo(B.What)
			&& A.Why.EqualTo(B.Why) && A.Cost.EqualTo(B.Cost);
	}

	/** L'ultimo segmento di un id, `Action.Counter` -> `Counter`: la cascata di `ARTUnit::DisplayLabel`. */
	FText RTLastIdSegment(const FName& Id)
	{
		const FString Testo = Id.ToString();
		int32 Punto = INDEX_NONE;
		return FText::FromString(Testo.FindLastChar(TEXT('.'), Punto) ? Testo.Mid(Punto + 1) : Testo);
	}

	bool RTSameCard(const FRTUnitCardView& A, const FRTUnitCardView& B)
	{
		return A.HeroId == B.HeroId && A.DisplayName.EqualTo(B.DisplayName) && A.Health == B.Health
			&& A.MaxHealth == B.MaxHealth && A.Shield == B.Shield && A.bIsAlly == B.bIsAlly && A.bAlive == B.bAlive;
	}

	/** Il colore della striscia per un segno di fase: [D-233] per le macro-fasi, `Violet` per la reazione. */
	FLinearColor RTPhaseStripColor(ERTActionPhaseMark Mark)
	{
		using T = ERTUIToken;
		switch (Mark)
		{
		case ERTActionPhaseMark::Prep:     return URTUIPalette::ColorFor(T::Phase_Prep);
		case ERTActionPhaseMark::Dash:     return URTUIPalette::ColorFor(T::Phase_Dash);
		case ERTActionPhaseMark::Blast:    return URTUIPalette::ColorFor(T::Phase_Blast);
		case ERTActionPhaseMark::Move:     return URTUIPalette::ColorFor(T::Phase_Move);
		case ERTActionPhaseMark::Reaction: return URTUIPalette::ColorFor(T::Violet);
		case ERTActionPhaseMark::Cleanup:  // un'etichetta e non un colore ([D-232] §1)
		case ERTActionPhaseMark::None:     break;
		}
		return FLinearColor::Transparent;
	}

	/** Crea un widget figlio col proprietario giusto, o col mondo in sua assenza (come `MakeOptionWidget`). */
	template <typename TWidget>
	TWidget* RTCreateChild(UUserWidget& Parent, TSubclassOf<TWidget> Class)
	{
		if (APlayerController* Proprietario = Parent.GetOwningPlayer())
		{
			return CreateWidget<TWidget>(Proprietario, Class);
		}
		if (UWorld* Mondo = Parent.GetWorld())
		{
			return CreateWidget<TWidget>(Mondo, Class);
		}
		return nullptr;
	}
}

void URTUnitCardWidget::SetCard(const FRTUnitCardView& InCard, bool bInReactionArmed)
{
	const bool bCambiata = !bHasCard || bReactionArmed != bInReactionArmed || !RTSameCard(Card, InCard);
	Card = InCard;
	bReactionArmed = bInReactionArmed;
	bHasCard = true;

	using T = ERTUIToken;
	const auto C = [](const ERTUIToken Token) { return URTUIPalette::ColorFor(Token); };

	if (CardFrame)
	{
		CardFrame->SetRenderOpacity(Card.bAlive ? 1.f : 0.45f);
	}
	if (TeamDot)
	{
		TeamDot->SetBrushColor(C(Card.bIsAlly ? T::Cyan : T::Red));
	}
	if (NameText)
	{
		NameText->SetText(Card.DisplayName);
		NameText->SetColorAndOpacity(FSlateColor(C(T::Text_Primary)));
	}
	RTShowIf(ReactionChip, bReactionArmed);
	if (HealthBar)
	{
		HealthBar->SetPercent(Card.HealthFraction);
		HealthBar->SetFillColorAndOpacity(C(T::Cyan));
	}
	if (HealthText)
	{
		HealthText->SetText(FText::FromString(FString::Printf(TEXT("%d/%d"), Card.Health, Card.MaxHealth)));
		HealthText->SetColorAndOpacity(FSlateColor(C(T::Text_Primary)));
	}
	if (ShieldText)
	{
		ShieldText->SetText(FText::AsNumber(Card.Shield));
		ShieldText->SetColorAndOpacity(FSlateColor(C(T::Text_Secondary)));
	}

	// ⚠️ L'evento solo a carta cambiata: il roster la riscrive a ogni tick, e un grafo che ridisegna a ogni tick
	// costa senza dire niente di nuovo.
	if (bCambiata)
	{
		OnCardChanged();
	}
}

void URTPlanWarningEntryWidget::SetWarning(const FRTPlanWarningView& InWarning)
{
	const bool bCambiato = !bHasWarning || !RTSameWarning(Warning, InWarning);
	Warning = InWarning;
	bHasWarning = true;

	using T = ERTUIToken;
	const auto C = [](const ERTUIToken Token) { return URTUIPalette::ColorFor(Token); };

	ERTUIToken Colore = T::Cyan;
	ERTUIToken Fondo = T::BG_ProfileActive;
	const TCHAR* Forma = TEXT("\u25CF");    // ●
	const TCHAR* Segno = TEXT("i");
	FText Livello = NSLOCTEXT("RTPlanWarning", "LevelInfo", "INFO");
	switch (Warning.Level)
	{
	case ERTPlanWarningLevel::Critical:
		Colore = T::Red;
		Fondo = T::BG_Invalid;
		Forma = TEXT("\u25C6");  // ◆
		Segno = TEXT("\u2715");  // ✕
		Livello = NSLOCTEXT("RTPlanWarning", "LevelCritical", "CRITICAL");
		break;
	case ERTPlanWarningLevel::Warning:
		Colore = T::Amber;
		Fondo = T::BG_Selected;
		Forma = TEXT("\u25B2");  // ▲
		Segno = TEXT("!");
		Livello = NSLOCTEXT("RTPlanWarning", "LevelWarning", "WARNING");
		break;
	case ERTPlanWarningLevel::Info:
		break;
	}

	RTPaintFrame(EntryFrame, C(Fondo).CopyWithNewOpacity(0.94f), C(Colore), 1.f);
	if (LevelGlyphText)
	{
		LevelGlyphText->SetText(FText::FromString(Forma));
		LevelGlyphText->SetColorAndOpacity(FSlateColor(C(Colore)));
	}
	if (LevelMarkText)
	{
		LevelMarkText->SetText(FText::FromString(Segno));
		LevelMarkText->SetColorAndOpacity(FSlateColor(C(T::BG_Deep)));
	}
	if (LevelText)
	{
		LevelText->SetText(Livello);
		LevelText->SetColorAndOpacity(FSlateColor(C(Colore)));
	}
	if (WhatText)
	{
		WhatText->SetText(Warning.What);
		WhatText->SetColorAndOpacity(FSlateColor(C(T::White)));
	}
	if (WhyText)
	{
		WhyText->SetText(Warning.Why);
		WhyText->SetColorAndOpacity(FSlateColor(C(T::Text_Primary)));
	}
	if (CostText)
	{
		CostText->SetText(Warning.Cost);
		CostText->SetColorAndOpacity(FSlateColor(C(T::Text_Primary)));
	}

	if (bCambiato)
	{
		OnWarningChanged();
	}
}

void URTTeamRosterWidget::RefreshCards(bool bRecountReactions)
{
	if (!CardClass)
	{
		return; // la seduta non ha ancora dato la classe: il roster di oggi resta al grafo
	}

	// Una carta per voce, nell'ordine dell'elenco. Si tengono le carte che ci sono: ricostruirle a ogni tick
	// spezzerebbe hover e click, come per i bottoni della finestra di reazione.
	const auto Allinea = [this](UPanelWidget& Box, TArray<TObjectPtr<URTUnitCardWidget>>& Carte, int32 NumVoci)
	{
		while (Carte.Num() > NumVoci)
		{
			if (URTUnitCardWidget* Ultima = Carte.Last())
			{
				Ultima->RemoveFromParent();
			}
			Carte.Pop();
		}
		while (Carte.Num() < NumVoci)
		{
			URTUnitCardWidget* Carta = RTCreateChild<URTUnitCardWidget>(*this, CardClass);
			if (!Carta)
			{
				return false;
			}
			Box.AddChild(Carta);
			Carte.Add(Carta);
		}
		return true;
	};

	if (CardsBox)
	{
		const TArray<FRTUnitCardView> Roster = GetRoster();
		if (!Allinea(*CardsBox, Cards, Roster.Num()))
		{
			return;
		}
		for (int32 i = 0; i < Roster.Num(); ++i)
		{
			const FName Eroe = Roster[i].HeroId;
			if (bRecountReactions || !ArmedByHero.Contains(Eroe))
			{
				ArmedByHero.Add(Eroe, IsReactionArmed(Eroe));
			}
			Cards[i]->SetCard(Roster[i], ArmedByHero.FindChecked(Eroe));
		}
	}

	// Le altre squadre: vuoto in sessione presidiata, e allora il pannello si svuota (`GetOpposingRoster`, #2744).
	// Il chip resta spento senza chiedere `IsReactionArmed`: per chi non si comanda la risposta e' falso per
	// costruzione, e chiederla rifarebbe gli slot per niente.
	if (OpposingCardsBox)
	{
		const TArray<FRTUnitCardView> Altre = GetOpposingRoster();
		if (!Allinea(*OpposingCardsBox, OpposingCards, Altre.Num()))
		{
			return;
		}
		for (int32 i = 0; i < Altre.Num(); ++i)
		{
			OpposingCards[i]->SetCard(Altre[i], /*bInReactionArmed=*/ false);
		}
	}
}

void URTTeamRosterWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	SecondsSinceReactionRecount += InDeltaTime;
	const bool bRiconta = SecondsSinceReactionRecount >= 0.2f;
	if (bRiconta)
	{
		SecondsSinceReactionRecount = 0.f;
	}
	RefreshCards(bRiconta);
}

void URTSelectedUnitPanelWidget::RefreshLook(bool bRecountWarnings)
{
	using T = ERTUIToken;
	const auto C = [](const ERTUIToken Token) { return URTUIPalette::ColorFor(Token); };

	const bool bRisoluzione = HasMatchContext() && URTHudViewModel::BuildMatchHeader(GetTurnManager()).bResolving;
	const FRTUnitSlotsView Slots = GetSlots();

	// La carta del soggetto: nome e PV di chi si comanda o si ispeziona. Il chip dal piano, che per un'ispezionata
	// non c'e' (`GetSlots()` non ne costruisce gli slot, e `bReactionArmed` resta falso).
	// ⚠️ Anche senza soggetto: la carta si svuota invece di restare quella di prima, come faceva il grafo che la
	// scriveva a ogni tick (review di #3656).
	if (SubjectCard)
	{
		SubjectCard->SetCard(GetCard(), Slots.bReactionArmed);
	}

	// ⛔ Chiuso, non «—», per chi non si comanda: tre «—» direbbero «non ha pianificato» (#2757).
	RTShowIf(PlanChipsBox, Slots.bAuthorized && !bRisoluzione);

	// Fuori dal piano della comandata gli avvisi si azzerano SUBITO, non al prossimo riconteggio: in Risoluzione
	// [D-480] li vuole nascosti, e per un'ispezionata non ci sono. Cambiata la comandata, si riconta subito.
	const ARTUnit* Comandata = GetSelectedUnit();
	bool bRicontati = false;
	if (!Slots.bAuthorized || bRisoluzione)
	{
		LastWarnings.Reset();
		LastWarningsSubject.Reset();
	}
	else if (bRecountWarnings || LastWarningsSubject.Get() != Comandata)
	{
		LastWarnings = GetPlanWarnings();
		LastWarningsSubject = Comandata;
		bRicontati = true;
	}
	const auto Chip = [&](const FRTPlannedSlotView& VistaSlot, ERTPlanChip Quale, UBorder* Frame, UBorder* Strip,
		UTextBlock* Valore, UWidget* Avviso)
	{
		const bool bMovimento = Quale == ERTPlanChip::Movement;
		const bool bOccupato = Slots.bAuthorized && VistaSlot.bOccupied;
		// Ogni avviso a un chip solo (`ChipForWarning`): anche quelli sulle voci di movimento che lo slot non nomina.
		const bool bAvviso = bOccupato && LastWarnings.ContainsByPredicate([&Slots, Quale](const FRTPlanWarningView& W)
		{
			return URTHudViewModel::ChipForWarning(Slots, W) == Quale;
		});

		RTPaintFrame(Frame, C(T::BG_Raised), C(bAvviso ? T::Amber : T::Frame_Off), 1.f);
		if (Strip)
		{
			Strip->SetBrushColor(bOccupato ? RTPhaseStripColor(URTHudViewModel::SlotPhaseMark(Comandata, VistaSlot))
				: FLinearColor::Transparent);
		}
		if (Valore)
		{
			FText Testo = NSLOCTEXT("RTHud", "ChipEmpty", "\u2014"); // —
			if (bOccupato)
			{
				// Un percorso non ha un'azione: lo descrive la stessa riga dello slot movimento del pannello.
				// Mai l'id grezzo: il nome del kit, la descrizione del percorso, o l'ultimo segmento dell'id.
				Testo = !VistaSlot.DisplayName.IsEmpty() ? VistaSlot.DisplayName
					: (bMovimento && VistaSlot.ActionId.IsNone()) ? ARTHUD::DescribeMovementSlot(Slots)
					: RTLastIdSegment(VistaSlot.ActionId);
			}
			Valore->SetText(Testo);
			Valore->SetColorAndOpacity(FSlateColor(C(bOccupato ? T::Text_Primary : T::Text_Disabled)));
		}
		RTShowIf(Avviso, bAvviso);
	};
	Chip(Slots.Main, ERTPlanChip::Main, MainChipFrame, MainChipStrip, MainChipValueText, MainChipAlert);
	Chip(Slots.Movement, ERTPlanChip::Movement, MovementChipFrame, MovementChipStrip, MovementChipValueText, MovementChipAlert);
	Chip(Slots.Reaction, ERTPlanChip::Reaction, ReactionChipFrame, ReactionChipStrip, ReactionChipValueText, ReactionChipAlert);

	// Gli avvisi: una voce per avviso, dalla classe dei default; le voci che ci sono si riusano.
	RTShowIf(PlanWarningsBox, LastWarnings.Num() > 0);
	if (!PlanWarningsBox || !PlanWarningEntryClass)
	{
		return;
	}
	while (WarningEntries.Num() > LastWarnings.Num())
	{
		if (URTPlanWarningEntryWidget* Ultima = WarningEntries.Last())
		{
			Ultima->RemoveFromParent();
		}
		WarningEntries.Pop();
	}
	while (WarningEntries.Num() < LastWarnings.Num())
	{
		URTPlanWarningEntryWidget* Voce = RTCreateChild<URTPlanWarningEntryWidget>(*this, PlanWarningEntryClass);
		if (!Voce)
		{
			return;
		}
		PlanWarningsBox->AddChild(Voce);
		WarningEntries.Add(Voce);
	}
	if (bRicontati)
	{
		for (int32 i = 0; i < LastWarnings.Num(); ++i)
		{
			WarningEntries[i]->SetWarning(LastWarnings[i]);
		}
	}
}

void URTSelectedUnitPanelWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	SecondsSinceWarningRecount += InDeltaTime;
	const bool bRiconta = SecondsSinceWarningRecount >= 0.2f;
	if (bRiconta)
	{
		SecondsSinceWarningRecount = 0.f;
	}
	RefreshLook(bRiconta);
}

// =====================================================================================================
// Il registro come la tavola D (#3637, T8)
// =====================================================================================================

namespace
{
	/** Il segno di una fase del turno, per la striscia e la sigla della riga. */
	ERTActionPhaseMark RTMarkForPhase(ERTMatchPhase Phase)
	{
		switch (Phase)
		{
		case ERTMatchPhase::Prep:    return ERTActionPhaseMark::Prep;
		case ERTMatchPhase::Dash:    return ERTActionPhaseMark::Dash;
		case ERTMatchPhase::Blast:   return ERTActionPhaseMark::Blast;
		case ERTMatchPhase::Move:    return ERTActionPhaseMark::Move;
		case ERTMatchPhase::Cleanup: return ERTActionPhaseMark::Cleanup;
		case ERTMatchPhase::Planning:
		case ERTMatchPhase::MatchEnded: break;
		}
		return ERTActionPhaseMark::None;
	}

	bool RTSameLine(const FRTPlayerEventLineView& A, const FRTPlayerEventLineView& B)
	{
		return A.Text.EqualTo(B.Text) && A.Phase == B.Phase && A.Sequence == B.Sequence && A.bReaction == B.bReaction
			&& A.Importance == B.Importance;
	}
}

void URTPlayerEventLineWidget::SetLine(const FRTPlayerEventLineView& InLine)
{
	const bool bCambiata = !bHasLine || !RTSameLine(Line, InLine);
	Line = InLine;
	bHasLine = true;

	using T = ERTUIToken;
	const auto C = [](const ERTUIToken Token) { return URTUIPalette::ColorFor(Token); };
	const ERTActionPhaseMark Segno = RTMarkForPhase(Line.Phase);

	if (PhaseStrip)
	{
		PhaseStrip->SetBrushColor(RTPhaseStripColor(Segno));
	}
	if (PhaseLabelText)
	{
		PhaseLabelText->SetText(URTHudViewModel::PhaseMarkLabel(Segno));
		PhaseLabelText->SetColorAndOpacity(FSlateColor(C(T::Text_Primary))); // la sigla #E6EBF2; il «#n» #A9B4C2
	}
	if (SequenceText)
	{
		SequenceText->SetText(FText::FromString(FString::Printf(TEXT("#%d"), Line.Sequence)));
		SequenceText->SetColorAndOpacity(FSlateColor(C(T::Text_Secondary)));
	}
	RTShowIf(ReactionBadge, Line.bReaction);
	if (LineText)
	{
		LineText->SetText(Line.Text);
		LineText->SetColorAndOpacity(FSlateColor(C(T::Text_Primary)));
	}

	if (bCambiata)
	{
		OnLineChanged();
	}
}

void URTPlayerEventLogWidget::RefreshLook(bool bRereadFeed)
{
	const FRTMatchHeaderView Header = URTHudViewModel::BuildMatchHeader(GetTurnManager());
	const ERTEventLogMode Modo = URTHudViewModel::EventLogModeFor(Header, HasMatchContext());

	// A ogni cambio di modo il feed si rilegge subito, senza aspettare il giro dei 5 Hz: le righe non arrivano in ritardo
	// all'ingresso in Risoluzione, e in Pianificazione la visibilita' DIPENDE dal feed — senza la rilettura si deciderebbe
	// su quello del modo di prima.
	const bool bCambioDiModo = Modo != LastMode;
	LastMode = Modo;

	// Chiuso non si legge niente. Aperto si legge il feed: in Pianificazione e' lui a dire se c'e' un turno da mostrare, e in
	// Risoluzione serve alle righe. Le righe si costruiscono solo se il WBP ha dato pannello e classe.
	if (Modo != ERTEventLogMode::Hidden && (bRereadFeed || bCambioDiModo))
	{
		// Le righe vive; se il turno non ne ha (il proiettore scarta i movimenti) restano quelle di prima, ma solo per gli
		// stessi occhi: un altro manager, altri osservatori o un'altra squadra le buttano ([D-548] (2) e (4)).
		const TArray<FRTPlayerEventLineView> Vive = GetFeed();
		const FRTEventLogKey Chiave = URTHudViewModel::MakeEventLogKey(GetTurnManager(), ResolveObserverTeamIds(), GetPlayerTeamId());
		bool bRicordate = false; // il confronto fra turni, e non questo, decide l'intestazione
		const TArray<FRTPlayerEventLineView> Feed = URTHudViewModel::PickEventLogLines(Vive, Chiave, Memory, bRicordate);

		// Senza pannello e classe delle righe non c'e' niente da aprire: una cornice vuota non e' un registro.
		const bool bPuoCostruire = LinesBox && LineClass;
		bFeedHasLines = Feed.Num() > 0 && bPuoCostruire;
		FeedTurn = Feed.Num() > 0 ? Feed[0].TurnNumber : 0;
		if (bPuoCostruire)
		{
			RebuildLines(Feed);
		}
	}

	// [D-548]: in Pianificazione il registro e' aperto solo se c'e' un turno risolto da mostrare; in Risoluzione c'e' sempre.
	RTShowIf(LogRoot, Modo == ERTEventLogMode::Current || (Modo == ERTEventLogMode::Previous && bFeedHasLines));
	if (LogTurnText)
	{
		// Il turno delle RIGHE, preso dalle righe: «round corrente meno uno» sbaglierebbe dove un turno non ha voci. Che siano
		// passate lo dice il confronto con il round corrente, non il modo ([D-548] (3)).
		LogTurnText->SetText(URTHudViewModel::ComposeEventLogTitle(Header.Round, bFeedHasLines ? FeedTurn : 0));
		LogTurnText->SetColorAndOpacity(FSlateColor(URTUIPalette::ColorFor(ERTUIToken::Text_Secondary)));
	}
}

void URTPlayerEventLogWidget::RebuildLines(const TArray<FRTPlayerEventLineView>& Feed)
{
	while (LineWidgets.Num() > Feed.Num())
	{
		if (URTPlayerEventLineWidget* Ultima = LineWidgets.Last())
		{
			Ultima->RemoveFromParent();
		}
		LineWidgets.Pop();
	}
	while (LineWidgets.Num() < Feed.Num())
	{
		URTPlayerEventLineWidget* Riga = RTCreateChild<URTPlayerEventLineWidget>(*this, LineClass);
		if (!Riga)
		{
			return;
		}
		LinesBox->AddChild(Riga);
		LineWidgets.Add(Riga);
	}
	for (int32 i = 0; i < Feed.Num(); ++i)
	{
		LineWidgets[i]->SetLine(Feed[i]);
	}
}

void URTPlayerEventLogWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	TickFeed(InDeltaTime);
}

void URTPlayerEventLogWidget::TickFeed(float DeltaSeconds)
{
	// [D-603] (1), #4052: una riga d'attivazione nata da `ShowActivation` si mostra nel primo giro del widget dopo di lei,
	// insieme al fumetto che la stessa chiamata ha fatto partire; che a schermo sia lo stesso frame lo misura la voce PIE. Il
	// resto del feed si rilegge a 5 Hz, come prima. Il conteggio cambia anche quando il
	// commit del turno azzera le righe: una rilettura in piu', innocua.
	SecondsSinceFeedReread += DeltaSeconds;
	const int32 Attivazioni = URTHudViewModel::CountActivationLines(GetTurnManager());
	const bool bRileggi = SecondsSinceFeedReread >= 0.2f || Attivazioni != SeenActivationLines;
	if (bRileggi)
	{
		SecondsSinceFeedReread = 0.f;
		SeenActivationLines = Attivazioni;
	}
	RefreshLook(bRileggi);
}
