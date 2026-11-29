#pragma once

#include "CoreMinimal.h"
#include "Map/RTCellId.h"
#include "Misc/Optional.h"

/**
 * La fascia di una cella del ventaglio di movimento, dalla piu' interna alla piu' esterna. `Chained` e `ChainedAlt` sono i
 * tratti in piu' oltre il primo, alternati (secondo, quarto... / terzo, quinto...): due tratti consecutivi non stanno mai
 * nella stessa fascia, cosi' fra loro c'e' un bordo.
 *
 * L'ordine dell'enum e' il disegno: e' anche l'ordine degli slot della palette, e a parita' di priorita' il lato condiviso
 * va alla fascia che viene prima.
 */
enum class ERTMoveBand : uint8 { Silent, Move, Run, Chained, ChainedAlt, Unpaid, Count };

/**
 * Il ventaglio di movimento diviso per fasce: per ogni cella raggiungibile la fascia in cui cade e il costo in Movement
 * Point del suo percorso.
 *
 * Tipo semplice e senza `USTRUCT`, senza dipendenze dalla palette: lo scambiano solo funzioni C++ pure. Le liste di celle
 * tengono l'ordine d'ingresso (che e' quello del chiamante, `StableLess`); le mappe servono solo alle domande su UNA cella
 * e nessuna uscita ne dipende dall'ordine.
 */
struct FRTMovementFan
{
	/**
	 * Aggiunge una cella alla sua fascia; `Cost` e' il costo in Movement Point del percorso, `INDEX_NONE` se non si sa.
	 * Aggiungere una cella gia' presente non fa niente: resta dov'e', cosi' le liste e la mappa non si contraddicono.
	 */
	void Add(ERTMoveBand Band, const FRTCellId& Cell, int32 Cost = INDEX_NONE)
	{
		check(Band != ERTMoveBand::Count);
		if (Entries.Contains(Cell))
		{
			return;
		}
		Entries.Add(Cell, FEntry{ Band, Cost });
		CellsByBand[static_cast<int32>(Band)].Add(Cell);
		if (Band != ERTMoveBand::Unpaid)
		{
			Paid.Add(Cell);
		}
	}

	const TArray<FRTCellId>& CellsOf(ERTMoveBand Band) const
	{
		check(Band != ERTMoveBand::Count);
		return CellsByBand[static_cast<int32>(Band)];
	}

	/** Ogni fascia tranne `Unpaid`, nell'ordine d'ingresso. */
	const TArray<FRTCellId>& PaidCells() const { return Paid; }

	/** La fascia della cella, se il ventaglio la contiene. */
	TOptional<ERTMoveBand> BandOf(const FRTCellId& Cell) const
	{
		const FEntry* Entry = Entries.Find(Cell);
		return Entry ? TOptional<ERTMoveBand>(Entry->Band) : TOptional<ERTMoveBand>();
	}

	/** `INDEX_NONE` se la cella non ha un costo. */
	int32 CostOf(const FRTCellId& Cell) const
	{
		const FEntry* Entry = Entries.Find(Cell);
		return Entry ? Entry->Cost : INDEX_NONE;
	}

	bool Contains(const FRTCellId& Cell) const { return Entries.Contains(Cell); }

	int32 Num() const { return Entries.Num(); }

	/**
	 * Il ventaglio a due fasce di prima della divisione (#4199): `MoveCells` in `Move`, `UnpaidCells` in `Unpaid`, nell'ordine dato,
	 * col costo di ognuna da `Costs` (`INDEX_NONE` se manca). E' cio' che chiede `ARTHexMapActor::SetPreviewReachableCells`.
	 */
	static FRTMovementFan FromMoveAndUnpaid(const TArray<FRTCellId>& MoveCells, const TArray<FRTCellId>& UnpaidCells,
		const TMap<FRTCellId, int32>& Costs)
	{
		FRTMovementFan Fan;
		for (const FRTCellId& Cell : MoveCells)
		{
			Fan.Add(ERTMoveBand::Move, Cell, Costs.FindRef(Cell, INDEX_NONE));
		}
		for (const FRTCellId& Cell : UnpaidCells)
		{
			Fan.Add(ERTMoveBand::Unpaid, Cell, Costs.FindRef(Cell, INDEX_NONE));
		}
		return Fan;
	}

	/** Falso con la corsa negata: i tratti in piu' sono movimento. */
	bool bChainedIsRun = true;

private:
	struct FEntry
	{
		ERTMoveBand Band = ERTMoveBand::Unpaid;
		int32 Cost = INDEX_NONE;
	};

	TArray<FRTCellId> CellsByBand[static_cast<int32>(ERTMoveBand::Count)];
	TArray<FRTCellId> Paid;
	TMap<FRTCellId, FEntry> Entries;
};
