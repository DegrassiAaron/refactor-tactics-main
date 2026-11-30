#include "UI/HUD/Hover/RTHudTextBox.h"
#include "GameFramework/HUD.h"
#include "UI/HUD/RTHudLayout.h"
#include "UI/Inspect/RTGlance.h" // URTGlanceLibrary::WrapLines: le righe dell'etichetta vanno a capo come quelle dello sguardo

namespace
{
	// I valori del riquadro dello sguardo com'era in linea in `ARTHUD::DrawHUD` (#3747): nominati qui, non cambiati.
	const FLinearColor HudTextBoxFill(0.f, 0.f, 0.f, 0.72f);
	constexpr float HudTextBoxPadX = 8.f;       // dal bordo sinistro al testo; la scatola e' larga il testo piu' due volte questo
	constexpr float HudTextBoxPadY = 4.f;       // dal bordo alto alla prima riga; alta le righe piu' due volte questo
	constexpr float HudTextBoxAnchorGap = 12.f; // il margine di `GlancePlacement` fra l'ancora e la scatola

	// Il segno di divieto in testa a una riga (#3512): un cerchio barrato. Ogni misura e' in altezze di riga, cosi' segue la scala del testo.
	constexpr float HudTextBoxMarkAdvance = 1.f;     // lo spazio che il segno prende prima del testo
	constexpr float HudTextBoxMarkCenterX = 0.42f;   // il centro del cerchio, dal bordo sinistro del testo
	constexpr float HudTextBoxMarkRadius = 0.36f;    // il cerchio va da 0.06 a 0.78, piu' mezzo tratto (0.06): fino al testo restano 0.16 di riga
	constexpr float HudTextBoxMarkThickness = 0.12f; // lo spessore del tratto, mai sotto un pixel
	constexpr int32 HudTextBoxMarkSides = 16;        // i lati del poligono che fa il cerchio

	/** Il cerchio e la barra, dall'alto a sinistra al basso a destra come nel segnale di divieto, nel colore della riga. */
	void DrawHudTextBoxMark(AHUD& Hud, const FVector2D& LineTopLeft, const float LineH, const FLinearColor& Color)
	{
		const FVector2D Center(LineTopLeft.X + HudTextBoxMarkCenterX * LineH, LineTopLeft.Y + 0.5f * LineH);
		const float Radius = HudTextBoxMarkRadius * LineH;
		const float Thickness = FMath::Max(1.f, HudTextBoxMarkThickness * LineH);
		for (int32 i = 0; i < HudTextBoxMarkSides; ++i)
		{
			const float A0 = UE_TWO_PI * i / HudTextBoxMarkSides;
			const float A1 = UE_TWO_PI * (i + 1) / HudTextBoxMarkSides;
			Hud.DrawLine(Center.X + Radius * FMath::Cos(A0), Center.Y + Radius * FMath::Sin(A0),
				Center.X + Radius * FMath::Cos(A1), Center.Y + Radius * FMath::Sin(A1), Color, Thickness);
		}
		const float Diagonal = Radius * UE_INV_SQRT_2;
		Hud.DrawLine(Center.X - Diagonal, Center.Y - Diagonal, Center.X + Diagonal, Center.Y + Diagonal, Color, Thickness);
	}
}

