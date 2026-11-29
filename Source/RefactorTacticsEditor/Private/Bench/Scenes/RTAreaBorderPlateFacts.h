// I FATTI della board (#4192, Task 12a, giro di correzione 1): tutto cio' che il testo di una tavola afferma sulla board si legge DALLA
// BOARD dopo averla impostata, non da una tabella del banco. Le celle di ogni area, dai getter pubblici dell'attore; la famiglia, il
// colore, lo strato e i lati, dalle istanze che le due famiglie mostrano davvero (`GetShown`). Se il banco ricalcolasse, prima o poi
// divergerebbe dal gioco, e la tavola direbbe il falso.
//
// Qui non si disegna e non si ha un mondo: si legge una board gia' impostata.

#pragma once

#include "CoreMinimal.h"
#include "Bench/Scenes/RTAreaBorderPlateScene.h"
#include "Map/Actor/RTOverlayArea.h"
#include "Map/Overlay/RTAreaBorderTypes.h"
#include "Map/RTHexCellData.h"

class ARTHexMapActor;

/** Un'area della tavola, com'e' sulla board: le celle richieste e riportate, e le istanze mostrate che le appartengono. */
struct FRTPlateAreaFact
{
	/** Come il testo la chiama (`raggiungibili`, `cursore`). */
	FString Label;

	ERTOverlayMeaning Meaning = ERTOverlayMeaning::Movement;

	/** Il colore sRGB che le sue istanze devono avere: quello della palette, o quello che il presenter del velo da' all'arco. */
	FColor Color = FColor::White;

	/** Le celle che la tavola ha dato ai setter. */
	TArray<FRTCellId> Requested;

	/** Le celle che la board riporta (i getter pubblici dell'attore). */
	TArray<FRTCellId> Reported;

	/** Falso per il percorso: la board ne dice solo quante sono, e `Reported` ripete `Requested` se il conto torna. */
	bool bCellsKnown = true;

	/** La fascia del ventaglio di movimento, se la riga e' una delle sue: il testo legge da qui quale fascia accende i lati fra due. */
	TOptional<ERTMoveBand> Band;

	/** Le istanze mostrate dalle due famiglie che hanno il colore dell'area e stanno su una sua cella. */
	TArray<FRTAreaBorderInstance> Instances;
};

/** Un pannello di bordo come l'asset della mappa lo dichiara (una copertura): la cella, il suo lato e quella dall'altra parte. */
struct FRTPlateWallFact
{
	FRTCellId Cell;
	ERTHexDirection Edge = ERTHexDirection::E;
	FRTCellId Toward;
	ERTHexCoverType Type = ERTHexCoverType::None;
};

struct FRTPlateBoardFacts
{
	TArray<FRTPlateAreaFact> Areas;

	/** I pannelli di bordo che l'asset della mappa dichiara, e quante istanze di pannello l'attore ne ha posato (`EdgeFeatures`). */
	TArray<FRTPlateWallFact> Walls;
	int32 PanelInstances = 0;

	/** Tutte le istanze mostrate, per famiglia. */
	TArray<FRTAreaBorderInstance> Behind;
	TArray<FRTAreaBorderInstance> Front;

	/** Le istanze mostrate che nessuna area della tavola spiega. */
	TArray<FRTAreaBorderInstance> Unclaimed;

	/** Dove cio' che la tavola ha richiesto e cio' che la board riporta non coincidono. */
	TArray<FString> Mismatches;
};

namespace RTAreaBorderPlates
{
	/**
	 * Legge la board dopo `Apply`. Per una scena di controllo (istanze a mano) non ci sono aree richieste: ogni istanza mostrata diventa la
	 * sua area, e non c'e' nulla da confrontare con i getter.
	 */
	FRTPlateBoardFacts ReadBoard(const ARTHexMapActor& Board, const FRTPlateScene& Scene);

	/** Il colore sRGB di un'istanza (e' lineare: lo si riporta a sRGB per leggerlo e confrontarlo con i pixel). */
	FColor InstanceColor(const FRTAreaBorderInstance& Instance);

	/** Il nome dello strato di un'istanza. */
	const TCHAR* LayerText(ERTAreaBorderLayer Layer);
}
