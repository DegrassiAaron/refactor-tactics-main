// Le CELLE delle tavole (#4192, Task 12a): gli aiuti con cui il catalogo compone le aree (un disco, un anello, l'unione) e sceglie un lato del
// perimetro dove posare un'unita' o un muro. Dati puri e funzioni pure: non toccano il motore. Stanno in un header perche' li usano i due
// file del catalogo (`RTAreaBorderPlateCatalog.cpp`, `RTAreaBorderPlateCatalogGame.cpp`).

#pragma once

#include "CoreMinimal.h"
#include "Bench/Scenes/RTAreaBorderPlateCatalog.h"
#include "Bench/Scenes/RTAreaBorderPlateScene.h"
#include "Map/RTHexLibrary.h"

namespace RTAreaBorderPlates
{
	/**
	 * La cella esiste nella mappa di `MakeMap`? Il piano 0 e' l'esagono pieno di raggio `MapRadius` (quello della scena), il piano 1 (se
	 * c'e') il mezzanino.
	 */
	inline bool PlateInMap(const FRTCellId& Cell, const bool bTwoLayers, const int32 MapRadius = FlatRadius)
	{
		if (Cell.Layer == 0)
		{
			return URTHexLibrary::HexDistance(FRTCellId(0, 0, 0), Cell) <= MapRadius;
		}
		return bTwoLayers && Cell.Layer == 1 && URTHexLibrary::HexDistance(MezzanineCenter, Cell) <= MezzanineRadius;
	}

	/** Le celle a distanza da `Min` a `Max` da `Center` (sul suo piano) che la mappa ha: un anello, un disco se `Min` e' 0. */
	inline TArray<FRTCellId> PlateBand(const FRTCellId& Center, const int32 Min, const int32 Max, const bool bTwoLayers = false,
		const int32 MapRadius = FlatRadius)
	{
		TArray<FRTCellId> Out;
		for (const FRTCellId& Cell : URTHexLibrary::HexArea(Center, Max))
		{
			if (URTHexLibrary::HexDistance(Center, Cell) >= Min && PlateInMap(Cell, bTwoLayers, MapRadius))
			{
				Out.Add(Cell);
			}
		}
		Out.Sort([](const FRTCellId& A, const FRTCellId& B) { return URTHexLibrary::StableLess(A, B); });
		return Out;
	}

	inline TArray<FRTCellId> PlateDisk(const FRTCellId& Center, const int32 Radius, const bool bTwoLayers = false,
		const int32 MapRadius = FlatRadius)
	{
		return PlateBand(Center, 0, Radius, bTwoLayers, MapRadius);
	}

	/**
	 * `PlateBand` sul raggio e sui piani della SCENA (`MapRadius`, `bTwoLayers`): le tavole che allargano la mappa compongono le aree da
	 * qui. Con `PlateBand` il raggio va ripetuto a ogni chiamata, e uno dimenticato ricade su `FlatRadius` e taglia l'anello esterno a
	 * niente, in silenzio.
	 */
	inline TArray<FRTCellId> PlateSceneBand(const FRTPlateScene& Scene, const FRTCellId& Center, const int32 Min, const int32 Max)
	{
		return PlateBand(Center, Min, Max, Scene.bTwoLayers, Scene.MapRadius);
	}

	inline TArray<FRTCellId> PlateSceneDisk(const FRTPlateScene& Scene, const FRTCellId& Center, const int32 Radius)
	{
		return PlateSceneBand(Scene, Center, 0, Radius);
	}

	inline TArray<FRTCellId> PlateUnion(const TArray<FRTCellId>& A, const TArray<FRTCellId>& B)
	{
		TArray<FRTCellId> Out = A;
		for (const FRTCellId& Cell : B)
		{
			Out.AddUnique(Cell);
		}
		return Out;
	}

	inline FRTPlateScene PlateNew(const TCHAR* Id, const TCHAR* Slug, const TCHAR* Title)
	{
		FRTPlateScene Scene;
		Scene.Id = Id;
		Scene.Slug = Slug;
		Scene.Title = Title;
		return Scene;
	}

	/** Un lato del perimetro di un'area: la cella dentro, quella fuori, e dove guarda (la direzione mondo da dentro a fuori, in XY, di lunghezza uno). */
	struct FRTPlateSide
	{
		FRTCellId Inside;
		FRTCellId Outside;
		FVector2D Normal = FVector2D::ZeroVector;
	};

	/**
	 * Tutti i lati del perimetro di `Area`: i lati di una sua cella il cui vicino esiste nella mappa, non e' in `Area` e non e' in `Barrier`.
	 * `Barrier` serve a escludere i lati che confinano con un'altra area (o con un vuoto, come la cella di partenza di una portata). Ordine
	 * stabile: per cella (`StableLess`) e, a parita', per vicino.
	 */
	inline TArray<FRTPlateSide> PlateOuterSides(const TArray<FRTCellId>& Area, const TArray<FRTCellId>& Barrier, const bool bTwoLayers = false,
		const int32 MapRadius = FlatRadius)
	{
		TArray<FRTCellId> Sorted = Area;
		Sorted.Sort([](const FRTCellId& A, const FRTCellId& B) { return URTHexLibrary::StableLess(A, B); });
		TArray<FRTPlateSide> Sides;
		for (const FRTCellId& Cell : Sorted)
		{
			const FVector From = URTHexLibrary::AxialToWorld(Cell, FVector::ZeroVector, 100.f, 0.f);
			for (const FRTCellId& Neighbor : URTHexLibrary::Neighbors(Cell))
			{
				if (Area.Contains(Neighbor) || Barrier.Contains(Neighbor) || !PlateInMap(Neighbor, bTwoLayers, MapRadius))
				{
					continue;
				}
				const FVector To = URTHexLibrary::AxialToWorld(Neighbor, FVector::ZeroVector, 100.f, 0.f);
				FRTPlateSide Side;
				Side.Inside = Cell;
				Side.Outside = Neighbor;
				Side.Normal = FVector2D(To.X - From.X, To.Y - From.Y).GetSafeNormal();
				Sides.Add(Side);
			}
		}
		return Sides;
	}

	/** Fra i lati dati, quello che guarda piu' vicino a `Prefer` (dot piu' alto); a parita' il primo. Falso se non ce n'e'. */
	inline bool PlateBestSide(const TArray<FRTPlateSide>& Sides, const FVector2D& Prefer, FRTPlateSide& OutSide)
	{
		double BestScore = -2.0;
		bool bFound = false;
		for (const FRTPlateSide& Side : Sides)
		{
			const double Score = FVector2D::DotProduct(Side.Normal, Prefer.GetSafeNormal());
			if (Score > BestScore + 1.e-6)
			{
				BestScore = Score;
				OutSide = Side;
				bFound = true;
			}
		}
		return bFound;
	}

	/** Un'unita' posata sul lato `Side`: il suo corpo attraversa la riga di un perimetro che corre li'. */
	inline FRTPlateUnit PlateUnitOnSide(const FRTPlateSide& Side, const ERTPlateUnitKind Kind)
	{
		FRTPlateUnit Unit;
		Unit.Cell = Side.Inside;
		Unit.Kind = Kind;
		Unit.bOnSide = true;
		Unit.SideToward = Side.Outside;
		return Unit;
	}
}
