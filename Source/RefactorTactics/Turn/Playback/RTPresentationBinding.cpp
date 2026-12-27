#include "Turn/Playback/RTPresentationBinding.h"

#include "Core/RTGameplayTags.h" // #2881: gli stati che riducono l'andatura, dal tag e non da un letterale

TArray<FRTPresentationBinding> URTPresentationBindingLibrary::DeclaredBindings()
{
	TArray<FRTPresentationBinding> Out;

	// Move — il playback muove il cilindro e accende la locomozione. `bIsMovingVisually` e' cio' che
	// `URTUnitAnimInstance` legge per passare Idle<->Run (lo accende `FRTPlaybackDirector`), e `SetVisualLocation`
	// posiziona all'inizio della prima anim perche' non ci sia un flash sulla cella finale.
	Out.Add(FRTPresentationBinding(ERTResolvedEventType::Move,
		{ FName(TEXT("bIsMovingVisually")), FName(TEXT("SetVisualLocation")) }));

	// Attack — due soggetti: l'attaccante gioca il colpo, il bersaglio lo incassa (`FRTPlaybackDirector`), e
	// mostra anche **quanto** (`#2455`).
	//
	// ⚠️ **La clip la sceglie il C++** (`#2448`): il director chiama `PlayPresentationRole(Attack|Hit)`, che
	// risolve dal CDO, suona sullo slot e POI notifica il Blueprint passandogli cio' che ha suonato.
	// `PlayAttackMontage` e `PlayHitMontage` sono i nomi degli EVENTI Blueprint, che e' cio' che questa tabella
	// dichiara.
	//
	// 🔴 **`ShowDamageToken` e `PulseHealthBar` invece sono C++ dalla A alla Z, e la differenza e' il punto
	// di `#2455`.** Cio' che decidono — la cifra, il segno, il caso `Amount <= 0`, quando la barra pulsa —
	// vive in funzioni pure che un test chiama senza costruire un widget
	// (`URTHudViewModel::BuildDamageToken`, `URTUnitOverlayWidget::FadeAlpha`). Un grafo Blueprint avrebbe
	// avuto copertura headless **zero**, ed e' la ragione che [D-320] punto (5) scrive per esteso.
	//
	// ⚠️ **Il numero mostrato e' `Amount`, che e' il danno NOMINALE e non gli HP persi**: per un `Attack`
	// vale `Hit.Power`, cioe' la potenza dell'intento meno la sola **copertura** — Deflect, Guard, Brace e
	// lo scudo agiscono a valle, su un altro array. Un colpo da 30 su un bersaglio in Brace con scudo mostra
	// `-30` mentre la barra scende di meno: e' la convenzione di `#2460`, scelta perche' i due canali
	// raccontino lo stesso colpo con lo stesso numero.
	//
	// `#2454`: `SetPlaybackTracers` — il tracer fra lancio e arrivo, secondo il profilo FX (#3578: il volo dalla forma di
	// default di un'azione con un id, il disegno dall'override) e solo se chi guarda conosceva entrambi gli estremi.
	// #3578: `SetPlaybackCues` — il `Marker` all'arrivo di ogni colpo e, sul primo colpo dell'atto, la cue d'impronta
	// (`AreaPulse`, `ConeSweep`): `AttackFootprint` non ha una cue propria, la consegna il colpo che la consuma.
	// ➕ [D-621] (#4136): `SpawnChainArc` — il salto della scarica a catena, al lancio, per le azioni che ne hanno una
	// (`DeclaredChainFxRows`). Che sia chiamata lo dice `Playback.ChainArcHopsFollowTheLine`.
	// ⚠️ Il gate conta i nomi, non le chiamate: che le cue siano chiamate lo dicono
	// `Playback.TracerIsInFlightBetweenLaunchAndArrival` e `Playback.ImpactCueComesAtTheArrival`.
	Out.Add(FRTPresentationBinding(ERTResolvedEventType::Attack,
		{ FName(TEXT("PlayAttackMontage")), FName(TEXT("PlayHitMontage")),
		  FName(TEXT("ShowDamageToken")), FName(TEXT("PulseHealthBar")),
		  FName(TEXT("SetPlaybackTracers")), FName(TEXT("SetPlaybackCues")),
		  FName(TEXT("SpawnChainArc")) }));

	// HazardDamage — PendingPresentation, owner `#2505`. Il produttore e' di `#2460`: l'evento nasce in
	// `ARTTurnManager::AppendLogEntry`, per entrambe le cause che `URTTurnLogLibrary::IsEnvironmentalDamage`
	// riconosce. La tassonomia fra assenza decisa e assenza in attesa e' di `#2483`.
	//
	// ✅ **L'assenza e' IN ATTESA, e la decisione e' d'autore.** Non e' una scelta di design contro il disegno —
	// e' che **non c'e' un istante in cui giocare la cue**: `BeginPlayback` non consuma questo tipo, e
	// `PlaybackPhases` contiene il `Cleanup`, dove nasce il danno di `Status.Burning`, solo per una reazione o una
	// rotta che chi guarda vede (#4059). Un turno di solo danno ambientale, senza reazioni ne' rotte visibili, non
	// apre nessuna fase e conclude subito.
	//
	// ⛔ **Non e' una promozione a "disegnato".** `PendingPresentation` dichiara che l'evento **non si
	// mostra** — esattamente come `NoPresentation` — e aggiunge chi lo mostrera'. Il passaggio a `Cues`
	// dichiarerebbe disegnato un evento che nessuno disegna: `FindMissingBindings` non chiede nessuna cue per
	// questa voce.
	//
	// 🔑 **L'owner e' un CAMPO, non una frase** (`PendingOwner`, `#2483`): gli si puo' chiedere se e' ancora aperto,
	// e `Presentation.AbsenceCensusIsPinned` lo pinna per nome, quindi cambiarlo costa una revisione dichiarata.
	//
	// ⚠️ Una cue dedicata sta nel perimetro: [D-124] tiene fuori il **sistema VFX degli status**, ma un testo
	// fluttuante non e' un VFX di status, e l'epic `#2453` lo elenca fra le primitive ammesse in v0.1.
	//
	// ⚠️ **La morte da hazard non ha un beat proprio.** `Defeated` lo emette **solo** `ResolveCombatPasses`, da
	// `NewlyDefeated` calcolato sul Blast. Chi muore bruciato nel Cleanup, o entrando nel fuoco, **non lo
	// produce**: resta coperto dal catch-all di `ConcludeTurn` (`DestroyDefeatedUnits`). Chi costruira' la
	// cue non lo dia per scontato.
	Out.Add(FRTPresentationBinding::MakePendingPresentation(ERTResolvedEventType::HazardDamage,
		TEXT("Il produttore ESISTE da #2460 (AppendLogEntry, per ogni causa che IsEnvironmentalDamage ")
		TEXT("riconosce): l'evento accade e non e' muto. Cio' che manca e' l'ISTANTE in cui giocare una cue: ")
		TEXT("BeginPlayback non consuma questo tipo, e PlaybackPhases non contiene mai Cleanup, dove nasce ")
		TEXT("meta' del danno da fuoco. Costruire quel beat e' #2505; il token per Attack, che un beat ce ")
		TEXT("l'ha, e' gia' stato consegnato da #2455. ATTENZIONE: la morte da hazard non emette Defeated - ")
		TEXT("la nasconde il catch-all di ConcludeTurn, quindi chi scrive la cue non dia per scontato un ")
		TEXT("beat di morte che non esiste."),
		TEXT("#2505")));

	// AttackFootprint — **con cue** (`#2454`). L'evento porta a valle le celle risolte (#1945).
	//
	// 🔑 All'impronta non serve solo il disegno: serve il **momento**. Un'area su sole celle vuote produce zero
	// `Attack` e UNA impronta, e un cancello di fase che contasse i soli colpi non le darebbe una fase in cui
	// accadere. Il cancello e' `URTPlaybackLibrary::BlastPhaseIsActive`, che conta anche le impronte (e i colpi a
	// struttura, `#2828`), ed e' puro perche' cambia la DURATA di un turno.
	//
	// ⛔ `AddPlaybackFootprint` riceve `HitCells` COSI' COME ARRIVANO: nessun ricalcolo di `HexHitCells`
	// nella presentazione, che e' cio' che [D-301] punto (1) esclude a monte.
	// ➕ [D-621] (#4136): `SpawnChainArc` — l'arco a vuoto di una scarica a catena che non ha colpito nessuno.
	Out.Add(FRTPresentationBinding(ERTResolvedEventType::AttackFootprint,
		{ FName(TEXT("AddPlaybackFootprint")), FName(TEXT("SpawnChainArc")) }));

	// Defeated — la morte visiva e' DIFFERITA: l'unita' sparisce dopo che il colpo o l'attraversamento e'
	// stato mostrato. La presentazione non decide quando si muore: lo decide il resolver, e questa cue lo
	// mostra dopo.
	//
	// ⚠️ **Le due funzioni sono chiamate in momenti diversi, e l'ordine e' il punto** (#2452).
	// `PlayDefeatMontage` parte a fine della fase in cui l'unita' e' caduta; `HideForDefeat` avviene una
	// volta sola, in `FinishPlayback`. `HideForDefeat` chiama `SetActorHiddenInGame(true)`, che propaga alla
	// skeletal: chiamata prima del montaggio, `Death` partirebbe su un attore gia' nascosto e non verrebbe
	// mai disegnato.
	//
	// 🔑 La coppia resta dichiarata QUI perche' questa tabella nomina **cio' che l'evento mostra**, non il
	// punto del codice che lo chiama: entrambe le funzioni fanno parte della presentazione di `Defeated`.
	// Separarle renderebbe l'evento parzialmente muto per il gate.
	Out.Add(FRTPresentationBinding(ERTResolvedEventType::Defeated,
		{ FName(TEXT("HideForDefeat")), FName(TEXT("PlayDefeatMontage")) }));

	// ReactionResolved — **con cue** (#4059, [D-604], [D-605]).
	//
	// 🔑 Il playback mostra la reazione nel momento in cui scatta: nel Blast, all'arrivo del colpo che l'ha innescata
	// (`URTPlaybackLibrary::BuildBlastSequence` la mette subito dopo quel colpo, R4 della spec di #4059). Il momento lo
	// presenta `FRTPlaybackDirector::ShowReaction`: il fumetto sopra chi reagisce (`ShowSkillCallout`) e la riga
	// d'attivazione del Registro (`AddActivationLine`). Chi puo' vederla lo dice il verdetto congelato quando la reazione
	// nasce (`SourceVerdict`, R3), come per le attivazioni.
	//
	// ✅ **Questa cue rende giudicabili due voci PIE**: `PIE-VIS-DEFLECT` e `PIE-VIS-INTERPOSE` esistono per
	// giudicare a schermo cio' che senza una cue non si vedrebbe — *«resta la sola barra che scende poco»*, cioe'
	// un attacco debole invece di una difesa riuscita.
	//
	// ⚠️ **Il colpo di ritorno del Contrattacco resta senza cue**: non ha un evento `Attack` (limite dichiarato della spec).
	Out.Add(FRTPresentationBinding(ERTResolvedEventType::ReactionResolved,
		{ FName(TEXT("ShowSkillCallout")), FName(TEXT("AddActivationLine")) }));

	// StatusChanged — PendingPresentation, owner `#2456`: l'assenza e' TEMPORANEA.
	//
	// 🔴 **Il dato esiste perche' la cue POSSA essere costruita, ed e' il caso piu' documentato fra le assenze temporanee**:
	// [D-320] decide COME si mostrano gli stati — un `UWidgetComponent` per unita' (`URTUnitOverlayWidget`,
	// `#2288`), con le icone `RT_UI_Icon_Status_*` gia' versionate — e questa voce va rivista quando nasce la cue
	// sull'evento, il pulse e il fade delle icone di `#2456`.
	//
	// ⚠️ **Chi scrivera' la cue deve sapere due cose che il tipo dell'evento non dice da solo**:
	//  - il verso (nascita o morte) si chiede a `URTTurnLogLibrary::IsStatusBirth`, mai deducendolo a
	//    occhio dai valori di `ERTStatusOutcome`;
	//  - `Status.Electrified` produce una nascita (`AppliedInstantly`) e **mai** una morte — e' inerte
	//    (`#1324`): un'icona persistente aperta su di lui resterebbe accesa per sempre.
	//
	// ⚠️ Voce da RIVEDERE, non da ereditare.
	Out.Add(FRTPresentationBinding::MakePendingPresentation(ERTResolvedEventType::StatusChanged,
		TEXT("Gli stati arrivano al playback perche' la cue POSSA essere costruita: #2245 li emette dove la ")
		TEXT("voce di TurnLog viene scritta, e il disegno e' D-320 (WidgetComponent + le undici icone gia' ")
		TEXT("versionate), che non esiste ancora. Nessuna cue oggi lo consuma. Chi la scrive chieda il verso ")
		TEXT("a IsStatusBirth, e sappia che Status.Electrified nasce e non muore mai."),
		TEXT("#2456")));

	// StructureHit — la copertura colpita o abbattuta, `#2828`. **Con cue**, non in attesa.
	//
	// 🔴 **Il VALORE in `ERTResolvedEventType`, non solo il momento.** Senza un valore per la struttura non ci
	// sarebbe una riga a cui appendere nemmeno un'assenza, e `Presentation.AbsenceCensusIsPinned` non avrebbe
	// niente da sorvegliare. Un'assenza che nessun censimento vede e' peggio di una dichiarata: e' invisibile.
	//
	// 🔑 **Il caso di `AttackFootprint` si ripete un passo piu' in la'.** Un muro abbattuto senza vittime da'
	// zero `Attack`, zero spinta e — se il muro alto ferma la linea di tiro — puo' non dare nemmeno
	// un'impronta: per questo il cancello di fase ha il termine `NumStructureHits`. Senza, l'evento
	// esisterebbe e non avrebbe una fase in cui accadere, cioe' lo stesso difetto che `#2828` chiude.
	//
	// ⛔ `AddPlaybackStructureHit` riceve il bordo COSI' COME ARRIVA — due celle e l'esito, copiati
	// dall'evento. Nessun `FirstCoveredEdge` e nessun `EdgeDirection` nella presentazione: e' il divieto che
	// `#2828` scrive per intero, e la forma che [D-278] impone all'intero layer.
	//
	// ⚠️ **Graybox, e la voce lo dice perche' nessuno la erediti come finita**: un segmento sul bordo, piu'
	// spesso se e' caduto. Detriti e crolli sono `#1848` (E51, v0.2).
	Out.Add(FRTPresentationBinding(ERTResolvedEventType::StructureHit,
		{ FName(TEXT("AddPlaybackStructureHit")) }));

	// ArcHit — l'arco colpito o abbattuto, `#3280`. **In attesa**, owner `#3293`, perche' a runtime
	// **nessuno disegna gli archi**.
	//
	// 🔴 **La differenza con `StructureHit` e' che li' c'e' su cosa posare il segno.** Un bordo di
	// copertura e' un lato fra due esagoni che esistono a schermo; un arco non ha
	// nessuna rappresentazione a runtime — e' `#1768` a misurarlo e a possedere *«un arco si vede in PIE»*.
	// ⛔ Inventare qui una cue significherebbe disegnare un segno su una geometria che non c'e', che e'
	// precisamente cio' che `#2483` vieta.
	//
	// ⚠️ **E il termine nel cancello di fase si sposta CON la cue, non prima.** Un arco abbattuto senza
	// vittime da' zero `Attack` e puo' non dare impronta: servira' un termine suo in `BlastPhaseIsActive`,
	// come quelli di `AttackFootprint` (`#2454`) e di `StructureHit` (`#2828`).
	// ⛔ Va aggiunto quando la cue esiste — un beat che non mostra niente e' mezzo secondo di silenzio
	// inspiegato, cioe' peggio dell'assenza.
	//
	// ⚠️ **Chi scrivera' la cue deve sapere due cose che il tipo dell'evento non dice da solo**:
	//  - l'evento e' per arco **DIRETTO**: un ponte bidirezionale ne produce due, con la coppia scambiata e
	//    con esiti che possono differire. ⛔ Non e' un duplicato da collassare ([D-437]);
	//  - la geometria non e' quella delle coperture: la cue di `#2828` e' un segmento sul lato condiviso fra
	//    due esagoni adiacenti, e su un arco a colonna quel segmento ha lunghezza **zero**.
	Out.Add(FRTPresentationBinding::MakePendingPresentation(ERTResolvedEventType::ArcHit,
		TEXT("Gli archi colpiti arrivano al playback perche' la cue POSSA essere costruita: #3280 li emette ")
		TEXT("dove la voce di TurnLog viene scritta, e a runtime nessuno disegna gli archi — #1768 lo misura ")
		TEXT("e possiede 'un arco si vede in PIE'. Inventare un segno su una geometria che non c'e' e' cio' ")
		TEXT("che #2483 vieta. Con la cue va anche il termine nel cancello di fase, come per AttackFootprint. ")
		TEXT("Chi la scrive sappia che l'evento e' per arco DIRETTO: un ponte bidirezionale ne da' due, con ")
		TEXT("esiti che possono differire, e non sono un duplicato (D-437)."),
		TEXT("#3293")));

	// AbilityActivated — il momento del cast (#3549). **Con cue**, non in attesa.
	//
	// 🔑 **`PlayCastMontage` e' l'evento Blueprint che `ARTUnit::PlayPresentationRole(Cast)` notifica**, con la
	// clip gia' risolta dal CDO: la stessa forma di `PlayAttackMontage`. ➕ #3578: il segnale visivo (`Ring`, `Pulse`,
	// `Flash`) e' il profilo d'attivazione del sotto-progetto 4, grammatica di #2454, consegnato con `SetPlaybackCues`
	// sulla cella della sorgente (`Playback.ActivationCueAtTheSourceCell`).
	//
	// ⚠️ **Il gate `FindMissingBindings` verifica solo che la cue non sia `NAME_None`**: che venga CHIAMATA lo
	// prova `Playback.ActivationPlaysTheCastCue`, che conta le chiamate sulla sorgente.
	Out.Add(FRTPresentationBinding(ERTResolvedEventType::AbilityActivated,
		{ FName(TEXT("PlayCastMontage")), FName(TEXT("SetPlaybackCues")) }));

	// [D-505], `#3600` — LA CURA SUL CURATO: «+N» e la barra che pulsa, alla rivelazione dell'elemento. Le cue
	// sono C++ dalla A alla Z come quelle del colpo: `ARTUnit::ShowHealToken` compone il token con
	// `URTHudViewModel::BuildHealToken`, e la pulsazione la decide il token. ⚠️ Il COLORE del «+N» e' quello
	// del token del colpo finche' §32 non ne sceglie uno: a distinguerli oggi e' il segno ([D-505], `#2453`).
	Out.Add(FRTPresentationBinding(ERTResolvedEventType::Healed,
		{ FName(TEXT("ShowHealToken")), FName(TEXT("PulseHealthBar")) }));

	// `#4034`, [D-622] — L'AZIONE BLOCCATA: il fumetto col nome barrato sopra chi e' bloccato, e nessun suono ([D-622] (3)).
	// La cue e' la stessa del fumetto d'attivazione, `ARTUnit::ShowSkillCallout`, con il fumetto marcato come barrato.
	Out.Add(FRTPresentationBinding(ERTResolvedEventType::ActionBlocked,
		{ FName(TEXT("ShowSkillCallout")) }));

	return Out;
}

