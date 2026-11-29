#include "Misc/AutomationTest.h"
#include "Map/RTCellId.h"
#include "Map/RTHexLibrary.h"
#include "Map/Overlay/RTAreaBorderComposer.h"
#include "Map/Overlay/RTAreaBorderTypes.h"
#include "Perception/Veil/RTVisibilityBorder.h"
#include "Tests/Map/Overlay/RTAreaBorderTestSupport.h"

#if WITH_DEV_AUTOMATION_TESTS

/**
 * Dalle richieste alle istanze per cella (#4192, secondo mattone del disegno delle aree a bordo): i modi e le
 * maschere, i TRACCIATI di linee (`Edges`), i valori dell'istanza e l'ordine d'uscita. La contesa della cella, gli
 * strati e il lato condiviso stanno in `RTAreaBorderContestTests.cpp`; gli helper in `RTAreaBorderTestSupport.h`.
 *
 * Funzione pura e headless: nessun Actor, nessuna mappa. Che una maschera sia il perimetro giusto e' di
 * `RefactorTactics.AreaBorder.Edges.*`: qui il perimetro atteso si ricalcola a mano, cella per cella.
 */

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderComposePerimeterAreaHasNoInnerInstancesTest,
	"RefactorTactics.AreaBorder.Compose.PerimeterAreaHasNoInnerInstances",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderComposePerimeterAreaHasNoInnerInstancesTest::RunTest(const FString&)
{
	using namespace RTAreaBorderTest;

	// Sette celle, `Perimeter`, senza tasto: il centro non espone niente e non ha nulla da disegnare, quindi
	// l'istanza non esce. Restano le sei del contorno, nel colore di `Movement`, dietro le unita'.
	const FRTCellId Center(0, 0, 0);
	const TArray<FRTCellId> Cells = SevenAround(Center);

	const TArray<FRTAreaBorderInstance> Out = URTAreaBorderComposer::Compose(
		{ MakeRequest(ERTOverlayMeaning::Movement, Cells) }, false);

	if (!TestEqual(TEXT("sei istanze: il contorno, senza il centro"), Out.Num(), 6))
	{
		return false;
	}
	TestTrue(TEXT("il centro non ha istanza"), FindInstance(Out, Center) == nullptr);

	for (const FRTAreaBorderInstance& Instance : Out)
	{
		const FString Who = Instance.Cell.ToString();
		TestTrue(*FString::Printf(TEXT("%s: nel colore di Movement"), *Who), HasColor(Instance, ERTOverlayMeaning::Movement));
		TestFalse(*FString::Printf(TEXT("%s: Movement sta dietro le unita'"), *Who), Instance.bFront);
		TestFalse(*FString::Printf(TEXT("%s: non e' tratteggiata"), *Who), Instance.bDashed);
		TestTrue(*FString::Printf(TEXT("%s: nello strato Base"), *Who), Instance.Layer == ERTAreaBorderLayer::Base);
		TestMask(*this, FString::Printf(TEXT("%s: i lati luminosi sono il perimetro"), *Who),
			Instance.GlowMask, PerimeterOf(Cells, Instance.Cell));
		TestNotEqual(*FString::Printf(TEXT("%s: ha almeno un lato acceso"), *Who), static_cast<int32>(Instance.GlowMask), 0);
		TestMask(*this, FString::Printf(TEXT("%s: senza tasto nessun lato sottile"), *Who), Instance.ThinMask, 0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderComposeKeyAddsThinSidesEverywhereTest,
	"RefactorTactics.AreaBorder.Compose.KeyAddsThinSidesEverywhere",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderComposeKeyAddsThinSidesEverywhereTest::RunTest(const FString&)
{
	using namespace RTAreaBorderTest;

	// La stessa richiesta col tasto "mostra ogni cella": ora anche il centro ha qualcosa da disegnare (i sei lati
	// sottili), e i lati luminosi del contorno restano quelli di prima.
	const FRTCellId Center(0, 0, 0);
	const TArray<FRTCellId> Cells = SevenAround(Center);

	const TArray<FRTAreaBorderInstance> Out = URTAreaBorderComposer::Compose(
		{ MakeRequest(ERTOverlayMeaning::Movement, Cells) }, true);

	if (!TestEqual(TEXT("sette istanze, il centro compreso"), Out.Num(), 7))
	{
		return false;
	}
	for (const FRTAreaBorderInstance& Instance : Out)
	{
		const FString Who = Instance.Cell.ToString();
		TestMask(*this, FString::Printf(TEXT("%s: sei lati sottili"), *Who), Instance.ThinMask, AllSides);
		TestMask(*this, FString::Printf(TEXT("%s: i lati luminosi non cambiano col tasto"), *Who),
			Instance.GlowMask, PerimeterOf(Cells, Instance.Cell));
	}
	const FRTAreaBorderInstance* Inner = FindInstance(Out, Center);
	if (!Inner)
	{
		AddError(TEXT("il centro deve avere un'istanza col tasto"));
		return false;
	}
	TestMask(*this, TEXT("il centro non ha lati luminosi"), Inner->GlowMask, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderComposeModesChooseTheMasksTest,
	"RefactorTactics.AreaBorder.Compose.ModesChooseTheMasks",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderComposeModesChooseTheMasksTest::RunTest(const FString&)
{
	using namespace RTAreaBorderTest;

	// I tre modi, con e senza tasto, in tabella: `bGlow` dice se i lati luminosi sono il perimetro o niente.
	struct FRow
	{
		ERTAreaBorderMode Mode;
		bool bKey;
		bool bGlow;
		uint8 Thin;
		int32 NumInstances;
	};
	const FRow Rows[] = {
		{ ERTAreaBorderMode::Perimeter,         false, true,  0,        6 },
		{ ERTAreaBorderMode::Perimeter,         true,  true,  AllSides, 7 },
		{ ERTAreaBorderMode::EveryCell,         false, false, AllSides, 7 },
		{ ERTAreaBorderMode::EveryCell,         true,  false, AllSides, 7 },
		{ ERTAreaBorderMode::PerimeterAndCells, false, true,  AllSides, 7 },
		{ ERTAreaBorderMode::PerimeterAndCells, true,  true,  AllSides, 7 },
	};

	const TArray<FRTCellId> Cells = SevenAround(FRTCellId(0, 0, 0));

	for (const FRow& Row : Rows)
	{
		const int32 RowIndex = static_cast<int32>(&Row - Rows);
		const TArray<FRTAreaBorderInstance> Out = URTAreaBorderComposer::Compose(
			{ MakeRequest(ERTOverlayMeaning::Attack, Cells, Row.Mode) }, Row.bKey);

		if (!TestEqual(*FString::Printf(TEXT("riga %d: quante istanze"), RowIndex), Out.Num(), Row.NumInstances))
		{
			continue;
		}
		for (const FRTAreaBorderInstance& Instance : Out)
		{
			const FString Who = FString::Printf(TEXT("riga %d, %s"), RowIndex, *Instance.Cell.ToString());
			TestMask(*this, Who + TEXT(": lati luminosi"), Instance.GlowMask,
				Row.bGlow ? PerimeterOf(Cells, Instance.Cell) : static_cast<uint8>(0));
			TestMask(*this, Who + TEXT(": lati sottili"), Instance.ThinMask, Row.Thin);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderComposeTraceGivesItsLitSidesTest,
	"RefactorTactics.AreaBorder.Compose.TraceGivesItsLitSides",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderComposeTraceGivesItsLitSidesTest::RunTest(const FString&)
{
	using namespace RTAreaBorderTest;

	// Un tracciato (`Edges` non vuoto, l'arco di vista) disegna ESATTAMENTE i lati dati: una istanza per cella che ne
	// ha almeno uno, qualunque cosa dica `Area.Cells` (qui vuoto, poi con una cella estranea), e nessun lato
	// sottile nemmeno col tasto ne' con un modo che altrove li vorrebbe. NE e SW sono diagonali: li' il bit non e'
	// il valore dell'enum.
	const FRTCellId A(0, 0, 0);
	const FRTCellId B(1, 0, 0);
	const FRTCellId Far(9, 9, 0);

	FRTAreaBorderRequest Trace = MakeTrace(ERTOverlayMeaning::Vision, {
		FRTExposedEdge(A, ERTHexDirection::NE),
		FRTExposedEdge(A, ERTHexDirection::SW),
		FRTExposedEdge(A, ERTHexDirection::NE),
		FRTExposedEdge(Far, ERTHexDirection::E),
	});
	Trace.bDashed = true;

	for (const bool bKey : { false, true })
	{
		const FString Key = bKey ? TEXT("col tasto") : TEXT("senza tasto");
		for (const ERTAreaBorderMode Mode : { ERTAreaBorderMode::Perimeter, ERTAreaBorderMode::EveryCell })
		{
			Trace.Mode = Mode;
			Trace.Area.Cells = Mode == ERTAreaBorderMode::Perimeter ? TArray<FRTCellId>() : TArray<FRTCellId>({ B });
			const FString Case = FString::Printf(TEXT("%s, modo %d"), *Key, static_cast<int32>(Mode));

			const TArray<FRTAreaBorderInstance> Out = URTAreaBorderComposer::Compose({ Trace }, bKey);
			if (!TestEqual(*FString::Printf(TEXT("%s: due celle con lati, A e Far"), *Case), Out.Num(), 2))
			{
				return false;
			}
			const FRTAreaBorderInstance* IA = FindInstance(Out, A);
			const FRTAreaBorderInstance* IFar = FindInstance(Out, Far);
			if (!IA || !IFar)
			{
				AddError(*FString::Printf(TEXT("%s: A e Far devono avere un'istanza"), *Case));
				return false;
			}
			TestMask(*this, Case + TEXT(": A, NE e SW"), IA->GlowMask,
				static_cast<uint8>(BitOf(ERTHexDirection::NE) | BitOf(ERTHexDirection::SW)));
			TestMask(*this, Case + TEXT(": Far, E"), IFar->GlowMask, BitOf(ERTHexDirection::E));
			TestMask(*this, Case + TEXT(": A, nessun lato sottile"), IA->ThinMask, 0);
			TestMask(*this, Case + TEXT(": Far, nessun lato sottile"), IFar->ThinMask, 0);
			TestTrue(*(Case + TEXT(": B, listata in Area.Cells, non ha lati e non esce")), FindInstance(Out, B) == nullptr);
			TestTrue(*(Case + TEXT(": nel colore del significato, tratteggiato, dietro le unita'")),
				HasColor(*IA, ERTOverlayMeaning::Vision) && IA->bDashed && !IA->bFront);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderComposeTraceDoesNotContestTheCellsTest,
	"RefactorTactics.AreaBorder.Compose.TraceDoesNotContestTheCells",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderComposeTraceDoesNotContestTheCellsTest::RunTest(const FString&)
{
	using namespace RTAreaBorderTest;

	// Un tracciato non vince e non perde celle: sulle stesse celle e nello stesso strato di un'area escono le
	// istanze dell'area (perimetro intatto) E quelle del tracciato (lati dati), qualunque sia la priorita' del
	// tracciato rispetto all'area e l'ordine d'array. `AbilityRange` sta a 15: `Attack` (40) sta sopra, `Movement`
	// (10) sotto.
	const FRTCellId Center(0, 0, 0);
	const TArray<FRTCellId> Cells = SevenAround(Center);
	const FRTCellId RingA = URTHexLibrary::Neighbor(Center, ERTHexDirection::E);
	const FRTCellId RingB = URTHexLibrary::Neighbor(Center, ERTHexDirection::NW);
	const TArray<FRTExposedEdge> Given = {
		FRTExposedEdge(RingA, ERTHexDirection::NE),
		FRTExposedEdge(RingB, ERTHexDirection::SW),
		FRTExposedEdge(Center, ERTHexDirection::SE),
	};

	for (const ERTOverlayMeaning TraceMeaning : { ERTOverlayMeaning::Attack, ERTOverlayMeaning::Movement })
	{
		for (const bool bTraceFirst : { false, true })
		{
			const FRTAreaBorderRequest Area = MakeRequest(ERTOverlayMeaning::AbilityRange, Cells);
			// `Area.Cells` del tracciato elenca le stesse celle dell'area, e non conta: se contasse, le contenderebbe.
			FRTAreaBorderRequest Trace = MakeTrace(TraceMeaning, Given);
			Trace.Area.Cells = Cells;
			TArray<FRTAreaBorderRequest> Requests;
			Requests.Add(bTraceFirst ? Trace : Area);
			Requests.Add(bTraceFirst ? Area : Trace);
			const FString Case = FString::Printf(TEXT("tracciato %d, %s"), static_cast<int32>(TraceMeaning),
				bTraceFirst ? TEXT("per primo") : TEXT("per secondo"));

			const TArray<FRTAreaBorderInstance> Out = URTAreaBorderComposer::Compose(Requests, false);

			// Sei celle del contorno per l'area (il centro e' interno) piu' le tre del tracciato.
			if (!TestEqual(*(Case + TEXT(": nove istanze")), Out.Num(), 9))
			{
				return false;
			}
			for (const FRTCellId& Cell : Cells)
			{
				const FRTAreaBorderInstance* OfArea = FindColored(Out, Cell, ERTOverlayMeaning::AbilityRange);
				if (Cell == Center)
				{
					TestTrue(*(Case + TEXT(": il centro non ha istanza d'area")), OfArea == nullptr);
				}
				else if (!OfArea)
				{
					AddError(*FString::Printf(TEXT("%s: %s deve avere l'istanza dell'area"), *Case, *Cell.ToString()));
				}
				else
				{
					TestMask(*this, FString::Printf(TEXT("%s: %s, il perimetro dell'area e' intatto"), *Case, *Cell.ToString()),
						OfArea->GlowMask, PerimeterOf(Cells, Cell));
				}
			}
			const FRTAreaBorderInstance* TA = FindColored(Out, RingA, TraceMeaning);
			const FRTAreaBorderInstance* TB = FindColored(Out, RingB, TraceMeaning);
			const FRTAreaBorderInstance* TC = FindColored(Out, Center, TraceMeaning);
			if (!TA || !TB || !TC)
			{
				AddError(*(Case + TEXT(": le tre celle del tracciato devono avere la sua istanza")));
				return false;
			}
			TestMask(*this, Case + TEXT(": il tracciato su RingA"), TA->GlowMask, BitOf(ERTHexDirection::NE));
			TestMask(*this, Case + TEXT(": il tracciato su RingB"), TB->GlowMask, BitOf(ERTHexDirection::SW));
			TestMask(*this, Case + TEXT(": il tracciato sul centro, dove l'area non disegna"), TC->GlowMask, BitOf(ERTHexDirection::SE));
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderComposeTraceFollowsTheAreaInTheOutputTest,
	"RefactorTactics.AreaBorder.Compose.TraceFollowsTheAreaInTheOutput",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderComposeTraceFollowsTheAreaInTheOutputTest::RunTest(const FString&)
{
	using namespace RTAreaBorderTest;

	// Sulla stessa cella e nello stesso strato: prima l'istanza dell'area, poi quelle dei tracciati nell'ordine
	// dell'array, anche se un tracciato sta prima dell'area nell'ingresso.
	const FRTCellId A(0, 0, 0);
	const TArray<FRTAreaBorderInstance> Out = URTAreaBorderComposer::Compose({
		MakeTrace(ERTOverlayMeaning::Hover, { FRTExposedEdge(A, ERTHexDirection::E) }),
		MakeRequest(ERTOverlayMeaning::Movement, { A }),
		MakeTrace(ERTOverlayMeaning::Attack, { FRTExposedEdge(A, ERTHexDirection::W) }) }, false);

	if (!TestEqual(TEXT("tre istanze sulla stessa cella"), Out.Num(), 3))
	{
		return false;
	}
	TestTrue(TEXT("prima l'area"), HasColor(Out[0], ERTOverlayMeaning::Movement));
	TestTrue(TEXT("poi il primo tracciato dell'array"), HasColor(Out[1], ERTOverlayMeaning::Hover));
	TestTrue(TEXT("poi il secondo"), HasColor(Out[2], ERTOverlayMeaning::Attack));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderComposeFrontFollowsThePaletteTest,
	"RefactorTactics.AreaBorder.Compose.FrontFollowsThePalette",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderComposeFrontFollowsThePaletteTest::RunTest(const FString&)
{
	using namespace RTAreaBorderTest;

	// `bFront` segue `DrawsThroughUnits`: `Movement` sta dietro le unita', `Attack` le attraversa. Un override
	// vince sulla palette in entrambe le direzioni. Le quattro aree stanno lontane: nessuna contesa.
	const FRTCellId MovementCell(0, 0, 0);
	const FRTCellId AttackCell(3, 0, 0);
	const FRTCellId MovementForced(6, 0, 0);
	const FRTCellId AttackForced(9, 0, 0);

	FRTAreaBorderRequest ForcedFront = MakeRequest(ERTOverlayMeaning::Movement, { MovementForced });
	ForcedFront.FrontOverride = true;
	FRTAreaBorderRequest ForcedBack = MakeRequest(ERTOverlayMeaning::Attack, { AttackForced });
	ForcedBack.FrontOverride = false;

	const TArray<FRTAreaBorderInstance> Out = URTAreaBorderComposer::Compose({
		MakeRequest(ERTOverlayMeaning::Movement, { MovementCell }),
		MakeRequest(ERTOverlayMeaning::Attack, { AttackCell }),
		ForcedFront, ForcedBack }, false);

	const FRTAreaBorderInstance* M = FindInstance(Out, MovementCell);
	const FRTAreaBorderInstance* A = FindInstance(Out, AttackCell);
	const FRTAreaBorderInstance* MF = FindInstance(Out, MovementForced);
	const FRTAreaBorderInstance* AF = FindInstance(Out, AttackForced);
	if (!TestEqual(TEXT("quattro istanze"), Out.Num(), 4) || !M || !A || !MF || !AF)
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
	using namespace RTAreaBorderTest;

	// Tratteggio e colore dato arrivano all'istanza. Il colore dato e' sRGB come quello della palette, e l'istanza
	// lo porta in lineare: un grigio medio (128) non diventa 0.5.
	const FRTCellId Plain(0, 0, 0);
	const FRTCellId Custom(3, 0, 0);
	const FColor Grey(128, 128, 128);

	FRTAreaBorderRequest Dashed = MakeRequest(ERTOverlayMeaning::Movement, { Custom });
	Dashed.bDashed = true;
	Dashed.ColorOverride = Grey;

	const TArray<FRTAreaBorderInstance> Out = URTAreaBorderComposer::Compose({
		MakeRequest(ERTOverlayMeaning::Movement, { Plain }), Dashed }, false);

	const FRTAreaBorderInstance* PlainInstance = FindInstance(Out, Plain);
	const FRTAreaBorderInstance* CustomInstance = FindInstance(Out, Custom);
	if (!PlainInstance || !CustomInstance)
	{
		AddError(TEXT("entrambe le celle devono avere un'istanza"));
		return false;
	}

	TestTrue(TEXT("il tratteggio arriva all'istanza"), CustomInstance->bDashed);
	TestTrue(TEXT("il colore dato vince sulla palette"),
		SameColor(CustomInstance->Color, FLinearColor::FromSRGBColor(Grey)));
	TestFalse(TEXT("e non e' la palette"), HasColor(*CustomInstance, ERTOverlayMeaning::Movement));
	TestFalse(TEXT("il colore e' lineare: 128 non diventa 0.5"),
		FMath::IsNearlyEqual(CustomInstance->Color.R, 128.f / 255.f, 0.01f));

	TestFalse(TEXT("senza richiesta non e' tratteggiata"), PlainInstance->bDashed);
	TestTrue(TEXT("senza colore dato vale la palette"), HasColor(*PlainInstance, ERTOverlayMeaning::Movement));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderComposeEmptyRequestsGiveNothingTest,
	"RefactorTactics.AreaBorder.Compose.EmptyRequestsGiveNothing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderComposeEmptyRequestsGiveNothingTest::RunTest(const FString&)
{
	using namespace RTAreaBorderTest;

	// Niente richieste, o richieste senza celle (e senza lati): niente istanze, col tasto e senza.
	for (const bool bKey : { false, true })
	{
		const FString Key = bKey ? TEXT("col tasto") : TEXT("senza tasto");
		TestEqual(*FString::Printf(TEXT("%s: nessuna richiesta"), *Key),
			URTAreaBorderComposer::Compose(TArray<FRTAreaBorderRequest>(), bKey).Num(), 0);
		TestEqual(*FString::Printf(TEXT("%s: un'area senza celle"), *Key),
			URTAreaBorderComposer::Compose({ MakeRequest(ERTOverlayMeaning::Movement, TArray<FRTCellId>()) }, bKey).Num(), 0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderComposeOutputIsOrderedByLayerThenCellTest,
	"RefactorTactics.AreaBorder.Compose.OutputIsOrderedByLayerThenCell",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderComposeOutputIsOrderedByLayerThenCellTest::RunTest(const FString&)
{
	using namespace RTAreaBorderTest;

	// Richieste in disordine (il cursore per primo, un doppione nelle celle): l'uscita e' ordinata per strato e,
	// dentro lo strato, per `StableLess`, senza doppioni. Le celle stanno lontane: nessuna contesa.
	const TArray<FRTAreaBorderInstance> Out = URTAreaBorderComposer::Compose({
		MakeRequest(ERTOverlayMeaning::Hover, { FRTCellId(2, 0, 0), FRTCellId(0, 0, 1) },
			ERTAreaBorderMode::EveryCell, ERTAreaBorderLayer::Cursor),
		MakeRequest(ERTOverlayMeaning::Movement,
			{ FRTCellId(5, 0, 0), FRTCellId(-1, 0, 0), FRTCellId(5, 0, 0), FRTCellId(0, 3, 0) }),
		MakeRequest(ERTOverlayMeaning::Attack, { FRTCellId(1, 1, 0) },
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
