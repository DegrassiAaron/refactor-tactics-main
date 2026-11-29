// I FILE del banco di resa (#4192, Task 12a, giro di correzione 1): come si chiamano, quali si tolgono all'inizio di un lancio, e il
// manifest che dice da dove vengono. Un PNG da solo non ha nulla: il nome porta le opzioni che cambiano che cosa si vede, e il
// `manifest.txt` porta il commit, il ramo, l'ora, la riga di comando e l'esito di ogni tavola.

#pragma once

#include "CoreMinimal.h"
#include "Bench/Render/RTAreaBorderPlateCapture.h"
#include "Bench/Scenes/RTAreaBorderPlateScene.h"

/** Com'e' andata una tavola, per il manifest. */
struct FRTPlateOutcome
{
	FString Id;
	bool bPassed = false;
	TArray<FString> Errors;

	/** I file scritti per questa tavola: i PNG e il testo. Per una tavola fallita, il solo testo del fallimento. */
	TArray<FString> Files;
};

namespace RTAreaBorderPlateOutput
{
	/** Il nome del manifest, dentro la cartella di uscita. */
	inline const TCHAR* ManifestName = TEXT("manifest.txt");

	/**
	 * Il nome dei file di una tavola, senza estensione: `<sigla>-<slug>` piu' le opzioni che cambiano che cosa si vede (`-gamelook`, `-ss4`).
	 * Le scene di controllo (istanze a mano) portano il prefisso `controllo-`, perche' non si confondano con le tavole del gioco.
	 */
	FString BaseName(const FRTPlateScene& Scene, const FRTPlateCaptureOptions& Options);

	FString PngName(const FRTPlateScene& Scene, const FRTPlateCaptureOptions& Options, const FString& ViewSuffix);

	/** Il testo di una tavola riuscita, o (con `bFailed`) quello del suo fallimento: l'unico file che una tavola fallita lascia. */
	FString TextName(const FRTPlateScene& Scene, const FRTPlateCaptureOptions& Options, bool bFailed);

	/**
	 * Toglie dalla cartella i file che il banco produce, riconosciuti PER NOME: quelli che il banco puo' scrivere per ogni tavola del
	 * catalogo, con ogni combinazione di opzioni, piu' il manifest. Un file che il banco non riconosce non si tocca. Ritorna i nomi tolti.
	 */
	TArray<FString> CleanOutputDir(const FString& OutDir, const TArray<FRTPlateScene>& AllScenes);

	/** Il manifest di un lancio. */
	FString ManifestText(const FRTPlateCaptureOptions& Options, const FString& SceneFilter, bool bControls,
		const TArray<FRTPlateOutcome>& Outcomes);
}