int32 URTPresentationBindingLibrary::DeclaredEventTypeCount()
{
	const UEnum* Enum = StaticEnum<ERTResolvedEventType>();
	// `NumEnums() - 1`: l'ultimo e' il `_MAX` sintetico che UHT aggiunge, e non e' un valore scrivibile.
	// Senza reflection non esiste una risposta onesta: `0` e' l'unica che non finge una copertura.
	return Enum ? FMath::Max(0, Enum->NumEnums() - 1) : 0;
}

FString URTPresentationBindingLibrary::EventTypeName(ERTResolvedEventType Type)
{
	const UEnum* Enum = StaticEnum<ERTResolvedEventType>();
	return Enum ? Enum->GetNameStringByValue(static_cast<int64>(Type))
	            : FString::Printf(TEXT("%d"), static_cast<int32>(Type));
}

TArray<FString> URTPresentationBindingLibrary::FindMissingBindings(
	const TArray<FRTPresentationBinding>& Bindings)
{
	TArray<FString> Missing;

	const UEnum* Enum = StaticEnum<ERTResolvedEventType>();
	if (!Enum)
	{
		// Senza reflection il gate non puo' sapere cosa coprire, e tacere sarebbe la risposta peggiore:
		// direbbe «tutto coperto» proprio quando non ha guardato niente.
		Missing.Add(TEXT("ERTResolvedEventType: reflection non disponibile, copertura non verificabile"));
		return Missing;
	}

	// Si itera l'ENUM, non le voci: e' cio' che rende coperto per costruzione un valore aggiunto domani.
	// L'ordine dell'uscita segue i valori dell'enum, quindi e' deterministico senza bisogno di ordinare.
	const int32 Count = Enum->NumEnums() - 1;
	for (int32 I = 0; I < Count; ++I)
	{
		const ERTResolvedEventType Type = static_cast<ERTResolvedEventType>(Enum->GetValueByIndex(I));
		const FString TypeName = Enum->GetNameStringByIndex(I);

		// Quante voci parlano di questo tipo. Zero e' una dimenticanza; piu' di una e' un'ambiguita', e
		// un'ambiguita' non e' una dichiarazione: quale delle due valga non lo decide chi legge.
		const FRTPresentationBinding* Found = nullptr;
		int32 Declared = 0;
		for (const FRTPresentationBinding& B : Bindings)
		{
			if (B.Type == Type)
			{
				++Declared;
				if (!Found) { Found = &B; }
			}
		}

		if (Declared == 0)
		{
			Missing.Add(FString::Printf(TEXT("%s: nessuna voce lo dichiara"), *TypeName));
			continue;
		}
		if (Declared > 1)
		{
			Missing.Add(FString::Printf(
				TEXT("%s: dichiarato %d volte, quale valga e' ambiguo"), *TypeName, Declared));
			continue;
		}

		if (Found->Kind == ERTPresentationKind::NoPresentation)
		{
			// `NoPresentation` senza motivo e' indistinguibile da una dimenticanza che ha imparato a tacere:
			// e' il default implicito che `D-278` vieta, scritto a mano.
			if (Found->Rationale.TrimStartAndEnd().IsEmpty())
			{
				Missing.Add(FString::Printf(
					TEXT("%s: NoPresentation dichiarato senza motivo scritto"), *TypeName));
			}
			continue;
		}

		if (Found->Kind == ERTPresentationKind::PendingPresentation)
		{
			// ✅ Una voce «in attesa» BEN FORMATA **copre** (`#2483`), e non e' una concessione: se il gate
			// andasse rosso su uno stato legittimo, la pressione sarebbe a cancellare la distinzione per
			// tornare verdi — e il gate tornerebbe a misurare niente. Rosso solo se e' MAL formata.
			if (Found->Rationale.TrimStartAndEnd().IsEmpty())
			{
				Missing.Add(FString::Printf(
					TEXT("%s: PendingPresentation dichiarato senza motivo scritto"), *TypeName));
				continue;
			}
			// 🔑 Senza owner, «in attesa» e' una promessa che nessuno puo' riscuotere: non si puo' chiedere
			// *«quell'owner e' ancora aperto?»*, che e' l'unica domanda per cui questo stato esiste.
			if (Found->PendingOwner.TrimStartAndEnd().IsEmpty())
			{
				Missing.Add(FString::Printf(
					TEXT("%s: PendingPresentation dichiarato senza owner che la sciolga"), *TypeName));
			}
			continue;
		}

		// `Cues` senza cue valide: la voce esiste, e non copre nulla. `NAME_None` non conta — dichiarare una
		// chiave vuota e' il widget dichiarato e mai disegnato.
		int32 ValidCues = 0;
		for (const FName& Cue : Found->Cues)
		{
			if (!Cue.IsNone()) { ++ValidCues; }
		}
		if (ValidCues == 0)
		{
			Missing.Add(FString::Printf(
				TEXT("%s: dichiarato con cue, ma nessuna cue valida"), *TypeName));
		}
	}

	return Missing;
}

