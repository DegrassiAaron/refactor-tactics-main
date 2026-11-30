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

	/**
	 * Le tavole che compongono uno stato del gioco in cui i segni si contendono lo schermo (la mira, la skill in hover, i muri sul
	 * perimetro), in `RTAreaBorderPlateCatalogGame.cpp`: ognuna dice in `GameState` quali setter il gioco chiama insieme.
	 */
	void AddGameStateScenes(TArray<FRTPlateScene>& Scenes);

	/**
	 * Le tavole del ventaglio diviso in fasce (#4199), in `RTAreaBorderPlateCatalogGame.cpp`: le fasce annidate, dal silenzioso all'anello
	 * oltre il residuo (`M1`), le stesse col tasto (`M2`), lo Sneak dichiarato (`M3`). Stanno su una mappa piu' larga (`MapRadius`)
	 * perche' le fasce ci stiano tutte.
	 */
	void AddMovementBandScenes(TArray<FRTPlateScene>& Scenes);

	/**
	 * Le tavole dell'area sotto il cursore (#3512), in `RTAreaBorderPlateCatalogGame.cpp`: un'azione ad area armata col cursore su una cella
	 * (`N1`), un'azione a linea col cursore su un nemico (`N2`), e un'azione gia' dichiarata insieme a un'altra armata in hover, con le due
	 * aree che si sovrappongono (`N3`).
	 */
	void AddHoverAreaScenes(TArray<FRTPlateScene>& Scenes);

	/** Il testo di `GameState` per l'attacco pianificato con l'azione armata: lo stesso per `C1`, `C2` e `J`. */
	FString AimGameStateText();

	/**
	 * La mappa di prova di una tavola: un esagono pieno di raggio `Scene.MapRadius`, piu' un mezzanino sul piano 1 per `F`, piu' i pannelli
	 * di bordo di `Scene.Walls` (eretti da `URTHexCoverLibrary::AddCover`, la via del gioco). Nullo se la mappa non nasce o se un muro
	 * e' rifiutato (cella assente, lato non adiacente, bordo gia' riparato).
	 */
	URTHexMapAsset* MakeMap(UObject* Outer, const FRTPlateScene& Scene);
}
