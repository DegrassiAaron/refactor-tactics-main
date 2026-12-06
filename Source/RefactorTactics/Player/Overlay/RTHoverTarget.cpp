#include "Player/Overlay/RTHoverTarget.h"
#include "Ability/RTActionData.h"
#include "Ability/Catalog/RTCatalogLibrary.h" // IsFastMovement: lo scatto non bersaglia un'unita'
#include "Combat/RTCombatLibrary.h"
#include "Combat/RTHexCombatLibrary.h"
#include "Map/RTHexMapAsset.h"
#include "Map/Actor/RTHexMapActor.h"
#include "Player/Planning/RTPlanningSnapshot.h" // lo snapshot e le unita' dell'anteprima, come `RTPlanningPreview::Refresh`
#include "Player/RTPlayerController.h"
#include "Player/RTPlayerState.h"              // TeamIdOf, ControlGroupOf: chi comanda chi, come il click
#include "Turn/RTPlanEntry.h"
#include "Turn/RTTurnManager.h"                // PlayerAimMap: la mira si giudica sulla mappa della squadra
#include "Turn/Resolution/RTHexSim.h"          // FRTHexSnapshot
#include "UI/HUD/RTHudViewModel.h"             // MakeBlastPreviewPlanForEntry: la traduzione piano -> anteprima e' una sola
#include "Unit/RTUnit.h"
#include "EngineUtils.h"                       // TActorIterator: le unita' NOTE sulla cella puntata

namespace
{
	/**
	 * Il giocatore di questo controller comanda `Unit`? E' il corpo di `ARTPlayerController::IsUnitCommandedByThisPlayer`, che e'
	 * privato: la stessa chiamata con gli stessi argomenti, quella che `DispatchUnitClick` e la guardia di `OnSelect` fanno.
	 */
	bool HoverTargetCommands(const ARTPlayerController& PC, const ARTUnit* Unit)
	{
		return Unit != nullptr && URTCombatLibrary::CanPlayerControlUnitInGroup(Unit->TeamId, Unit->ControlGroup,
			ARTPlayerState::TeamIdOf(&PC), ARTPlayerState::ControlGroupOf(&PC), Unit->bIsBotControlled);
	}
}