namespace
{
	/**
	 * Gli stati che RIDUCONO l'andatura.
	 *
	 * 🔑 **Una tabella, non un `if` sparso**, per la ragione che [`D-406`] ha scritto per un criterio
	 * vicino: un confronto per nome disseminato *«lascerebbe fuori la prossima senza che nulla diventi
	 * rosso»*. Una voce nuova si aggiunge QUI, e il test che la enumera cade se qualcuno la dimentica.
	 *
	 * ⚠️ Il nome arriva dal TAG e non da un letterale: se `Status.Slow` viene rinominato, questo segue.
	 * ⛔ `Status.Root` NON e' in elenco: azzera il budget, quindi l'unita' non si muove affatto e non
	 * esiste un'anim da rendere. Un'andatura per chi sta fermo sarebbe un segnale senza referente.
	 */
	bool ReducesGait(const FName& StatusName)
	{
		return StatusName == TAG_Status_Slow.GetTag().GetTagName();
	}
}

ERTGraykitLocomotionStyle URTPresentationBindingLibrary::StyleForMovement(ERTMatchPhase Phase,
	const TArray<FName>& ActiveStatusNames)
{
	// `#2881` — lo stato del corpo viene PRIMA della fase. Gli stati arrivano da
	// `FRTResolvedEvent::SourceStatusNames` (`#3117`), cioe' da com'era l'unita' **quando si e' mossa**:
	// ⛔ chi chiama non deve leggerli dall'unita' viva, che al playback direbbe un'altra cosa.
	for (const FName& StatusName : ActiveStatusNames)
	{
		if (ReducesGait(StatusName))
		{
			return ERTGraykitLocomotionStyle::Reduced;
		}
	}

	switch (Phase)
	{
	case ERTMatchPhase::Dash:
		// L'unica fase che corre. Il Dash e' uno scatto dichiarato, non un Move piu' lungo, e
		// `DescriptorForStyle(Run)` lo rende con una COMPOSIZIONE diversa — non con magnitudini piu' alte.
		return ERTGraykitLocomotionStyle::Run;

	// ⚠️ **Le altre fasi si elencano invece di cadere in un `default` muto**, ed e' cio' che rende questa
	// funzione una tabella leggibile invece di una scorciatoia. Il `Blast` in particolare muove le unita'
	// (knockback) e finisce qui: un knockback non e' una corsa, e' uno spostamento subito.
	case ERTMatchPhase::Move:
	case ERTMatchPhase::Blast:
	case ERTMatchPhase::Planning:
	case ERTMatchPhase::Prep:
	case ERTMatchPhase::Cleanup:
	case ERTMatchPhase::MatchEnded:
		return ERTGraykitLocomotionStyle::Normal;

	default:
		// ⛔ Un valore che questa build non conosce: andatura neutra, mai un crash e mai un ensure. La
		// presentazione degrada; e' la simulazione che deve essere rumorosa quando incontra l'ignoto.
		return ERTGraykitLocomotionStyle::Normal;
	}
}

