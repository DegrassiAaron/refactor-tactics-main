// #4199, fetta 2 di #4191 -- **la scatola di testo accanto alla cella**: le righe dell'etichetta del click stanno in testa alla
// scatola dello sguardo, la prima nel colore della fascia; senza etichetta la scatola e' quella dello sguardo di prima.
//
// Qui si provano le righe che la scatola riceve (`Compose`), la decisione di una scatola sola (`SharesTheBox`) e la misura della scatola
// (`Measure`). Il disegno (`RTHudTextBox::Draw`) vuole il Canvas di un HUD in un viewport, e non si prova senza finestra.

#include "Misc/AutomationTest.h"
#include "Map/RTCellId.h"
#include "UI/HUD/Hover/RTHudTextBox.h"
#include "UI/Inspect/RTGlance.h" // URTGlanceLibrary::WrapLines: la stessa andata a capo dello sguardo

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	/** Le righe in una stringa sola, per i messaggi dei test. */
	FString HudTextBoxLinesText(const TArray<FRTHudBoxLine>& Lines)
	{
		TArray<FString> Texts;
		for (const FRTHudBoxLine& Line : Lines)
		{
			Texts.Add(Line.Text);
		}
		return Texts.Num() > 0 ? FString::Join(Texts, TEXT(" | ")) : FString(TEXT("(nessuna riga)"));
	}

	/** Un colore che non e' il bianco: se `Compose` lo ignorasse, la prima riga uscirebbe bianca e il test lo vedrebbe. */
	const FLinearColor HudTextBoxBandColor(0.2f, 0.6f, 1.f, 1.f);

	/** La riga piu' lunga: con questa larghezza nessuna riga data si spezza, e il test prova l'ordine e i colori, non l'andata a capo. */
	int32 HudTextBoxWidest(const TArray<FString>& A, const TArray<FString>& B)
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
}

/**
 * **Le righe del click vengono prima**: due righe dell'etichetta e due dello sguardo fanno quattro righe in quest'ordine. La prima ha il
 * colore dato (quello della fascia), le altre sono bianche come le righe dello sguardo di sempre, compresa la seconda del click.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTHudTextBoxClickLinesComeFirstTest,
	"RefactorTactics.HudTextBox.ClickLinesComeFirst",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTHudTextBoxClickLinesComeFirstTest::RunTest(const FString&)
{
	const TArray<FString> Click = { TEXT("Corsa: 2 AP"), TEXT("nessuna reazione") };
	const TArray<FString> Sguardo = { TEXT("Gadget"), TEXT("HP 10/10") };
	const TArray<FRTHudBoxLine> Righe = RTHudTextBox::Compose(Click, HudTextBoxBandColor, /*bMarkFirstClickLine=*/ false, Sguardo,
		HudTextBoxWidest(Click, Sguardo));
	if (!TestEqual(*FString::Printf(TEXT("quattro righe: %s"), *HudTextBoxLinesText(Righe)), Righe.Num(), 4))
	{
		return false;
	}
	TestEqual(TEXT("la prima e' la prima del click"), Righe[0].Text, Click[0]);
	TestEqual(TEXT("la seconda e' la seconda del click"), Righe[1].Text, Click[1]);
	TestEqual(TEXT("la terza e' la prima dello sguardo"), Righe[2].Text, Sguardo[0]);
	TestEqual(TEXT("la quarta e' la seconda dello sguardo"), Righe[3].Text, Sguardo[1]);

	TestEqual(TEXT("la prima ha il colore dato"), Righe[0].Color, HudTextBoxBandColor);
	for (int32 i = 1; i < Righe.Num(); ++i)
	{
		TestEqual(*FString::Printf(TEXT("la riga %d e' bianca: %s"), i, *Righe[i].Text), Righe[i].Color, FLinearColor::White);
	}
	return true;
}

/**
 * **Senza righe, nessuna scatola**: due liste vuote non compongono niente. Che `Draw` senza righe esca prima di disegnare il fondo non
 * si prova qui (vuole un Canvas): si legge nel codice.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTHudTextBoxNoLinesNoBoxTest,
	"RefactorTactics.HudTextBox.NoLinesNoBox",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTHudTextBoxNoLinesNoBoxTest::RunTest(const FString&)
{
	const TArray<FRTHudBoxLine> Righe = RTHudTextBox::Compose(TArray<FString>(), HudTextBoxBandColor, /*bMarkFirstClickLine=*/ false,
		TArray<FString>(), HudTextBoxWidest(TArray<FString>(), TArray<FString>()));
	TestEqual(*FString::Printf(TEXT("nessuna riga: %s"), *HudTextBoxLinesText(Righe)), Righe.Num(), 0);
	return true;
}

