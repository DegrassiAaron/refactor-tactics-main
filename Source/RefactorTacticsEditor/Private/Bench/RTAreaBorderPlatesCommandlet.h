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
 * Opzioni: `-Scenes=A,C1` per scattare solo alcune tavole (una sigla che il catalogo non ha e' un errore); `-GameLook` per l'immagine
 * finita del motore (tonemapper e bagliore) invece del colore della scena tale e quale, ed e' l'unico aspetto in cui compaiono le linee;
 * `-SuperSample=N` (default 2); `-Controls` per aggiungere le scene di controllo, che scrivono istanze a mano e portano il prefisso
 * `controllo-` nei nomi dei file.
 *
 * Ogni lancio svuota la cartella dei soli file che il banco produce (riconosciuti per nome), scrive un PNG solo per una tavola che ha
 * superato i controlli, e lascia un `manifest.txt` con il commit, l'albero, il ramo, l'ora, la riga di comando e l'esito di ogni tavola.
 * Le opzioni che cambiano che cosa si vede (`-GameLook`, `-SuperSample` diverso da 2) entrano nel nome dei file.
 *
 * Codici di uscita: 0 tutte le tavole scritte; 1 una tavola e' fallita (non supera i controlli, nessun PNG); 2 il banco non puo'
 * partire (niente `-Out`, niente RHI vero, sigla sbagliata, flag di mostra sconosciuto).
 */
UCLASS()
class URTAreaBorderPlatesCommandlet : public UCommandlet
{
	GENERATED_BODY()

public:
	URTAreaBorderPlatesCommandlet();

	virtual int32 Main(const FString& Params) override;
};
