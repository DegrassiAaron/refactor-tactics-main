// #3512, fetta 3 di #4191 -- **quali riquadri accanto alla cella, e dove** (`RTHoverBox::Layout`). Lo sguardo e l'etichetta del click
// dividono un riquadro solo all'ancora dello sguardo se lo sguardo ha righe, la sua ancora e' davanti alla camera e riguarda la cella sotto
// il cursore; altrimenti ognuno ha il suo, e un'ancora dietro la camera non disegna niente li'.
//
// Sono le decisioni che `ARTHUD::DrawHUD` prendeva in linea: qui si provano senza mondo. Il disegno (`RTHoverBox::Draw`) vuole il Canvas
// di un HUD in un viewport, e non si prova senza finestra. Le righe di un riquadro le compone `RTHudTextBox::Compose`, provata in
// `RTHudTextBoxTests.cpp`: qui si guarda quale riquadro le riceve.

#include "Misc/AutomationTest.h"
#include "Combat/RTCombatLibrary.h" // ERTTargetRefusal: la parola del rifiuto nel riquadro (#3512)
#include "Map/RTCellId.h"
#include "UI/HUD/Hover/RTHoverBox.h"
#include "UI/HUD/Hover/RTTargetRefusalBadge.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	/** Le righe in una stringa sola, per confrontarle e per i messaggi dei test. */
	FString HoverBoxLinesText(const TArray<FRTHudBoxLine>& Lines)
	{
		TArray<FString> Texts;
		for (const FRTHudBoxLine& Line : Lines)
		{
			Texts.Add(Line.Text);
		}
		return Texts.Num() > 0 ? FString::Join(Texts, TEXT(" | ")) : FString(TEXT("(nessuna riga)"));
	}

	/** Le righe attese, unite come `HoverBoxLinesText`. */
	FString HoverBoxExpectedText(const TArray<FString>& A, const TArray<FString>& B = TArray<FString>())
	{
		TArray<FString> Texts = A;
		Texts.Append(B);
		return Texts.Num() > 0 ? FString::Join(Texts, TEXT(" | ")) : FString(TEXT("(nessuna riga)"));
	}

	/** Un colore che non e' il bianco: se il riquadro del click lo perdesse, la sua prima riga uscirebbe bianca e il test lo vedrebbe. */
	const FLinearColor HoverBoxBandColor(0.2f, 0.6f, 1.f, 1.f);

	/** Il segno del rifiuto (#3512) sulla prima riga del click: spento nei test dell'etichetta, che restano quelli di prima. */
	constexpr bool HoverBoxNoMark = false;

	/** La riga piu' lunga: con questa larghezza nessuna riga data si spezza, e il test prova quali riquadri, non l'andata a capo. */
	int32 HoverBoxWidest(const TArray<FString>& A, const TArray<FString>& B)
	{
		int32 Widest = 0;
		for (const TArray<FString>* Lines : { &A, &B })
		{
			for (const FString& Line : *Lines)
			{
				Widest = FMath::Max(Widest, Line.Len());
			}
		}
		return Widest;
	}

	const FRTCellId HoverBoxCursor(2, 0, 0);
	const FRTCellId HoverBoxOther(3, 0, 0);
	const TArray<FString> HoverBoxClick = { TEXT("Corsa: 2 AP"), TEXT("nessuna reazione") };
	const TArray<FString> HoverBoxGlance = { TEXT("Cella vuota"), TEXT("Copertura: nessuna") };
}

