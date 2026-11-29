#include "Algo/Reverse.h"
#include "Misc/AutomationTest.h"
#include "Map/RTCellId.h"
#include "Map/RTHexLibrary.h"
#include "Map/Overlay/RTAreaBorderTypes.h"
#include "Map/Overlay/RTAreaEdgeLibrary.h"
#include "Perception/Veil/RTVisibilityBorder.h"

#if WITH_DEV_AUTOMATION_TESTS

/**
 * Dai lati esposti alle maschere per cella (#4192, primo mattone del disegno delle aree a bordo).
 *
 * Funzione pura e headless: nessun Actor, nessuna mappa. La regola "lato acceso = il vicino sullo stesso piano
 * non e' nell'area" non si ritesta qui: e' di `RefactorTactics.Visibility.Border*`. Qui si prova che diventi
 * la maschera giusta, bit per bit.
 *
 * Il bit `i` e' `EdgeIndexForDirection(D)`, mai il valore dell'enum: le due numerazioni coincidono solo su `E` e
 * `W`, quindi un test che usasse solo quelle due direzioni non vedrebbe lo scambio (#712). Dove la numerazione
 * conta, i test passano anche dalle diagonali.
 */

namespace
{
	/** Tutte e sei le direzioni, nell'ordine dell'enum. */
	const ERTHexDirection AreaEdgeTestDirections[] = {
		ERTHexDirection::E, ERTHexDirection::NE, ERTHexDirection::NW,
		ERTHexDirection::W, ERTHexDirection::SW, ERTHexDirection::SE
	};

	/** Il bit del lato `Dir` in una maschera, dal ponte fra le due numerazioni. */
	uint8 AreaEdgeTestBit(ERTHexDirection Dir)
	{
		return static_cast<uint8>(1u << URTHexLibrary::EdgeIndexForDirection(Dir));
	}

	/** La voce di `Cell`, o `nullptr`. Un puntatore e non un indice: l'ordine lo prova un altro test. */
	const FRTAreaEdgeCell* AreaEdgeTestFind(const TArray<FRTAreaEdgeCell>& Entries, const FRTCellId& Cell)
	{
		return Entries.FindByPredicate([&Cell](const FRTAreaEdgeCell& E) { return E.Cell == Cell; });
	}

	/** Le voci sono in ordine `StableLess` stretto: ordinate e senza doppioni. */
	bool AreaEdgeTestIsStrictlyOrdered(const TArray<FRTAreaEdgeCell>& Entries)
	{
		for (int32 i = 1; i < Entries.Num(); ++i)
		{
			if (!URTHexLibrary::StableLess(Entries[i - 1].Cell, Entries[i].Cell))
			{
				return false;
			}
		}
		return true;
	}

