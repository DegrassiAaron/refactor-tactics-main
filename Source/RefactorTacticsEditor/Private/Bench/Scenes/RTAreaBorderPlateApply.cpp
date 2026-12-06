#include "Bench/Scenes/RTAreaBorderPlateApply.h"

#include "Bench/Scenes/RTAreaBorderPlateText.h"
#include "Map/Actor/RTHexMapActor.h"
#include "Map/Actor/RTOverlayArea.h"
#include "Map/Overlay/RTAreaBorderComponent.h"
#include "Map/Overlay/RTAreaBorderTypes.h"
#include "Map/RTHexLibrary.h"
#include "Map/RTHexMapAsset.h"
#include "Perception/RTEnemyArcLibrary.h"
#include "Perception/RTTeamKnowledge.h"

FColor RTAreaBorderPlates::EnemyArcColor()
{
	// Il rosso dei nemici che il presenter del velo da' a ogni arco (`URTKnowledgeVeilPresenter::PresentEnemyArcs`).
	return FLinearColor(1.00f, 0.20f, 0.15f).ToFColor(/*bSRGB=*/ true);
}

void RTAreaBorderPlates::Apply(ARTHexMapActor& Board, const FRTPlateScene& Scene)
{
	// Il velo per primo: e' lo stato della board, e le aree si posano sopra. Il primo velo e' uno scatto, senza dissolvenza.
	if (Scene.bVeil)
	{
		FRTTeamKnowledge Knowledge;
		Knowledge.TeamId = 0;
		Knowledge.TurnNumber = 1;
		Knowledge.VisibleCells = Scene.Visible;
		Knowledge.ExploredCells = Scene.Explored;
		Board.ApplyKnowledgeVeil(Knowledge);
	}
	if (Scene.bTwoLayers)
	{
		// Come fa il controller quando i piani sono due: quello attivo pieno, gli altri col trattamento di D-501.
		Board.SyncActiveLayerPresentation(0);
	}

	if (Scene.HasMovementBands())
	{
		// Il ventaglio diviso, come lo posa il gioco (`RTPlanningPreview::Refresh`): ogni lista nella sua fascia, nell'ordine delle fasce.
		// I costi restano `INDEX_NONE`: la board non li disegna, li legge l'HUD, che il banco non ha.
		FRTMovementFan Fan;
		for (int32 Index = 0; Index < static_cast<int32>(ERTMoveBand::Count); ++Index)
		{
			const ERTMoveBand Band = static_cast<ERTMoveBand>(Index);
			for (const FRTCellId& Cell : Scene.CellsOfBand(Band))
			{
				Fan.Add(Band, Cell);
			}
		}
		Fan.bChainedIsRun = Scene.bChainedIsRun;
		Board.SetPreviewMovementFan(Fan);
	}
	else
	{
		Board.SetPreviewReachableCells(Scene.Reachable, Scene.OverBudget);
	}
	Board.SetPreviewRangeCells(Scene.Range);
	Board.SetPreviewFocusAreas(Scene.FocusNormal, Scene.FocusRunOnly);
	Board.SetPreviewSkillRange(Scene.SkillFree, Scene.SkillBlocked, Scene.SkillUnverdicted);
	Board.SetPreviewHitCells(Scene.Hit, Scene.HitAllies);
	Board.SetPreviewPath(Scene.Path);
	Board.SetPreviewAttack(Scene.AttackOrigin, Scene.AttackAim, Scene.bAttack, /*bOriginPredicted=*/ false);
	Board.SetPreviewSightBlock(Scene.bSightBlock, Scene.SightFrom, Scene.SightBlockedAt);
	Board.SetHoveredCell(Scene.Hover, Scene.bHover);
	// L'area sotto il cursore (#3512) la scrive l'arbitro delle aree dopo il ramo del piano, e quindi dopo il cursore, che il controller
	// posa prima di aggiornare le aree: in due slot suoi, che non toccano quelli del bersaglio dichiarato.
	Board.SetPreviewHoverHit(Scene.HoverHit, Scene.HoverHitAllies, Scene.bHoverHitPredicted);

	if (Scene.bEnemyArc)
	{
		// L'arco come lo costruisce il gioco: chi guarda vede il nemico, e conosce tutto il terreno.
		TArray<FRTCellId> Everything;
		for (int32 I = 0; I < Board.NumInstanceCells(); ++I)
		{
			Everything.Add(Board.CellForInstance(I));
		}
		FRTTeamKnowledge Viewer;
		Viewer.TeamId = 0;
		Viewer.VisibleCells = Everything;
		Viewer.ExploredCells = Everything;

		FRTEnemyForArc Enemy;
		Enemy.Cell = Scene.EnemyCell;
		Enemy.Facing = Scene.EnemyFacing;
		Enemy.VisionRange = Scene.EnemyVisionRange;
		Enemy.TeamId = 1;
		Enemy.Color = EnemyArcColor();
		Board.SetEnemyArcs(URTEnemyArcLibrary::ArcsOfEnemiesInView(Board.MapAsset, Viewer, { Enemy }));
		Board.SetEnemyArcFocus(Scene.EnemyCell, /*bHasHover=*/ true, FRTCellId(), /*bHasInspected=*/ false);
	}
	else
	{
		Board.SetEnemyArcs(TMap<FRTCellId, FRTEnemyArcView>());
		Board.SetEnemyArcFocus(FRTCellId(), false, FRTCellId(), false);
	}

	Board.SetAllHexBordersShown(Scene.bAllBorders);

	if (Scene.bProbeFamilies)
	{
		// Tre istanze a mano: lati luminosi (rosso, dietro), lati sottili (verde, dietro), tutti e due (giallo, davanti, su una unita'). Il giallo
		// non e' il colore di nessun cilindro finto: il controllo dei pixel non deve scambiarlo per l'unita' che sta sulla sua cella.
		const auto Pose = [&Board](const FRTCellId& Cell, const ERTAreaBorderLayer Layer, FTransform& Out)
		{
			return Board.PoseAreaBorderCell(Cell, Layer, Out);
		};
		const auto Make = [](const FRTCellId& Cell, const FLinearColor& Color, const uint8 Glow, const uint8 Thin, const bool bFront)
		{
			FRTAreaBorderInstance Instance;
			Instance.Cell = Cell;
			Instance.Color = Color;
			Instance.GlowMask = Glow;
			Instance.ThinMask = Thin;
			Instance.bFront = bFront;
			return Instance;
		};
		Board.GetAreaBorderFamily(/*bFront=*/ false)->Show(
			{ Make(FRTCellId(-2, 0), FLinearColor(1.f, 0.f, 0.f), 63, 0, false), Make(FRTCellId(0, 0), FLinearColor(0.f, 1.f, 0.f), 0, 63, false) }, Pose);
		Board.GetAreaBorderFamily(/*bFront=*/ true)->Show({ Make(FRTCellId(2, 0), FLinearColor(1.f, 0.85f, 0.f), 63, 63, true) }, Pose);
	}
}