FRTHoverTargetFacts RTHoverTarget::Gather(const ARTPlayerController& PC, const ARTUnit* TraceUnit)
{
	FRTHoverTargetFacts Facts;

	// ⛔ **Un'unita' che la squadra non conosce non e' il corpo colpito dal raggio, e lo si decide QUI, prima di leggerne
	// qualunque altra cosa** ([D-225]). Da qui in giu' un nemico ignoto e il pavimento sono la stessa raccolta, quindi la stessa
	// vista in ogni campo. E' difesa in profondita', non una divergenza dal click: col flag falso la collisione e' spenta
	// (`ARTUnit::SetKnownToObserver` -> `RefreshComponentVisibility` -> `SetActorEnableCollision`; `Veil.HiddenEnemyIsNotPickable`),
	// quindi il raggio vero arriva al pavimento, e click e hover rispondono uguale. La guardia regge se un giorno non fosse cosi'.
	if (TraceUnit && !TraceUnit->IsKnownToObserver())
	{
		TraceUnit = nullptr;
	}

	// Le stesse uscite del click, nello stesso ordine: dove il click non mostrerebbe un rifiuto, nemmeno lo
	// slot lo mostra. Input inerte, nessun targeting — il click li tace o li dice altrove. ⏱️ *Fino a `#3833` apriva
	// l'elenco anche «azione non pronta»*: da `#3830`, in Pianificazione, quella armata e' sempre pronta.
	Facts.bInputInert = PC.IsPlanningInputInert();
	if (Facts.bInputInert)
	{
		return Facts;
	}
	Facts.Context = PC.GetPointerContext();
	if (Facts.Context != ERTPointerContext::Targeting)
	{
		return Facts;
	}
	const ARTUnit* Unit = PC.GetSelectedUnit();
	Facts.bHasUnit = Unit != nullptr;
	if (!Unit)
	{
		return Facts;
	}
	const int32 Armed = Unit->SelectedAbilityIndex;
	const URTActionData* Ability = Unit->GetAbility(Armed);
	Facts.bHasAbility = Ability != nullptr;
	if (!Ability)
	{
		return Facts;
	}
	Facts.AbilityIndex = Armed;
	// Carica e scatto non bersagliano un'unita': il click li manda alla cella o li rifiuta a parole
	// (`HandleClickOnUnit`), senza un `ERTTargetRefusal`.
	Facts.bChargeOrFastMove = Ability->Def.MovementStyle == ERTMovementStyle::LinearCharge
		|| URTCatalogLibrary::IsFastMovement(Ability->Def);
	Facts.Kind = PC.GetPointerTargetKind();
	// [D-464]: la stessa origine del click che questo stato anticipa — la fase dell'azione ARMATA.
	Facts.AimOrigin = Unit->AimOriginFor(Ability->Def.ResolutionPhase);

	// ➕ Le porte dell'accettazione che non leggono la mappa: tutte letture di campi, nessun giro sul mondo.
	// ⚠️ `IsDockReadOnly` e non `IsPlanningWriteBlocked`, ed e' la stessa domanda: l'altra meta', `IsWorldReadOnly`, e' vera solo per
	// i contesti `ResolutionPlayback`, `ReactionWindow` e `Modal`, e qui il contesto e' `Targeting`. Richiederla rileggerebbe il
	// contesto — un altro giro per il manager del turno — a ogni tick della barra, per una risposta gia' nota.
	Facts.bDockReadOnly = PC.IsDockReadOnly();
	// `Ctrl` tenuto: in `OnSelect` il sinistro arma un gesto della camera ed esce, senza selezionare ne' mirare (#1772).
	Facts.bCameraGesture = PC.GetCameraGestures().IsModifierDown();
	// La guardia d'autorita' in cima a `OnSelect`: una selezionata che il giocatore non comanda viene deselezionata, e il click
	// non mira niente.
	Facts.bSelectedCommandable = HoverTargetCommands(PC, Unit);
	Facts.bPredictive = Ability->Def.PredictiveTargeting != ERTPredictiveTargeting::None;
	const FRTUnitPlan& Plan = Unit->GetPlan();
	Facts.bTargetDeclared = Plan.PlannedAbilityIndex() == Armed
		&& (Plan.PlannedAttackTarget() != nullptr || Plan.bAttackTargetsCell());

	// La stessa ricerca di `HexMapWithContext` nel controller: la prima mappa del livello e la sua scala, poi la copia della
	// squadra.
	FVector Origin; float HexSize; float LayerH; const URTHexMapAsset* ActorMap = nullptr;
	const ARTHexMapActor* HexMap = ARTHexMapActor::FindInWorld(PC.GetWorld());
	if (HexMap)
	{
		ActorMap = HexMap->GetHexContext(Origin, HexSize, LayerH);
	}
	const URTHexMapAsset* Map = ARTTurnManager::PlayerAimMap(&PC, Unit->TeamId, ActorMap); // [D-465] (3), `#2794`
	Facts.bHasMap = HexMap && Map;
	if (!Facts.bHasMap)
	{
		return Facts;
	}

	// ➕ **Il corpo colpito dal raggio, prima della cella sotto il cursore**: e' l'ordine di `OnSelect`, e il click su un corpo non
	// chiede la cella dell'hover. Senza raggio (`RefusalUnderPointerForArmed`) questo blocco non gira.
	if (TraceUnit)
	{
		Facts.bHasTraceUnit = true;
		Facts.TraceUnit = TraceUnit;
		Facts.TraceCell = TraceUnit->Cell;
		Facts.bTraceCommandable = HoverTargetCommands(PC, TraceUnit);
		Facts.bTraceIsSelected = TraceUnit == Unit;
		// I rifiuti solo dove `Decide` li legge: un corpo che il click seleziona non ha niente da mirare.
		if (!Facts.bTraceCommandable && !Facts.bTraceIsSelected)
		{
			if (Facts.bPredictive)
			{
				// `HandleClickOnUnit` -> `HandleClickOnCell(ClickedUnit->Cell)`: la mappa dell'attore contiene la cella, poi la porta
				// della cella (`HandleTargetCell`) sulla copia di squadra.
				Facts.bTraceCellInMap = ActorMap->ContainsCell(Facts.TraceCell) && Map->ContainsCell(Facts.TraceCell);
				Facts.TraceCellRefusal = URTCombatLibrary::DescribeCellTargetRefusal(Map, Facts.AimOrigin, Facts.TraceCell,
					Ability->RangeCells, Ability->Def.LineOfSightPolicy, Ability->Def.MinRangeCells,
					URTCombatLibrary::CrossLayerAimFor(Ability->Def)).Refusal;
			}
			else
			{
				// `HandleClickOnUnit`: `ClassifyHexTargeting` sulla copia di squadra, poi la guardia della conoscenza. La coppia ha un
				// nome, ed e' quella dello slot: `None` se e solo se il motivo e' `Ok` per un bersaglio noto.
				Facts.TraceUnitRefusal = URTCombatLibrary::RefusalForKnownTarget(Map, Facts.AimOrigin, Facts.TraceCell,
					Ability->RangeCells, Ability->Def.LineOfSightPolicy, TraceUnit->IsKnownToObserver(),
					Ability->Def.MinRangeCells, URTCombatLibrary::CrossLayerAimFor(Ability->Def));
			}
		}
	}

	if (!HexMap->IsHoveredCellValid())
	{
		return Facts;
	}
	const FRTCellId Cell = HexMap->GetHoveredCell();
	if (!Map->ContainsCell(Cell))
	{
		return Facts;
	}
	Facts.bHoveredInMap = true;
	Facts.HoveredCell = Cell;

	switch (Facts.Kind)
	{
	case ERTPointerTargetKind::Unit:
	{
		if (Facts.bChargeOrFastMove)
		{
			return Facts;
		}
		// Solo le unita' NOTE: un'ombra sulla cella non accende niente (vedi il docstring di
		// `ARTPlayerController::RefusalUnderPointerForArmed`). E' la stessa guardia del click, che su un bersaglio ignoto esce
		// senza dire niente.
		//
		// ⚠️ **Il flag si passa VERO anche dopo la guardia, e non `true`**: e' cio' che fa il sito del click,
		// e per la stessa ragione — `RefusalForKnownTarget` collassa da se' un ignoto su `Nothing`, quindi la
		// privacy non dipende dalla sola condizione del ciclo (revisione indipendente di #3483).
		for (TActorIterator<ARTUnit> It(PC.GetWorld()); It; ++It)
		{
			const ARTUnit* Bersaglio = *It;
			if (!Bersaglio || Bersaglio == Unit || !Bersaglio->IsAlive() || Bersaglio->Cell != Cell
				|| !Bersaglio->IsKnownToObserver())
			{
				continue;
			}
			Facts.bKnownUnitOnCell = true;
			Facts.KnownUnitRefusal = URTCombatLibrary::RefusalForKnownTarget(Map, Facts.AimOrigin,
				Bersaglio->Cell, Ability->RangeCells, Ability->Def.LineOfSightPolicy, Bersaglio->IsKnownToObserver(),
				Ability->Def.MinRangeCells, URTCombatLibrary::CrossLayerAimFor(Ability->Def));
			return Facts;
		}
		return Facts;
	}
	case ERTPointerTargetKind::Cell:
		// La porta del click su una cella (`HandleTargetCell`), non la coppia delle unita': una cella non
		// ha un flag di conoscenza, e il suo rifiuto non guarda chi la occupa (`#2791`).
		Facts.CellRefusal = URTCombatLibrary::DescribeCellTargetRefusal(Map, Facts.AimOrigin,
			Cell, Ability->RangeCells, Ability->Def.LineOfSightPolicy, Ability->Def.MinRangeCells,
			URTCombatLibrary::CrossLayerAimFor(Ability->Def)).Refusal;
		break;
	case ERTPointerTargetKind::None:
	case ERTPointerTargetKind::Edge:
	case ERTPointerTargetKind::Object:
		break;
	}
	return Facts;
}

