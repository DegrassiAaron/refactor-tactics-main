#include "Misc/AutomationTest.h"
#include "Map/RTCellId.h"
#include "Map/RTHexLibrary.h"
#include "Map/Overlay/RTAreaBorderComposer.h"
#include "Map/Overlay/RTAreaBorderSlots.h"
#include "Map/Overlay/RTAreaBorderTypes.h"
#include "Map/Overlay/RTMovementFan.h"
#include "Perception/Veil/RTVisibilityBorder.h"
#include "Tests/Map/Overlay/RTAreaBorderTestSupport.h"

#if WITH_DEV_AUTOMATION_TESTS

/**
 * La contesa della cella, gli strati e il lato condiviso del compositore (#4192): chi vince una cella, e a chi
 * resta il confine fra due aree. I modi, i tracciati e i valori dell'istanza stanno in
 * `RTAreaBorderComposerTests.cpp`; gli helper in `RTAreaBorderTestSupport.h`.
 *
 * Dove la numerazione dei bit conta i test passano dalle sei direzioni, non solo da `E` e `W`, che coincidono nelle
 * due numerazioni (#712).
 */

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderComposeHigherPriorityWinsTheCellTest,
	"RefactorTactics.AreaBorder.Compose.HigherPriorityWinsTheCell",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderComposeHigherPriorityWinsTheCellTest::RunTest(const FString&)
{
	using namespace RTAreaBorderTest;

	// `AbilityRange` (15) su sette celle e `Attack` (40) su una di bordo, nello stesso strato: la cella contesa ha
	// UNA istanza, nel colore di `Attack`. Vale in qualunque ordine d'array: decide la priorita', non l'ordine.
	const FRTCellId Center(0, 0, 0);
	const TArray<FRTCellId> Cells = SevenAround(Center);
	const FRTCellId Hot = URTHexLibrary::Neighbor(Center, ERTHexDirection::NE);

	const FRTAreaBorderRequest Range = MakeRequest(ERTOverlayMeaning::AbilityRange, Cells);
	const FRTAreaBorderRequest Attack = MakeRequest(ERTOverlayMeaning::Attack, { Hot });

	for (const bool bAttackFirst : { false, true })
	{
		TArray<FRTAreaBorderRequest> Requests;
		Requests.Add(bAttackFirst ? Attack : Range);
		Requests.Add(bAttackFirst ? Range : Attack);
		const FString Order = bAttackFirst ? TEXT("Attack per prima") : TEXT("Attack per seconda");

		const TArray<FRTAreaBorderInstance> Out = URTAreaBorderComposer::Compose(Requests, false);

		// Cinque celle di AbilityRange (il centro e' interno, la cella calda e' persa) piu' quella di Attack.
		if (!TestEqual(*(Order + TEXT(": sei istanze")), Out.Num(), 6)
			|| !TestEqual(*(Order + TEXT(": la cella calda ne ha una sola")), CountOn(Out, Hot), 1))
		{
			return false;
		}
		const FRTAreaBorderInstance* HotInstance = FindInstance(Out, Hot);
		if (!HotInstance)
		{
			AddError(TEXT("la cella calda deve avere un'istanza Base"));
			return false;
		}
		TestTrue(*(Order + TEXT(": nel colore di Attack")), HasColor(*HotInstance, ERTOverlayMeaning::Attack));
		TestMask(*this, Order + TEXT(": Attack vince anche i lati: tutti e sei accesi"), HotInstance->GlowMask, AllSides);

		// Le altre celle restano di AbilityRange, col suo perimetro: il lato verso la cella persa non e' esposto
		// (e' nell'area), e quel confine lo disegna Attack.
		for (const FRTAreaBorderInstance& Instance : Out)
		{
			if (Instance.Cell == Hot)
			{
				continue;
			}
			const FString Who = Order + TEXT(", ") + Instance.Cell.ToString();
			TestTrue(*(Who + TEXT(": nel colore di AbilityRange")), HasColor(Instance, ERTOverlayMeaning::AbilityRange));
			TestMask(*this, Who + TEXT(": il perimetro dell'area"), Instance.GlowMask, PerimeterOf(Cells, Instance.Cell));
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderComposeEqualPriorityFirstRequestWinsTheCellTest,
	"RefactorTactics.AreaBorder.Compose.EqualPriorityFirstRequestWinsTheCell",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderComposeEqualPriorityFirstRequestWinsTheCellTest::RunTest(const FString&)
{
	using namespace RTAreaBorderTest;

	// `Movement` e `MovementOverBudget` stanno entrambe a 10: la cella contesa e' di quella che viene PRIMA
	// nell'array, e un'implementazione in cui "la successiva sostituisce a parita'" qui cade.
	const FRTCellId Cell(0, 0, 0);
	for (const bool bMovementFirst : { false, true })
	{
		const ERTOverlayMeaning First = bMovementFirst ? ERTOverlayMeaning::Movement : ERTOverlayMeaning::MovementOverBudget;
		const ERTOverlayMeaning Second = bMovementFirst ? ERTOverlayMeaning::MovementOverBudget : ERTOverlayMeaning::Movement;
		const FString Order = bMovementFirst ? TEXT("Movement per prima") : TEXT("MovementOverBudget per prima");

		// Sulla stessa cella: una sola istanza, nel colore della prima.
		const TArray<FRTAreaBorderInstance> Same = URTAreaBorderComposer::Compose({
			MakeRequest(First, { Cell }), MakeRequest(Second, { Cell }) }, false);
		if (!TestEqual(*(Order + TEXT(": una cella contesa, una istanza")), Same.Num(), 1))
		{
			return false;
		}
		TestTrue(*(Order + TEXT(": nel colore della prima")), HasColor(Same[0], First));

		// Su un'area di sette celle, con la cella calda contesa: la vince la prima, in qualunque posizione stia.
		const FRTCellId Hot = URTHexLibrary::Neighbor(Cell, ERTHexDirection::SW);
		const TArray<FRTAreaBorderInstance> Wide = URTAreaBorderComposer::Compose({
			MakeRequest(First, SevenAround(Cell)), MakeRequest(Second, { Hot }) }, false);
		const FRTAreaBorderInstance* HotInstance = FindInstance(Wide, Hot);
		if (!TestEqual(*(Order + TEXT(": la cella calda ne ha una sola")), CountOn(Wide, Hot), 1) || !HotInstance)
		{
			return false;
		}
		TestTrue(*(Order + TEXT(": la cella calda e' della prima")), HasColor(*HotInstance, First));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderComposeSharedSideIsDrawnOnceTest,
	"RefactorTactics.AreaBorder.Compose.SharedSideIsDrawnOnce",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderComposeSharedSideIsDrawnOnceTest::RunTest(const FString&)
{
	using namespace RTAreaBorderTest;

	// A parita' di priorita' il lato che due celle si dividono lo disegna quella la cui richiesta viene PRIMA
	// nell'array, e l'altra lo spegne. Si prova per le sei direzioni, in entrambi gli ordini.
	const FRTCellId A(0, 0, 0);

	for (const ERTHexDirection Dir : AllDirections)
	{
		const FRTCellId B = URTHexLibrary::Neighbor(A, Dir);
		const FString Where = WhereIs(Dir);

		// Movement per prima, sulla cella A: tiene il suo lato; la seconda, su B, lo spegne.
		const TArray<FRTAreaBorderInstance> MovementFirst = URTAreaBorderComposer::Compose({
			MakeRequest(ERTOverlayMeaning::Movement, { A }),
			MakeRequest(ERTOverlayMeaning::MovementOverBudget, { B }) }, false);
		const FRTAreaBorderInstance* FirstA = FindInstance(MovementFirst, A);
		const FRTAreaBorderInstance* FirstB = FindInstance(MovementFirst, B);
		if (!TestEqual(*(Where + TEXT(": due istanze")), MovementFirst.Num(), 2) || !FirstA || !FirstB)
		{
			return false;
		}
		TestMask(*this, Where + TEXT(": la prima tiene tutti e sei i lati"), FirstA->GlowMask, AllSides);
		TestMask(*this, Where + TEXT(": la seconda spegne il lato comune, tiene gli altri cinque"), FirstB->GlowMask,
			AllSidesBut(URTHexLibrary::OppositeDirection(Dir)));
		TestTrue(*(Where + TEXT(": ciascuna nel suo colore")),
			HasColor(*FirstA, ERTOverlayMeaning::Movement) && HasColor(*FirstB, ERTOverlayMeaning::MovementOverBudget));

		// Ordine invertito: cambia chi tiene il lato, non quante volte e' disegnato.
		const TArray<FRTAreaBorderInstance> OverBudgetFirst = URTAreaBorderComposer::Compose({
			MakeRequest(ERTOverlayMeaning::MovementOverBudget, { B }),
			MakeRequest(ERTOverlayMeaning::Movement, { A }) }, false);
		const FRTAreaBorderInstance* SecondA = FindInstance(OverBudgetFirst, A);
		const FRTAreaBorderInstance* SecondB = FindInstance(OverBudgetFirst, B);
		if (!SecondA || !SecondB)
		{
			AddError(TEXT("ordine invertito: entrambe le celle devono avere un'istanza"));
			return false;
		}
		TestMask(*this, Where + TEXT(", ordine invertito: ora e' A a spegnere il lato comune"), SecondA->GlowMask, AllSidesBut(Dir));
		TestMask(*this, Where + TEXT(", ordine invertito: e B a tenerlo"), SecondB->GlowMask, AllSides);
	}

	// Il caso della consegna in chiaro: (0,0,0) e (1,0,0) lungo `E`.
	const TArray<FRTAreaBorderInstance> Pair = URTAreaBorderComposer::Compose({
		MakeRequest(ERTOverlayMeaning::Movement, { A }),
		MakeRequest(ERTOverlayMeaning::MovementOverBudget, { FRTCellId(1, 0, 0) }) }, false);
	const FRTAreaBorderInstance* PA = FindInstance(Pair, A);
	const FRTAreaBorderInstance* PB = FindInstance(Pair, FRTCellId(1, 0, 0));
	if (!PA || !PB)
	{
		AddError(TEXT("(0,0,0) e (1,0,0) devono comparire entrambe"));
		return false;
	}
	TestNotEqual(TEXT("il bit di E e' acceso sulla prima"),
		static_cast<int32>(PA->GlowMask & BitOf(ERTHexDirection::E)), 0);
	TestEqual(TEXT("il bit di W e' spento sulla seconda"),
		static_cast<int32>(PB->GlowMask & BitOf(ERTHexDirection::W)), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderComposeTheInnerBandOwnsTheSharedSideTest,
	"RefactorTactics.AreaBorder.Compose.TheInnerBandOwnsTheSharedSide",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderComposeTheInnerBandOwnsTheSharedSideTest::RunTest(const FString&)
{
	using namespace RTAreaBorderTest;

	// Cinque celle in fila, una per fascia pagata da `Silent` a `ChainedAlt`, ciascuna nel suo slot e nel suo significato
	// come li dice la tabella delle fasce. Le richieste vanno al compositore nell'ordine degli slot, come fa il presentatore:
	// il lato fra due fasce lo tiene la piu' interna, compreso quello fra i due tratti in piu'. Per le sei direzioni della fila,
	// con la corsa permessa e con la corsa negata, che cambia i significati e non l'ordine.
	const ERTMoveBand Bands[] = { ERTMoveBand::Silent, ERTMoveBand::Move, ERTMoveBand::Run, ERTMoveBand::Chained,
		ERTMoveBand::ChainedAlt };

	for (const ERTHexDirection Dir : AllDirections)
	{
		TArray<FRTCellId> Row = { FRTCellId(0, 0, 0) };
		while (Row.Num() < static_cast<int32>(UE_ARRAY_COUNT(Bands)))
		{
			Row.Add(URTHexLibrary::Neighbor(Row.Last(), Dir));
		}

		for (const bool bChainedIsRun : { true, false })
		{
			const FString Where = WhereIs(Dir) + (bChainedIsRun ? TEXT(", corsa permessa") : TEXT(", corsa negata"));
			TArray<FRTAreaBorderRequest> Requests;
			for (int32 Index = 0; Index < Row.Num(); ++Index)
			{
				FRTOverlayArea Area;
				Area.Cells = { Row[Index] };
				Area.Meaning = RTAreaBorderSlots::MeaningForBand(Bands[Index], bChainedIsRun);
				Requests.Add(RTAreaBorderSlots::RequestFor(RTAreaBorderSlots::SlotForBand(Bands[Index]), Area));

				// Le premesse: gli slot vengono nell'ordine delle fasce, e le fasce sono a pari priorita'. Senza la seconda il
				// lato lo deciderebbe la priorita' e non l'ordine, e il test proverebbe un'altra regola.
				if (Index > 0
					&& (!TestTrue(*FString::Printf(TEXT("%s: premessa, lo slot della fascia %d viene dopo"), *Where, Index),
							RTAreaBorderSlots::SlotForBand(Bands[Index]) > RTAreaBorderSlots::SlotForBand(Bands[Index - 1]))
						|| !TestEqual(*FString::Printf(TEXT("%s: premessa, la fascia %d ha la priorita' della prima"), *Where, Index),
							URTOverlayPalette::PriorityFor(Area.Meaning), URTOverlayPalette::PriorityFor(Requests[0].Area.Meaning))))
				{
					return false;
				}
			}

			const TArray<FRTAreaBorderInstance> Out = URTAreaBorderComposer::Compose(Requests, false);
			if (!TestEqual(*(Where + TEXT(": una istanza per fascia")), Out.Num(), Row.Num()))
			{
				return false;
			}
			for (int32 Index = 0; Index < Row.Num(); ++Index)
			{
				const FRTAreaBorderInstance* Instance = FindInstance(Out, Row[Index]);
				if (!Instance)
				{
					AddError(*FString::Printf(TEXT("%s: la cella della fascia %d deve avere un'istanza"), *Where, Index));
					return false;
				}
				// La piu' interna tiene tutti i lati; ogni altra cede alla precedente il lato che guarda indietro lungo la fila,
				// e tiene quello verso la fascia successiva.
				TestMask(*this, FString::Printf(TEXT("%s, fascia %d"), *Where, Index), Instance->GlowMask,
					Index == 0 ? AllSides : AllSidesBut(URTHexLibrary::OppositeDirection(Dir)));
			}
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderComposeSharedSideGoesToHigherPriorityTest,
	"RefactorTactics.AreaBorder.Compose.SharedSideGoesToHigherPriority",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderComposeSharedSideGoesToHigherPriorityTest::RunTest(const FString&)
{
	using namespace RTAreaBorderTest;

	// A priorita' diverse il lato comune e' di chi ha la priorita' piu' alta, in qualunque ordine d'array: la
	// regola dell'ordine vale solo a parita'.
	const FRTCellId Low(0, 0, 0);

	for (const ERTHexDirection Dir : AllDirections)
	{
		const FRTCellId High = URTHexLibrary::Neighbor(Low, Dir);

		for (const bool bHighFirst : { false, true })
		{
			const FRTAreaBorderRequest LowRequest = MakeRequest(ERTOverlayMeaning::Movement, { Low });
			const FRTAreaBorderRequest HighRequest = MakeRequest(ERTOverlayMeaning::Attack, { High });
			TArray<FRTAreaBorderRequest> Requests;
			Requests.Add(bHighFirst ? HighRequest : LowRequest);
			Requests.Add(bHighFirst ? LowRequest : HighRequest);
			const FString Where = WhereIs(Dir) + (bHighFirst ? TEXT(", Attack per prima") : TEXT(", Attack per seconda"));

			const TArray<FRTAreaBorderInstance> Out = URTAreaBorderComposer::Compose(Requests, false);
			const FRTAreaBorderInstance* LowInstance = FindInstance(Out, Low);
			const FRTAreaBorderInstance* HighInstance = FindInstance(Out, High);
			if (!LowInstance || !HighInstance)
			{
				AddError(*(Where + TEXT(": entrambe le celle devono avere un'istanza")));
				return false;
			}
			TestMask(*this, Where + TEXT(": la priorita' piu' alta tiene tutti i lati"), HighInstance->GlowMask, AllSides);
			TestMask(*this, Where + TEXT(": la piu' bassa spegne il lato comune"), LowInstance->GlowMask, AllSidesBut(Dir));
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderComposeSideStaysLitNextToAnEveryCellWinnerTest,
	"RefactorTactics.AreaBorder.Compose.SideStaysLitNextToAnEveryCellWinner",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderComposeSideStaysLitNextToAnEveryCellWinnerTest::RunTest(const FString&)
{
	using namespace RTAreaBorderTest;

	// Una richiesta `EveryCell` non ha lati luminosi: se vince la cella di fronte a un perimetro di priorita' piu'
	// bassa, quel confine non lo disegna nessuno a meno che il perimetro lo tenga. Resta acceso. Il controllo e' lo
	// stesso con `PerimeterAndCells`, che il confine lo disegna: li' il lato si spegne.
	const FRTCellId A(0, 0, 0);

	for (const ERTHexDirection Dir : AllDirections)
	{
		const FRTCellId B = URTHexLibrary::Neighbor(A, Dir);
		const FRTAreaBorderRequest Low = MakeRequest(ERTOverlayMeaning::Movement, { A });

		const TArray<FRTAreaBorderInstance> Cursor = URTAreaBorderComposer::Compose({
			Low, MakeRequest(ERTOverlayMeaning::Hover, { B }, ERTAreaBorderMode::EveryCell) }, false);
		const FRTAreaBorderInstance* LowInstance = FindInstance(Cursor, A);
		if (!LowInstance)
		{
			AddError(TEXT("la cella del perimetro deve avere un'istanza"));
			return false;
		}
		TestMask(*this, WhereIs(Dir) + TEXT(": accanto a EveryCell tiene tutti i lati"), LowInstance->GlowMask, AllSides);

		const TArray<FRTAreaBorderInstance> Control = URTAreaBorderComposer::Compose({
			Low, MakeRequest(ERTOverlayMeaning::Hover, { B }, ERTAreaBorderMode::PerimeterAndCells) }, false);
		const FRTAreaBorderInstance* ControlInstance = FindInstance(Control, A);
		if (!ControlInstance)
		{
			AddError(TEXT("controllo: la cella del perimetro deve avere un'istanza"));
			return false;
		}
		TestMask(*this, WhereIs(Dir) + TEXT(": controllo, accanto a PerimeterAndCells spegne il lato comune"),
			ControlInstance->GlowMask, AllSidesBut(Dir));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderComposeSideStaysLitNextToATraceTest,
	"RefactorTactics.AreaBorder.Compose.SideStaysLitNextToATrace",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderComposeSideStaysLitNextToATraceTest::RunTest(const FString&)
{
	using namespace RTAreaBorderTest;

	// Un tracciato non vince celle, quindi non spegne il lato di un'area vicina neppure con priorita' piu' alta:
	// l'area tiene tutti i lati e il tracciato disegna i suoi, uno e l'altro.
	const FRTCellId A(0, 0, 0);

	for (const ERTHexDirection Dir : AllDirections)
	{
		const FRTCellId B = URTHexLibrary::Neighbor(A, Dir);
		const ERTHexDirection Back = URTHexLibrary::OppositeDirection(Dir);
		const TArray<FRTAreaBorderInstance> Out = URTAreaBorderComposer::Compose({
			MakeRequest(ERTOverlayMeaning::Movement, { A }),
			MakeTrace(ERTOverlayMeaning::Attack, { FRTExposedEdge(B, Back) }) }, false);

		const FRTAreaBorderInstance* OfArea = FindColored(Out, A, ERTOverlayMeaning::Movement);
		const FRTAreaBorderInstance* OfTrace = FindColored(Out, B, ERTOverlayMeaning::Attack);
		if (!TestEqual(*(WhereIs(Dir) + TEXT(": due istanze")), Out.Num(), 2) || !OfArea || !OfTrace)
		{
			return false;
		}
		TestMask(*this, WhereIs(Dir) + TEXT(": l'area tiene tutti i lati"), OfArea->GlowMask, AllSides);
		TestMask(*this, WhereIs(Dir) + TEXT(": il tracciato disegna il suo lato"), OfTrace->GlowMask, BitOf(Back));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderComposeLayersDoNotEraseEachOtherTest,
	"RefactorTactics.AreaBorder.Compose.LayersDoNotEraseEachOther",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderComposeLayersDoNotEraseEachOtherTest::RunTest(const FString&)
{
	using namespace RTAreaBorderTest;

	// La stessa cella in tre strati: ognuno ha la sua istanza, col suo colore e le sue maschere. Il cursore sta
	// sopra la cella colpita e non la fa sparire, anche se `Hover` ha la priorita' piu' alta.
	const FRTCellId Cell(0, 0, 0);

	const TArray<FRTAreaBorderInstance> Out = URTAreaBorderComposer::Compose({
		MakeRequest(ERTOverlayMeaning::Movement, { Cell }, ERTAreaBorderMode::Perimeter, ERTAreaBorderLayer::Base),
		MakeRequest(ERTOverlayMeaning::Attack, { Cell }, ERTAreaBorderMode::PerimeterAndCells, ERTAreaBorderLayer::Cells),
		MakeRequest(ERTOverlayMeaning::Hover, { Cell }, ERTAreaBorderMode::EveryCell, ERTAreaBorderLayer::Cursor) },
		false);

	if (!TestEqual(TEXT("tre istanze, una per strato"), Out.Num(), 3))
	{
		return false;
	}
	const FRTAreaBorderInstance* Base = FindInstance(Out, Cell, ERTAreaBorderLayer::Base);
	const FRTAreaBorderInstance* Cells = FindInstance(Out, Cell, ERTAreaBorderLayer::Cells);
	const FRTAreaBorderInstance* Cursor = FindInstance(Out, Cell, ERTAreaBorderLayer::Cursor);
	if (!Base || !Cells || !Cursor)
	{
		AddError(TEXT("ogni strato deve avere la sua istanza sulla cella"));
		return false;
	}

	TestTrue(TEXT("Base: nel colore di Movement"), HasColor(*Base, ERTOverlayMeaning::Movement));
	TestMask(*this, TEXT("Base: i sei lati luminosi"), Base->GlowMask, AllSides);
	TestMask(*this, TEXT("Base: nessun lato sottile"), Base->ThinMask, 0);

	TestTrue(TEXT("Cells: nel colore di Attack"), HasColor(*Cells, ERTOverlayMeaning::Attack));
	TestMask(*this, TEXT("Cells: i sei lati luminosi"), Cells->GlowMask, AllSides);
	TestMask(*this, TEXT("Cells: i sei lati sottili"), Cells->ThinMask, AllSides);

	TestTrue(TEXT("Cursor: nel colore di Hover"), HasColor(*Cursor, ERTOverlayMeaning::Hover));
	TestMask(*this, TEXT("Cursor: nessun lato luminoso"), Cursor->GlowMask, 0);
	TestMask(*this, TEXT("Cursor: i sei lati sottili"), Cursor->ThinMask, AllSides);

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
	using namespace RTAreaBorderTest;

	// Una cella di `Attack` in un altro strato accanto a una di `Movement` non le spegne il lato: la regola del
	// lato condiviso confronta solo richieste dello stesso strato, perche' solo quelle si contendono la cella.
	const FRTCellId A(0, 0, 0);

	for (const ERTHexDirection Dir : AllDirections)
	{
		const FRTCellId B = URTHexLibrary::Neighbor(A, Dir);
		const TArray<FRTAreaBorderInstance> Out = URTAreaBorderComposer::Compose({
			MakeRequest(ERTOverlayMeaning::Movement, { A }, ERTAreaBorderMode::Perimeter, ERTAreaBorderLayer::Base),
			MakeRequest(ERTOverlayMeaning::Attack, { B }, ERTAreaBorderMode::Perimeter, ERTAreaBorderLayer::Cells) },
			false);

		const FRTAreaBorderInstance* InBase = FindInstance(Out, A, ERTAreaBorderLayer::Base);
		const FRTAreaBorderInstance* InCells = FindInstance(Out, B, ERTAreaBorderLayer::Cells);
		if (!InBase || !InCells)
		{
			AddError(*(WhereIs(Dir) + TEXT(": entrambe le istanze devono comparire")));
			return false;
		}
		TestMask(*this, WhereIs(Dir) + TEXT(": Base tiene tutti i lati"), InBase->GlowMask, AllSides);
		TestMask(*this, WhereIs(Dir) + TEXT(": Cells tiene tutti i lati"), InCells->GlowMask, AllSides);
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
