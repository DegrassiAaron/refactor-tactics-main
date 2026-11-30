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

/**
 * Una cella che l'area del bersaglio dichiarato e quella sotto il cursore hanno in comune (#3512, `N3`): che cosa vi attende la regola
 * della contesa del compositore e che cosa la board vi mostra.
 */
struct FRTPlateSharedCellFact
{
	FRTCellId Cell;

	/** Il significato della cella in ciascuna delle due aree, come la board le riporta: `FriendlyFire` fra le alleate, `Attack` altrimenti. */
	ERTOverlayMeaning Declared = ERTOverlayMeaning::Attack;
	ERTOverlayMeaning Hover = ERTOverlayMeaning::Attack;

	/** Chi la vince per la regola (priorita' della palette, poi l'ordine degli slot), e il colore sRGB che la regola vi attende. */
	bool bDeclaredWins = true;
	FColor Expected = FColor::White;

	/** Le istanze che le due famiglie mostrano sulla cella negli strati delle due aree: la regola ne attende una, del colore atteso. */
	TArray<FRTAreaBorderInstance> Shown;
};

/** L'area sotto il cursore (#3512) come la board la riporta: un dato suo, accanto a quello del bersaglio dichiarato. */
struct FRTPlateHoverFacts
{
	/** `GetPreviewHoverHitArea` e `GetPreviewHoverAllyArea`: le colpite e le alleate. */
	TArray<FRTCellId> Hit;
	TArray<FRTCellId> Allies;

	/** La certezza che la board tiene per le colpite. La composizione oggi non la legge: nessun pixel la mostra. */
	ERTOverlayCertainty Certainty = ERTOverlayCertainty::Confirmed;

	/** Le colpite del bersaglio dichiarato che la board riporta, fra quelle che la tavola ha chiesto (la board risponde cella per cella). */
	TArray<FRTCellId> DeclaredHit;

	/** Le celle in comune fra le due aree, in ordine `StableLess`. Vuoto se una delle due manca o se non si toccano. */
	TArray<FRTPlateSharedCellFact> Shared;
};

struct FRTPlateBoardFacts
{
	TArray<FRTPlateAreaFact> Areas;

	/** L'area sotto il cursore e le celle che divide con quella del bersaglio dichiarato. */
	FRTPlateHoverFacts Hover;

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