/**
 * **Il click da solo sta sulla cella sotto il cursore**: con le righe del click e nessuna riga di sguardo il riquadro e' uno, non
 * all'ancora dello sguardo, con le righe del click e la prima nel colore dato. Lo sguardo e' "valido" e sulla stessa cella: senza righe
 * non si prende il click, che altrimenti finirebbe in un riquadro all'ancora di uno sguardo che non dice niente.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTHoverBoxTheClickLinesAloneSitOnTheHoveredCellTest,
	"RefactorTactics.HoverBox.TheClickLinesAloneSitOnTheHoveredCell",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTHoverBoxTheClickLinesAloneSitOnTheHoveredCellTest::RunTest(const FString&)
{
	const TArray<FRTHoverBoxItem> Riquadri = RTHoverBox::Layout(HoverBoxClick, HoverBoxBandColor, HoverBoxNoMark, TArray<FString>(),
		/*bGlanceAnchorVisible=*/ true, HoverBoxCursor, /*bHoveredAnchorVisible=*/ true, HoverBoxCursor,
		HoverBoxWidest(HoverBoxClick, TArray<FString>()));
	if (!TestEqual(TEXT("un riquadro"), Riquadri.Num(), 1))
	{
		return false;
	}
	TestFalse(TEXT("sulla cella sotto il cursore, non all'ancora dello sguardo"), Riquadri[0].bAtGlanceAnchor);
	TestEqual(TEXT("le righe del click"), HoverBoxLinesText(Riquadri[0].Lines), HoverBoxExpectedText(HoverBoxClick));
	TestEqual(TEXT("la prima nel colore dato"), Riquadri[0].Lines[0].Color, HoverBoxBandColor);
	return true;
}

/**
 * **Lo sguardo sulla stessa cella divide il riquadro**: un riquadro solo, all'ancora dello sguardo, con le righe del click in testa e poi
 * quelle dello sguardo. La prima del click ha il colore dato, le altre sono bianche.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTHoverBoxTheGlanceOnTheSameCellSharesOneBoxTest,
	"RefactorTactics.HoverBox.TheGlanceOnTheSameCellSharesOneBox",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTHoverBoxTheGlanceOnTheSameCellSharesOneBoxTest::RunTest(const FString&)
{
	const TArray<FRTHoverBoxItem> Riquadri = RTHoverBox::Layout(HoverBoxClick, HoverBoxBandColor, HoverBoxNoMark, HoverBoxGlance,
		/*bGlanceAnchorVisible=*/ true, HoverBoxCursor, /*bHoveredAnchorVisible=*/ true, HoverBoxCursor,
		HoverBoxWidest(HoverBoxClick, HoverBoxGlance));
	if (!TestEqual(TEXT("un riquadro solo"), Riquadri.Num(), 1))
	{
		return false;
	}
	TestTrue(TEXT("all'ancora dello sguardo"), Riquadri[0].bAtGlanceAnchor);
	TestEqual(TEXT("le righe del click in testa, poi quelle dello sguardo"), HoverBoxLinesText(Riquadri[0].Lines),
		HoverBoxExpectedText(HoverBoxClick, HoverBoxGlance));
	TestEqual(TEXT("la prima nel colore dato"), Riquadri[0].Lines[0].Color, HoverBoxBandColor);
	for (int32 i = 1; i < Riquadri[0].Lines.Num(); ++i)
	{
		TestEqual(*FString::Printf(TEXT("la riga %d e' bianca: %s"), i, *Riquadri[0].Lines[i].Text), Riquadri[0].Lines[i].Color,
			FLinearColor::White);
	}
	return true;
}

/**
 * **Lo sguardo su un'altra cella ha il suo riquadro**: due riquadri, lo sguardo alla sua ancora con le sole sue righe, il click sulla
 * cella sotto il cursore con le sue. Lo sguardo viene prima: e' l'ordine in cui `DrawHUD` li disegnava, e decide chi copre chi.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTHoverBoxTheGlanceOnAnotherCellGetsItsOwnBoxTest,
	"RefactorTactics.HoverBox.TheGlanceOnAnotherCellGetsItsOwnBox",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTHoverBoxTheGlanceOnAnotherCellGetsItsOwnBoxTest::RunTest(const FString&)
{
	const TArray<FRTHoverBoxItem> Riquadri = RTHoverBox::Layout(HoverBoxClick, HoverBoxBandColor, HoverBoxNoMark, HoverBoxGlance,
		/*bGlanceAnchorVisible=*/ true, HoverBoxOther, /*bHoveredAnchorVisible=*/ true, HoverBoxCursor,
		HoverBoxWidest(HoverBoxClick, HoverBoxGlance));
	if (!TestEqual(TEXT("due riquadri"), Riquadri.Num(), 2))
	{
		return false;
	}
	TestTrue(TEXT("il primo all'ancora dello sguardo"), Riquadri[0].bAtGlanceAnchor);
	TestEqual(TEXT("con le sole righe dello sguardo"), HoverBoxLinesText(Riquadri[0].Lines), HoverBoxExpectedText(HoverBoxGlance));
	for (const FRTHudBoxLine& Riga : Riquadri[0].Lines)
	{
		TestEqual(*FString::Printf(TEXT("la riga dello sguardo e' bianca: %s"), *Riga.Text), Riga.Color, FLinearColor::White);
	}
	TestFalse(TEXT("il secondo sulla cella sotto il cursore"), Riquadri[1].bAtGlanceAnchor);
	TestEqual(TEXT("con le righe del click"), HoverBoxLinesText(Riquadri[1].Lines), HoverBoxExpectedText(HoverBoxClick));
	TestEqual(TEXT("la prima nel colore dato"), Riquadri[1].Lines[0].Color, HoverBoxBandColor);
	return true;
}

