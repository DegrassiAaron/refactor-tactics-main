// I CONTROLLI del banco su se' stesso (#4192, Task 12a, giro di correzione 1): una tavola che imposta aree e non le mostra deve FALLIRE,
// col nome dell'area e la causa, e non uscire con exit 0 e un'immagine senza bordi.
//
// Due livelli, perche' il difetto che ha aperto questo giro (il piano delle aree guardato dall'alto scartato dal culling) aveva istanze,
// proxy e mappa di shader a posto e un'immagine senza bordi:
//  - la STRUTTURA: ogni area richiesta ha istanze mostrate, e la famiglia che le porta ha materiale, mappa di shader completa e proxy;
//  - i PIXEL: nella regione delle celle di ogni area esistono pixel del colore che le sue istanze dicono (entro una tolleranza dichiarata).

#pragma once

#include "CoreMinimal.h"

class ARTHexMapActor;
struct FRTPlateBoardFacts;

/** Da dove e' stata scattata un'inquadratura: quanto basta per sapere dove cade nell'immagine un punto del mondo. */
struct FRTPlateViewPose
{
	FVector Location = FVector::ZeroVector;
	FRotator Rotation = FRotator::ZeroRotator;

	/** L'angolo di campo orizzontale. */
	float FovDegrees = 40.f;

	int32 Width = 0;
	int32 Height = 0;
};

namespace RTAreaBorderPlateChecks
{
	/**
	 * Quanto un canale del pixel puo' scostarsi dal colore atteso di un'area. Nell'aspetto neutro il colore a schermo e' quello che il
	 * materiale scrive, senza curva del tonemapper: sulle linee la misura trova il colore della palette tale e quale (scarto zero). La
	 * tolleranza sta sotto lo scarto fra il colore di un'area e il piu' vicino che un cilindro finto o il pavimento possono prendere.
	 */
	inline constexpr int32 ColorTolerance = 16;

	/**
	 * Quanti pixel di quel colore servono nella regione delle celle di un'area perche' si dica che si vede. Misurato sulle tavole del banco:
	 * un'area che si vede ne ha centinaia (una linea sottile di una sola cella, il minimo, ne ha comunque molte volte tanti), e con
	 * il piano delle aree guardato dall'alto, che nessun bordo disegna, nessuna ne ha piu' di una manciata.
	 */
	inline constexpr int32 MinMatchingPixels = 40;

	/**
	 * La struttura: per ogni area richiesta, almeno un'istanza mostrata; per ogni famiglia che le porta, materiale, mappa di shader
	 * completa e proxy di rendering. Aggiunge a `OutErrors` un messaggio per causa, col nome dell'area o della famiglia.
	 */
	void VerifyFamilies(const ARTHexMapActor& Board, const FRTPlateBoardFacts& Facts, TArray<FString>& OutErrors);

	/** Dove cade nell'immagine (in pixel, origine in alto a sinistra) un punto del mondo. Falso se sta dietro la camera. */
	bool ProjectToImage(const FRTPlateViewPose& Pose, const FVector& World, FVector2D& OutPixel);

	/**
	 * I pixel: per ogni area con istanze, quanti pixel della regione delle sue celle hanno il colore atteso. Meno di `MinMatchingPixels`
	 * e' un errore che dice quale area non si vede. `OutDiagnostics` riporta, area per area, quanti ne ha trovati.
	 */
	void VerifyPixels(const ARTHexMapActor& Board, const FRTPlateBoardFacts& Facts, const FRTPlateViewPose& Pose, const TCHAR* ViewName,
		const TArray<FColor>& Pixels, TArray<FString>& OutErrors, FString& OutDiagnostics);
}