/**
 * **Lo sguardo da solo resta com'era**: senza righe di click le righe sono quelle dello sguardo, nello stesso ordine, tutte bianche. Il
 * colore della fascia non tinge niente, anche se `Compose` lo riceve; e la larghezza dell'etichetta non le spezza, anche se e' piu' corta
 * di loro: lo sguardo arriva gia' spezzato da chi chiama.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTHudTextBoxGlanceAloneIsUnchangedTest,
	"RefactorTactics.HudTextBox.GlanceAloneIsUnchanged",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTHudTextBoxGlanceAloneIsUnchangedTest::RunTest(const FString&)
{
	const TArray<FString> Sguardo = { TEXT("Cella vuota"), TEXT("Copertura: nessuna") };
	const int32 Stretta = 1; // piu' corta di ogni parola: se `Compose` spezzasse lo sguardo, ogni riga diventerebbe due
	const TArray<FRTHudBoxLine> Righe = RTHudTextBox::Compose(TArray<FString>(), HudTextBoxBandColor, /*bMarkFirstClickLine=*/ false,
		Sguardo, Stretta);
	if (!TestEqual(*FString::Printf(TEXT("le righe dello sguardo: %s"), *HudTextBoxLinesText(Righe)), Righe.Num(), Sguardo.Num()))
	{
		return false;
	}
	for (int32 i = 0; i < Righe.Num(); ++i)
	{
		TestEqual(*FString::Printf(TEXT("la riga %d e' quella dello sguardo"), i), Righe[i].Text, Sguardo[i]);
		TestEqual(*FString::Printf(TEXT("la riga %d e' bianca: %s"), i, *Righe[i].Text), Righe[i].Color, FLinearColor::White);
	}
	return true;
}

/**
 * **Le righe del click vanno a capo come quelle dello sguardo, e ogni pezzo tiene il colore della sua riga**: con una larghezza piu' corta
 * delle due righe dell'etichetta, ognuna si spezza da sola con `URTGlanceLibrary::WrapLines` (la funzione e la larghezza dello sguardo),
 * i pezzi della prima sono tutti nel colore dato e quelli della seconda tutti bianchi. Una prima riga spezzata a meta' colorata direbbe
 * che il costo finisce dove finisce il colore. Le righe dello sguardo, dopo, restano intere.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTHudTextBoxClickLinesWrapAndKeepTheirColourTest,
	"RefactorTactics.HudTextBox.ClickLinesWrapAndKeepTheirColour",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTHudTextBoxClickLinesWrapAndKeepTheirColourTest::RunTest(const FString&)
{
	const TArray<FString> Click = { TEXT("Corsa: 4 AP (2 tratti) fino alla cella lontana"),
		TEXT("Esposto per 2 turni, Bagnato per 1 turno, nessuna reazione") };
	const TArray<FString> Sguardo = { TEXT("Cella vuota, nessuna copertura su alcun lato") };
	const int32 Larghezza = 16;
	const TArray<FString> Prima = URTGlanceLibrary::WrapLines({ Click[0] }, Larghezza);
	const TArray<FString> Seconda = URTGlanceLibrary::WrapLines({ Click[1] }, Larghezza);
	// Senza almeno due pezzi per riga il colore dei pezzi non distinguerebbe niente.
	if (!TestTrue(TEXT("premessa: a quella larghezza ognuna delle due righe del click si spezza"), Prima.Num() > 1 && Seconda.Num() > 1)
		|| !TestTrue(TEXT("premessa: e la riga dello sguardo e' piu' larga"), Sguardo[0].Len() > Larghezza))
	{
		return false;
	}

	const TArray<FRTHudBoxLine> Righe = RTHudTextBox::Compose(Click, HudTextBoxBandColor, /*bMarkFirstClickLine=*/ false, Sguardo, Larghezza);
	if (!TestEqual(*FString::Printf(TEXT("i pezzi delle due righe e la riga dello sguardo: %s"), *HudTextBoxLinesText(Righe)), Righe.Num(),
		Prima.Num() + Seconda.Num() + Sguardo.Num()))
	{
		return false;
	}
	int32 i = 0;
	for (const FString& Pezzo : Prima)
	{
		TestTrue(*FString::Printf(TEXT("la riga %d e' il pezzo della prima: %s"), i, *Righe[i].Text), Righe[i].Text.Equals(Pezzo, ESearchCase::CaseSensitive));
		TestEqual(*FString::Printf(TEXT("e ha il colore dato: %s"), *Righe[i].Text), Righe[i].Color, HudTextBoxBandColor);
		++i;
	}
	for (const FString& Pezzo : Seconda)
	{
		TestTrue(*FString::Printf(TEXT("la riga %d e' il pezzo della seconda: %s"), i, *Righe[i].Text), Righe[i].Text.Equals(Pezzo, ESearchCase::CaseSensitive));
		TestEqual(*FString::Printf(TEXT("ed e' bianca: %s"), *Righe[i].Text), Righe[i].Color, FLinearColor::White);
		++i;
	}
	TestTrue(*FString::Printf(TEXT("l'ultima e' la riga dello sguardo, intera: %s"), *Righe[i].Text), Righe[i].Text.Equals(Sguardo[0], ESearchCase::CaseSensitive));
	TestEqual(TEXT("e bianca"), Righe[i].Color, FLinearColor::White);
	return true;
}