bool RTAreaBorderPlates::AllCellsExist(const ARTHexMapActor& Board, const FRTPlateScene& Scene, TArray<FString>& OutMissing)
{
	OutMissing.Reset();
	const URTHexMapAsset* Map = Board.MapAsset;
	const auto Check = [&](const FRTCellId& Cell, const TCHAR* Where)
	{
		if (!Map || !Map->FindCell(Cell))
		{
			OutMissing.Add(FString::Printf(TEXT("%s %s"), Where, *CellText(Cell)));
		}
	};
	const auto CheckAll = [&](const TArray<FRTCellId>& Cells, const TCHAR* Where)
	{
		for (const FRTCellId& Cell : Cells)
		{
			Check(Cell, Where);
		}
	};

	for (int32 Index = 0; Index < static_cast<int32>(ERTMoveBand::Count); ++Index)
	{
		const ERTMoveBand Band = static_cast<ERTMoveBand>(Index);
		CheckAll(Scene.CellsOfBand(Band), BandText(Band));
	}
	CheckAll(Scene.Range, TEXT("portata armata"));
	CheckAll(Scene.FocusNormal, TEXT("fuoco normale"));
	CheckAll(Scene.FocusRunOnly, TEXT("fuoco di corsa"));
	CheckAll(Scene.SkillFree, TEXT("portata libera"));
	CheckAll(Scene.SkillBlocked, TEXT("portata bloccata"));
	CheckAll(Scene.SkillUnverdicted, TEXT("portata senza verdetto"));
	CheckAll(Scene.Hit, TEXT("colpite"));
	CheckAll(Scene.HitAllies, TEXT("alleate colpite"));
	CheckAll(Scene.HoverHit, TEXT("colpite sotto il cursore"));
	CheckAll(Scene.HoverHitAllies, TEXT("alleate sotto il cursore"));
	CheckAll(Scene.Path, TEXT("percorso"));
	CheckAll(Scene.Visible, TEXT("in vista"));
	CheckAll(Scene.Explored, TEXT("ricordate"));
	for (const FRTPlateUnit& Unit : Scene.Units)
	{
		Check(Unit.Cell, TEXT("unita'"));
		if (Unit.bOnSide)
		{
			Check(Unit.SideToward, TEXT("unita', cella dall'altra parte del lato"));
		}
	}
	if (Scene.bAttack)
	{
		Check(Scene.AttackOrigin, TEXT("origine"));
		Check(Scene.AttackAim, TEXT("mira"));
	}
	if (Scene.bSightBlock)
	{
		Check(Scene.SightFrom, TEXT("tiro, partenza"));
		Check(Scene.SightBlockedAt, TEXT("tiro, blocco"));
	}
	if (Scene.bHover)
	{
		Check(Scene.Hover, TEXT("cursore"));
	}
	if (Scene.bEnemyArc)
	{
		Check(Scene.EnemyCell, TEXT("nemico a fuoco"));
	}

	// Un percorso e' una catena di celle adiacenti: un salto direbbe una polilinea che non e' un percorso.
	for (int32 I = 1; I < Scene.Path.Num(); ++I)
	{
		if (URTHexLibrary::HexDistance(Scene.Path[I - 1], Scene.Path[I]) != 1)
		{
			OutMissing.Add(FString::Printf(TEXT("percorso non contiguo fra %s e %s"), *CellText(Scene.Path[I - 1]),
				*CellText(Scene.Path[I])));
		}
	}
	return OutMissing.IsEmpty();
}
