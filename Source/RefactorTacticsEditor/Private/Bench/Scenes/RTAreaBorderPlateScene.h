// Le SCENE del banco di resa delle aree a bordo (#4192, Task 12a): che cosa impostare sull'attore della mappa per ogni tavola.
// Qui non si disegna e non si ha un mondo: le scene sono dati, e `Apply` li consegna ai setter PUBBLICI dell'attore, gli stessi
// che usa il gioco. Se una scena non si ottiene da un setter pubblico, e' un'informazione da riportare, non un accesso da forzare.

#pragma once

#include "CoreMinimal.h"
#include "Map/RTCellId.h"
#include "Map/RTHexCellData.h"

/** Di che squadra e' il cilindro che sta al posto di un'unita': solo il colore, per distinguerle a colpo d'occhio. */
enum class ERTPlateUnitKind : uint8
{
	Friend,
	Enemy,
	Neutral
};

/**
 * Un'unita' finta: un cilindro ritto su una cella, per vedere che cosa i disegni a bordo passano davanti e che cosa dietro.
 *
 * Con `bOnSide` il cilindro sta sul LATO fra `Cell` e `SideToward` (sul punto medio dei due centri), cosi' il suo corpo attraversa
 * la riga di un perimetro che corre su quel lato. Non e' una posizione che il gioco produce (un'unita' sta su una cella): e' una
 * posa del banco, dichiarata nel testo, per far giudicare a chi guarda che cosa passa davanti al corpo e che cosa dietro.
 */
struct FRTPlateUnit
{
	FRTCellId Cell;
	ERTPlateUnitKind Kind = ERTPlateUnitKind::Neutral;
	bool bOnSide = false;
	FRTCellId SideToward;
};

/** Un pannello di bordo (una copertura) sul lato di `Cell` che guarda `Toward`, come lo erige `URTHexCoverLibrary::AddCover`. */
struct FRTPlateWall
{
	FRTCellId Cell;
	FRTCellId Toward;
	ERTHexCoverType Type = ERTHexCoverType::High;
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

	/** I pannelli di bordo della mappa (muri e coperture): stanno sull'asset, e l'attore li posa da solo. Vuoto per le tavole piatte. */
	TArray<FRTPlateWall> Walls;

	/**
	 * Come ci si arriva nel gioco: quali setter l'arbitro delle aree (`RTPlanningOverlayArbiter`, `RTPlanningPreview::Refresh`) e il
	 * controller chiamano insieme per questo stato, e che cosa spengono. Il testo lo stampa tale e quale: dice che la tavola compone
	 * uno stato del gioco e non una combinazione di banco.
	 */
	FString GameState;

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
	 * composizione (tre istanze: lati luminosi rossi e lati sottili verdi dietro le unita', luminosi e sottili gialli davanti). Se queste non
	 * si vedono, la famiglia (mesh, materiale, dati per istanza, profondita') non disegna; se si vedono e le aree no, il difetto sta a monte.
	 * Una scena cosi' NON mostra come disegna il gioco: si scatta solo con `-Controls` e i suoi file portano il prefisso `controllo-`.
	 */
	bool bProbeFamilies = false;

	/** Una scena di controllo scrive istanze a mano: non e' una tavola del gioco. */
	bool IsControl() const { return bProbeFamilies; }

	/** La scena imposta linee (percorso, mira, tiro interrotto): non sono istanze di bordo, e solo l'aspetto `-GameLook` le mostra. */
	bool HasLines() const { return !Path.IsEmpty() || bAttack || bSightBlock; }

	/** `ApplyKnowledgeVeil`: la squadra vede `Visible`, ricorda `Explored`. */
	bool bVeil = false;
	TArray<FRTCellId> Visible;
	TArray<FRTCellId> Explored;
};

namespace RTAreaBorderPlates
{
	/** Il raggio della mappa a un piano su cui stanno tutte le tavole tranne `F`. */
	inline constexpr int32 FlatRadius = 5;

	/** Il colore del cilindro finto: lo legge chi lo disegna (`Stage`) e il testo lo nomina con `UnitKindText`, dalla stessa funzione. */
	FLinearColor UnitColor(ERTPlateUnitKind Kind);

	/** Come il testo chiama quel cilindro: dice che cosa si vede, e il neutro e' un grigio medio che non si confonde col cursore bianco. */
	const TCHAR* UnitKindText(ERTPlateUnitKind Kind);
}
