#include "Map/Overlay/RTAreaBorderComposer.h"

#include "Map/Actor/RTOverlayPalette.h"
#include "Map/Overlay/RTAreaEdgeLibrary.h"
#include "Map/RTHexLibrary.h"

namespace
{
	/** La cella con tutti i lati. */
	constexpr uint8 AreaBorderComposeAllSides = 0x3F;

	/** Gli strati sono contigui da `Base`: `Cursor`, l'ultimo, ne da' il numero. */
	constexpr int32 AreaBorderComposeNumLayers = static_cast<int32>(ERTAreaBorderLayer::Cursor) + 1;

	/** I vincitori delle celle: per ogni strato, la cella e l'indice della richiesta che la vince. */
	using FAreaBorderComposeWinners = TArray<TMap<FRTCellId, int32>>;

	const ERTHexDirection AreaBorderComposeDirections[] = {
		ERTHexDirection::E, ERTHexDirection::NE, ERTHexDirection::NW,
		ERTHexDirection::W, ERTHexDirection::SW, ERTHexDirection::SE
	};

	/**
	 * Le celle che una richiesta reclama, ciascuna coi suoi lati luminosi di partenza: una voce per cella distinta
	 * di `Area.Cells`, in ordine `StableLess`. La regola del lato condiviso non e' ancora applicata.
	 */
	TArray<FRTAreaEdgeCell> AreaBorderComposeClaim(const FRTAreaBorderRequest& Request)
	{
		TArray<FRTAreaEdgeCell> Claim = URTAreaEdgeLibrary::PerimeterMasks(Request.Area.Cells);

		if (Request.Edges.Num() > 0)
		{
			// I lati sono dati: valgono quelli, e solo per le celle che la richiesta reclama.
			TMap<FRTCellId, uint8> Given;
			for (const FRTAreaEdgeCell& Entry : URTAreaEdgeLibrary::MasksFromExposedEdges(Request.Edges))
			{
				Given.Add(Entry.Cell, Entry.Mask);
			}
			for (FRTAreaEdgeCell& Entry : Claim)
			{
				const uint8* Mask = Given.Find(Entry.Cell);
				Entry.Mask = Mask ? *Mask : 0;
			}
		}
		else if (Request.Mode == ERTAreaBorderMode::EveryCell)
		{
			// Il cursore non ha lati luminosi: ha solo le celle.
			for (FRTAreaEdgeCell& Entry : Claim)
			{
				Entry.Mask = 0;
			}
		}
		return Claim;
	}

	/** Vero se la richiesta `A` batte la `B`: priorita' piu' alta; a parita', quella che viene prima nell'array. */
	bool AreaBorderComposeBeats(const TArray<FRTAreaBorderRequest>& Requests, const int32 A, const int32 B)
	{
		const int32 PriorityA = URTOverlayPalette::PriorityFor(Requests[A].Area.Meaning);
		const int32 PriorityB = URTOverlayPalette::PriorityFor(Requests[B].Area.Meaning);
		return PriorityA != PriorityB ? PriorityA > PriorityB : A < B;
	}

	/**
	 * Un vincitore per cella e per strato. Si cerca per chiave e non si itera mai una `TMap`: l'ordine dell'uscita
	 * non dipende dall'hash.
	 */
	FAreaBorderComposeWinners AreaBorderComposePickWinners(const TArray<FRTAreaBorderRequest>& Requests,
		const TArray<TArray<FRTAreaEdgeCell>>& Claims)
	{
		FAreaBorderComposeWinners Winners;
		Winners.SetNum(AreaBorderComposeNumLayers);

		for (int32 Index = 0; Index < Requests.Num(); ++Index)
		{
			TMap<FRTCellId, int32>& InLayer = Winners[static_cast<int32>(Requests[Index].Layer)];
			for (const FRTAreaEdgeCell& Entry : Claims[Index])
			{
				int32* Current = InLayer.Find(Entry.Cell);
				if (!Current)
				{
					InLayer.Add(Entry.Cell, Index);
				}
				else if (AreaBorderComposeBeats(Requests, Index, *Current))
				{
					*Current = Index;
				}
			}
		}
		return Winners;
	}

