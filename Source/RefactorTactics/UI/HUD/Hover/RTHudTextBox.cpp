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
}

TArray<FRTHudBoxLine> RTHudTextBox::Compose(const TArray<FString>& ClickLines, const FLinearColor& ClickColor,
	const TArray<FString>& GlanceLines, const int32 ClickWrapChars)
{
	TArray<FRTHudBoxLine> Lines;
	Lines.Reserve(ClickLines.Num() + GlanceLines.Num());
	for (int32 i = 0; i < ClickLines.Num(); ++i)
	{
		// Solo la prima nel colore della fascia: e' quella che nomina profilo e costo, le altre spiegano. Ogni riga si spezza da sola,
		// con la funzione e la larghezza dello sguardo, e ogni suo pezzo ne tiene il colore: una prima riga spezzata non esce meta'
		// colorata e meta' bianca, e una riga di conseguenze lunga non allarga la scatola che divide con lo sguardo.
		for (const FString& Piece : URTGlanceLibrary::WrapLines({ ClickLines[i] }, ClickWrapChars))
		{
			Lines.Add(FRTHudBoxLine{ Piece, i == 0 ? ClickColor : FLinearColor::White });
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

void RTHudTextBox::Draw(AHUD& Hud, const FIntPoint& ViewportPixels, const TArray<FRTHudBoxLine>& Lines, const FVector2D& Anchor,
	const float Scale)
{
	if (Lines.Num() == 0)
	{
		return; // nessun fondo vuoto: una scatola senza righe sarebbe un rettangolo nero che non dice niente
	}
	float TextW = 0.f, LineH = 0.f;
	for (const FRTHudBoxLine& Line : Lines)
	{
		float W = 0.f, H = 0.f;
		Hud.GetTextSize(Line.Text, W, H, nullptr, Scale);
		TextW = FMath::Max(TextW, W);
		LineH = FMath::Max(LineH, H);
	}
	const FVector2D BoxSize(TextW + 2.f * HudTextBoxPadX, LineH * Lines.Num() + 2.f * HudTextBoxPadY);
	const FBox2D SceneRect = RTHudLayout::SceneRectPixels(ViewportPixels, RTHudLayout::UiScaleFor(ViewportPixels), RTHudLayout::Bands());
	const FVector2D Where = RTHudLayout::GlancePlacement(Anchor, BoxSize, SceneRect, HudTextBoxAnchorGap);
	Hud.DrawRect(HudTextBoxFill, Where.X, Where.Y, BoxSize.X, BoxSize.Y);
	for (int32 i = 0; i < Lines.Num(); ++i)
	{
		Hud.DrawText(Lines[i].Text, Lines[i].Color, Where.X + HudTextBoxPadX, Where.Y + HudTextBoxPadY + LineH * i, nullptr, Scale);
	}
}
