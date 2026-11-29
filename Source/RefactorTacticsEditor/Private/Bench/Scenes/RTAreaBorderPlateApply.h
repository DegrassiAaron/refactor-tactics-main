// L'APPLICAZIONE di una tavola alla board (#4192, Task 12a): consegna la scena ai setter PUBBLICI dell'attore, gli stessi che usa il gioco.

#pragma once

#include "CoreMinimal.h"
#include "Bench/Scenes/RTAreaBorderPlateScene.h"

class ARTHexMapActor;

namespace RTAreaBorderPlates
{
	/** Consegna la tavola ai setter pubblici di `Board`, che deve avere gia' la mappa di `MakeMap`. */
	void Apply(ARTHexMapActor& Board, const FRTPlateScene& Scene);

	/**
	 * Ogni cella che la tavola nomina esiste nella mappa di `Board`? Le celle che mancano si elencano in `OutMissing`: un'area su una
	 * cella che la mappa non ha sparirebbe in silenzio, e la tavola direbbe il falso.
	 */
	bool AllCellsExist(const ARTHexMapActor& Board, const FRTPlateScene& Scene, TArray<FString>& OutMissing);

	/** Il rosso dei nemici che il presenter del velo da' a ogni arco. */
	FColor EnemyArcColor();
}