	bool AreaEdgeTestSame(const TArray<FRTAreaEdgeCell>& A, const TArray<FRTAreaEdgeCell>& B)
	{
		if (A.Num() != B.Num())
		{
			return false;
		}
		for (int32 i = 0; i < A.Num(); ++i)
		{
			if (A[i].Cell != B[i].Cell || A[i].Mask != B[i].Mask)
			{
				return false;
			}
		}
		return true;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaEdgeSingleCellLightsAllSixTest,
	"RefactorTactics.AreaBorder.Edges.SingleCellLightsAllSix",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaEdgeSingleCellLightsAllSixTest::RunTest(const FString&)
{
	// Una cella SOLA: sei lati accesi. E' anche il caso del bordo di mappa: qui non c'e' nessuna mappa, e il
	// vuoto oltre il margine conta come "fuori dall'area" come qualunque altro.
	const FRTCellId Lone(2, -1, 0);
	const TArray<FRTAreaEdgeCell> Masks = URTAreaEdgeLibrary::PerimeterMasks({ Lone });

	if (!TestEqual(TEXT("una cella sola da' una voce"), Masks.Num(), 1))
	{
		return false;
	}
	TestTrue(TEXT("la voce e' quella cella"), Masks[0].Cell == Lone);
	TestEqual(TEXT("tutti e sei i lati accesi"), static_cast<int32>(Masks[0].Mask), 63);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaEdgeSharedSideIsDarkTest,
	"RefactorTactics.AreaBorder.Edges.SharedSideIsDark",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaEdgeSharedSideIsDarkTest::RunTest(const FString&)
{
	// Due celle adiacenti: il lato che condividono e' interno e resta spento su ENTRAMBE, gli altri cinque
	// sono accesi. Si prova per ognuna delle sei direzioni: `E`/`W` da sole sono i due punti fissi della
	// numerazione e non distinguerebbero il bit giusto dal valore dell'enum.
	const FRTCellId A(0, 0, 0);

	for (const ERTHexDirection Dir : AreaEdgeTestDirections)
	{
		const FRTCellId B = URTHexLibrary::Neighbor(A, Dir);
		const TArray<FRTAreaEdgeCell> Masks = URTAreaEdgeLibrary::PerimeterMasks({ A, B });

		const FRTAreaEdgeCell* EntryA = AreaEdgeTestFind(Masks, A);
		const FRTAreaEdgeCell* EntryB = AreaEdgeTestFind(Masks, B);
		if (!TestEqual(TEXT("due celle, due voci"), Masks.Num(), 2) || !EntryA || !EntryB)
		{
			return false;
		}

		const uint8 SideOfA = AreaEdgeTestBit(Dir);
		const uint8 SideOfB = AreaEdgeTestBit(URTHexLibrary::OppositeDirection(Dir));

		TestEqual(*FString::Printf(TEXT("dir %d: il lato condiviso e' spento sulla prima, gli altri cinque accesi"),
			static_cast<int32>(Dir)), static_cast<int32>(EntryA->Mask), 63 & ~SideOfA);
		TestEqual(*FString::Printf(TEXT("dir %d: e sulla seconda, dal suo lato"),
			static_cast<int32>(Dir)), static_cast<int32>(EntryB->Mask), 63 & ~SideOfB);
	}

	// Il caso della consegna, letto in chiaro: A=(0,0,0), B=(1,0,0) lungo `E`.
	const FRTCellId East(1, 0, 0);
	const TArray<FRTAreaEdgeCell> Pair = URTAreaEdgeLibrary::PerimeterMasks({ A, East });
	const FRTAreaEdgeCell* PA = AreaEdgeTestFind(Pair, A);
	const FRTAreaEdgeCell* PB = AreaEdgeTestFind(Pair, East);
	if (!PA || !PB)
	{
		AddError(TEXT("(0,0,0) e (1,0,0) devono comparire entrambe"));
		return false;
	}
	TestEqual(TEXT("il bit di E e' spento su (0,0,0)"),
		static_cast<int32>(PA->Mask & AreaEdgeTestBit(ERTHexDirection::E)), 0);
	TestEqual(TEXT("il bit di W e' spento su (1,0,0)"),
		static_cast<int32>(PB->Mask & AreaEdgeTestBit(ERTHexDirection::W)), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaEdgeHoleLightsTheInnerSidesTest,
	"RefactorTactics.AreaBorder.Edges.HoleLightsTheInnerSides",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaEdgeHoleLightsTheInnerSidesTest::RunTest(const FString&)
{
	// L'anello dei sei vicini di (0,0,0), SENZA il centro: un buco. Il bordo non e' solo "fuori": il lato che
	// guarda il buco e' un lato esposto come quello che guarda l'esterno.
	const FRTCellId Center(0, 0, 0);
	const TArray<FRTCellId> Ring = URTHexLibrary::Neighbors(Center);

	const TArray<FRTAreaEdgeCell> Masks = URTAreaEdgeLibrary::PerimeterMasks(Ring);
	if (!TestEqual(TEXT("l'anello ha sei celle, e il centro non c'e'"), Masks.Num(), 6)
		|| !TestTrue(TEXT("il centro non e' nell'area"), AreaEdgeTestFind(Masks, Center) == nullptr))
	{
		return false;
	}

	for (const FRTAreaEdgeCell& Entry : Masks)
	{
		// Da questa cella, in quale direzione sta il centro?
		bool bFound = false;
		for (const ERTHexDirection Dir : AreaEdgeTestDirections)
		{
			if (URTHexLibrary::Neighbor(Entry.Cell, Dir) == Center)
			{
				bFound = true;
				TestTrue(*FString::Printf(TEXT("%s: il lato verso il centro e' acceso"), *Entry.Cell.ToString()),
					(Entry.Mask & AreaEdgeTestBit(Dir)) != 0);
			}
		}
		TestTrue(*FString::Printf(TEXT("%s: il centro e' un suo vicino"), *Entry.Cell.ToString()), bFound);

		// E il resto: un lato e' acceso se e solo se il suo vicino non e' nell'anello.
		for (const ERTHexDirection Dir : AreaEdgeTestDirections)
		{
			const bool bNeighborInArea = Ring.Contains(URTHexLibrary::Neighbor(Entry.Cell, Dir));
			TestEqual(*FString::Printf(TEXT("%s dir %d: acceso se il vicino non e' nell'area"),
				*Entry.Cell.ToString(), static_cast<int32>(Dir)),
				(Entry.Mask & AreaEdgeTestBit(Dir)) != 0, !bNeighborInArea);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaEdgeLayersDoNotTouchTest,
	"RefactorTactics.AreaBorder.Edges.LayersDoNotTouch",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaEdgeLayersDoNotTouchTest::RunTest(const FString&)
{
	// Stessa X/Y su due piani, nella STESSA area: i piani non si toccano, quindi nessuna delle due spegne un
	// lato dell'altra. Ciascuna e' una cella isolata sul proprio piano.
	const FRTCellId Ground(0, 0, 0);
	const FRTCellId Above(0, 0, 1);
	const TArray<FRTAreaEdgeCell> Masks = URTAreaEdgeLibrary::PerimeterMasks({ Ground, Above });

	if (!TestEqual(TEXT("una voce per piano"), Masks.Num(), 2))
	{
		return false;
	}
	const FRTAreaEdgeCell* OnGround = AreaEdgeTestFind(Masks, Ground);
	const FRTAreaEdgeCell* OnAbove = AreaEdgeTestFind(Masks, Above);
	if (!OnGround || !OnAbove)
	{
		AddError(TEXT("entrambe le celle devono comparire"));
		return false;
	}
	TestEqual(TEXT("il piano 0 ha tutti i lati accesi"), static_cast<int32>(OnGround->Mask), 63);
	TestEqual(TEXT("il piano 1 ha tutti i lati accesi"), static_cast<int32>(OnAbove->Mask), 63);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaEdgeInteriorCellsStayInTheOutputTest,
	"RefactorTactics.AreaBorder.Edges.InteriorCellsStayInTheOutput",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaEdgeInteriorCellsStayInTheOutputTest::RunTest(const FString&)
{
	// Il centro PIU' i sei vicini: il centro non espone niente, ma e' una cella dell'area e resta nell'uscita
	// con maschera 0 (chi disegna riempie tutte le celle, non solo il perimetro).
	const FRTCellId Center(0, 0, 0);
	TArray<FRTCellId> Cells = URTHexLibrary::Neighbors(Center);
	Cells.Add(Center);

	const TArray<FRTAreaEdgeCell> Masks = URTAreaEdgeLibrary::PerimeterMasks(Cells);
	if (!TestEqual(TEXT("sette voci"), Masks.Num(), 7))
	{
		return false;
	}

	const FRTAreaEdgeCell* Inner = AreaEdgeTestFind(Masks, Center);
	if (!Inner)
	{
		AddError(TEXT("il centro deve restare nell'uscita"));
		return false;
	}
	TestEqual(TEXT("il centro ha maschera 0"), static_cast<int32>(Inner->Mask), 0);
	TestTrue(TEXT("e' l'unico a non avere lati accesi"),
		Masks.FilterByPredicate([](const FRTAreaEdgeCell& E) { return E.Mask == 0; }).Num() == 1);
	TestTrue(TEXT("ordine StableLess, senza doppioni"), AreaEdgeTestIsStrictlyOrdered(Masks));

	// Un doppione nell'ingresso non cambia l'uscita, e nemmeno l'ordine in cui le celle arrivano.
	TArray<FRTCellId> Doubled = Cells;
	Doubled.Add(Center);
	Doubled.Add(Cells[0]);
	TestTrue(TEXT("un doppione in ingresso non cambia l'uscita"),
		AreaEdgeTestSame(URTAreaEdgeLibrary::PerimeterMasks(Doubled), Masks));

	TArray<FRTCellId> Reversed = Cells;
	Algo::Reverse(Reversed);
	TestTrue(TEXT("l'ordine dell'ingresso non cambia l'uscita"),
		AreaEdgeTestSame(URTAreaEdgeLibrary::PerimeterMasks(Reversed), Masks));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaEdgeExposedEdgesBecomeMasksTest,
	"RefactorTactics.AreaBorder.Edges.ExposedEdgesBecomeMasks",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaEdgeExposedEdgesBecomeMasksTest::RunTest(const FString&)
{
	// Tre lati dati uno per uno, due sulla stessa cella e in disordine: escono DUE voci, in ordine StableLess,
	// coi bit giusti. NE e SW sono diagonali: li' il bit non e' il valore dell'enum.
	const FRTCellId A(0, 0, 0);
	const FRTCellId B(2, 0, 0);
	const TArray<FRTExposedEdge> Edges = {
		FRTExposedEdge(B, ERTHexDirection::NE),
		FRTExposedEdge(A, ERTHexDirection::E),
		FRTExposedEdge(A, ERTHexDirection::SW),
	};

	const TArray<FRTAreaEdgeCell> Masks = URTAreaEdgeLibrary::MasksFromExposedEdges(Edges);
	if (!TestEqual(TEXT("tre lati su due celle danno due voci"), Masks.Num(), 2))
	{
		return false;
	}

	TestTrue(TEXT("la prima e' A: StableLess, non l'ordine d'ingresso"), Masks[0].Cell == A);
	TestTrue(TEXT("la seconda e' B"), Masks[1].Cell == B);
	TestEqual(TEXT("A ha acceso E e SW"), static_cast<int32>(Masks[0].Mask),
		static_cast<int32>(AreaEdgeTestBit(ERTHexDirection::E) | AreaEdgeTestBit(ERTHexDirection::SW)));
	TestEqual(TEXT("B ha acceso NE"), static_cast<int32>(Masks[1].Mask),
		static_cast<int32>(AreaEdgeTestBit(ERTHexDirection::NE)));

	// Il bit di una diagonale non e' il valore dell'enum: se lo fosse, questo test non vedrebbe lo scambio.
	TestNotEqual(TEXT("il bit di NE non e' 1 << valore dell'enum"),
		static_cast<int32>(AreaEdgeTestBit(ERTHexDirection::NE)),
		1 << static_cast<int32>(ERTHexDirection::NE));
	TestEqual(TEXT("senza lati non c'e' niente"),
		URTAreaEdgeLibrary::MasksFromExposedEdges(TArray<FRTExposedEdge>()).Num(), 0);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