namespace
{
	/** La regola del rifiuto per cella, quella che la funzione del controller aveva: e' cio' che lo slot mostra ([D-459]). */
	ERTTargetRefusal HoverTargetSlotRefusal(const FRTHoverTargetFacts& Facts)
	{
		if (Facts.bInputInert || Facts.Context != ERTPointerContext::Targeting || !Facts.bHasUnit || !Facts.bHasAbility
			|| !Facts.bHoveredInMap)
		{
			return ERTTargetRefusal::None;
		}
		switch (Facts.Kind)
		{
		case ERTPointerTargetKind::Unit:
			// Carica e scatto: il click non risponde con un `ERTTargetRefusal`. Senza un'unita' NOTA sulla cella non c'e'
			// niente da rifiutare: un'ombra e una cella vuota tacciono uguali ([D-225]).
			return !Facts.bChargeOrFastMove && Facts.bKnownUnitOnCell ? Facts.KnownUnitRefusal : ERTTargetRefusal::None;
		case ERTPointerTargetKind::Cell:
			return Facts.CellRefusal;
		case ERTPointerTargetKind::None:
		case ERTPointerTargetKind::Edge:
		case ERTPointerTargetKind::Object:
			break;
		}
		return ERTTargetRefusal::None;
	}

	void HoverTargetAcceptOnCell(FRTHoverTargetView& View, const FRTCellId& Cell)
	{
		View.bAccepted = true;
		View.bTargetsCell = true;
		View.TargetCell = Cell;
	}