/**
 * **Un'ancora dietro la camera non disegna niente li'**: e' il `Z > 0` della proiezione, che `DrawHUD` controllava in linea.
 *
 * - l'ancora dello sguardo non e' visibile, sulla stessa cella: nessun riquadro all'ancora dello sguardo, e il click ha il suo sulla cella
 *   sotto il cursore, che e' visibile. Lo sguardo dietro la camera non si prende il click;
 * - la cella sotto il cursore non e' visibile, lo sguardo e' su un'altra cella: nessun riquadro del click, e lo sguardo resta;
 * - nessuna delle due e' visibile: niente;
 * - la cella sotto il cursore non e' visibile ma lo sguardo e' sulla stessa cella e la sua ancora si': il riquadro e' quello diviso,
 *   all'ancora dello sguardo, perche' e' la sola ancora che quel riquadro legge. Cosi' faceva `DrawHUD`.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTHoverBoxAnAnchorBehindTheCameraDrawsNothingThereTest,
	"RefactorTactics.HoverBox.AnAnchorBehindTheCameraDrawsNothingThere",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTHoverBoxAnAnchorBehindTheCameraDrawsNothingThereTest::RunTest(const FString&)
{
	const int32 Larghezza = HoverBoxWidest(HoverBoxClick, HoverBoxGlance);

	const TArray<FRTHoverBoxItem> SguardoDietro = RTHoverBox::Layout(HoverBoxClick, HoverBoxBandColor, HoverBoxNoMark, HoverBoxGlance,
		/*bGlanceAnchorVisible=*/ false, HoverBoxCursor, /*bHoveredAnchorVisible=*/ true, HoverBoxCursor, Larghezza);
	if (TestEqual(TEXT("sguardo dietro la camera: un riquadro"), SguardoDietro.Num(), 1))
	{
		TestFalse(TEXT("sguardo dietro la camera: non all'ancora dello sguardo"), SguardoDietro[0].bAtGlanceAnchor);
		TestEqual(TEXT("sguardo dietro la camera: le sole righe del click"), HoverBoxLinesText(SguardoDietro[0].Lines),
			HoverBoxExpectedText(HoverBoxClick));
	}

	const TArray<FRTHoverBoxItem> CellaDietro = RTHoverBox::Layout(HoverBoxClick, HoverBoxBandColor, HoverBoxNoMark, HoverBoxGlance,
		/*bGlanceAnchorVisible=*/ true, HoverBoxOther, /*bHoveredAnchorVisible=*/ false, HoverBoxCursor, Larghezza);
	if (TestEqual(TEXT("cella sotto il cursore dietro la camera: un riquadro"), CellaDietro.Num(), 1))
	{
		TestTrue(TEXT("cella sotto il cursore dietro la camera: lo sguardo"), CellaDietro[0].bAtGlanceAnchor);
		TestEqual(TEXT("cella sotto il cursore dietro la camera: le sole righe dello sguardo"), HoverBoxLinesText(CellaDietro[0].Lines),
			HoverBoxExpectedText(HoverBoxGlance));
	}

	const TArray<FRTHoverBoxItem> TutteDietro = RTHoverBox::Layout(HoverBoxClick, HoverBoxBandColor, HoverBoxNoMark, HoverBoxGlance,
		/*bGlanceAnchorVisible=*/ false, HoverBoxOther, /*bHoveredAnchorVisible=*/ false, HoverBoxCursor, Larghezza);
	TestEqual(TEXT("entrambe dietro la camera: nessun riquadro"), TutteDietro.Num(), 0);

	const TArray<FRTHoverBoxItem> DivisoConCellaDietro = RTHoverBox::Layout(HoverBoxClick, HoverBoxBandColor, HoverBoxNoMark, HoverBoxGlance,
		/*bGlanceAnchorVisible=*/ true, HoverBoxCursor, /*bHoveredAnchorVisible=*/ false, HoverBoxCursor, Larghezza);
	if (TestEqual(TEXT("stessa cella, solo l'ancora dello sguardo visibile: un riquadro"), DivisoConCellaDietro.Num(), 1))
	{
		TestTrue(TEXT("stessa cella, solo l'ancora dello sguardo visibile: all'ancora dello sguardo"),
			DivisoConCellaDietro[0].bAtGlanceAnchor);
		TestEqual(TEXT("stessa cella, solo l'ancora dello sguardo visibile: il riquadro diviso"),
			HoverBoxLinesText(DivisoConCellaDietro[0].Lines), HoverBoxExpectedText(HoverBoxClick, HoverBoxGlance));
	}
	return true;
}

