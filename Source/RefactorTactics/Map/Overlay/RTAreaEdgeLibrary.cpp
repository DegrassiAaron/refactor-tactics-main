#include "Map/Overlay/RTAreaEdgeLibrary.h"

#include "Map/RTHexLibrary.h"

namespace
{
	/**
	 * Le voci in ordine `StableLess`. Le celle di `Entries` sono distinte, quindi il comparatore e' un ordine
	 * totale e l'esito non dipende da come l'array e' stato riempito (hash di un `TMap`, ordine d'ingresso).
	 */
	void AreaEdgeSortByStableLess(TArray<FRTAreaEdgeCell>& Entries)
	{
		Entries.Sort([](const FRTAreaEdgeCell& A, const FRTAreaEdgeCell& B)
		{
			return URTHexLibrary::StableLess(A.Cell, B.Cell);
		});
	}
}

uint8 URTAreaEdgeLibrary::EdgeBit(const ERTHexDirection Direction)
{
	return static_cast<uint8>(1u << URTHexLibrary::EdgeIndexForDirection(Direction));
}

TArray<FRTAreaEdgeCell> URTAreaEdgeLibrary::MasksFromExposedEdges(const TArray<FRTExposedEdge>& Edges)
{
	// Un OR per lato: il bit e' quello del ponte fra le due numerazioni, e lo stesso lato ripetuto accende lo
	// stesso bit due volte senza effetto.
	TMap<FRTCellId, uint8> MaskByCell;
	for (const FRTExposedEdge& Edge : Edges)
	{
		uint8& Mask = MaskByCell.FindOrAdd(Edge.Cell);
		Mask |= EdgeBit(Edge.Direction);
	}

	TArray<FRTAreaEdgeCell> Out;
	Out.Reserve(MaskByCell.Num());
	for (const TPair<FRTCellId, uint8>& Pair : MaskByCell)
	{
		FRTAreaEdgeCell& Entry = Out.AddDefaulted_GetRef();
		Entry.Cell = Pair.Key;
		Entry.Mask = Pair.Value;
	}

	// L'ordine di un `TMap` dipende dall'hash: si ordina DOPO, per cella.
	AreaEdgeSortByStableLess(Out);
	return Out;
}

TArray<FRTAreaEdgeCell> URTAreaEdgeLibrary::PerimeterMasks(const TArray<FRTCellId>& Cells)
{
	// La regola dei lati accesi e' di `ExposedEdges`, che lavora gia' su un insieme: qui non si rifa'.
	TArray<FRTAreaEdgeCell> Out = MasksFromExposedEdges(URTVisibilityBorderLibrary::ExposedEdges(Cells));

	// Le celle interne non espongono niente, quindi `ExposedEdges` non le nomina: si aggiungono con maschera 0.
	// L'uscita e' la lista delle celle dell'area, che e' cio' che chi disegna riempie.
	TSet<FRTCellId> WithEdges;
	WithEdges.Reserve(Out.Num());
	for (const FRTAreaEdgeCell& Entry : Out)
	{
		WithEdges.Add(Entry.Cell);
	}

	const TSet<FRTCellId> Distinct(Cells);
	for (const FRTCellId& Cell : Distinct)
	{
		if (!WithEdges.Contains(Cell))
		{
			FRTAreaEdgeCell& Interior = Out.AddDefaulted_GetRef();
			Interior.Cell = Cell;
		}
	}

	AreaEdgeSortByStableLess(Out);
	return Out;
}
