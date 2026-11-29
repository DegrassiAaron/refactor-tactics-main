// La camera del banco di resa (#4192, Task 12a): le due inquadrature di ogni tavola, dove mettere l'occhio perche' la mappa stia nel quadro,
// e i flag di mostra della cattura. Pura matematica e dati: non tocca il mondo.

#pragma once

#include "CoreMinimal.h"
#include "Components/SceneCaptureComponent.h"

namespace RTAreaBorderPlateCamera
{
	/** Un'inquadratura: la fine del nome del file e l'inclinazione. */
	struct FView
	{
		const TCHAR* Suffix;
		float PitchDegrees;
	};

	/** Le due inquadrature di ogni tavola: a picco (`top`) e obliqua a circa 40 gradi (`obl`). */
	TArrayView<const FView> Views();

	/**
	 * Dove mettere la camera perche' `Points` stia nel quadro. L'imbardata e' fissa a -90: l'immagine ha la X del mondo verso destra e
	 * la Y verso il basso, cioe' `q` verso destra e `r` verso il basso, come si disegna una griglia esagonale. Si allontana la camera
	 * lungo l'asse di vista finche' ogni punto entra, con un margine. Falso se non ne trova una.
	 */
	bool Frame(const TArray<FVector>& Points, float PitchDegrees, float HorizontalFovDegrees, float Aspect, FVector& OutLocation, FRotator& OutRotation);

	/** I flag di mostra che la cattura spegne. */
	TArray<FEngineShowFlagsSetting> ShowFlags(bool bGameLook);

	/**
	 * I nomi, fra quelli che `ShowFlags` spegne, che il motore non conosce. Il motore ignora in silenzio un nome sbagliato, e il banco
	 * girerebbe con un flag acceso che crede spento: chi parte controlla questo elenco e, se non e' vuoto, non parte.
	 */
	TArray<FString> UnknownShowFlags(bool bGameLook);
}