// --- Il profilo FX per abilita' (#3578) -----------------------------------------------------------------------

FRTAbilityFxProfile URTPresentationBindingLibrary::MakeFxProfile(ERTActivationFxStyle Activation, ERTTracerStyle Tracer,
	ERTImpactFxStyle Impact, ERTFootprintFxStyle Footprint)
{
	FRTAbilityFxProfile P;
	P.Activation = Activation;
	P.Tracer = Tracer;
	P.Impact = Impact;
	P.Footprint = Footprint;
	return P;
}

FRTAbilityFxProfile URTPresentationBindingLibrary::DefaultFxProfileFor(ERTAbilityShape Shape)
{
	// La grammatica di #2454 per forma (spec §2.2). ⚠️ `Single`/`Line` sono le sole forme con un tracer di default,
	// quindi le sole con un VOLO (R13, `URTPlaybackLibrary::IsTracerEligible`).
	switch (Shape)
	{
	case ERTAbilityShape::Single:
		return MakeFxProfile(ERTActivationFxStyle::Ring, ERTTracerStyle::Projectile, ERTImpactFxStyle::Marker, ERTFootprintFxStyle::None);
	case ERTAbilityShape::Line:
		return MakeFxProfile(ERTActivationFxStyle::Ring, ERTTracerStyle::Jet, ERTImpactFxStyle::Marker, ERTFootprintFxStyle::None);
	case ERTAbilityShape::Area:
		return MakeFxProfile(ERTActivationFxStyle::Ring, ERTTracerStyle::None, ERTImpactFxStyle::Marker, ERTFootprintFxStyle::AreaPulse);
	case ERTAbilityShape::Cone:
		return MakeFxProfile(ERTActivationFxStyle::Ring, ERTTracerStyle::None, ERTImpactFxStyle::Marker, ERTFootprintFxStyle::ConeSweep);
	}
	return FRTAbilityFxProfile();
}

