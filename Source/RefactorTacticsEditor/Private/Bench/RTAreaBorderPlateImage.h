// Dal render target ai file del banco di resa (#4192, Task 12a): lettura dei pixel, riduzione, controllo che l'immagine non sia
// vuota, PNG. Solo immagini: niente mondo, niente scena.

#pragma once

#include "CoreMinimal.h"

class UTextureRenderTarget2D;

namespace RTAreaBorderPlateImage
{
	/** Legge `Target` in RGBA8, nell'ordine di riga del motore. Falso, con il perche' in `OutError`, se la lettura non riesce. */
	bool ReadPixels(UTextureRenderTarget2D& Target, TArray<FColor>& OutPixels, FString& OutError);

	/**
	 * Come `ReadPixels`, ma per un render target a virgola mobile (`SCS_SceneColorHDR`): il colore lineare si porta a sRGB a 8 bit,
	 * tagliato a uno. Un valore sopra uno e' bruciato nell'immagine, e `OutMaxLinear` lo dice (il massimo lineare letto).
	 */
	bool ReadLinearPixelsAsSrgb(UTextureRenderTarget2D& Target, TArray<FColor>& OutPixels, float& OutMaxLinear, FString& OutError);

	/**
	 * Riduce di `Factor` per lato mediando i pixel: serve a togliere la scalettatura dei bordi sottili senza un antialiasing del
	 * motore, che sul render target di una cattura senza storia non ha cosa mediare. L'alfa esce sempre piena.
	 */
	void Downsample(const TArray<FColor>& Source, int32 SourceWidth, int32 SourceHeight, int32 Factor, TArray<FColor>& OutPixels);

	/**
	 * Quanta parte dell'immagine differisce dal fondo (il pixel d'angolo), da 0 a 1. Un'immagine con quasi niente di diverso e' un
	 * fotogramma vuoto o nero: la cattura e' fallita anche se il file si e' scritto.
	 */
	double FractionDifferentFromBackground(const TArray<FColor>& Pixels, int32 Width, int32 Height);

	/** Scrive un PNG. Il file esistente si sovrascrive. */
	bool SavePng(const FString& Path, int32 Width, int32 Height, const TArray<FColor>& Pixels, FString& OutError);
}