/**
 * **Il segno di divieto sta sulla sua riga** (#3512, fetta 3): con la prima riga del click marcata la marca sta sulla prima riga, e se
 * quella riga va a capo solo sul primo pezzo: un pezzo che va a capo non porta il segno, e chi disegna non lo rientra per un segno che non
 * c'e'. La seconda riga del click e le righe dello sguardo non sono marcate. Senza il flag nessuna riga lo e'.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTHudTextBoxTheForbiddenMarkStaysOnItsLineTest,
	"RefactorTactics.HudTextBox.TheForbiddenMarkStaysOnItsLine",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTHudTextBoxTheForbiddenMarkStaysOnItsLineTest::RunTest(const FString&)
{
	const TArray<FString> Click = { TEXT("Fuori portata, e la riga va a capo"), TEXT("seconda riga") };
	const TArray<FString> Sguardo = { TEXT("Cella vuota") };
	const int32 Stretta = 16;
	const int32 PezziDellaPrima = URTGlanceLibrary::WrapLines({ Click[0] }, Stretta).Num();
	if (!TestTrue(TEXT("premessa: a quella larghezza la prima riga si spezza, e la seconda no"),
		PezziDellaPrima > 1 && URTGlanceLibrary::WrapLines({ Click[1] }, Stretta).Num() == 1))
	{
		return false;
	}

	// Righe intere: la marca e' sulla prima, e solo li'.
	const TArray<FRTHudBoxLine> Intere = RTHudTextBox::Compose(Click, HudTextBoxBandColor, /*bMarkFirstClickLine=*/ true, Sguardo,
		HudTextBoxWidest(Click, Sguardo));
	if (TestEqual(*FString::Printf(TEXT("intere: tre righe: %s"), *HudTextBoxLinesText(Intere)), Intere.Num(), 3))
	{
		for (int32 i = 0; i < Intere.Num(); ++i)
		{
			TestEqual(*FString::Printf(TEXT("intere: la riga %d e' marcata solo se e' la prima: %s"), i, *Intere[i].Text),
				Intere[i].bForbiddenMark, i == 0);
		}
	}

	// La prima va a capo: il segno sta sul suo primo pezzo, e i pezzi dopo non lo portano.
	const TArray<FRTHudBoxLine> Spezzate = RTHudTextBox::Compose(Click, HudTextBoxBandColor, /*bMarkFirstClickLine=*/ true, Sguardo, Stretta);
	if (TestEqual(*FString::Printf(TEXT("spezzate: i pezzi della prima, la seconda e lo sguardo: %s"), *HudTextBoxLinesText(Spezzate)),
		Spezzate.Num(), PezziDellaPrima + 2))
	{
		for (int32 i = 0; i < Spezzate.Num(); ++i)
		{
			TestEqual(*FString::Printf(TEXT("spezzate: la riga %d e' marcata solo se e' il primo pezzo: %s"), i, *Spezzate[i].Text),
				Spezzate[i].bForbiddenMark, i == 0);
		}
	}

	// Senza il flag: nessuna marca, sulle righe intere e su quelle spezzate.
	for (const int32 Larghezza : { HudTextBoxWidest(Click, Sguardo), Stretta })
	{
		for (const FRTHudBoxLine& Riga : RTHudTextBox::Compose(Click, HudTextBoxBandColor, /*bMarkFirstClickLine=*/ false, Sguardo, Larghezza))
		{
			TestFalse(*FString::Printf(TEXT("senza il flag, a %d caratteri, nessuna marca: %s"), Larghezza, *Riga.Text), Riga.bForbiddenMark);
		}
	}
	return true;
}

