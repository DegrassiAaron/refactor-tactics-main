#pragma once

#include "CoreMinimal.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Map/Actor/RTHexMapActor.h"
#include "Map/Actor/RTOverlayArea.h"
#include "Map/Actor/RTOverlayPalette.h"
#include "Map/RTCellId.h"
#include "Map/RTHexLibrary.h"
#include "Map/Overlay/RTAreaBorderTypes.h"
#include "Perception/Veil/RTVisibilityBorder.h"

#if WITH_DEV_AUTOMATION_TESTS

/**
 * Gli helper dei test delle aree a bordo (#4192): del compositore, nei due file che lo provano
 * (`RTAreaBorderComposerTests.cpp`: modi, tracciati, valori, ordine; `RTAreaBorderContestTests.cpp`: contesa della
 * cella, strati, lato condiviso), e delle famiglie posate sulla board (`RTAreaBorderComponentTests.cpp`).
 *
 * Un namespace NOMINATO con funzioni `inline`, non un namespace anonimo: nella unity build due anonimi con lo
 * stesso nome collidono, un'entita' sola no. Le funzioni hanno nomi che non coincidono con le variabili dei test
 * (`Request`, `Cells`, `Out`): un test li apre con `using namespace RTAreaBorderTest;` dentro la funzione.
 *
 * Il bit `i` di una maschera e' `EdgeIndexForDirection(D)`, mai il valore dell'enum: `BitOf` e `PerimeterOf` sono
 * l'ORACOLO, scritto qui e non preso da `URTAreaEdgeLibrary`.
 */
namespace RTAreaBorderTest
{
	/** La cella con tutti i lati. */
	inline constexpr uint8 AllSides = 63;

	/** Tutte e sei le direzioni, nell'ordine dell'enum. */
	inline constexpr ERTHexDirection AllDirections[] = {
		ERTHexDirection::E, ERTHexDirection::NE, ERTHexDirection::NW,
		ERTHexDirection::W, ERTHexDirection::SW, ERTHexDirection::SE
	};

	/** Il bit del lato `Dir`, dal ponte fra le due numerazioni. */
	inline uint8 BitOf(const ERTHexDirection Dir)
	{
		return static_cast<uint8>(1u << URTHexLibrary::EdgeIndexForDirection(Dir));
	}

	/** Tutti i lati meno quello di `Dir`. */
	inline uint8 AllSidesBut(const ERTHexDirection Dir)
	{
		return static_cast<uint8>(AllSides & ~BitOf(Dir));
	}

	/** Per i messaggi dei test che girano sulle sei direzioni. */
	inline FString WhereIs(const ERTHexDirection Dir)
	{
		return FString::Printf(TEXT("dir %d"), static_cast<int32>(Dir));
	}

	/** Una richiesta d'area: celle, significato, modo e strato. */
	inline FRTAreaBorderRequest MakeRequest(const ERTOverlayMeaning Meaning, const TArray<FRTCellId>& Cells,
		const ERTAreaBorderMode Mode = ERTAreaBorderMode::Perimeter,
		const ERTAreaBorderLayer Layer = ERTAreaBorderLayer::Base)
	{
		FRTAreaBorderRequest Request;
		Request.Area.Cells = Cells;
		Request.Area.Meaning = Meaning;
		Request.Mode = Mode;
		Request.Layer = Layer;
		return Request;
	}

	/** Un tracciato di linee: i lati dati e il significato, con `Area.Cells` vuoto (il tracciato non lo legge). */
	inline FRTAreaBorderRequest MakeTrace(const ERTOverlayMeaning Meaning, const TArray<FRTExposedEdge>& Edges,
		const ERTAreaBorderLayer Layer = ERTAreaBorderLayer::Base)
	{
		FRTAreaBorderRequest Request = MakeRequest(Meaning, TArray<FRTCellId>(), ERTAreaBorderMode::Perimeter, Layer);
		Request.Edges = Edges;
		return Request;
	}

	/** Il centro e i suoi sei vicini. */
	inline TArray<FRTCellId> SevenAround(const FRTCellId& Center)
	{
		TArray<FRTCellId> Cells = URTHexLibrary::Neighbors(Center);
		Cells.Add(Center);
		return Cells;
	}

