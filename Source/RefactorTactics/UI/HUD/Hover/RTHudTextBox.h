#pragma once

#include "CoreMinimal.h"
#include "Map/RTCellId.h"

class AHUD;

/** Una riga della scatola di testo: il testo, il colore in cui si scrive, e se porta in testa il segno di divieto. */
struct FRTHudBoxLine
{
	FString Text;
	FLinearColor Color = FLinearColor::White;
	/** Prima del testo si disegna il segno di divieto, nel colore della riga (`#3512`): il bersaglio sotto il cursore e' rifiutato. */
	bool bForbiddenMark = false;
};

/**
 * **LA SCATOLA DI TESTO ACCANTO ALLA CELLA** -- `#4199`, fetta 2 di `#4191`.
 *
 * E' il riquadro dello sguardo (`#3747`, F2), che `ARTHUD::DrawHUD` misurava e disegnava in linea: estratto qui perche' ora lo usa anche
 * l'etichetta del click (`RTMoveClickLabel`). Il fondo nero al 72%, i margini e la collocazione dentro la scena (`RTHudLayout::GlancePlacement`)
 * sono quelli che lo sguardo aveva: senza etichetta lo sguardo si disegna come prima.
 *
 * Le righe dell'etichetta compaiono subito, senza il ritardo dello sguardo. Se lo sguardo c'e' e riguarda la cella sotto il cursore (la cella
 * o l'unita' che ci sta sopra) la scatola e' una sola, all'ancora dello sguardo, con l'etichetta in testa: due scatole che dicono della stessa
 * cella si coprirebbero. Altrimenti l'etichetta ha la sua scatola, sulla cella, e lo sguardo resta com'e'.
 *
 * `Compose` e `SharesTheBox` sono pure; `Draw` e' la sola che tocca l'HUD.
 */
namespace RTHudTextBox
{
	/**
	 * Le righe dell'etichetta del click in testa, poi quelle dello sguardo. Ogni riga dell'etichetta si spezza da sola a `ClickWrapChars`
	 * caratteri con `URTGlanceLibrary::WrapLines`, come lo sguardo, e ogni pezzo tiene il colore della riga da cui viene: quelli della
	 * prima nel colore dato, gli altri bianchi. Le righe dello sguardo arrivano gia' spezzate da chi chiama, e restano come sono.
	 *
	 * Con `bMarkFirstClickLine` la prima riga del click porta il segno di divieto (`#3512`): solo il suo primo pezzo, perche' il segno sta
	 * in testa alla riga e un pezzo che va a capo non lo ripete.
	 */
	REFACTORTACTICS_API TArray<FRTHudBoxLine> Compose(const TArray<FString>& ClickLines, const FLinearColor& ClickColor,
		bool bMarkFirstClickLine, const TArray<FString>& GlanceLines, int32 ClickWrapChars);

	/** Vero se le righe dell'etichetta e quelle dello sguardo stanno nella stessa scatola: lo sguardo e' valido e riguarda la cella sotto il cursore. */
	REFACTORTACTICS_API bool SharesTheBox(bool bGlanceValid, const FRTCellId& GlanceCell, const FRTCellId& HoveredCell);

	/**
	 * Misura le righe, colloca la scatola con `GlancePlacement` dentro il rettangolo della scena e disegna. Senza righe non disegna.
	 *
	 * `ViewportPixels` e' la dimensione del Canvas dell'HUD, che da fuori non si legge; `Anchor` e' il punto a schermo accanto a cui la
	 * scatola si posa, `Scale` la scala del testo. Una riga con `bForbiddenMark` ha in testa il segno di divieto, misurato sull'altezza
	 * della riga (cosi' segue la scala), e il suo testo comincia dopo: la larghezza della scatola lo conta.
	 */
	REFACTORTACTICS_API void Draw(AHUD& Hud, const FIntPoint& ViewportPixels, const TArray<FRTHudBoxLine>& Lines, const FVector2D& Anchor, float Scale);
}