	/**
	 * I lati luminosi di una cella vinta dalla richiesta `Index`. Un lato del perimetro la cui cella di fronte e'
	 * vinta, nello stesso strato, da un'altra richiesta resta acceso solo se `Index` la batte: il confine fra due
	 * aree si disegna una volta. I lati dati non passano di qui: sono dati, non un'area accanto ad altre.
	 */
	uint8 AreaBorderComposeGlowMask(const TArray<FRTAreaBorderRequest>& Requests, const FAreaBorderComposeWinners& Winners,
		const int32 Index, const FRTAreaEdgeCell& Entry)
	{
		if (Requests[Index].Edges.Num() > 0)
		{
			return Entry.Mask;
		}

		const TMap<FRTCellId, int32>& InLayer = Winners[static_cast<int32>(Requests[Index].Layer)];
		uint8 Mask = Entry.Mask;
		for (const ERTHexDirection Direction : AreaBorderComposeDirections)
		{
			const uint8 Bit = URTAreaEdgeLibrary::EdgeBit(Direction);
			if ((Mask & Bit) == 0)
			{
				continue;
			}
			const int32* Other = InLayer.Find(URTHexLibrary::Neighbor(Entry.Cell, Direction));
			if (Other && *Other != Index && !AreaBorderComposeBeats(Requests, Index, *Other))
			{
				Mask &= static_cast<uint8>(~Bit);
			}
		}
		return Mask;
	}

	/** I lati sottili di ogni cella della richiesta: il tasto, o il modo che li vuole sempre. */
	uint8 AreaBorderComposeThinMask(const FRTAreaBorderRequest& Request, const bool bShowEveryCell)
	{
		// Con lati dati il modo non conta: i sottili seguono il tasto come in `Perimeter`.
		const bool bAlways = Request.Edges.Num() == 0 && Request.Mode != ERTAreaBorderMode::Perimeter;
		return (bAlways || bShowEveryCell) ? AreaBorderComposeAllSides : 0;
	}

	/** Per strato (quota crescente) e, dentro lo strato, per cella. Le coppie sono distinte: l'ordine e' totale. */
	void AreaBorderComposeSort(TArray<FRTAreaBorderInstance>& Instances)
	{
		Instances.Sort([](const FRTAreaBorderInstance& A, const FRTAreaBorderInstance& B)
		{
			if (A.Layer != B.Layer)
			{
				return static_cast<uint8>(A.Layer) < static_cast<uint8>(B.Layer);
			}
			return URTHexLibrary::StableLess(A.Cell, B.Cell);
		});
	}
}

TArray<FRTAreaBorderInstance> URTAreaBorderComposer::Compose(const TArray<FRTAreaBorderRequest>& Requests, const bool bShowEveryCell)
{
	TArray<TArray<FRTAreaEdgeCell>> Claims;
	Claims.Reserve(Requests.Num());
	for (const FRTAreaBorderRequest& Request : Requests)
	{
		Claims.Add(AreaBorderComposeClaim(Request));
	}

	const FAreaBorderComposeWinners Winners = AreaBorderComposePickWinners(Requests, Claims);

	TArray<FRTAreaBorderInstance> Out;
	for (int32 Index = 0; Index < Requests.Num(); ++Index)
	{
		const FRTAreaBorderRequest& Request = Requests[Index];
		const TMap<FRTCellId, int32>& InLayer = Winners[static_cast<int32>(Request.Layer)];
		const uint8 ThinMask = AreaBorderComposeThinMask(Request, bShowEveryCell);

		for (const FRTAreaEdgeCell& Entry : Claims[Index])
		{
			// La cella e' di un'altra richiesta: qui non disegna.
			if (InLayer.FindChecked(Entry.Cell) != Index)
			{
				continue;
			}

			const uint8 GlowMask = AreaBorderComposeGlowMask(Requests, Winners, Index, Entry);
			if (GlowMask == 0 && ThinMask == 0)
			{
				continue;
			}

			FRTAreaBorderInstance& Instance = Out.AddDefaulted_GetRef();
			Instance.Cell = Entry.Cell;
			Instance.Color = FLinearColor::FromSRGBColor(
				Request.ColorOverride.Get(URTOverlayPalette::ColorFor(Request.Area.Meaning)));
			Instance.GlowMask = GlowMask;
			Instance.ThinMask = ThinMask;
			Instance.bDashed = Request.bDashed;
			Instance.Layer = Request.Layer;
			Instance.bFront = Request.FrontOverride.Get(URTOverlayPalette::DrawsThroughUnits(Request.Area.Meaning));
		}
	}

	AreaBorderComposeSort(Out);
	return Out;
}