/**
 * **Il segno allarga solo la sua riga** (#3512): la misura che `Draw` usa (`Measure`), senza Canvas. Senza segni i numeri sono quelli del
 * riquadro dello sguardo di prima: la scatola e' larga la riga piu' larga piu' due margini da 8 pixel, e ogni testo comincia dove
 * comincia la riga. Una riga col segno e' larga un'altezza di riga in piu' e il suo testo comincia un'altezza di riga piu' in la'; le
 * altre righe non cambiano, e la scatola si allarga solo se la riga col segno diventa la piu' larga.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTHudTextBoxTheMarkWidensOnlyItsLineTest,
	"RefactorTactics.HudTextBox.TheMarkWidensOnlyItsLine",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTHudTextBoxTheMarkWidensOnlyItsLineTest::RunTest(const FString&)
{
	// I numeri del riquadro di prima (#3747), scritti qui e non letti dal codice sotto prova: 8 pixel di margine per parte.
	constexpr float Margine = 8.f;
	constexpr float Riga = 20.f;
	const auto Righe = [](const bool bPrima, const bool bSeconda)
	{
		return TArray<FRTHudBoxLine>{ FRTHudBoxLine{ TEXT("prima"), FLinearColor::White, bPrima },
			FRTHudBoxLine{ TEXT("seconda"), FLinearColor::White, bSeconda } };
	};
	struct FCaso
	{
		const TCHAR* Nome;
		bool bPrima;
		bool bSeconda;
		float Seconda;   // la larghezza del testo della seconda riga; la prima e' larga 100
		float Larghezza; // la scatola attesa
	};
	const FCaso Casi[] = {
		{ TEXT("senza segni"), false, false, 60.f, 100.f + 2.f * Margine },
		{ TEXT("il segno sulla seconda, che resta la piu' corta"), false, true, 60.f, 100.f + 2.f * Margine },
		{ TEXT("il segno sulla prima, la piu' larga"), true, false, 60.f, 100.f + Riga + 2.f * Margine },
		{ TEXT("il segno sulla seconda, che diventa la piu' larga"), false, true, 90.f, 90.f + Riga + 2.f * Margine },
	};
	for (const FCaso& Caso : Casi)
	{
		const TArray<float> Larghezze = { 100.f, Caso.Seconda };
		const FRTHudBoxMeasure Misura = RTHudTextBox::Measure(Righe(Caso.bPrima, Caso.bSeconda), Larghezze, Riga);
		if (!TestEqual(*FString::Printf(TEXT("%s: uno scarto per riga"), Caso.Nome), Misura.TextOffsets.Num(), 2))
		{
			continue;
		}
		TestEqual(*FString::Printf(TEXT("%s: la larghezza della scatola"), Caso.Nome), Misura.Width, Caso.Larghezza);
		TestEqual(*FString::Printf(TEXT("%s: la prima comincia dopo il suo segno, se lo ha"), Caso.Nome), Misura.TextOffsets[0],
			Caso.bPrima ? Riga : 0.f);
		TestEqual(*FString::Printf(TEXT("%s: e la seconda"), Caso.Nome), Misura.TextOffsets[1], Caso.bSeconda ? Riga : 0.f);
	}
	return true;
}

/**
 * **Una scatola sola solo sulla stessa cella**: l'etichetta entra nella scatola dello sguardo quando lo sguardo c'e' e riguarda la cella
 * sotto il cursore. Uno sguardo non valido non la ospita nemmeno sulla stessa cella, e uno sguardo rimasto su un'altra cella tiene la sua
 * scatola.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTHudTextBoxTheBoxIsSharedOnlyOnTheSameCellTest,
	"RefactorTactics.HudTextBox.TheBoxIsSharedOnlyOnTheSameCell",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTHudTextBoxTheBoxIsSharedOnlyOnTheSameCellTest::RunTest(const FString&)
{
	const FRTCellId Cursore(2, 0, 0);
	const FRTCellId Altra(3, 0, 0);
	TestFalse(TEXT("sguardo non valido, stessa cella: due scatole"), RTHudTextBox::SharesTheBox(false, Cursore, Cursore));
	TestTrue(TEXT("sguardo valido, stessa cella: una scatola"), RTHudTextBox::SharesTheBox(true, Cursore, Cursore));
	TestFalse(TEXT("sguardo valido, altra cella: due scatole"), RTHudTextBox::SharesTheBox(true, Altra, Cursore));
	// Il piano conta: la cella del ponte sopra quella sotto il cursore e' un'altra cella.
	TestFalse(TEXT("sguardo valido, stessa colonna su un altro piano: due scatole"),
		RTHudTextBox::SharesTheBox(true, FRTCellId(2, 0, 1), Cursore));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
