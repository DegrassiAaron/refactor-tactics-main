#include "Map/Overlay/RTAreaBorderSlots.h"

#include "Perception/RTEnemyArcLibrary.h"

FRTAreaBorderRequest RTAreaBorderSlots::RequestFor(const ERTAreaBorderSlot Slot, const FRTOverlayArea& Area)
{
	FRTAreaBorderRequest Request;
	Request.Area = Area;

	// Ogni slot ha il suo caso, senza `default`: uno slot nuovo dimenticato qui esce con la richiesta di default invece di
	// prendere a caso la riga di un altro, e `AreaBorder.Slots.TableMatchesTheSpec`, che gira su tutti gli slot, lo vede.
	switch (Slot)
	{
	case ERTAreaBorderSlot::ReachableSilent:
	case ERTAreaBorderSlot::Reachable:
	case ERTAreaBorderSlot::ReachableRun:
	case ERTAreaBorderSlot::OverBudget:
	case ERTAreaBorderSlot::Range:
	case ERTAreaBorderSlot::SkillFree:
	case ERTAreaBorderSlot::SkillBlocked:
	case ERTAreaBorderSlot::EnemyArc:
		Request.Mode = ERTAreaBorderMode::Perimeter;
		Request.Layer = ERTAreaBorderLayer::Base;
		break;

	// Le tre aree che oggi si disegnano a contorno spezzato: previsioni, non certezze. Il tratteggio resta il loro canale
	// non cromatico.
	case ERTAreaBorderSlot::SkillUnverdicted:
	case ERTAreaBorderSlot::FocusNormal:
	case ERTAreaBorderSlot::FocusRun:
	// I tratti in piu' oltre il primo (#4199, spec §5.2): hanno il colore della corsa, e il tratteggio dice che sono tratti
	// concatenati e non la corsa. Due slot alternati, perche' fra due tratti consecutivi resti un bordo.
	case ERTAreaBorderSlot::ReachableChained:
	case ERTAreaBorderSlot::ReachableChainedAlt:
		Request.Mode = ERTAreaBorderMode::Perimeter;
		Request.Layer = ERTAreaBorderLayer::Base;
		Request.bDashed = true;
		break;

	case ERTAreaBorderSlot::Hit:
	case ERTAreaBorderSlot::AllyHit:
	// L'area sotto il cursore (#3512) e' quella del bersaglio dichiarato, prima del click: la stessa riga, perche' il giocatore la
	// legga allo stesso modo.
	case ERTAreaBorderSlot::HoverHit:
	case ERTAreaBorderSlot::HoverAllyHit:
		Request.Mode = ERTAreaBorderMode::PerimeterAndCells;
		Request.Layer = ERTAreaBorderLayer::Cells;
		break;

	case ERTAreaBorderSlot::PathCells:
	case ERTAreaBorderSlot::SightBlock:
		Request.Mode = ERTAreaBorderMode::EveryCell;
		Request.Layer = ERTAreaBorderLayer::Cells;
		break;

	// Il cursore e l'origine dell'attacco stanno nello strato che nessuna area cancella: l'origine e' dentro l'area colpita
	// (`HexHitCells` non esclude `From`), e nello strato `Cells` la vincerebbe l'area e il segno «da qui parte» sparirebbe.
	// Qui la cella si legge origine e resta dentro il perimetro dell'area colpita; contende solo col cursore, che la vince.
	//
	// Ma la FORMA e' diversa (Ruling 17): il cursore e' una linea sottile (`EveryCell`), l'origine un esagono luminoso
	// (`Perimeter` su un'area di una cella, sei lati luminosi). Bianco e lavanda stanno a 70 punti RGB, e due segni della stessa
	// geometria si distinguerebbero per la sola tinta. Accanto al cursore l'origine tiene acceso il lato in comune: `EveryCell`
	// non e' un'«altra area» per la regola del lato condiviso.
	case ERTAreaBorderSlot::AttackOrigin:
		Request.Mode = ERTAreaBorderMode::Perimeter;
		Request.Layer = ERTAreaBorderLayer::Cursor;
		break;

	case ERTAreaBorderSlot::Hover:
		Request.Mode = ERTAreaBorderMode::EveryCell;
		Request.Layer = ERTAreaBorderLayer::Cursor;
		break;

	case ERTAreaBorderSlot::Count:
		break;
	}

	// I tre stati della portata in hover si disegnavano alla profondita' del MONDO, dietro le unita', mentre la palette risponde
	// «attraverso le unita'» per i loro significati: la migrazione non cambia la profondita' di niente, quindi la dicono qui.
	// Allinearli alla palette e' una scelta di resa che spetta all'autore.
	if (Slot == ERTAreaBorderSlot::SkillFree || Slot == ERTAreaBorderSlot::SkillBlocked
		|| Slot == ERTAreaBorderSlot::SkillUnverdicted)
	{
		Request.FrontOverride = false;
	}
	return Request;
}