	/**
	 * **Il click poserebbe il bersaglio?** La strada di `OnSelect`, uscita per uscita: i fatti non dicono niente di piu' di quello
	 * che il click guarda, e ogni `return` qui ha la sua uscita nel controller. Le uscite, e la porta che le rispecchia:
	 * - `OnSelect`, il modificatore della camera tenuto -> `bCameraGesture`;
	 * - `OnSelect`, l'input inerte; e `HandleClickOnUnit`, `HandleTargetCell` -> la guardia di `Decide` (`bInputInert`);
	 * - `OnSelect`, la selezionata che non si comanda -> `bSelectedCommandable`;
	 * - `DispatchUnitClick`, `ResolveOutcome` non `Confirm`, o il cliccato e' la selezionata -> `bTraceCommandable`, `bTraceIsSelected`;
	 * - `HandleClickOnUnit` e `HandleClickOnCell`, la barra in sola lettura -> `bDockReadOnly`; senza mappa -> `bHasMap`;
	 * - `HandleClickOnUnit`, la carica o il movimento rapido -> `bChargeOrFastMove`;
	 * - `HandleClickOnUnit`, la predittiva -> `HandleClickOnCell(ClickedUnit->Cell)` -> `bPredictive`, `bTraceCellInMap`, `TraceCellRefusal`;
	 * - `HandleClickOnUnit`, `ClassifyHexTargeting` non `Ok` o il bersaglio ignoto -> `TraceUnitRefusal`;
	 * - `HandleClickOnCell`, la cella fuori mappa -> `bHoveredInMap`; in `Targeting` solo il tipo `Cell` va a `HandleTargetCell` -> `Kind`;
	 * - `HandleTargetCell`, `DescribeCellTargetRefusal` -> `CellRefusal`.
	 */
	void HoverTargetAccept(const FRTHoverTargetFacts& Facts, FRTHoverTargetView& View)
	{
		// Le porte comuni. Carica e scatto non sono in `Targeting` (`GetPointerContext`), e se ci fossero il click li manderebbe
		// alla cella o li rifiuterebbe a parole; la barra in sola lettura ferma `HandleClickOnUnit` e `HandleClickOnCell`; una
		// selezionata che non si comanda la deseleziona `OnSelect`; senza mappa nessuno dei due rami mira. Con `Ctrl` tenuto il
		// click e' un gesto della camera (`OnSelect`, prima di ogni altra uscita di gioco).
		if (Facts.bCameraGesture || Facts.bChargeOrFastMove || Facts.bDockReadOnly || !Facts.bSelectedCommandable || !Facts.bHasMap)
		{
			return;
		}
		// Il selettore del verso di `OnSelect` non ha una porta qui: in `Targeting` reclama il click solo per un'azione di tipo `None`,
		// e per quel tipo nessun ramo qui sotto accetta (il pavimento vuole `Cell`; sul corpo un supporto ha portata 0).
		if (Facts.bHasTraceUnit)
		{
			// `DispatchUnitClick`: la riga di matrice e poi «una selezionata diversa da quella cliccata». Il corpo nei fatti e'
			// noto per costruzione (`Gather` scarta l'ignoto), quindi `bObserved` e' vero. ⚠️ L'ultimo argomento — «la carica armata
			// punta quel nemico» — e' vero solo per una carica, e la carica e' uscita sopra: qui e' falso.
			const ERTPointerOutcome Outcome = URTPointerLibrary::ResolveOutcome(Facts.Context, /*bHitUnit=*/ true,
				Facts.bTraceCommandable, /*bObserved=*/ true, /*bArmedChargeTargetsUnit=*/ false);
			if (Outcome != ERTPointerOutcome::Confirm || Facts.bTraceIsSelected)
			{
				return; // una propria unita' comandabile: il click la SELEZIONA, e il pavimento non si prova (`OnSelect`)
			}
			if (Facts.bPredictive)
			{
				// `HandleClickOnUnit` manda la predittiva a `HandleClickOnCell(ClickedUnit->Cell)`, che arriva a `HandleTargetCell`
				// solo se l'azione chiede una cella: la regola del pavimento, sulla cella dell'unita', a terra.
				if (Facts.Kind == ERTPointerTargetKind::Cell && Facts.bTraceCellInMap
					&& Facts.TraceCellRefusal == ERTTargetRefusal::None)
				{
					HoverTargetAcceptOnCell(View, Facts.TraceCell);
				}
				return;
			}
			// `HandleClickOnUnit`: `ClassifyHexTargeting` dice `Ok` e il bersaglio e' noto. ⚠️ Anche un'AREA sul corpo di un'unita'
			// scrive l'unita' (`DeclareAttackOnUnit`): il bersaglio e' lei, e l'area la segue.
			if (Facts.TraceUnitRefusal == ERTTargetRefusal::None)
			{
				View.bAccepted = true;
				View.bTargetsCell = false;
				View.TargetCell = Facts.TraceCell;
				View.TargetUnit = Facts.TraceUnit;
			}
			return;
		}
		// Il pavimento: `HandleClickOnCell` arriva a `HandleTargetCell` solo per un'azione che chiede una cella; con un bersaglio
		// unita' il click sul pavimento non dichiara un bersaglio (prosegue come waypoint).
		if (Facts.Kind == ERTPointerTargetKind::Cell && Facts.bHoveredInMap && Facts.CellRefusal == ERTTargetRefusal::None)
		{
			HoverTargetAcceptOnCell(View, Facts.HoveredCell);
		}
	}
}

