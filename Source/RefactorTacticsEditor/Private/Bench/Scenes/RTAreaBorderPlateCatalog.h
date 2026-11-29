// Il CATALOGO del banco di resa (#4192, Task 12a): quali tavole si scattano e su quale mappa. Dati puri: non tocca il motore.

#pragma once

#include "CoreMinimal.h"
#include "Bench/Scenes/RTAreaBorderPlateScene.h"

class URTHexMapAsset;

namespace RTAreaBorderPlates
{
	/** Tutte le tavole, nell'ordine in cui si scattano. Pura: non tocca il motore. */
	TArray<FRTPlateScene> MakeScenes();

	/** La mappa di prova di una tavola: un esagono pieno di raggio `FlatRadius`, piu' un mezzanino sul piano 1 per `F`. */
	URTHexMapAsset* MakeMap(UObject* Outer, bool bTwoLayers);
}