FRTOverlayArea RTAreaBorderSlots::SingleCellArea(const ERTOverlayMeaning Meaning, const bool bPresent, const FRTCellId& Cell)
{
	FRTOverlayArea Area;
	Area.Meaning = Meaning;
	if (bPresent)
	{
		Area.Cells.Add(Cell);
	}
	return Area;
}

FRTOverlayArea RTAreaBorderSlots::HoverHitArea(const ERTOverlayMeaning Meaning, const TArray<FRTCellId>& Cells, const bool bPredicted)
{
	FRTOverlayArea Area;
	Area.Cells = Cells;
	Area.Meaning = Meaning;
	Area.Certainty = bPredicted ? ERTOverlayCertainty::Predicted : ERTOverlayCertainty::Confirmed;
	return Area;
}

FRTAreaBorderRequest RTAreaBorderSlots::EnemyArcRequest(const FRTEnemyArcView& Arc, const FRTCellId& OwnerCell)
{
	// Il significato e' la vista, ma colore e profondita' non vengono dalla palette: il colore e' quello che il presenter del velo
	// ha dato all'arco (il rosso dei nemici, relativo a chi guarda) e la profondita' e' sempre davanti, come vuole [D-521].
	// Modo, strato e tratteggio restano quelli della riga `EnemyArc`.
	FRTOverlayArea Area;
	Area.Meaning = ERTOverlayMeaning::Vision;
	FRTAreaBorderRequest Request = RequestFor(ERTAreaBorderSlot::EnemyArc, Area);

	// Prima i lati dell'arco, poi i sei della cella del nemico: nell'ordine dell'enum, perche' due richieste uguali devono
	// avere i lati nello stesso ordine (l'uguaglianza e' severa sull'ordine, e il presentatore non ricompone se e' uguale).
	Request.Edges.Reserve(Arc.Edges.Num() + 6);
	Request.Edges.Append(Arc.Edges);
	for (const ERTHexDirection Direction : { ERTHexDirection::E, ERTHexDirection::NE, ERTHexDirection::NW, ERTHexDirection::W,
		ERTHexDirection::SW, ERTHexDirection::SE })
	{
		Request.Edges.Emplace(OwnerCell, Direction);
	}
	Request.ColorOverride = Arc.Color;
	Request.FrontOverride = true;
	return Request;
}

ERTAreaBorderSlot RTAreaBorderSlots::SlotForBand(const ERTMoveBand Band)
{
	// Senza `default`, come la tabella: una fascia nuova dimenticata qui esce `Count`, che il presentatore scarta, e
	// `AreaBorder.Slots.EveryBandHasItsSlot`, che gira su tutte le fasce, lo vede.
	switch (Band)
	{
	case ERTMoveBand::Silent:     return ERTAreaBorderSlot::ReachableSilent;
	case ERTMoveBand::Move:       return ERTAreaBorderSlot::Reachable;
	case ERTMoveBand::Run:        return ERTAreaBorderSlot::ReachableRun;
	case ERTMoveBand::Chained:    return ERTAreaBorderSlot::ReachableChained;
	case ERTMoveBand::ChainedAlt: return ERTAreaBorderSlot::ReachableChainedAlt;
	case ERTMoveBand::Unpaid:     return ERTAreaBorderSlot::OverBudget;
	case ERTMoveBand::Count:      break;
	}
	return ERTAreaBorderSlot::Count;
}

ERTOverlayMeaning RTAreaBorderSlots::MeaningForBand(const ERTMoveBand Band, const bool bChainedIsRun)
{
	switch (Band)
	{
	case ERTMoveBand::Silent:     return ERTOverlayMeaning::MovementSilent;
	case ERTMoveBand::Move:       return ERTOverlayMeaning::Movement;
	case ERTMoveBand::Run:        return ERTOverlayMeaning::MovementRun;
	// Con la corsa negata (`Unbalanced`) i tratti in piu' sono movimento: verdi, e tratteggiati dal loro slot.
	case ERTMoveBand::Chained:
	case ERTMoveBand::ChainedAlt: return bChainedIsRun ? ERTOverlayMeaning::MovementRun : ERTOverlayMeaning::Movement;
	case ERTMoveBand::Unpaid:     return ERTOverlayMeaning::MovementOverBudget;
	case ERTMoveBand::Count:      break;
	}
	checkNoEntry();
	return ERTOverlayMeaning::Movement;
}

int32 RTAreaBorderSlots::NumCellsWithMeaning(const FRTMovementFan& Fan, const ERTOverlayMeaning Meaning)
{
	int32 Num = 0;
	for (int32 Index = 0; Index < static_cast<int32>(ERTMoveBand::Count); ++Index)
	{
		const ERTMoveBand Band = static_cast<ERTMoveBand>(Index);
		Num += MeaningForBand(Band, Fan.bChainedIsRun) == Meaning ? Fan.CellsOf(Band).Num() : 0;
	}
	return Num;
}