const TArray<TPair<FName, FRTAbilityFxProfile>>& URTPresentationBindingLibrary::DeclaredFxOverrideRows()
{
	// La mappa approvata dall'autore (spec §2.2, D5). Notazione: Activation · Tracer · Impact · Footprint.
	// Le ragioni stanno nella spec, una riga per override; qui solo i dati.
	// ⚠️ `Hero.Gadget.ReactiveCapacitor` NON ha riga (F22, ➕ rev2.): il suo contrattacco non emette un evento `Attack`
	// (`ARTTurnManager::ResolveCombatPasses` emette `Attack` per i colpi del piano, e accoda dopo i contrattacchi di
	// `RunReactionPass`), quindi non ha colpo da disegnare; resta il default della forma.
	static const TArray<TPair<FName, FRTAbilityFxProfile>> Righe = []()
	{
		using A = ERTActivationFxStyle;
		using T = ERTTracerStyle;
		using I = ERTImpactFxStyle;
		using F = ERTFootprintFxStyle;
		TArray<TPair<FName, FRTAbilityFxProfile>> R;
		auto Riga = [&R](const TCHAR* Id, const FRTAbilityFxProfile& P) { R.Emplace(FName(Id), P); };
		Riga(TEXT("Hero.Gadget.LinearDischarge"), URTPresentationBindingLibrary::MakeFxProfile(A::Ring,  T::Zigzag, I::Marker, F::None));
		Riga(TEXT("Hero.Gadget.Overload"),        URTPresentationBindingLibrary::MakeFxProfile(A::Flash, T::None,   I::Marker, F::AreaPulse));
		Riga(TEXT("Hero.Muiren.CircularTide"),   URTPresentationBindingLibrary::MakeFxProfile(A::Pulse, T::None,   I::None,   F::None)); // #3593: una cura non ha un colpo, quindi ne' Marker ne' onda (spec SP5 F4, R7)
		Riga(TEXT("Hero.Muiren.TideGuard"),      URTPresentationBindingLibrary::MakeFxProfile(A::Pulse, T::None,   I::None,   F::None));
		Riga(TEXT("Hero.Riktor.Ram"),            URTPresentationBindingLibrary::MakeFxProfile(A::Ring,  T::None,   I::Marker, F::None));
		Riga(TEXT("Hero.Ivrin.InterceptShot"),   URTPresentationBindingLibrary::MakeFxProfile(A::Flash, T::None,   I::None,   F::None));
		Riga(TEXT("Hero.Ivrin.PassingBlade"),    URTPresentationBindingLibrary::MakeFxProfile(A::Ring,  T::None,   I::Marker, F::None));
		Riga(TEXT("Hero.Ivrin.Feint"),           URTPresentationBindingLibrary::MakeFxProfile(A::Flash, T::None,   I::None,   F::None));
		Riga(TEXT("Hero.Ivrin.PhaseGuard"),      URTPresentationBindingLibrary::MakeFxProfile(A::Pulse, T::None,   I::None,   F::None));
		Riga(TEXT("Action.Charge"),              URTPresentationBindingLibrary::MakeFxProfile(A::Ring,  T::None,   I::Marker, F::None));
		// #3578, Ruling R15 del controller (review del Task 2, la logica della riga `Ram`): un'azione CORE che conta come
		// attacco (`bCountsAsAttack`) ed e' A CONTATTO — `RangeCells == 1` — non disegna un proiettile: dalla cella adiacente
		// mentirebbe. ⚠️ `RangeCells <= 0` NON e' contatto: e' «la portata del portatore» (`FRTActionDef::RangeCells`, punto 2),
		// quindi `BasicAttack`, `PrecisionAttack`, `HeavyAttack` e `MarkTarget` tengono il default della forma.
		// Si misura sul catalogo: `URTCatalogLibrary::GetCoreActionCatalog()` filtrato su `bCountsAsAttack && RangeCells == 1`
		// — e' cio' che `Fx.DeclaredOverridesMatchTheProposal` deriva e confronta con queste righe, che restano esplicite.
		// Forma: `FRTActionDef` non porta `Shape`; l'azione core vive in un `URTActionData` di forma `Single` (default del
		// campo, `Ability/RTActionData.h`). Volo di `Single` (R13); attivazione, impatto e impronta del default di `Single`.
		Riga(TEXT("Action.Push"),                URTPresentationBindingLibrary::MakeFxProfile(A::Ring,  T::None,   I::Marker, F::None));
		Riga(TEXT("Action.Root"),                URTPresentationBindingLibrary::MakeFxProfile(A::Ring,  T::None,   I::Marker, F::None));
		Riga(TEXT("Action.Slow"),                URTPresentationBindingLibrary::MakeFxProfile(A::Ring,  T::None,   I::Marker, F::None));
		Riga(TEXT("Action.Interrupt"),           URTPresentationBindingLibrary::MakeFxProfile(A::Ring,  T::None,   I::Marker, F::None));
		return R;
	}();
	return Righe;
}