TArray<FRTHudBoxLine> RTHudTextBox::Compose(const TArray<FString>& ClickLines, const FLinearColor& ClickColor,
	const bool bMarkFirstClickLine, const TArray<FString>& GlanceLines, const int32 ClickWrapChars)
{
	TArray<FRTHudBoxLine> Lines;
	Lines.Reserve(ClickLines.Num() + GlanceLines.Num());
	for (int32 i = 0; i < ClickLines.Num(); ++i)
	{
		// Solo la prima nel colore della fascia: e' quella che nomina profilo e costo, le altre spiegano. Ogni riga si spezza da sola,
		// con la funzione e la larghezza dello sguardo, e ogni suo pezzo ne tiene il colore: una prima riga spezzata non esce meta'
		// colorata e meta' bianca, e una riga di conseguenze lunga non allarga la scatola che divide con lo sguardo.
		const TArray<FString> Pieces = URTGlanceLibrary::WrapLines({ ClickLines[i] }, ClickWrapChars);
		for (int32 p = 0; p < Pieces.Num(); ++p)
		{
			// Il segno di divieto sta in testa alla prima riga, cioe' sul suo primo pezzo: quelli che vanno a capo non lo ripetono.
			Lines.Add(FRTHudBoxLine{ Pieces[p], i == 0 ? ClickColor : FLinearColor::White, bMarkFirstClickLine && i == 0 && p == 0 });
		}
	}
	for (const FString& Line : GlanceLines)
	{
		Lines.Add(FRTHudBoxLine{ Line, FLinearColor::White });
	}
	return Lines;
}

bool RTHudTextBox::SharesTheBox(const bool bGlanceValid, const FRTCellId& GlanceCell, const FRTCellId& HoveredCell)
{
	return bGlanceValid && GlanceCell == HoveredCell;
}

FRTHudBoxMeasure RTHudTextBox::Measure(const TArray<FRTHudBoxLine>& Lines, const TConstArrayView<float> TextWidths, const float LineH)
{
	// Il segno prende il suo posto in testa alla riga che lo porta, e la scatola lo conta: le altre righe sono misurate come prima.
	const float MarkAdvance = HudTextBoxMarkAdvance * LineH;
	FRTHudBoxMeasure Out;
	float TextW = 0.f;
	for (int32 i = 0; i < Lines.Num(); ++i)
	{
		const float Advance = Lines[i].bForbiddenMark ? MarkAdvance : 0.f;
		TextW = FMath::Max(TextW, (TextWidths.IsValidIndex(i) ? TextWidths[i] : 0.f) + Advance);
		Out.TextOffsets.Add(Advance);
	}
	Out.Width = TextW + 2.f * HudTextBoxPadX;
	return Out;
}

void RTHudTextBox::Draw(AHUD& Hud, const FIntPoint& ViewportPixels, const TArray<FRTHudBoxLine>& Lines, const FVector2D& Anchor,
	const float Scale)
{
	if (Lines.Num() == 0)
	{
		return; // nessun fondo vuoto: una scatola senza righe sarebbe un rettangolo nero che non dice niente
	}
	TArray<float, TInlineAllocator<8>> TextWidths;
	float LineH = 0.f;
	for (const FRTHudBoxLine& Line : Lines)
	{
		float W = 0.f, H = 0.f;
		Hud.GetTextSize(Line.Text, W, H, nullptr, Scale);
		TextWidths.Add(W);
		LineH = FMath::Max(LineH, H);
	}
	// La larghezza e lo scarto del testo li da' `Measure`, pura, che conta il posto del segno: qui si misura il testo e si disegna.
	const FRTHudBoxMeasure Size = Measure(Lines, TextWidths, LineH);
	const FVector2D BoxSize(Size.Width, LineH * Lines.Num() + 2.f * HudTextBoxPadY);
	const FBox2D SceneRect = RTHudLayout::SceneRectPixels(ViewportPixels, RTHudLayout::UiScaleFor(ViewportPixels), RTHudLayout::Bands());
	const FVector2D Where = RTHudLayout::GlancePlacement(Anchor, BoxSize, SceneRect, HudTextBoxAnchorGap);
	Hud.DrawRect(HudTextBoxFill, Where.X, Where.Y, BoxSize.X, BoxSize.Y);
	for (int32 i = 0; i < Lines.Num(); ++i)
	{
		const FVector2D LineAt(Where.X + HudTextBoxPadX, Where.Y + HudTextBoxPadY + LineH * i);
		if (Lines[i].bForbiddenMark)
		{
			DrawHudTextBoxMark(Hud, LineAt, LineH, Lines[i].Color);
		}
		Hud.DrawText(Lines[i].Text, Lines[i].Color, LineAt.X + Size.TextOffsets[i], LineAt.Y, nullptr, Scale);
	}
}
