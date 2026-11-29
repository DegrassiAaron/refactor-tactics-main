#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "RTAreaBorderPlatesCommandlet.generated.h"

/**
 * Il banco di resa delle aree a bordo (#4192, Task 12a): costruisce un mondo di prova con la mappa esagonale, imposta le tavole dai
 * setter pubblici dell'attore e salva i PNG, con il rendering vero e SENZA finestra e SENZA input. Serve a vedere che cosa il ramo
 * disegna prima che qualcuno lo veda in una seduta di gioco.
 *
 * Non e' un test di automazione e non entra nella suite. Non e' la PIE: niente HUD, niente camera di gioco, luci di prova, unita'
 * finte. Gli stati `PASS` del gioco non nascono da qui.
 *
 * Uso (l'RHI vero lo accende `-AllowCommandletRendering`; sotto `-nullrhi` il banco esce subito con un errore):
 *
 *     UnrealEditor-Cmd RefactorTactics.uproject -run=RTAreaBorderPlates -Out=<cartella assoluta> -AllowCommandletRendering
 *         -unattended -nopause -nosplash -NoSound -abslog=<log nello scratchpad della sessione>
 *
 * Opzioni: `-Scenes=A,C1` per scattare solo alcune tavole; `-GameLook` per l'immagine finita del motore (tonemapper e bagliore)
 * invece del colore della scena tale e quale; `-SuperSample=N` (default 2); `-PlaneFacingUp` per sostituire il piano delle aree del gioco con
 * una copia del banco a triangoli girati (NON e' il gioco: serve a vedere il disegno com'e' pensato).
 *
 * Codici di uscita: 0 tutte le tavole scritte; 1 una tavola e' fallita; 2 il banco non puo' partire (niente `-Out`, niente RHI vero).
 */
UCLASS()
class URTAreaBorderPlatesCommandlet : public UCommandlet
{
	GENERATED_BODY()

public:
	URTAreaBorderPlatesCommandlet();

	virtual int32 Main(const FString& Params) override;
};
