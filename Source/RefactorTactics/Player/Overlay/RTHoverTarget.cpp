#include "Player/Overlay/RTHoverTarget.h"
#include "Ability/RTActionData.h"
#include "Ability/Catalog/RTCatalogLibrary.h" // IsFastMovement: lo scatto non bersaglia un'unita'
#include "Combat/RTCombatLibrary.h"
#include "Map/RTHexMapAsset.h"
#include "Map/Actor/RTHexMapActor.h"
#include "Player/RTPlayerController.h"
#include "Turn/RTTurnManager.h"                // PlayerAimMap: la mira si giudica sulla mappa della squadra
#include "Unit/RTUnit.h"
#include "EngineUtils.h"                       // TActorIterator: le unita' NOTE sulla cella puntata

// `TraceUnit` non si legge in questo task: e' nella firma per il giudizio del click su un'unita', che viene dopo.
FRTHoverTargetFacts RTHoverTarget::Gather(const ARTPlayerController& PC, const ARTUnit* /*TraceUnit*/)
{
	FRTHoverTargetFacts Facts;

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

	// La stessa ricerca di `HexMapWithContext` nel controller: la prima mappa del livello e la sua scala, poi la copia della
	// squadra.
	FVector Origin; float HexSize; float LayerH; const URTHexMapAsset* Map = nullptr;
	const ARTHexMapActor* HexMap = ARTHexMapActor::FindInWorld(PC.GetWorld());
	if (HexMap)
	{
		Map = HexMap->GetHexContext(Origin, HexSize, LayerH);
	}
	Map = ARTTurnManager::PlayerAimMap(&PC, Unit ? Unit->TeamId : INDEX_NONE, Map); // [D-465] (3), `#2794`
	if (!HexMap || !Map || !HexMap->IsHoveredCellValid())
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
	// [D-464]: la stessa origine del click che questo stato anticipa — la fase dell'azione ARMATA.
	Facts.AimOrigin = Unit->AimOriginFor(Ability->Def.ResolutionPhase);

	Facts.Kind = PC.GetPointerTargetKind();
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

FRTHoverTargetView RTHoverTarget::Decide(const FRTHoverTargetFacts& Facts)
{
	FRTHoverTargetView View;
	if (Facts.bInputInert || Facts.Context != ERTPointerContext::Targeting || !Facts.bHasUnit || !Facts.bHasAbility
		|| !Facts.bHoveredInMap)
	{
		return View;
	}
	switch (Facts.Kind)
	{
	case ERTPointerTargetKind::Unit:
		// Carica e scatto: il click non risponde con un `ERTTargetRefusal`. Senza un'unita' NOTA sulla cella non c'e'
		// niente da rifiutare: un'ombra e una cella vuota tacciono uguali ([D-225]).
		if (!Facts.bChargeOrFastMove && Facts.bKnownUnitOnCell)
		{
			View.Refusal = Facts.KnownUnitRefusal;
		}
		break;
	case ERTPointerTargetKind::Cell:
		View.Refusal = Facts.CellRefusal;
		break;
	case ERTPointerTargetKind::None:
	case ERTPointerTargetKind::Edge:
	case ERTPointerTargetKind::Object:
		break;
	}
	return View;
}