FRTHoverTargetView RTHoverTarget::Decide(const FRTHoverTargetFacts& Facts)
{
	FRTHoverTargetView View;
	View.Refusal = HoverTargetSlotRefusal(Facts);
	// ⛔ **L'accettazione non e' «il rifiuto e' `None`»**: quello e' `None` anche fuori da `Targeting`, sulla cella fuori mappa e, per
	// un bersaglio unita', su ogni cella senza un'unita' nota — proprio dove il click non pianifica. E' un predicato suo.
	if (Facts.bInputInert || Facts.Context != ERTPointerContext::Targeting || !Facts.bHasUnit || !Facts.bHasAbility)
	{
		return View;
	}
	// Cio' che la vista porta per chi disegna anche quando il click rifiuterebbe: il segno, la sua linea, lo slot.
	View.AbilityIndex = Facts.AbilityIndex;
	View.AimOrigin = Facts.AimOrigin;
	View.bDockReadOnly = Facts.bDockReadOnly;
	View.bCameraGesture = Facts.bCameraGesture;
	// Il corpo sotto il raggio che il click seleziona e non mira: `DispatchUnitClick` in `Targeting`, con `ResolveOutcome` che risponde
	// `Select` per un'unita' che si comanda, e «il cliccato e' la selezionata» che non arriva a `HandleClickOnUnit`. Se la selezionata non
	// si comanda, la guardia d'autorita' di `OnSelect` la deseleziona: nemmeno li' il click mira. Il corpo nei fatti e' noto per costruzione
	// (`Gather` scarta l'ignoto), e un'unita' che si comanda e' propria: questo campo non dice niente di un nemico ([D-225]).
	View.bClickSelectsUnit = Facts.bHasTraceUnit && (Facts.bTraceCommandable || Facts.bTraceIsSelected);
	View.bTargetDeclared = Facts.bTargetDeclared;
	View.bHoveredInMap = Facts.bHoveredInMap;
	View.HoveredCell = Facts.HoveredCell;
	HoverTargetAccept(Facts, View);
	return View;
}

bool FRTHoverTargetView::operator==(const FRTHoverTargetView& Other) const
{
	return Refusal == Other.Refusal && bAccepted == Other.bAccepted && bTargetDeclared == Other.bTargetDeclared
		&& bDockReadOnly == Other.bDockReadOnly && bCameraGesture == Other.bCameraGesture && bClickSelectsUnit == Other.bClickSelectsUnit
		&& bTargetsCell == Other.bTargetsCell
		&& TargetCell == Other.TargetCell
		&& TargetUnit == Other.TargetUnit && AbilityIndex == Other.AbilityIndex && AimOrigin == Other.AimOrigin
		&& HoveredCell == Other.HoveredCell && bHoveredInMap == Other.bHoveredInMap;
}