	/** Il perimetro di `Cell` dentro `Cells`, ricalcolato a mano: un lato e' acceso se il vicino non e' nell'area. */
	inline uint8 PerimeterOf(const TArray<FRTCellId>& Cells, const FRTCellId& Cell)
	{
		uint8 Mask = 0;
		for (const ERTHexDirection Dir : AllDirections)
		{
			if (!Cells.Contains(URTHexLibrary::Neighbor(Cell, Dir)))
			{
				Mask |= BitOf(Dir);
			}
		}
		return Mask;
	}

	/** La prima istanza di `Cell` nello strato `Layer` (l'area, prima dei tracciati), o `nullptr`. */
	inline const FRTAreaBorderInstance* FindInstance(const TArray<FRTAreaBorderInstance>& Instances,
		const FRTCellId& Cell, const ERTAreaBorderLayer Layer = ERTAreaBorderLayer::Base)
	{
		return Instances.FindByPredicate([&Cell, Layer](const FRTAreaBorderInstance& I)
		{
			return I.Cell == Cell && I.Layer == Layer;
		});
	}

	/** Quante istanze ha `Cell`, in tutti gli strati. */
	inline int32 CountOn(const TArray<FRTAreaBorderInstance>& Instances, const FRTCellId& Cell)
	{
		int32 Count = 0;
		for (const FRTAreaBorderInstance& Instance : Instances)
		{
			Count += Instance.Cell == Cell ? 1 : 0;
		}
		return Count;
	}

	/** Il colore atteso per un significato: quello della palette, in lineare. */
	inline FLinearColor ColorOf(const ERTOverlayMeaning Meaning)
	{
		return FLinearColor::FromSRGBColor(URTOverlayPalette::ColorFor(Meaning));
	}

	inline bool SameColor(const FLinearColor& A, const FLinearColor& B)
	{
		return A.Equals(B, 1.e-6f);
	}

	/** L'istanza e' nel colore di `Meaning`. */
	inline bool HasColor(const FRTAreaBorderInstance& Instance, const ERTOverlayMeaning Meaning)
	{
		return SameColor(Instance.Color, ColorOf(Meaning));
	}

	/** L'istanza di `Cell` nel colore di `Meaning`: distingue l'area dai tracciati sulla stessa cella. */
	inline const FRTAreaBorderInstance* FindColored(const TArray<FRTAreaBorderInstance>& Instances,
		const FRTCellId& Cell, const ERTOverlayMeaning Meaning)
	{
		return Instances.FindByPredicate([&Cell, Meaning](const FRTAreaBorderInstance& I)
		{
			return I.Cell == Cell && HasColor(I, Meaning);
		});
	}

	/** Asserisce una maschera: i due valori a confronto come interi, per un messaggio leggibile. */
	inline bool TestMask(FAutomationTestBase& Test, const FString& What, const uint8 Actual, const uint8 Expected)
	{
		return Test.TestEqual(*What, static_cast<int32>(Actual), static_cast<int32>(Expected));
	}

	/**
	 * La board di prova: l'attore della mappa con `Asset` assegnato prima di `FinishSpawning`, come al caricamento del
	 * livello. `OnConstruction` ricostruisce le istanze, e con loro da' mesh e materiale alle due famiglie delle aree e
	 * lega il presentatore.
	 */
	inline ARTHexMapActor* SpawnBoard(UWorld* World, URTHexMapAsset* Asset)
	{
		ARTHexMapActor* Board = World ? World->SpawnActorDeferred<ARTHexMapActor>(
			ARTHexMapActor::StaticClass(), FTransform::Identity) : nullptr;
		if (Board)
		{
			Board->MapAsset = Asset;
			Board->FinishSpawning(FTransform::Identity);
		}
		return Board;
	}

	/** La posa delle celle di `Board`, nella forma che le famiglie vogliono. */
	inline FRTAreaBorderPoseFn PoseOn(const ARTHexMapActor* Board)
	{
		return [Board](const FRTCellId& Cell, const ERTAreaBorderLayer Layer, FTransform& Out)
		{
			return Board->PoseAreaBorderCell(Cell, Layer, Out);
		};
	}
}

#endif // WITH_DEV_AUTOMATION_TESTS