/**
 * **Lo sguardo senza righe del click resta alla sua ancora**: e' il caso di ogni giorno, il cursore fermo senza niente armato. Con le
 * sole righe dello sguardo, sulla stessa cella del cursore e su un'altra, il riquadro e' uno, all'ancora dello sguardo, con le sole sue
 * righe, tutte bianche e senza segno. Il colore della fascia non tinge niente, anche se `Layout` lo riceve.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTHoverBoxTheGlanceWithoutClickLinesStaysAtItsAnchorTest,
	"RefactorTactics.HoverBox.TheGlanceWithoutClickLinesStaysAtItsAnchor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTHoverBoxTheGlanceWithoutClickLinesStaysAtItsAnchorTest::RunTest(const FString&)
{
	const TPair<const TCHAR*, FRTCellId> GlanceCells[] = { { TEXT("stessa cella"), HoverBoxCursor }, { TEXT("altra cella"), HoverBoxOther } };
	for (const TPair<const TCHAR*, FRTCellId>& Glance : GlanceCells)
	{
		const TArray<FRTHoverBoxItem> Riquadri = RTHoverBox::Layout(TArray<FString>(), HoverBoxBandColor, HoverBoxNoMark, HoverBoxGlance,
			/*bGlanceAnchorVisible=*/ true, Glance.Value, /*bHoveredAnchorVisible=*/ true, HoverBoxCursor,
			HoverBoxWidest(TArray<FString>(), HoverBoxGlance));
		if (!TestEqual(*FString::Printf(TEXT("%s: un riquadro"), Glance.Key), Riquadri.Num(), 1))
		{
			continue;
		}
		TestTrue(*FString::Printf(TEXT("%s: all'ancora dello sguardo"), Glance.Key), Riquadri[0].bAtGlanceAnchor);
		TestEqual(*FString::Printf(TEXT("%s: le sole righe dello sguardo"), Glance.Key), HoverBoxLinesText(Riquadri[0].Lines),
			HoverBoxExpectedText(HoverBoxGlance));
		for (const FRTHudBoxLine& Riga : Riquadri[0].Lines)
		{
			TestEqual(*FString::Printf(TEXT("%s: la riga e' bianca: %s"), Glance.Key, *Riga.Text), Riga.Color, FLinearColor::White);
			TestFalse(*FString::Printf(TEXT("%s: e senza segno: %s"), Glance.Key, *Riga.Text), Riga.bForbiddenMark);
		}
	}
	return true;
}

