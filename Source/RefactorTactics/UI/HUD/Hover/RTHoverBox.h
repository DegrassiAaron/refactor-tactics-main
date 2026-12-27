#pragma once

#include "CoreMinimal.h"
#include "Map/RTCellId.h"
#include "UI/HUD/Hover/RTHudTextBox.h" // FRTHudBoxLine: le righe di un riquadro

class AActor;
class ARTHUD;
class ARTHexMapActor;
class ARTPlayerController;
class ARTTurnManager;
class URTHexMapAsset;

/**
 * Cio' che `ARTHUD::DrawHUD` sa gia' e il riquadro legge. Valori, non riferimenti all'HUD; `Actors` e' una vista dell'array locale di
 * `DrawHUD`, che vive per tutta la chiamata di `RTHoverBox::Draw`: niente copia per fotogramma.
 */
struct FRTHoverBoxContext
{
	const ARTPlayerController* PC = nullptr;
	const ARTHexMapActor* HexActor = nullptr;
	const ARTTurnManager* TurnManager = nullptr;
	const URTHexMapAsset* Map = nullptr;
	TConstArrayView<AActor*> Actors;
	int32 PlayerTeamId = INDEX_NONE;
	FVector Origin = FVector::ZeroVector;
	float HexSize = 0.f;
	float LayerHeight = 0.f;
	FIntPoint ViewportPixels = FIntPoint::ZeroValue;
	float WorldHeadOffset = 0.f;   // i tre che in ARTHUD sono protetti passano per valore
	float Scale = 1.f;
	int32 WrapChars = 0;
};

/** Un riquadro da disegnare: le sue righe, e se sta all'ancora dello sguardo o alla cella sotto il cursore. */
struct FRTHoverBoxItem
{
	TArray<FRTHudBoxLine> Lines;
	bool bAtGlanceAnchor = false;
};

/**
 * **IL RIQUADRO ACCANTO ALLA CELLA** -- `#3512`, fetta 3 di `#4191`.
 *
 * Lo sguardo (`#3747`, F2) e l'etichetta del click (`#4199`) che `ARTHUD::DrawHUD` raccoglieva, collocava e disegnava in linea: spostati
 * qui senza cambiarli, perche' `ARTHUD` e' al suo tetto di righe. Le decisioni che il blocco prendeva in linea (un riquadro o due, e
 * niente riquadro su un'ancora dietro la camera) stanno in `Layout`, che e' pura e si prova senza mondo; `Draw` raccoglie, proietta e
 * disegna cio' che `Layout` risponde, con `RTHudTextBox::Draw`.
 */
namespace RTHoverBox
{
	/**
	 * Quali riquadri, e dove. Uno solo all'ancora dello sguardo, con le righe del click in testa, se lo sguardo ha righe, la
	 * sua ancora e' davanti alla camera e riguarda la cella sotto il cursore; altrimenti lo sguardo alla sua ancora (se
	 * visibile) e le righe del click in un riquadro proprio alla cella sotto il cursore (se visibile). Senza righe, niente.
	 * `bMarkFirstClickLine` passa a `RTHudTextBox::Compose`: la prima riga del click porta il segno di divieto, dovunque stia.
	 */
	REFACTORTACTICS_API TArray<FRTHoverBoxItem> Layout(const TArray<FString>& ClickLines, const FLinearColor& ClickColor,
		bool bMarkFirstClickLine, const TArray<FString>& GlanceLines, bool bGlanceAnchorVisible, const FRTCellId& GlanceCell,
		bool bHoveredAnchorVisible, const FRTCellId& HoveredCell, int32 WrapChars);

	/**
	 * Calcola righe e ancore dal contesto che passa `ARTHUD::DrawHUD`, e disegna con `RTHudTextBox::Draw`. Le righe del click
	 * sono l'etichetta del movimento oppure, se `RTTargetRefusalBadge::ShowsFor` e' vero per la vista dell'arbitro, la parola
	 * del rifiuto col segno (`#3512`); per il rifiuto di portata, prima dei riquadri, la linea tratteggiata dall'origine di mira
	 * alla cella sotto il cursore.
	 */
	REFACTORTACTICS_API void Draw(ARTHUD& Hud, const FRTHoverBoxContext& Context);
}
