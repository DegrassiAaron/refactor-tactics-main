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

	/** Un'istanza con il suo posto nell'uscita fra quelle che stanno sulla stessa cella e nello stesso strato. */
	struct FAreaBorderComposeEntry
	{
		FRTAreaBorderInstance Instance;

		/** `-1` per l'istanza dell'area; per un tracciato, l'indice della sua richiesta nell'array. */
		int32 Order = -1;
	};

	const ERTHexDirection AreaBorderComposeDirections[] = {
		ERTHexDirection::E, ERTHexDirection::NE, ERTHexDirection::NW,
		ERTHexDirection::W, ERTHexDirection::SW, ERTHexDirection::SE
	};

	/** Un tracciato di linee: ha i lati dati, e non e' un'area (non contende celle). */
	bool AreaBorderComposeIsTrace(const FRTAreaBorderRequest& Request)
	{
		return Request.Edges.Num() > 0;
	}

	/**
	 * Se i lati luminosi della richiesta vengono da un perimetro: solo allora la cella che vince e' un'"altra area"
	 * il cui confine vale la pena di non disegnare due volte. `EveryCell` non accende nessun lato.
	 */
	bool AreaBorderComposeDrawsPerimeter(const FRTAreaBorderRequest& Request)
	{
		return !AreaBorderComposeIsTrace(Request) && Request.Mode != ERTAreaBorderMode::EveryCell;
	}

	/**
	 * Le celle che un'area reclama, ciascuna col perimetro di partenza: una voce per cella distinta di
	 * `Area.Cells`, in ordine `StableLess`. La regola del lato condiviso non e' ancora applicata. Un tracciato non
	 * reclama niente.
	 */
	TArray<FRTAreaEdgeCell> AreaBorderComposeClaim(const FRTAreaBorderRequest& Request)
	{
		if (AreaBorderComposeIsTrace(Request))
		{
			return TArray<FRTAreaEdgeCell>();
		}

		TArray<FRTAreaEdgeCell> Claim = URTAreaEdgeLibrary::PerimeterMasks(Request.Area.Cells);
		if (Request.Mode == ERTAreaBorderMode::EveryCell)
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
	 * Un vincitore per cella e per strato, fra le aree: i tracciati non reclamano celle. Si cerca per chiave e non
	 * si itera mai una `TMap`: l'ordine dell'uscita non dipende dall'hash.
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
	 * I lati luminosi di una cella vinta dall'area `Index`. Un lato del perimetro la cui cella di fronte e' vinta,
	 * nello stesso strato, da un'altra area che disegna un perimetro resta acceso solo se `Index` la batte: il
	 * confine fra due aree si disegna una volta. Verso una cella vinta da `EveryCell` il lato resta acceso: quella
	 * richiesta non lo disegnerebbe.
	 */
	uint8 AreaBorderComposeGlowMask(const TArray<FRTAreaBorderRequest>& Requests, const FAreaBorderComposeWinners& Winners,
		const int32 Index, const FRTAreaEdgeCell& Entry)
	{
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
			if (Other && *Other != Index && AreaBorderComposeDrawsPerimeter(Requests[*Other])
				&& !AreaBorderComposeBeats(Requests, Index, *Other))
			{
				Mask &= static_cast<uint8>(~Bit);
			}
		}
		return Mask;
	}

	/** I lati sottili di ogni cella di un'area: il tasto, o il modo che li vuole sempre. Un tracciato non ne ha. */
	uint8 AreaBorderComposeThinMask(const FRTAreaBorderRequest& Request, const bool bShowEveryCell)
	{
		const bool bAlways = Request.Mode != ERTAreaBorderMode::Perimeter;
		return (bAlways || bShowEveryCell) ? AreaBorderComposeAllSides : 0;
	}

	/** L'istanza di una cella di `Request`: colore, tratteggio, strato e profondita' vengono dalla richiesta. */
	FRTAreaBorderInstance AreaBorderComposeMakeInstance(const FRTAreaBorderRequest& Request, const FRTCellId& Cell,
		const uint8 GlowMask, const uint8 ThinMask)
	{
		FRTAreaBorderInstance Instance;
		Instance.Cell = Cell;
		Instance.Color = FLinearColor::FromSRGBColor(
			Request.ColorOverride.Get(URTOverlayPalette::ColorFor(Request.Area.Meaning)));
		Instance.GlowMask = GlowMask;
		Instance.ThinMask = ThinMask;
		Instance.bDashed = Request.bDashed;
		Instance.Layer = Request.Layer;
		Instance.bFront = Request.FrontOverride.Get(URTOverlayPalette::DrawsThroughUnits(Request.Area.Meaning));
		return Instance;
	}

	/** Per strato (quota crescente), poi per cella, poi l'area e i tracciati in ordine d'array: un ordine totale. */
	void AreaBorderComposeSort(TArray<FAreaBorderComposeEntry>& Entries)
	{
		Entries.Sort([](const FAreaBorderComposeEntry& A, const FAreaBorderComposeEntry& B)
		{
			if (A.Instance.Layer != B.Instance.Layer)
			{
				return static_cast<uint8>(A.Instance.Layer) < static_cast<uint8>(B.Instance.Layer);
			}
			if (A.Instance.Cell != B.Instance.Cell)
			{
				return URTHexLibrary::StableLess(A.Instance.Cell, B.Instance.Cell);
			}
			return A.Order < B.Order;
		});
	}

	/**
	 * Le istanze di un tracciato: una per cella che ha almeno un lato dato, qualunque cosa dica `Area.Cells`, senza
	 * lati sottili e senza passare dalla contesa.
	 */
	void AreaBorderComposeAppendTrace(const FRTAreaBorderRequest& Request, const int32 Index,
		TArray<FAreaBorderComposeEntry>& Entries)
	{
		for (const FRTAreaEdgeCell& Entry : URTAreaEdgeLibrary::MasksFromExposedEdges(Request.Edges))
		{
			FAreaBorderComposeEntry& Added = Entries.AddDefaulted_GetRef();
			Added.Instance = AreaBorderComposeMakeInstance(Request, Entry.Cell, Entry.Mask, 0);
			Added.Order = Index;
		}
	}

	/** Le istanze di un'area: le sue celle vinte, a meno che non abbiano niente da disegnare. */
	void AreaBorderComposeAppendArea(const TArray<FRTAreaBorderRequest>& Requests, const FAreaBorderComposeWinners& Winners,
		const TArray<FRTAreaEdgeCell>& Claim, const int32 Index, const bool bShowEveryCell,
		TArray<FAreaBorderComposeEntry>& Entries)
	{
		const FRTAreaBorderRequest& Request = Requests[Index];
		const TMap<FRTCellId, int32>& InLayer = Winners[static_cast<int32>(Request.Layer)];
		const uint8 ThinMask = AreaBorderComposeThinMask(Request, bShowEveryCell);

		for (const FRTAreaEdgeCell& Entry : Claim)
		{
			// La cella e' di un'altra richiesta: qui non disegna.
			if (InLayer.FindChecked(Entry.Cell) != Index)
			{
				continue;
			}

			const uint8 GlowMask = AreaBorderComposeGlowMask(Requests, Winners, Index, Entry);
			if (GlowMask != 0 || ThinMask != 0)
			{
				Entries.AddDefaulted_GetRef().Instance = AreaBorderComposeMakeInstance(Request, Entry.Cell, GlowMask, ThinMask);
			}
		}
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

	TArray<FAreaBorderComposeEntry> Entries;
	for (int32 Index = 0; Index < Requests.Num(); ++Index)
	{
		if (AreaBorderComposeIsTrace(Requests[Index]))
		{
			AreaBorderComposeAppendTrace(Requests[Index], Index, Entries);
		}
		else
		{
			AreaBorderComposeAppendArea(Requests, Winners, Claims[Index], Index, bShowEveryCell, Entries);
		}
	}

	AreaBorderComposeSort(Entries);

	TArray<FRTAreaBorderInstance> Out;
	Out.Reserve(Entries.Num());
	for (const FAreaBorderComposeEntry& Entry : Entries)
	{
		Out.Add(Entry.Instance);
	}
	return Out;
}
