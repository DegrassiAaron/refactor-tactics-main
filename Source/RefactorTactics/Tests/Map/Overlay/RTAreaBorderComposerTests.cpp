#include "Misc/AutomationTest.h"
#include "Map/Actor/RTOverlayArea.h"
#include "Map/Actor/RTOverlayPalette.h"
#include "Map/RTCellId.h"
#include "Map/RTHexLibrary.h"
#include "Map/Overlay/RTAreaBorderComposer.h"
#include "Map/Overlay/RTAreaBorderTypes.h"
#include "Perception/Veil/RTVisibilityBorder.h"

#if WITH_DEV_AUTOMATION_TESTS

/**
 * Dalle richieste alle istanze per cella (#4192, secondo mattone del disegno delle aree a bordo).
 *
 * Funzione pura e headless: nessun Actor, nessuna mappa. Qui si provano le regole del giudizio, una per test: il
 * vincitore per cella e per strato, il lato condiviso disegnato una volta, i modi, i lati dati, l'ordine
 * d'uscita. Che una maschera sia il perimetro giusto e' di `RefactorTactics.AreaBorder.Edges.*`: qui il perimetro
 * atteso si ricalcola a mano, cella per cella, con i vicini.
 *
 * Il bit `i` di una maschera e' `EdgeIndexForDirection(D)`, mai il valore dell'enum: dove la numerazione conta i
 * test passano dalle sei direzioni, non solo da `E` e `W` che coincidono nelle due numerazioni (#712).
 */

namespace
{
	/** Tutte e sei le direzioni, nell'ordine dell'enum. */
	const ERTHexDirection AreaBorderTestDirections[] = {
		ERTHexDirection::E, ERTHexDirection::NE, ERTHexDirection::NW,
		ERTHexDirection::W, ERTHexDirection::SW, ERTHexDirection::SE
	};

	/** La cella con tutti i lati. */
	constexpr uint8 AreaBorderTestAllSides = 63;

	/** Il bit del lato `Dir`, dal ponte fra le due numerazioni: l'oracolo, scritto qui e non preso dal codice. */
	uint8 AreaBorderTestBit(ERTHexDirection Dir)
	{
		return static_cast<uint8>(1u << URTHexLibrary::EdgeIndexForDirection(Dir));
	}

	FRTAreaBorderRequest AreaBorderTestRequest(ERTOverlayMeaning Meaning, const TArray<FRTCellId>& Cells,
		ERTAreaBorderMode Mode = ERTAreaBorderMode::Perimeter, ERTAreaBorderLayer Layer = ERTAreaBorderLayer::Base)
	{
		FRTAreaBorderRequest Request;
		Request.Area.Cells = Cells;
		Request.Area.Meaning = Meaning;
		Request.Mode = Mode;
		Request.Layer = Layer;
		return Request;
	}

	/** Il centro e i suoi sei vicini. */
	TArray<FRTCellId> AreaBorderTestSeven(const FRTCellId& Center)
	{
		TArray<FRTCellId> Cells = URTHexLibrary::Neighbors(Center);
		Cells.Add(Center);
		return Cells;
	}

	/** Il perimetro di `Cell` dentro `Cells`, ricalcolato a mano: un lato e' acceso se il vicino non e' nell'area. */
	uint8 AreaBorderTestPerimeter(const TArray<FRTCellId>& Cells, const FRTCellId& Cell)
	{
		uint8 Mask = 0;
		for (const ERTHexDirection Dir : AreaBorderTestDirections)
		{
			if (!Cells.Contains(URTHexLibrary::Neighbor(Cell, Dir)))
			{
				Mask |= AreaBorderTestBit(Dir);
			}
		}
		return Mask;
	}

	/** L'istanza di `Cell` nello strato `Layer`, o `nullptr`. */
	const FRTAreaBorderInstance* AreaBorderTestFind(const TArray<FRTAreaBorderInstance>& Instances,
		const FRTCellId& Cell, ERTAreaBorderLayer Layer = ERTAreaBorderLayer::Base)
	{
		return Instances.FindByPredicate([&Cell, Layer](const FRTAreaBorderInstance& I)
		{
			return I.Cell == Cell && I.Layer == Layer;
		});
	}

	/** Quante istanze ha `Cell`, in tutti gli strati. */
	int32 AreaBorderTestCountOn(const TArray<FRTAreaBorderInstance>& Instances, const FRTCellId& Cell)
	{
		int32 Count = 0;
		for (const FRTAreaBorderInstance& Instance : Instances)
		{
			Count += Instance.Cell == Cell ? 1 : 0;
		}
		return Count;
	}

	/** Il colore atteso per un significato: quello della palette, in lineare. */
	FLinearColor AreaBorderTestColor(ERTOverlayMeaning Meaning)
	{
		return FLinearColor::FromSRGBColor(URTOverlayPalette::ColorFor(Meaning));
	}