/** **Niente da dire, niente riquadri**: due liste vuote non danno riquadri, ne' sulla stessa cella ne' su due celle diverse. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTHoverBoxNothingToSayDrawsNothingTest,
	"RefactorTactics.HoverBox.NothingToSayDrawsNothing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTHoverBoxNothingToSayDrawsNothingTest::RunTest(const FString&)
{
	TestEqual(TEXT("stessa cella: nessun riquadro"), RTHoverBox::Layout(TArray<FString>(), HoverBoxBandColor, HoverBoxNoMark, TArray<FString>(),
		true, HoverBoxCursor, true, HoverBoxCursor, 0).Num(), 0);
	TestEqual(TEXT("due celle: nessun riquadro"), RTHoverBox::Layout(TArray<FString>(), HoverBoxBandColor, HoverBoxNoMark, TArray<FString>(),
		true, HoverBoxOther, true, HoverBoxCursor, 0).Num(), 0);
	return true;
}

/**
 * **La parola del rifiuto apre il riquadro** (#3512, fetta 3): con la parola del rifiuto come riga del click e il flag, il riquadro e'
 * uno, sulla cella sotto il cursore, e la sua prima riga e' la parola, col segno, nel colore del rifiuto. Con lo sguardo sulla stessa
 * cella il riquadro diviso si apre con la parola marcata, e le righe dello sguardo non portano il segno.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTHoverBoxTheRefusalWordOpensTheBoxTest,
	"RefactorTactics.HoverBox.TheRefusalWordOpensTheBox",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTHoverBoxTheRefusalWordOpensTheBoxTest::RunTest(const FString&)
{
	const TArray<FString> Parola = { RTTargetRefusalBadge::Word(ERTTargetRefusal::Range) };
	const FLinearColor Colore = RTTargetRefusalBadge::Color();
	if (!TestFalse(TEXT("premessa: il rifiuto di portata ha una parola"), Parola[0].IsEmpty())
		|| !TestFalse(TEXT("premessa: il colore del rifiuto non e' il bianco"), Colore.Equals(FLinearColor::White)))
	{
		return false;
	}
	const int32 Larghezza = HoverBoxWidest(Parola, HoverBoxGlance);

	const TArray<FRTHoverBoxItem> Solo = RTHoverBox::Layout(Parola, Colore, /*bMarkFirstClickLine=*/ true, TArray<FString>(),
		/*bGlanceAnchorVisible=*/ true, HoverBoxCursor, /*bHoveredAnchorVisible=*/ true, HoverBoxCursor, Larghezza);
	if (TestEqual(TEXT("da sola: un riquadro"), Solo.Num(), 1) && TestEqual(TEXT("da sola: una riga"), Solo[0].Lines.Num(), 1))
	{
		TestFalse(TEXT("da sola: sulla cella sotto il cursore"), Solo[0].bAtGlanceAnchor);
		TestEqual(TEXT("da sola: la riga e' la parola"), Solo[0].Lines[0].Text, Parola[0]);
		TestTrue(TEXT("da sola: col segno"), Solo[0].Lines[0].bForbiddenMark);
		TestEqual(TEXT("da sola: nel colore del rifiuto"), Solo[0].Lines[0].Color, Colore);
	}

	const TArray<FRTHoverBoxItem> Diviso = RTHoverBox::Layout(Parola, Colore, /*bMarkFirstClickLine=*/ true, HoverBoxGlance,
		/*bGlanceAnchorVisible=*/ true, HoverBoxCursor, /*bHoveredAnchorVisible=*/ true, HoverBoxCursor, Larghezza);
	if (TestEqual(TEXT("con lo sguardo: un riquadro"), Diviso.Num(), 1))
	{
		TestTrue(TEXT("con lo sguardo: all'ancora dello sguardo"), Diviso[0].bAtGlanceAnchor);
		TestEqual(TEXT("con lo sguardo: la parola in testa, poi lo sguardo"), HoverBoxLinesText(Diviso[0].Lines),
			HoverBoxExpectedText(Parola, HoverBoxGlance));
		for (int32 i = 0; i < Diviso[0].Lines.Num(); ++i)
		{
			TestEqual(*FString::Printf(TEXT("con lo sguardo: la riga %d porta il segno solo se e' la parola: %s"), i,
				*Diviso[0].Lines[i].Text), Diviso[0].Lines[i].bForbiddenMark, i == 0);
		}
		TestEqual(TEXT("con lo sguardo: la parola nel colore del rifiuto"), Diviso[0].Lines[0].Color, Colore);
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
