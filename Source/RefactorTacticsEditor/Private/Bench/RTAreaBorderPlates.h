// Le SCENE del banco di resa delle aree a bordo (#4192, Task 12a): che cosa impostare sull'attore della mappa per ogni tavola.
// Qui non si disegna e non si ha un mondo: le scene sono dati, e `Apply` li consegna ai setter PUBBLICI dell'attore, gli stessi
// che usa il gioco. Se una scena non si ottiene da un setter pubblico, e' un'informazione da riportare, non un accesso da forzare.

#pragma once

#include "CoreMinimal.h"
#include "Map/RTCellId.h"

class ARTHexMapActor;
class URTHexMapAsset;

/** Di che squadra e' il cilindro che sta al posto di un'unita': solo il colore, per distinguerle a colpo d'occhio. */
enum class ERTPlateUnitKind : uint8
{
	Friend,
	Enemy,
	Neutral
};

/** Un'unita' finta: un cilindro ritto su una cella, per vedere che cosa i disegni a bordo passano davanti e che cosa dietro. */
struct FRTPlateUnit
{
	FRTCellId Cell;
	ERTPlateUnitKind Kind = ERTPlateUnitKind::Neutral;
};

/**
 * Una tavola: la mappa su cui si posa, le unita' finte, e ogni argomento dei setter pubblici dell'attore. Un insieme vuoto o un
 * `b...` falso spegne quel setter, come fa il gioco quando non c'e' nulla da mostrare.
 */
struct FRTPlateScene
{
	/** La sigla della tavola (`A`, `C1`): anche l'inizio del nome dei file. */
	FString Id;

	/** Il resto del nome dei file, senza spazi. */
	FString Slug;

	/** Una riga: che cosa la tavola prova. */
	FString Title;

	/** Due piani (`F`) o uno solo. */
	bool bTwoLayers = false;

	TArray<FRTPlateUnit> Units;

	// --- I setter pubblici dell'attore, nell'ordine in cui il gioco li chiama ---

	/** `SetPreviewReachableCells`. */
	TArray<FRTCellId> Reachable;
	TArray<FRTCellId> OverBudget;

	/** `SetPreviewRangeCells`: la portata dell'azione armata. */
	TArray<FRTCellId> Range;

	/** `SetPreviewFocusAreas`: le due aree del nemico a fuoco. */
	TArray<FRTCellId> FocusNormal;
	TArray<FRTCellId> FocusRunOnly;

	/** `SetPreviewSkillRange`: i tre stati della portata in hover. */
	TArray<FRTCellId> SkillFree;
	TArray<FRTCellId> SkillBlocked;
	TArray<FRTCellId> SkillUnverdicted;

	/** `SetPreviewHitCells`: le colpite, e fra loro quelle con un alleato dentro. */
	TArray<FRTCellId> Hit;
	TArray<FRTCellId> HitAllies;

	/** `SetPreviewPath`. */
	TArray<FRTCellId> Path;

	/** `SetPreviewAttack`: l'origine e la mira. */
	bool bAttack = false;
	FRTCellId AttackOrigin;
	FRTCellId AttackAim;

	/** `SetPreviewSightBlock`. */
	bool bSightBlock = false;
	FRTCellId SightFrom;
	FRTCellId SightBlockedAt;

	/** `SetHoveredCell`. */
	bool bHover = false;
	FRTCellId Hover;

	/**
	 * `SetEnemyArcs` + `SetEnemyArcFocus`: il nemico a fuoco. L'arco si calcola come lo calcola il gioco
	 * (`URTEnemyArcLibrary::ArcsOfEnemiesInView`) da dove sta, dove guarda e quanto vede, non si scrive a mano.
	 */
	bool bEnemyArc = false;
	FRTCellId EnemyCell;
	ERTHexDirection EnemyFacing = ERTHexDirection::E;
	int32 EnemyVisionRange = 4;

	/** `SetAllHexBordersShown`: il tasto tenuto. */
	bool bAllBorders = false;

	/**
	 * Il controllo positivo delle famiglie: istanze posate a mano con `URTAreaBorderComponent::Show`, saltando il presentatore e la
	 * composizione (tre istanze: lati luminosi rossi e lati sottili verdi dietro le unita', luminosi e sottili blu davanti). Se queste non
	 * si vedono, la famiglia (mesh, materiale, dati per istanza, profondita') non disegna; se si vedono e le aree no, il difetto sta a monte.
	 */
	bool bProbeFamilies = false;

	/** Nella prova: la famiglia dietro usa il piano del motore (`/Engine/BasicShapes/Plane`, rivolto in su) invece della mesh delle aree. */
	bool bProbeEnginePlane = false;

	/** Nella prova: le istanze si posano con la scala Y negativa: specchia il piano e ne inverte il verso (con i sei lati accesi la forma resta la stessa). */
	bool bProbeMirroredPose = false;

	/** `ApplyKnowledgeVeil`: la squadra vede `Visible`, ricorda `Explored`. */
	bool bVeil = false;
	TArray<FRTCellId> Visible;
	TArray<FRTCellId> Explored;
};

namespace RTAreaBorderPlates
{
	/** Il raggio della mappa a un piano su cui stanno tutte le tavole tranne `F`. */
	inline constexpr int32 FlatRadius = 5;

	/** Tutte le tavole, nell'ordine in cui si scattano. Pura: non tocca il motore. */
	TArray<FRTPlateScene> MakeScenes();

	/** La mappa di prova di una tavola: un esagono pieno di raggio `FlatRadius`, piu' un mezzanino sul piano 1 per `F`. */
	URTHexMapAsset* MakeMap(UObject* Outer, bool bTwoLayers);

	/** Consegna la tavola ai setter pubblici di `Board`, che deve avere gia' la mappa di `MakeMap`. */
	void Apply(ARTHexMapActor& Board, const FRTPlateScene& Scene);

	/**
	 * Ogni cella che la tavola nomina esiste nella mappa di `Board`? Le celle che mancano si elencano in `OutMissing`: un'area su una
	 * cella che la mappa non ha sparirebbe in silenzio, e la tavola direbbe il falso.
	 */
	bool AllCellsExist(const ARTHexMapActor& Board, const FRTPlateScene& Scene, TArray<FString>& OutMissing);

	/** Una cella in forma corta: `(q,r)` sul piano 0, `(q,r,Lk)` sugli altri. */
	FString CellText(const FRTCellId& Cell);

	/** Il rosso dei nemici che il presenter del velo da' a ogni arco. */
	FColor EnemyArcColor();

	/** Il testo accanto ai PNG: che cosa contiene la tavola, per significato e per cella, e che cosa dovrebbe vedersi. */
	FString Describe(const FRTPlateScene& Scene);
}
