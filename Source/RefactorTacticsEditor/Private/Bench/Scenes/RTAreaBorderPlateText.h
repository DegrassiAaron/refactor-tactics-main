// Il TESTO accanto ai PNG del banco di resa (#4192, Task 12a): che cosa contiene la tavola, per significato e per cella.

#pragma once

#include "CoreMinimal.h"
#include "Bench/Scenes/RTAreaBorderPlateScene.h"

struct FRTPlateBoardFacts;

namespace RTAreaBorderPlates
{
	/** Una cella in forma corta: `(q,r)` sul piano 0, `(q,r,Lk)` sugli altri. */
	FString CellText(const FRTCellId& Cell);

	/**
	 * Il testo accanto ai PNG: che cosa contiene la tavola, per significato e per cella, e che cosa si vede. Le celle, la famiglia, lo
	 * strato e i lati vengono da `Facts`, letti dalla board; `bGameLook` dice se le linee compaiono nell'immagine.
	 */
	FString Describe(const FRTPlateScene& Scene, const FRTPlateBoardFacts& Facts, bool bGameLook);
}
