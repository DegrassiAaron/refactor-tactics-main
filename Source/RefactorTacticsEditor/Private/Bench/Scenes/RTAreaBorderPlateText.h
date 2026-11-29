// Il TESTO accanto ai PNG del banco di resa (#4192, Task 12a): che cosa contiene la tavola, per significato e per cella.

#pragma once

#include "CoreMinimal.h"
#include "Bench/Scenes/RTAreaBorderPlateScene.h"

namespace RTAreaBorderPlates
{
	/** Una cella in forma corta: `(q,r)` sul piano 0, `(q,r,Lk)` sugli altri. */
	FString CellText(const FRTCellId& Cell);

	/** Il testo accanto ai PNG: che cosa contiene la tavola, per significato e per cella, e che cosa dovrebbe vedersi. */
	FString Describe(const FRTPlateScene& Scene);
}