const ARTUnit* RTHoverTarget::TraceUnitUnderCursor(const ARTPlayerController& PC)
{
	// Lo stesso raggio di `OnSelect`, con la stessa guardia: fuori dalla scena UE estrapolerebbe il raggio (#3661).
	FHitResult Hit;
	if (!PC.IsCursorInsideScene() || !PC.GetHitResultUnderCursor(ECC_Visibility, /*bTraceComplex=*/ false, Hit))
	{
		return nullptr;
	}
	return Cast<ARTUnit>(Hit.GetActor());
}

FRTHoverTargetView RTHoverTarget::Judge(const ARTPlayerController& PC)
{
	// ⚡ **Il raggio solo in `Targeting`, e con l'input vivo**: l'arbitro chiede questo giudizio a ogni tick della partita — anche in
	// playback, in modale e a partita finita — e a ogni ricalcolo esplicito (`RefreshPlanningOverlay`). Fuori da `Targeting` costa la sola
	// lettura del contesto qui sotto (`GetPointerContext`, una ricerca del manager del turno). In `Targeting` il contesto e l'input inerte
	// si leggono due volte, qui e in `Gather`, e in piu' c'e' il raggio e la raccolta intera.
	// La vista e' la stessa di prima in ogni stato, e si vede leggendo: sulle stesse due uscite `Gather` esce prima di scrivere un fatto
	// che il raggio alimenti (il corpo colpito entra nei fatti solo dopo la mappa) e prima di leggere selezione e mappa, e `Decide`
	// restituisce la vista di default prima di leggere qualunque altro fatto — il rifiuto e' `None` (`HoverTargetSlotRefusal` ha le stesse
	// due guardie in testa) e nessun campo della vista e' ancora scritto. Senza raggio e senza raccolta, la risposta e' quella. Il contesto
	// si chiede per primo: fuori da `Targeting` basta lui (`HoverTarget.JudgeOutsideTargetingIsTheDefaultView`).
	if (PC.GetPointerContext() != ERTPointerContext::Targeting || PC.IsPlanningInputInert())
	{
		return FRTHoverTargetView();
	}
	return Decide(Gather(PC, TraceUnitUnderCursor(PC)));
}

FRTBlastPreview RTHoverTarget::BlastFor(const UWorld* World, const ARTUnit& Unit, const FRTHoverTargetView& View)
{
	if (!View.ShowsArea())
	{
		return FRTBlastPreview();
	}
	// 🔑 **Una sola derivazione delle celle colpite**: la stessa di `RTPlanningPreview::Refresh` dopo il click — lo snapshot e le
	// unita' di `RTPlanningSnapshot::For`, `MakeBlastPreviewPlanForEntry`, `MakeBlastPreview` — su una voce del piano costruita qui
	// col bersaglio della vista. Come in `Refresh`, uno snapshot mancato lascia le unita' vuote, e l'area esce vuota da sola.
	FRTHexSnapshot Snapshot;
	int32 UnitId = INDEX_NONE;
	TArray<ARTUnit*> Units;
	RTPlanningSnapshot::For(World, &Unit, Snapshot, UnitId, &Units);

	// ⛔ La voce e' LOCALE: il piano dell'unita' non si tocca. Porta i soli campi che `MakeBlastPreviewPlanForEntry` legge.
	FRTPlanEntry Entry;
	Entry.Class = ERTPlanEntryClass::Main;
	Entry.AbilityIndex = View.AbilityIndex;
	if (View.bTargetsCell)
	{
		Entry.bAttackTargetsCell = true;
		Entry.AttackCell = View.TargetCell;
	}
	else
	{
		// `AttackTarget` non e' const: la voce e' locale e non si riscrive mai nel piano, quindi il cast non apre una scrittura.
		Entry.AttackTarget = const_cast<ARTUnit*>(View.TargetUnit.Get());
	}
	const FRTBlastPreviewPlan Plan = URTHudViewModel::MakeBlastPreviewPlanForEntry(Unit, UnitId, Units, &Entry);
	return URTHexCombatLibrary::MakeBlastPreview(Plan, URTHudViewModel::MakeHexCombatUnits(Units));
}

bool RTHoverTarget::IsPredicted(const FRTHoverTargetView& View, const FRTBlastPreview& Blast)
{
	const bool bOnAUnit = View.bAccepted && !View.bTargetsCell;
	return bOnAUnit || Blast.bOriginFromPlannedDash;
}