	bool AreaBorderTestSameColor(const FLinearColor& A, const FLinearColor& B)
	{
		return A.Equals(B, 1.e-6f);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderComposePerimeterAreaHasNoInnerInstancesTest,
	"RefactorTactics.AreaBorder.Compose.PerimeterAreaHasNoInnerInstances",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderComposePerimeterAreaHasNoInnerInstancesTest::RunTest(const FString&)
{
	// Sette celle, `Perimeter`, senza tasto: il centro non espone niente e non ha nulla da disegnare, quindi
	// l'istanza non esce. Restano le sei del contorno, nel colore di `Movement`, dietro le unita'.
	const FRTCellId Center(0, 0, 0);
	const TArray<FRTCellId> Cells = AreaBorderTestSeven(Center);

	const TArray<FRTAreaBorderInstance> Out = URTAreaBorderComposer::Compose(
		{ AreaBorderTestRequest(ERTOverlayMeaning::Movement, Cells) }, false);

	if (!TestEqual(TEXT("sei istanze: il contorno, senza il centro"), Out.Num(), 6))
	{
		return false;
	}
	TestTrue(TEXT("il centro non ha istanza"), AreaBorderTestFind(Out, Center) == nullptr);

	for (const FRTAreaBorderInstance& Instance : Out)
	{
		const FString Who = Instance.Cell.ToString();
		TestTrue(*FString::Printf(TEXT("%s: nel colore di Movement"), *Who),
			AreaBorderTestSameColor(Instance.Color, AreaBorderTestColor(ERTOverlayMeaning::Movement)));
		TestFalse(*FString::Printf(TEXT("%s: Movement sta dietro le unita'"), *Who), Instance.bFront);
		TestFalse(*FString::Printf(TEXT("%s: non e' tratteggiata"), *Who), Instance.bDashed);
		TestTrue(*FString::Printf(TEXT("%s: nello strato Base"), *Who), Instance.Layer == ERTAreaBorderLayer::Base);
		TestEqual(*FString::Printf(TEXT("%s: i lati luminosi sono il perimetro"), *Who),
			static_cast<int32>(Instance.GlowMask), static_cast<int32>(AreaBorderTestPerimeter(Cells, Instance.Cell)));
		TestNotEqual(*FString::Printf(TEXT("%s: ha almeno un lato acceso"), *Who),
			static_cast<int32>(Instance.GlowMask), 0);
		TestEqual(*FString::Printf(TEXT("%s: senza tasto nessun lato sottile"), *Who),
			static_cast<int32>(Instance.ThinMask), 0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderComposeKeyAddsThinSidesEverywhereTest,
	"RefactorTactics.AreaBorder.Compose.KeyAddsThinSidesEverywhere",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderComposeKeyAddsThinSidesEverywhereTest::RunTest(const FString&)
{
	// La stessa richiesta col tasto "mostra ogni cella": ora anche il centro ha qualcosa da disegnare (i sei lati
	// sottili), e i lati luminosi del contorno restano quelli di prima.
	const FRTCellId Center(0, 0, 0);
	const TArray<FRTCellId> Cells = AreaBorderTestSeven(Center);

	const TArray<FRTAreaBorderInstance> Out = URTAreaBorderComposer::Compose(
		{ AreaBorderTestRequest(ERTOverlayMeaning::Movement, Cells) }, true);

	if (!TestEqual(TEXT("sette istanze, il centro compreso"), Out.Num(), 7))
	{
		return false;
	}
	for (const FRTAreaBorderInstance& Instance : Out)
	{
		const FString Who = Instance.Cell.ToString();
		TestEqual(*FString::Printf(TEXT("%s: sei lati sottili"), *Who),
			static_cast<int32>(Instance.ThinMask), static_cast<int32>(AreaBorderTestAllSides));
		TestEqual(*FString::Printf(TEXT("%s: i lati luminosi non cambiano col tasto"), *Who),
			static_cast<int32>(Instance.GlowMask), static_cast<int32>(AreaBorderTestPerimeter(Cells, Instance.Cell)));
	}

	const FRTAreaBorderInstance* Inner = AreaBorderTestFind(Out, Center);
	if (!Inner)
	{
		AddError(TEXT("il centro deve avere un'istanza col tasto"));
		return false;
	}
	TestEqual(TEXT("il centro non ha lati luminosi"), static_cast<int32>(Inner->GlowMask), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderComposeModesChooseTheMasksTest,
	"RefactorTactics.AreaBorder.Compose.ModesChooseTheMasks",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderComposeModesChooseTheMasksTest::RunTest(const FString&)
{
	// I tre modi, con e senza tasto, in tabella: quali lati luminosi e sottili, e quante istanze. `bGlow` dice se i
	// lati luminosi sono il perimetro o niente.
	struct FRow
	{
		ERTAreaBorderMode Mode;
		bool bKey;
		bool bGlow;
		uint8 Thin;
		int32 NumInstances;
	};
	const FRow Rows[] = {
		{ ERTAreaBorderMode::Perimeter,         false, true,  0,                       6 },
		{ ERTAreaBorderMode::Perimeter,         true,  true,  AreaBorderTestAllSides, 7 },
		{ ERTAreaBorderMode::EveryCell,         false, false, AreaBorderTestAllSides, 7 },
		{ ERTAreaBorderMode::EveryCell,         true,  false, AreaBorderTestAllSides, 7 },
		{ ERTAreaBorderMode::PerimeterAndCells, false, true,  AreaBorderTestAllSides, 7 },
		{ ERTAreaBorderMode::PerimeterAndCells, true,  true,  AreaBorderTestAllSides, 7 },
	};

	const FRTCellId Center(0, 0, 0);
	const TArray<FRTCellId> Cells = AreaBorderTestSeven(Center);

	for (const FRow& Row : Rows)
	{
		const int32 RowIndex = static_cast<int32>(&Row - Rows);
		const TArray<FRTAreaBorderInstance> Out = URTAreaBorderComposer::Compose(
			{ AreaBorderTestRequest(ERTOverlayMeaning::Attack, Cells, Row.Mode) }, Row.bKey);

		if (!TestEqual(*FString::Printf(TEXT("riga %d: quante istanze"), RowIndex), Out.Num(), Row.NumInstances))
		{
			continue;
		}
		for (const FRTAreaBorderInstance& Instance : Out)
		{
			const FString Who = FString::Printf(TEXT("riga %d, %s"), RowIndex, *Instance.Cell.ToString());
			TestEqual(*FString::Printf(TEXT("%s: lati luminosi"), *Who), static_cast<int32>(Instance.GlowMask),
				Row.bGlow ? static_cast<int32>(AreaBorderTestPerimeter(Cells, Instance.Cell)) : 0);
			TestEqual(*FString::Printf(TEXT("%s: lati sottili"), *Who),
				static_cast<int32>(Instance.ThinMask), static_cast<int32>(Row.Thin));
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderComposeHigherPriorityWinsTheCellTest,
	"RefactorTactics.AreaBorder.Compose.HigherPriorityWinsTheCell",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderComposeHigherPriorityWinsTheCellTest::RunTest(const FString&)
{
	// `AbilityRange` (15) su sette celle e `Attack` (40) su una di bordo, nello stesso strato: la cella contesa ha
	// UNA istanza, nel colore di `Attack`. Vale in qualunque ordine d'array: decide la priorita', non l'ordine.
	const FRTCellId Center(0, 0, 0);
	const TArray<FRTCellId> Cells = AreaBorderTestSeven(Center);
	const FRTCellId Hot = URTHexLibrary::Neighbor(Center, ERTHexDirection::NE);

	const FRTAreaBorderRequest Range = AreaBorderTestRequest(ERTOverlayMeaning::AbilityRange, Cells);
	const FRTAreaBorderRequest Attack = AreaBorderTestRequest(ERTOverlayMeaning::Attack, { Hot });

	for (const bool bAttackFirst : { false, true })
	{
		TArray<FRTAreaBorderRequest> Requests;
		Requests.Add(bAttackFirst ? Attack : Range);
		Requests.Add(bAttackFirst ? Range : Attack);
		const FString Order = bAttackFirst ? TEXT("Attack per prima") : TEXT("Attack per seconda");

		const TArray<FRTAreaBorderInstance> Out = URTAreaBorderComposer::Compose(Requests, false);

		// Cinque celle di AbilityRange (il centro e' interno, la cella calda e' persa) piu' quella di Attack.
		if (!TestEqual(*FString::Printf(TEXT("%s: sei istanze"), *Order), Out.Num(), 6))
		{
			return false;
		}
		if (!TestEqual(*FString::Printf(TEXT("%s: la cella calda ne ha una sola"), *Order),
			AreaBorderTestCountOn(Out, Hot), 1))
		{
			return false;
		}
		const FRTAreaBorderInstance* HotInstance = AreaBorderTestFind(Out, Hot);
		if (!HotInstance)
		{
			AddError(TEXT("la cella calda deve avere un'istanza Base"));
			return false;
		}
		TestTrue(*FString::Printf(TEXT("%s: nel colore di Attack"), *Order),
			AreaBorderTestSameColor(HotInstance->Color, AreaBorderTestColor(ERTOverlayMeaning::Attack)));
		TestEqual(*FString::Printf(TEXT("%s: Attack vince anche i lati: tutti e sei accesi"), *Order),
			static_cast<int32>(HotInstance->GlowMask), static_cast<int32>(AreaBorderTestAllSides));

		// Le altre celle restano di AbilityRange, col suo perimetro: il lato verso la cella persa non e' esposto
		// (e' nell'area), e quel confine lo disegna Attack.
		for (const FRTAreaBorderInstance& Instance : Out)
		{
			if (Instance.Cell == Hot)
			{
				continue;
			}
			TestTrue(*FString::Printf(TEXT("%s, %s: nel colore di AbilityRange"), *Order, *Instance.Cell.ToString()),
				AreaBorderTestSameColor(Instance.Color, AreaBorderTestColor(ERTOverlayMeaning::AbilityRange)));
			TestEqual(*FString::Printf(TEXT("%s, %s: il perimetro dell'area"), *Order, *Instance.Cell.ToString()),
				static_cast<int32>(Instance.GlowMask),
				static_cast<int32>(AreaBorderTestPerimeter(Cells, Instance.Cell)));
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderComposeSharedSideIsDrawnOnceTest,
	"RefactorTactics.AreaBorder.Compose.SharedSideIsDrawnOnce",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderComposeSharedSideIsDrawnOnceTest::RunTest(const FString&)
{
	// `Movement` e `MovementOverBudget` hanno la stessa priorita': il lato che le due celle si dividono lo
	// disegna quella che viene PRIMA nell'array e l'altra lo spegne. Si prova per le sei direzioni: `E` e `W`
	// da sole non distinguerebbero il bit giusto dal valore dell'enum.
	const FRTCellId A(0, 0, 0);

	for (const ERTHexDirection Dir : AreaBorderTestDirections)
	{
		const FRTCellId B = URTHexLibrary::Neighbor(A, Dir);
		const uint8 SideOfA = AreaBorderTestBit(Dir);
		const uint8 SideOfB = AreaBorderTestBit(URTHexLibrary::OppositeDirection(Dir));
		const FString Where = FString::Printf(TEXT("dir %d"), static_cast<int32>(Dir));

		// Movement prima: tiene il suo lato; l'altra lo spegne.
		const TArray<FRTAreaBorderInstance> MovementFirst = URTAreaBorderComposer::Compose({
			AreaBorderTestRequest(ERTOverlayMeaning::Movement, { A }),
			AreaBorderTestRequest(ERTOverlayMeaning::MovementOverBudget, { B }) }, false);
		const FRTAreaBorderInstance* FirstA = AreaBorderTestFind(MovementFirst, A);
		const FRTAreaBorderInstance* FirstB = AreaBorderTestFind(MovementFirst, B);
		if (!TestEqual(*FString::Printf(TEXT("%s: due istanze"), *Where), MovementFirst.Num(), 2) || !FirstA || !FirstB)
		{
			return false;
		}
		TestEqual(*FString::Printf(TEXT("%s: la prima tiene tutti e sei i lati"), *Where),
			static_cast<int32>(FirstA->GlowMask), static_cast<int32>(AreaBorderTestAllSides));
		TestEqual(*FString::Printf(TEXT("%s: la seconda spegne il lato comune e tiene gli altri cinque"), *Where),
			static_cast<int32>(FirstB->GlowMask), AreaBorderTestAllSides & ~SideOfB);
		TestEqual(*FString::Printf(TEXT("%s: il lato comune e' acceso una volta sola"), *Where),
			((FirstA->GlowMask & SideOfA) != 0 ? 1 : 0) + ((FirstB->GlowMask & SideOfB) != 0 ? 1 : 0), 1);
		TestTrue(*FString::Printf(TEXT("%s: ciascuna nel suo colore"), *Where),
			AreaBorderTestSameColor(FirstA->Color, AreaBorderTestColor(ERTOverlayMeaning::Movement))
			&& AreaBorderTestSameColor(FirstB->Color, AreaBorderTestColor(ERTOverlayMeaning::MovementOverBudget)));

		// Ordine invertito: cambia chi tiene il lato, non quante volte e' disegnato.
		const TArray<FRTAreaBorderInstance> OverBudgetFirst = URTAreaBorderComposer::Compose({
			AreaBorderTestRequest(ERTOverlayMeaning::MovementOverBudget, { B }),
			AreaBorderTestRequest(ERTOverlayMeaning::Movement, { A }) }, false);
		const FRTAreaBorderInstance* SecondA = AreaBorderTestFind(OverBudgetFirst, A);
		const FRTAreaBorderInstance* SecondB = AreaBorderTestFind(OverBudgetFirst, B);
		if (!SecondA || !SecondB)
		{
			AddError(TEXT("ordine invertito: entrambe le celle devono avere un'istanza"));
			return false;
		}
		TestEqual(*FString::Printf(TEXT("%s, ordine invertito: ora e' A a spegnere il lato comune"), *Where),
			static_cast<int32>(SecondA->GlowMask), AreaBorderTestAllSides & ~SideOfA);
		TestEqual(*FString::Printf(TEXT("%s, ordine invertito: e B a tenerlo"), *Where),
			static_cast<int32>(SecondB->GlowMask), static_cast<int32>(AreaBorderTestAllSides));
	}

	// Il caso della consegna in chiaro: (0,0,0) e (1,0,0) lungo `E`.
	const FRTCellId East(1, 0, 0);
	const TArray<FRTAreaBorderInstance> Pair = URTAreaBorderComposer::Compose({
		AreaBorderTestRequest(ERTOverlayMeaning::Movement, { A }),
		AreaBorderTestRequest(ERTOverlayMeaning::MovementOverBudget, { East }) }, false);
	const FRTAreaBorderInstance* PA = AreaBorderTestFind(Pair, A);
	const FRTAreaBorderInstance* PB = AreaBorderTestFind(Pair, East);
	if (!PA || !PB)
	{
		AddError(TEXT("(0,0,0) e (1,0,0) devono comparire entrambe"));
		return false;
	}
	TestNotEqual(TEXT("il bit di E e' acceso sulla prima"),
		static_cast<int32>(PA->GlowMask & AreaBorderTestBit(ERTHexDirection::E)), 0);
	TestEqual(TEXT("il bit di W e' spento sulla seconda"),
		static_cast<int32>(PB->GlowMask & AreaBorderTestBit(ERTHexDirection::W)), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderComposeSharedSideGoesToHigherPriorityTest,
	"RefactorTactics.AreaBorder.Compose.SharedSideGoesToHigherPriority",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderComposeSharedSideGoesToHigherPriorityTest::RunTest(const FString&)
{
	// A priorita' diverse il lato comune e' di chi ha la priorita' piu' alta, in qualunque ordine d'array: la
	// regola dell'ordine vale solo a parita'.
	const FRTCellId Low(0, 0, 0);

	for (const ERTHexDirection Dir : AreaBorderTestDirections)
	{
		const FRTCellId High = URTHexLibrary::Neighbor(Low, Dir);
		const uint8 SideOfLow = AreaBorderTestBit(Dir);

		for (const bool bHighFirst : { false, true })
		{
			const FRTAreaBorderRequest LowRequest = AreaBorderTestRequest(ERTOverlayMeaning::Movement, { Low });
			const FRTAreaBorderRequest HighRequest = AreaBorderTestRequest(ERTOverlayMeaning::Attack, { High });
			TArray<FRTAreaBorderRequest> Requests;
			Requests.Add(bHighFirst ? HighRequest : LowRequest);
			Requests.Add(bHighFirst ? LowRequest : HighRequest);
			const FString Where = FString::Printf(TEXT("dir %d, Attack %s"), static_cast<int32>(Dir),
				bHighFirst ? TEXT("per prima") : TEXT("per seconda"));

			const TArray<FRTAreaBorderInstance> Out = URTAreaBorderComposer::Compose(Requests, false);
			const FRTAreaBorderInstance* LowInstance = AreaBorderTestFind(Out, Low);
			const FRTAreaBorderInstance* HighInstance = AreaBorderTestFind(Out, High);
			if (!LowInstance || !HighInstance)
			{
				AddError(*FString::Printf(TEXT("%s: entrambe le celle devono avere un'istanza"), *Where));
				return false;
			}
			TestEqual(*FString::Printf(TEXT("%s: la priorita' piu' alta tiene tutti i lati"), *Where),
				static_cast<int32>(HighInstance->GlowMask), static_cast<int32>(AreaBorderTestAllSides));
			TestEqual(*FString::Printf(TEXT("%s: la piu' bassa spegne il lato comune"), *Where),
				static_cast<int32>(LowInstance->GlowMask), AreaBorderTestAllSides & ~SideOfLow);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderComposeLayersDoNotEraseEachOtherTest,
	"RefactorTactics.AreaBorder.Compose.LayersDoNotEraseEachOther",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderComposeLayersDoNotEraseEachOtherTest::RunTest(const FString&)
{
	// La stessa cella in tre strati: ognuno ha la sua istanza, col suo colore e le sue maschere. Il cursore sta
	// sopra la cella colpita e non la fa sparire, anche se `Hover` ha la priorita' piu' alta.
	const FRTCellId Cell(0, 0, 0);

	const TArray<FRTAreaBorderInstance> Out = URTAreaBorderComposer::Compose({
		AreaBorderTestRequest(ERTOverlayMeaning::Movement, { Cell }, ERTAreaBorderMode::Perimeter, ERTAreaBorderLayer::Base),
		AreaBorderTestRequest(ERTOverlayMeaning::Attack, { Cell }, ERTAreaBorderMode::PerimeterAndCells, ERTAreaBorderLayer::Cells),
		AreaBorderTestRequest(ERTOverlayMeaning::Hover, { Cell }, ERTAreaBorderMode::EveryCell, ERTAreaBorderLayer::Cursor) },
		false);

	if (!TestEqual(TEXT("tre istanze, una per strato"), Out.Num(), 3))
	{
		return false;
	}
	const FRTAreaBorderInstance* Base = AreaBorderTestFind(Out, Cell, ERTAreaBorderLayer::Base);
	const FRTAreaBorderInstance* Cells = AreaBorderTestFind(Out, Cell, ERTAreaBorderLayer::Cells);
	const FRTAreaBorderInstance* Cursor = AreaBorderTestFind(Out, Cell, ERTAreaBorderLayer::Cursor);
	if (!Base || !Cells || !Cursor)
	{
		AddError(TEXT("ogni strato deve avere la sua istanza sulla cella"));
		return false;
	}

	TestTrue(TEXT("Base: nel colore di Movement"),
		AreaBorderTestSameColor(Base->Color, AreaBorderTestColor(ERTOverlayMeaning::Movement)));
	TestEqual(TEXT("Base: i sei lati luminosi"), static_cast<int32>(Base->GlowMask), static_cast<int32>(AreaBorderTestAllSides));
	TestEqual(TEXT("Base: nessun lato sottile"), static_cast<int32>(Base->ThinMask), 0);

	TestTrue(TEXT("Cells: nel colore di Attack"),
		AreaBorderTestSameColor(Cells->Color, AreaBorderTestColor(ERTOverlayMeaning::Attack)));
	TestEqual(TEXT("Cells: i sei lati luminosi"), static_cast<int32>(Cells->GlowMask), static_cast<int32>(AreaBorderTestAllSides));
	TestEqual(TEXT("Cells: i sei lati sottili"), static_cast<int32>(Cells->ThinMask), static_cast<int32>(AreaBorderTestAllSides));

	TestTrue(TEXT("Cursor: nel colore di Hover"),
		AreaBorderTestSameColor(Cursor->Color, AreaBorderTestColor(ERTOverlayMeaning::Hover)));
	TestEqual(TEXT("Cursor: nessun lato luminoso"), static_cast<int32>(Cursor->GlowMask), 0);
	TestEqual(TEXT("Cursor: i sei lati sottili"), static_cast<int32>(Cursor->ThinMask), static_cast<int32>(AreaBorderTestAllSides));

	// L'uscita e' ordinata per strato, quota crescente.
	TestTrue(TEXT("ordine d'uscita: Base, Cells, Cursor"),
		Out[0].Layer == ERTAreaBorderLayer::Base && Out[1].Layer == ERTAreaBorderLayer::Cells
		&& Out[2].Layer == ERTAreaBorderLayer::Cursor);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderComposeSideRuleStaysInsideTheLayerTest,
	"RefactorTactics.AreaBorder.Compose.SideRuleStaysInsideTheLayer",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderComposeSideRuleStaysInsideTheLayerTest::RunTest(const FString&)
{
	// Una cella di `Attack` in un altro strato accanto a una di `Movement` non le spegne il lato: la regola del
	// lato condiviso confronta solo richieste dello stesso strato, perche' solo quelle si contendono la cella.
	const FRTCellId A(0, 0, 0);

	for (const ERTHexDirection Dir : AreaBorderTestDirections)
	{
		const FRTCellId B = URTHexLibrary::Neighbor(A, Dir);
		const TArray<FRTAreaBorderInstance> Out = URTAreaBorderComposer::Compose({
			AreaBorderTestRequest(ERTOverlayMeaning::Movement, { A }, ERTAreaBorderMode::Perimeter, ERTAreaBorderLayer::Base),
			AreaBorderTestRequest(ERTOverlayMeaning::Attack, { B }, ERTAreaBorderMode::Perimeter, ERTAreaBorderLayer::Cells) },
			false);

		const FRTAreaBorderInstance* InBase = AreaBorderTestFind(Out, A, ERTAreaBorderLayer::Base);
		const FRTAreaBorderInstance* InCells = AreaBorderTestFind(Out, B, ERTAreaBorderLayer::Cells);
		if (!InBase || !InCells)
		{
			AddError(*FString::Printf(TEXT("dir %d: entrambe le istanze devono comparire"), static_cast<int32>(Dir)));
			return false;
		}
		TestEqual(*FString::Printf(TEXT("dir %d: Base tiene tutti i lati"), static_cast<int32>(Dir)),
			static_cast<int32>(InBase->GlowMask), static_cast<int32>(AreaBorderTestAllSides));
		TestEqual(*FString::Printf(TEXT("dir %d: Cells tiene tutti i lati"), static_cast<int32>(Dir)),
			static_cast<int32>(InCells->GlowMask), static_cast<int32>(AreaBorderTestAllSides));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderComposeFrontFollowsThePaletteTest,
	"RefactorTactics.AreaBorder.Compose.FrontFollowsThePalette",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderComposeFrontFollowsThePaletteTest::RunTest(const FString&)
{
	// `bFront` segue `DrawsThroughUnits`: `Movement` sta dietro le unita', `Attack` le attraversa. Un override
	// vince sulla palette in entrambe le direzioni. Le quattro aree stanno lontane: nessuna contesa.
	const FRTCellId MovementCell(0, 0, 0);
	const FRTCellId AttackCell(3, 0, 0);
	const FRTCellId MovementForced(6, 0, 0);
	const FRTCellId AttackForced(9, 0, 0);

	FRTAreaBorderRequest ForcedFront = AreaBorderTestRequest(ERTOverlayMeaning::Movement, { MovementForced });
	ForcedFront.FrontOverride = true;
	FRTAreaBorderRequest ForcedBack = AreaBorderTestRequest(ERTOverlayMeaning::Attack, { AttackForced });
	ForcedBack.FrontOverride = false;

	const TArray<FRTAreaBorderInstance> Out = URTAreaBorderComposer::Compose({
		AreaBorderTestRequest(ERTOverlayMeaning::Movement, { MovementCell }),
		AreaBorderTestRequest(ERTOverlayMeaning::Attack, { AttackCell }),
		ForcedFront, ForcedBack }, false);

	if (!TestEqual(TEXT("quattro istanze"), Out.Num(), 4))
	{
		return false;
	}
	const FRTAreaBorderInstance* M = AreaBorderTestFind(Out, MovementCell);
	const FRTAreaBorderInstance* A = AreaBorderTestFind(Out, AttackCell);
	const FRTAreaBorderInstance* MF = AreaBorderTestFind(Out, MovementForced);
	const FRTAreaBorderInstance* AF = AreaBorderTestFind(Out, AttackForced);
	if (!M || !A || !MF || !AF)
	{
		AddError(TEXT("tutte e quattro le celle devono avere un'istanza"));
		return false;
	}
	TestFalse(TEXT("Movement segue la palette: dietro"), M->bFront);
	TestTrue(TEXT("Attack segue la palette: davanti"), A->bFront);
	TestTrue(TEXT("FrontOverride vero vince su Movement"), MF->bFront);
	TestFalse(TEXT("FrontOverride falso vince su Attack"), AF->bFront);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderComposeDashedAndOverridesAreCarriedTest,
	"RefactorTactics.AreaBorder.Compose.DashedAndOverridesAreCarried",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderComposeDashedAndOverridesAreCarriedTest::RunTest(const FString&)
{
	// Tratteggio e colore dato arrivano all'istanza. Il colore dato e' sRGB come quello della palette, e l'istanza
	// lo porta in lineare: un grigio medio (128) non diventa 0.5.
	const FRTCellId Plain(0, 0, 0);
	const FRTCellId Custom(3, 0, 0);
	const FColor Grey(128, 128, 128);

	FRTAreaBorderRequest Dashed = AreaBorderTestRequest(ERTOverlayMeaning::Movement, { Custom });
	Dashed.bDashed = true;
	Dashed.ColorOverride = Grey;

	const TArray<FRTAreaBorderInstance> Out = URTAreaBorderComposer::Compose({
		AreaBorderTestRequest(ERTOverlayMeaning::Movement, { Plain }), Dashed }, false);

	const FRTAreaBorderInstance* PlainInstance = AreaBorderTestFind(Out, Plain);
	const FRTAreaBorderInstance* CustomInstance = AreaBorderTestFind(Out, Custom);
	if (!PlainInstance || !CustomInstance)
	{
		AddError(TEXT("entrambe le celle devono avere un'istanza"));
		return false;
	}

	TestTrue(TEXT("il tratteggio arriva all'istanza"), CustomInstance->bDashed);
	TestTrue(TEXT("il colore dato vince sulla palette"),
		AreaBorderTestSameColor(CustomInstance->Color, FLinearColor::FromSRGBColor(Grey)));
	TestFalse(TEXT("e non e' la palette"),
		AreaBorderTestSameColor(CustomInstance->Color, AreaBorderTestColor(ERTOverlayMeaning::Movement)));
	TestFalse(TEXT("il colore e' lineare: 128 non diventa 0.5"),
		FMath::IsNearlyEqual(CustomInstance->Color.R, 128.f / 255.f, 0.01f));

	TestFalse(TEXT("senza richiesta non e' tratteggiata"), PlainInstance->bDashed);
	TestTrue(TEXT("senza colore dato vale la palette"),
		AreaBorderTestSameColor(PlainInstance->Color, AreaBorderTestColor(ERTOverlayMeaning::Movement)));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderComposeEdgesGiveTheLitSidesTest,
	"RefactorTactics.AreaBorder.Compose.EdgesGiveTheLitSides",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderComposeEdgesGiveTheLitSidesTest::RunTest(const FString&)
{
	// Con i lati dati (l'arco di vista) i lati luminosi sono ESATTAMENTE quelli, non il perimetro di `Area.Cells`;
	// i lati sottili seguono il tasto come in `Perimeter`. Le celle senza lati dati non hanno niente da
	// disegnare senza il tasto, e un lato dato su una cella fuori da `Area.Cells` non disegna niente. NE e SW sono
	// diagonali: li' il bit non e' il valore dell'enum.
	const FRTCellId A(0, 0, 0);
	const FRTCellId B(1, 0, 0);
	const FRTCellId C(2, 0, 0);
	const FRTCellId Outside(9, 9, 0);

	FRTAreaBorderRequest Request = AreaBorderTestRequest(ERTOverlayMeaning::Vision, { A, B, C });
	Request.Edges = {
		FRTExposedEdge(A, ERTHexDirection::NE),
		FRTExposedEdge(A, ERTHexDirection::SW),
		FRTExposedEdge(C, ERTHexDirection::SE),
		FRTExposedEdge(Outside, ERTHexDirection::E),
	};

	// Senza tasto: A e C hanno lati luminosi e nessun sottile; B non esce, e `Outside` neppure.
	const TArray<FRTAreaBorderInstance> NoKey = URTAreaBorderComposer::Compose({ Request }, false);
	if (!TestEqual(TEXT("senza tasto: A e C"), NoKey.Num(), 2))
	{
		return false;
	}
	const FRTAreaBorderInstance* IA = AreaBorderTestFind(NoKey, A);
	const FRTAreaBorderInstance* IC = AreaBorderTestFind(NoKey, C);
	if (!IA || !IC)
	{
		AddError(TEXT("A e C devono avere un'istanza"));
		return false;
	}
	TestEqual(TEXT("A: NE e SW, non il perimetro"), static_cast<int32>(IA->GlowMask),
		static_cast<int32>(AreaBorderTestBit(ERTHexDirection::NE) | AreaBorderTestBit(ERTHexDirection::SW)));
	TestEqual(TEXT("C: SE"), static_cast<int32>(IC->GlowMask), static_cast<int32>(AreaBorderTestBit(ERTHexDirection::SE)));
	TestEqual(TEXT("A: senza tasto nessun lato sottile"), static_cast<int32>(IA->ThinMask), 0);
	TestTrue(TEXT("B non ha lati: non esce"), AreaBorderTestFind(NoKey, B) == nullptr);
	TestTrue(TEXT("un lato su una cella fuori da Area.Cells non disegna"), AreaBorderTestFind(NoKey, Outside) == nullptr);

	// Con lati dati il modo non conta: `EveryCell` senza tasto da' gli stessi lati luminosi e nessun sottile.
	FRTAreaBorderRequest EveryCellRequest = Request;
	EveryCellRequest.Mode = ERTAreaBorderMode::EveryCell;
	const TArray<FRTAreaBorderInstance> EveryCellOut = URTAreaBorderComposer::Compose({ EveryCellRequest }, false);
	if (!TestEqual(TEXT("modo EveryCell con lati dati: ancora A e C"), EveryCellOut.Num(), 2))
	{
		return false;
	}
	for (const FRTAreaBorderInstance& Instance : EveryCellOut)
	{
		TestEqual(*FString::Printf(TEXT("%s: il modo non muove i sottili"), *Instance.Cell.ToString()),
			static_cast<int32>(Instance.ThinMask), 0);
	}

	// Col tasto: le tre celle di `Area.Cells` hanno i sei lati sottili; B resta senza lati luminosi.
	const TArray<FRTAreaBorderInstance> Key = URTAreaBorderComposer::Compose({ Request }, true);
	if (!TestEqual(TEXT("col tasto: le tre celle dell'area"), Key.Num(), 3))
	{
		return false;
	}
	for (const FRTAreaBorderInstance& Instance : Key)
	{
		TestEqual(*FString::Printf(TEXT("%s: col tasto i sei lati sottili"), *Instance.Cell.ToString()),
			static_cast<int32>(Instance.ThinMask), static_cast<int32>(AreaBorderTestAllSides));
	}
	const FRTAreaBorderInstance* KB = AreaBorderTestFind(Key, B);
	if (!KB)
	{
		AddError(TEXT("col tasto B deve avere un'istanza"));
		return false;
	}
	TestEqual(TEXT("B: nessun lato luminoso"), static_cast<int32>(KB->GlowMask), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderComposeEdgesAreNotFilteredBySharedSidesTest,
	"RefactorTactics.AreaBorder.Compose.EdgesAreNotFilteredBySharedSides",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderComposeEdgesAreNotFilteredBySharedSidesTest::RunTest(const FString&)
{
	// I lati dati sono dati, non un'area accanto ad altre: una richiesta di priorita' piu' alta sulla cella di
	// fronte non li spegne (a differenza di un perimetro, che la regola del lato condiviso filtra).
	const FRTCellId A(0, 0, 0);
	const FRTCellId B(1, 0, 0);

	FRTAreaBorderRequest Given = AreaBorderTestRequest(ERTOverlayMeaning::Movement, { A });
	Given.Edges = { FRTExposedEdge(A, ERTHexDirection::E) };

	const TArray<FRTAreaBorderInstance> Out = URTAreaBorderComposer::Compose({
		Given, AreaBorderTestRequest(ERTOverlayMeaning::Attack, { B }) }, false);

	const FRTAreaBorderInstance* IA = AreaBorderTestFind(Out, A);
	if (!TestEqual(TEXT("due istanze"), Out.Num(), 2) || !IA)
	{
		return false;
	}
	TestEqual(TEXT("il lato dato resta acceso anche contro una priorita' piu' alta"),
		static_cast<int32>(IA->GlowMask), static_cast<int32>(AreaBorderTestBit(ERTHexDirection::E)));

	// Ma la cella la contende lo stesso: se `Attack` la reclama, la richiesta coi lati dati la perde.
	const TArray<FRTAreaBorderInstance> Contested = URTAreaBorderComposer::Compose({
		Given, AreaBorderTestRequest(ERTOverlayMeaning::Attack, { A }) }, false);
	if (!TestEqual(TEXT("una cella contesa, una sola istanza"), Contested.Num(), 1))
	{
		return false;
	}
	TestTrue(TEXT("e' quella di Attack"),
		AreaBorderTestSameColor(Contested[0].Color, AreaBorderTestColor(ERTOverlayMeaning::Attack)));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderComposeEmptyRequestsGiveNothingTest,
	"RefactorTactics.AreaBorder.Compose.EmptyRequestsGiveNothing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderComposeEmptyRequestsGiveNothingTest::RunTest(const FString&)
{
	// Niente richieste, o richieste senza celle: niente istanze, col tasto e senza. Anche con lati dati: una
	// richiesta reclama le celle di `Area.Cells`, e senza celle non reclama niente.
	for (const bool bKey : { false, true })
	{
		const FString Key = bKey ? TEXT("col tasto") : TEXT("senza tasto");

		TestEqual(*FString::Printf(TEXT("%s: nessuna richiesta"), *Key),
			URTAreaBorderComposer::Compose(TArray<FRTAreaBorderRequest>(), bKey).Num(), 0);
		TestEqual(*FString::Printf(TEXT("%s: una richiesta senza celle"), *Key),
			URTAreaBorderComposer::Compose({ AreaBorderTestRequest(ERTOverlayMeaning::Movement, {}) }, bKey).Num(), 0);

		FRTAreaBorderRequest WithEdges = AreaBorderTestRequest(ERTOverlayMeaning::Vision, {});
		WithEdges.Edges = { FRTExposedEdge(FRTCellId(0, 0, 0), ERTHexDirection::E) };
		TestEqual(*FString::Printf(TEXT("%s: lati dati senza celle"), *Key),
			URTAreaBorderComposer::Compose({ WithEdges }, bKey).Num(), 0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderComposeOutputIsOrderedByLayerThenCellTest,
	"RefactorTactics.AreaBorder.Compose.OutputIsOrderedByLayerThenCell",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderComposeOutputIsOrderedByLayerThenCellTest::RunTest(const FString&)
{
	// Richieste in disordine (il cursore per primo, un doppione nelle celle): l'uscita e' ordinata per strato e,
	// dentro lo strato, per `StableLess`, senza doppioni. Le celle stanno lontane: nessuna contesa.
	const TArray<FRTAreaBorderInstance> Out = URTAreaBorderComposer::Compose({
		AreaBorderTestRequest(ERTOverlayMeaning::Hover, { FRTCellId(2, 0, 0), FRTCellId(0, 0, 1) },
			ERTAreaBorderMode::EveryCell, ERTAreaBorderLayer::Cursor),
		AreaBorderTestRequest(ERTOverlayMeaning::Movement,
			{ FRTCellId(5, 0, 0), FRTCellId(-1, 0, 0), FRTCellId(5, 0, 0), FRTCellId(0, 3, 0) }),
		AreaBorderTestRequest(ERTOverlayMeaning::Attack, { FRTCellId(1, 1, 0) },
			ERTAreaBorderMode::PerimeterAndCells, ERTAreaBorderLayer::Cells) }, false);

	// Tre celle distinte in Base (il doppione conta una volta), una in Cells, due in Cursor.
	if (!TestEqual(TEXT("sei istanze: i doppioni non contano"), Out.Num(), 6))
	{
		return false;
	}
	for (int32 i = 1; i < Out.Num(); ++i)
	{
		const FRTAreaBorderInstance& Prev = Out[i - 1];
		const FRTAreaBorderInstance& Next = Out[i];
		const bool bOrdered = Prev.Layer != Next.Layer
			? static_cast<uint8>(Prev.Layer) < static_cast<uint8>(Next.Layer)
			: URTHexLibrary::StableLess(Prev.Cell, Next.Cell);
		TestTrue(*FString::Printf(TEXT("posizione %d: dopo %s viene %s"), i, *Prev.Cell.ToString(), *Next.Cell.ToString()), bOrdered);
	}
	TestTrue(TEXT("si comincia da Base e si finisce al cursore"),
		Out[0].Layer == ERTAreaBorderLayer::Base && Out.Last().Layer == ERTAreaBorderLayer::Cursor);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
