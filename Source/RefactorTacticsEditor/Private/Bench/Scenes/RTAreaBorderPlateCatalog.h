// Il CATALOGO del banco di resa (#4192, Task 12a): quali tavole si scattano e su quale mappa. Dati puri: non tocca il motore.

#pragma once

#include "CoreMinimal.h"
#include "Bench/Scenes/RTAreaBorderPlateScene.h"

class URTHexMapAsset;

namespace RTAreaBorderPlates
{
	/** Il mezzanino del piano 1 (tavola `F`): un esagono di raggio `MezzanineRadius` sopra la mappa piatta. */
	inline const FRTCellId MezzanineCenter(1, -1, 1);
	inline constexpr int32 MezzanineRadius = 2;

	/**
	 * Il velo delle tavole `E`: la squadra vede le celle con `VeilCoefficientQ * q + VeilCoefficientR * r <= VeilLimit`. Il testo
	 * stampa la regola dalle stesse costanti (`VeilRuleText`) che la scena usa, e non la riscrive.
	 */
	inline constexpr int32 VeilCoefficientQ = 2;
	inline constexpr int32 VeilCoefficientR = 1;
	inline constexpr int32 VeilLimit = 0;
	bool IsVisibleInVeil(const FRTCellId& Cell);
	FString VeilRuleText();

	/**
	 * Le tavole, nell'ordine in cui si scattano. Pura: non tocca il motore. Le scene di controllo (`IsControl`) ci sono solo con
	 * `bControls`: scrivono istanze a mano e non si scattano senza averle chieste.
	 */
	TArray<FRTPlateScene> MakeScenes(bool bControls);

	/** La mappa di prova di una tavola: un esagono pieno di raggio `FlatRadius`, piu' un mezzanino sul piano 1 per `F`. */
	URTHexMapAsset* MakeMap(UObject* Outer, bool bTwoLayers);
}
