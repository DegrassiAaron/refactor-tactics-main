#include "Map/Overlay/RTAreaBorderSlots.h"

FRTAreaBorderRequest RTAreaBorderSlots::RequestFor(const ERTAreaBorderSlot Slot, const FRTOverlayArea& Area)
{
	FRTAreaBorderRequest Request;
	Request.Area = Area;

	// Ogni slot ha il suo caso, senza `default`: uno slot nuovo dimenticato qui esce con la richiesta di default invece di
	// prendere a caso la riga di un altro, e `AreaBorder.Slots.TableMatchesTheSpec`, che gira su tutti gli slot, lo vede.
	switch (Slot)
	{
	case ERTAreaBorderSlot::Reachable:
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
		Request.Mode = ERTAreaBorderMode::Perimeter;
		Request.Layer = ERTAreaBorderLayer::Base;
		Request.bDashed = true;
		break;

	case ERTAreaBorderSlot::Hit:
	case ERTAreaBorderSlot::AllyHit:
		Request.Mode = ERTAreaBorderMode::PerimeterAndCells;
		Request.Layer = ERTAreaBorderLayer::Cells;
		break;

	case ERTAreaBorderSlot::PathCells:
	case ERTAreaBorderSlot::AttackOrigin:
	case ERTAreaBorderSlot::SightBlock:
		Request.Mode = ERTAreaBorderMode::EveryCell;
		Request.Layer = ERTAreaBorderLayer::Cells;
		break;

	case ERTAreaBorderSlot::Hover:
		Request.Mode = ERTAreaBorderMode::EveryCell;
		Request.Layer = ERTAreaBorderLayer::Cursor;
		break;

	case ERTAreaBorderSlot::Count:
		break;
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
