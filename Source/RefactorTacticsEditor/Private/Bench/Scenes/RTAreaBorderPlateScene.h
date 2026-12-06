// Le SCENE del banco di resa delle aree a bordo (#4192, Task 12a): che cosa impostare sull'attore della mappa per ogni tavola.
// Qui non si disegna e non si ha un mondo: le scene sono dati, e `Apply` li consegna ai setter PUBBLICI dell'attore, gli stessi
// che usa il gioco. Se una scena non si ottiene da un setter pubblico, e' un'informazione da riportare, non un accesso da forzare.

#pragma once

#include "CoreMinimal.h"
#include "Map/Overlay/RTMovementFan.h"
#include "Map/RTCellId.h"
#include "Map/RTHexCellData.h"

namespace RTAreaBorderPlates
{
	/** Il raggio dell'esagono del piano 0 su cui stanno le tavole, salvo quelle che chiedono un `MapRadius` loro. */
	inline constexpr int32 FlatRadius = 5;
}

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

	/**
	 * Il raggio dell'esagono del piano 0. Le tavole delle fasce (`M`) lo allargano: le fasce annidate attorno a un'unita' al centro, dal
	 * silenzioso all'anello oltre il residuo, arrivano a distanza 6, e su `FlatRadius` l'ultima non ci starebbe. Le loro aree si compongono
	 * con `PlateSceneBand` e `PlateSceneDisk`, che leggono questo raggio dalla scena.
	 */
	int32 MapRadius = RTAreaBorderPlates::FlatRadius;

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

	/** `SetPreviewReachableCells`: il ventaglio a due fasce, `Move` (`Reachable`) e `Unpaid` (`OverBudget`). */
	TArray<FRTCellId> Reachable;
	TArray<FRTCellId> OverBudget;

	/**
	 * Le fasce del ventaglio oltre `Move` e `Unpaid` (#4199): il silenzioso, la corsa e i tratti in piu'. Se una non e' vuota, `Apply`
	 * costruisce il ventaglio intero dalle liste di tutte le fasce (`CellsOfBand`) e lo da' a `SetPreviewMovementFan`, il setter che usa il
	 * gioco; `Reachable` resta la fascia `Move` e `OverBudget` la `Unpaid`. `ReachableChained` sono i tratti in piu' secondo, quarto...;
	 * `ReachableChainedAlt` il terzo, il quinto...
	 */
	TArray<FRTCellId> ReachableSilent;
	TArray<FRTCellId> ReachableRun;
	TArray<FRTCellId> ReachableChained;
	TArray<FRTCellId> ReachableChainedAlt;

	/**
	 * Che cosa la tavola dice dei tratti in piu': corsa (vero) o movimento, con la corsa negata. `Apply` lo da' al ventaglio, e i fatti
	 * attendono questo valore, non quello che la board riporta: chi e' sotto prova non fornisce la propria attesa. Se la board ne riporta un
	 * altro, la tavola fallisce.
	 */
	bool bChainedIsRun = true;

	/** Il ventaglio ha una fascia di #4199 (silenzioso, corsa, tratti in piu'), e non solo le due di prima. */
	bool HasMovementBands() const
	{
		return !ReachableSilent.IsEmpty() || !ReachableRun.IsEmpty() || !ReachableChained.IsEmpty() || !ReachableChainedAlt.IsEmpty();
	}

	/** Le celle che la tavola da' alla fascia `Band`: la sola tabella fra le liste e le fasce. `Count` non e' una fascia ed esce vuota. */
	const TArray<FRTCellId>& CellsOfBand(const ERTMoveBand Band) const
	{
		switch (Band)
		{
		case ERTMoveBand::Silent:     return ReachableSilent;
		case ERTMoveBand::Move:       return Reachable;
		case ERTMoveBand::Run:        return ReachableRun;
		case ERTMoveBand::Chained:    return ReachableChained;
		case ERTMoveBand::ChainedAlt: return ReachableChainedAlt;
		case ERTMoveBand::Unpaid:     return OverBudget;
		case ERTMoveBand::Count:      break;
		}
		static const TArray<FRTCellId> NoCells;
		return NoCells;
	}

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
	 * `SetPreviewHoverHit` (#3512): le celle che l'azione armata colpirebbe sul bersaglio sotto il cursore, fra loro quelle con un alleato
	 * dentro, e se l'area e' una previsione (bersaglio unita', o origine da uno scatto pianificato: `RTHoverTarget::IsPredicted`). E' un
	 * dato suo della board, accanto all'area del bersaglio dichiarato (`Hit`) e non al suo posto: le due possono stare insieme (`N3`).
	 */
	TArray<FRTCellId> HoverHit;
	TArray<FRTCellId> HoverHitAllies;
	bool bHoverHitPredicted = false;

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
	/**
	 * Come il testo chiama la fascia `Band`: il nome della sua riga nei fatti e nel testo, e di dove manca una cella. `Move` e `Unpaid`
	 * tengono i nomi che avevano le due liste del ventaglio prima della divisione.
	 */
	inline const TCHAR* BandText(const ERTMoveBand Band)
	{
		switch (Band)
		{
		case ERTMoveBand::Silent:     return TEXT("silenzioso");
		case ERTMoveBand::Move:       return TEXT("raggiungibili");
		case ERTMoveBand::Run:        return TEXT("corsa");
		case ERTMoveBand::Chained:    return TEXT("tratti in piu' (secondo, quarto...)");
		case ERTMoveBand::ChainedAlt: return TEXT("tratti in piu' (terzo, quinto...)");
		case ERTMoveBand::Unpaid:     return TEXT("oltre il residuo");
		case ERTMoveBand::Count:      break;
		}
		return TEXT("?");
	}

	/** Il colore del cilindro finto: lo legge chi lo disegna (`Stage`) e il testo lo nomina con `UnitKindText`, dalla stessa funzione. */
	FLinearColor UnitColor(ERTPlateUnitKind Kind);

	/** Come il testo chiama quel cilindro: dice che cosa si vede, e il neutro e' un grigio medio che non si confonde col cursore bianco. */
	const TCHAR* UnitKindText(ERTPlateUnitKind Kind);
}