const TMap<FName, FRTAbilityFxProfile>& URTPresentationBindingLibrary::DeclaredFxOverrides()
{
	static const TMap<FName, FRTAbilityFxProfile> Mappa = []()
	{
		TMap<FName, FRTAbilityFxProfile> M;
		for (const TPair<FName, FRTAbilityFxProfile>& Riga : URTPresentationBindingLibrary::DeclaredFxOverrideRows())
		{
			M.Add(Riga.Key, Riga.Value);
		}
		return M;
	}();
	return Mappa;
}

FRTAbilityFxProfile URTPresentationBindingLibrary::FxProfileForIn(const TMap<FName, FRTAbilityFxProfile>& Overrides,
	FName ActionId, FName BaseActionId, ERTAbilityShape Shape)
{
	// R12 (spec §2.2, F8): nessuna azione, nessun profilo — gli attacchi legacy restano senza FX e senza volo.
	if (ActionId.IsNone() && BaseActionId.IsNone())
	{
		return FRTAbilityFxProfile();
	}
	if (!ActionId.IsNone())
	{
		if (const FRTAbilityFxProfile* P = Overrides.Find(ActionId))
		{
			return *P;
		}
	}
	if (!BaseActionId.IsNone())
	{
		if (const FRTAbilityFxProfile* P = Overrides.Find(BaseActionId))
		{
			return *P;
		}
	}
	return DefaultFxProfileFor(Shape);
}

FRTAbilityFxProfile URTPresentationBindingLibrary::FxProfileFor(FName ActionId, FName BaseActionId, ERTAbilityShape Shape)
{
	return FxProfileForIn(DeclaredFxOverrides(), ActionId, BaseActionId, Shape);
}

const TArray<TPair<FName, FRTChainFxBinding>>& URTPresentationBindingLibrary::DeclaredChainFxRows()
{
	// [D-621], decisa dall'autore: la scarica rimbalza a catena lungo la linea, sopra lo zigzag del profilo.
	// L'asset e' la copia, nel progetto, del Blueprint del pack su spline (guida `docs/technical/runbooks/guida-vfx-skill.md`,
	// che sta sul ramo `docs/guida-vfx-skill` e non ancora su `main`):
	// l'autore ha scelto «una spline per salto e scegli tu il socket», quindi un attore per salto con la sua spline.
	// Il socket e' `canister_main`, la sfera sulla spalla: e' quello che anima `LMB_Fire_B_Slow_V1`, la clip dello sparo.
	// ⚠️ L'asset vive sotto `Content/`, che git ignora salvo eccezioni: su un clone che non lo ha il salto non si lancia.
	static const TArray<TPair<FName, FRTChainFxBinding>> Righe = []()
	{
		TArray<TPair<FName, FRTChainFxBinding>> R;
		FRTChainFxBinding Scarica;
		Scarica.ArcClass = FSoftClassPath(TEXT("/Game/RT/Characters/Gadget/FX/BP_Gadget_LinearDischarge_Arc.BP_Gadget_LinearDischarge_Arc_C"));
		Scarica.SourceSocket = FName(TEXT("canister_main"));
		// `LifeSeconds` resta al default di `FRTChainFxBinding`.
		R.Emplace(FName(TEXT("Hero.Gadget.LinearDischarge")), Scarica);
		return R;
	}();
	return Righe;
}

namespace
{
	/** ➕ #4166: l'override di test della classe dell'arco. Vuoto in produzione. */
	FSoftClassPath GChainArcClassOverrideForTest;
}

FSoftClassPath URTPresentationBindingLibrary::ChainArcClassFor(const FRTChainFxBinding& Fx)
{
	return GChainArcClassOverrideForTest.IsNull() ? Fx.ArcClass : GChainArcClassOverrideForTest;
}

void URTPresentationBindingLibrary::SetChainArcClassOverrideForTest(const FSoftClassPath& Class)
{
	GChainArcClassOverrideForTest = Class;
}

const FRTChainFxBinding* URTPresentationBindingLibrary::ChainFxFor(FName ActionId, FName BaseActionId)
{
	for (const FName Id : { ActionId, BaseActionId })
	{
		if (Id.IsNone())
		{
			continue;
		}
		for (const TPair<FName, FRTChainFxBinding>& Riga : DeclaredChainFxRows())
		{
			if (Riga.Key == Id)
			{
				return &Riga.Value;
			}
		}
	}
	return nullptr;
}
