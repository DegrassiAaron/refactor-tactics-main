#include "Bench/RTAreaBorderPlates.h"

#include "Map/Actor/RTHexMapActor.h"
#include "Map/Actor/RTOverlayArea.h"
#include "Map/Actor/RTOverlayPalette.h"
#include "Map/Overlay/RTAreaBorderComponent.h"
#include "Map/Overlay/RTAreaBorderTypes.h"
#include "Map/RTHexCellData.h"
#include "Map/RTHexLibrary.h"
#include "Map/RTHexMapAsset.h"
#include "Perception/RTEnemyArcLibrary.h"
#include "Perception/RTTeamKnowledge.h"
#include "Turn/Format/RTMatchSetupLibrary.h"

namespace
{
	/** Il mezzanino del piano 1 (tavola `F`): un esagono di raggio 2 sopra la mappa piatta. */
	const FRTCellId PlateMezzanineCenter(1, -1, 1);
	constexpr int32 PlateMezzanineRadius = 2;

	/** La cella esiste nella mappa di `MakeMap`? Il piano 0 e' l'esagono pieno, il piano 1 (se c'e') il mezzanino. */
	bool PlateInMap(const FRTCellId& Cell, const bool bTwoLayers)
	{
		if (Cell.Layer == 0)
		{
			return URTHexLibrary::HexDistance(FRTCellId(0, 0, 0), Cell) <= RTAreaBorderPlates::FlatRadius;
		}
		return bTwoLayers && Cell.Layer == 1 && URTHexLibrary::HexDistance(PlateMezzanineCenter, Cell) <= PlateMezzanineRadius;
	}

	/** Le celle a distanza da `Min` a `Max` da `Center` (sul suo piano) che la mappa ha: un anello, un disco se `Min` e' 0. */
	TArray<FRTCellId> PlateBand(const FRTCellId& Center, const int32 Min, const int32 Max, const bool bTwoLayers = false)
	{
		TArray<FRTCellId> Out;
		for (const FRTCellId& Cell : URTHexLibrary::HexArea(Center, Max))
		{
			if (URTHexLibrary::HexDistance(Center, Cell) >= Min && PlateInMap(Cell, bTwoLayers))
			{
				Out.Add(Cell);
			}
		}
		Out.Sort([](const FRTCellId& A, const FRTCellId& B) { return URTHexLibrary::StableLess(A, B); });
		return Out;
	}

	TArray<FRTCellId> PlateDisk(const FRTCellId& Center, const int32 Radius, const bool bTwoLayers = false)
	{
		return PlateBand(Center, 0, Radius, bTwoLayers);
	}

	TArray<FRTCellId> PlateUnion(const TArray<FRTCellId>& A, const TArray<FRTCellId>& B)
	{
		TArray<FRTCellId> Out = A;
		Out.Append(B);
		return Out;
	}

	FRTPlateScene PlateNew(const TCHAR* Id, const TCHAR* Slug, const TCHAR* Title)
	{
		FRTPlateScene Scene;
		Scene.Id = Id;
		Scene.Slug = Slug;
		Scene.Title = Title;
		return Scene;
	}

}

TArray<FRTPlateScene> RTAreaBorderPlates::MakeScenes()
{
	TArray<FRTPlateScene> Scenes;

	// --- A e B: il ventaglio di movimento, senza e col tasto --------------------------------------------------------
	// Il ventaglio e' un disco di raggio 2 (le celle che il residuo paga), la fascia "oltre il residuo" e' l'anello a distanza 3.
	// Il percorso resta dentro il ventaglio. Un'unita' sta sul perimetro del ventaglio e una sulla cella di partenza, un nemico
	// nella fascia: sono i tre punti dove un bordo luminoso deve passare davanti, dietro o attorno al cilindro.
	const FRTCellId Fan(-1, 1);
	FRTPlateScene A = PlateNew(TEXT("A"), TEXT("ventaglio"),
		TEXT("ventaglio di movimento, senza il tasto: raggiungibili, fascia oltre il residuo, percorso, cursore"));
	A.Reachable = PlateDisk(Fan, 2);
	A.OverBudget = PlateBand(Fan, 3, 3);
	A.Path = { Fan, FRTCellId(0, 1), FRTCellId(0, 2), FRTCellId(-1, 3), FRTCellId(-2, 3) };
	A.bHover = true;
	A.Hover = FRTCellId(-3, 2);
	A.Units = { { Fan, ERTPlateUnitKind::Friend }, { FRTCellId(2, 1), ERTPlateUnitKind::Enemy },
		{ FRTCellId(1, 0), ERTPlateUnitKind::Neutral } };
	Scenes.Add(A);

	FRTPlateScene B = A;
	B.Id = TEXT("B");
	B.Slug = TEXT("ventaglio-tasto");
	B.Title = TEXT("la stessa del ventaglio, col tasto tenuto: la griglia ovunque e il bordo sottile su ogni cella delle aree");
	B.bAllBorders = true;
	Scenes.Add(B);

	// --- C: l'attacco -----------------------------------------------------------------------------------------------
	// Le colpite sono sette celle attorno a T, una con un'alleata dentro. L'origine sta al centro (C1: dentro l'area) o su una
	// cella dell'anello (C2: sul bordo). Il cursore e' adiacente all'origine. Le tre portate stanno su tre gruppi di sette celle
	// che non si toccano e non toccano le colpite.
	const FRTCellId Target(0, 0);
	const FRTCellId Ally(1, -1);
	FRTPlateScene C1 = PlateNew(TEXT("C1"), TEXT("attacco-origine-dentro"),
		TEXT("attacco: portata a tre stati, area colpita con un'alleata, origine DENTRO l'area, mira, cursore adiacente all'origine"));
	C1.SkillFree = PlateDisk(FRTCellId(-3, -1), 1);
	C1.SkillBlocked = PlateDisk(FRTCellId(-3, 3), 1);
	C1.SkillUnverdicted = PlateDisk(FRTCellId(2, 2), 1);
	C1.Hit = PlateDisk(Target, 1);
	C1.HitAllies = { Ally };
	C1.bAttack = true;
	C1.AttackOrigin = Target;
	C1.AttackAim = FRTCellId(3, -2);
	C1.bHover = true;
	C1.Hover = FRTCellId(-1, 0);
	C1.Units = { { Target, ERTPlateUnitKind::Friend }, { Ally, ERTPlateUnitKind::Friend },
		{ C1.AttackAim, ERTPlateUnitKind::Enemy }, { FRTCellId(-3, -1), ERTPlateUnitKind::Neutral } };
	Scenes.Add(C1);

	FRTPlateScene C2 = C1;
	C2.Id = TEXT("C2");
	C2.Slug = TEXT("attacco-origine-sul-bordo");
	C2.Title = TEXT("attacco: come C1, ma l'origine sta SUL BORDO dell'area colpita (una cella dell'anello), cursore adiacente fuori");
	C2.AttackOrigin = FRTCellId(-1, 0);
	C2.Hover = FRTCellId(-2, 0);
	C2.Units = { { C2.AttackOrigin, ERTPlateUnitKind::Friend }, { Ally, ERTPlateUnitKind::Friend },
		{ C2.AttackAim, ERTPlateUnitKind::Enemy }, { FRTCellId(-3, -1), ERTPlateUnitKind::Neutral } };
	Scenes.Add(C2);

	// --- D: il nemico a fuoco ---------------------------------------------------------------------------------------
	// Le due aree di movimento del nemico, annidate: il disco di raggio 2 (normale) e l'anello 3-4 (solo correndo). L'arco di vista
	// lo calcola la libreria del gioco da dove il nemico sta e dove guarda. Il cursore e' sul nemico, come quando lo si punta.
	const FRTCellId EnemyCell(2, 0);
	FRTPlateScene D = PlateNew(TEXT("D"), TEXT("nemico-a-fuoco"),
		TEXT("nemico a fuoco: aree di movimento normale e di corsa (annidate), arco di vista, cella del nemico contornata"));
	D.FocusNormal = PlateDisk(EnemyCell, 2);
	D.FocusRunOnly = PlateBand(EnemyCell, 3, 4);
	D.bEnemyArc = true;
	D.EnemyCell = EnemyCell;
	D.EnemyFacing = ERTHexDirection::W;
	D.EnemyVisionRange = 4;
	D.bHover = true;
	D.Hover = EnemyCell;
	D.Units = { { EnemyCell, ERTPlateUnitKind::Enemy }, { FRTCellId(-1, 0), ERTPlateUnitKind::Friend },
		{ FRTCellId(0, 1), ERTPlateUnitKind::Friend }, { FRTCellId(4, -1), ERTPlateUnitKind::Neutral } };
	Scenes.Add(D);

	// --- E: il velo -------------------------------------------------------------------------------------------------
	// La squadra vede la meta' sinistra (le celle con 2q + r <= 0, cioe' x <= 0) e ricorda tutta la mappa: la destra e' terreno
	// ricordato. Un ventaglio a cavallo del confine mostra i bordi sopra le due meta'.
	const FRTCellId VeilFan(0, 0);
	FRTPlateScene E1 = PlateNew(TEXT("E1"), TEXT("velo"),
		TEXT("velo, senza il tasto: meta' in vista (griglia spenta), meta' ricordata (griglia accesa), ventaglio a cavallo"));
	E1.Reachable = PlateDisk(VeilFan, 2);
	E1.OverBudget = PlateBand(VeilFan, 3, 3);
	E1.bHover = true;
	E1.Hover = FRTCellId(2, -1);
	E1.bVeil = true;
	E1.Explored = PlateDisk(FRTCellId(0, 0), RTAreaBorderPlates::FlatRadius);
	for (const FRTCellId& Cell : E1.Explored)
	{
		if (2 * Cell.X + Cell.Y <= 0)
		{
			E1.Visible.Add(Cell);
		}
	}
	E1.Units = { { FRTCellId(-2, 1), ERTPlateUnitKind::Friend }, { FRTCellId(2, 0), ERTPlateUnitKind::Neutral } };
	Scenes.Add(E1);

	FRTPlateScene E2 = E1;
	E2.Id = TEXT("E2");
	E2.Slug = TEXT("velo-tasto");
	E2.Title = TEXT("velo, col tasto tenuto: la griglia si accende anche sulle celle in vista, il bordo sottile su ogni cella delle aree");
	E2.bAllBorders = true;
	Scenes.Add(E2);

	// --- F: due piani -----------------------------------------------------------------------------------------------
	// Un'area con celle su tutti e due i piani: il ventaglio a terra, e il mezzanino sopra con la sua fascia oltre il residuo.
	const FRTCellId GroundFan(-1, 1, 0);
	FRTPlateScene F1 = PlateNew(TEXT("F1"), TEXT("due-piani"),
		TEXT("due piani, senza il tasto: un'area con celle su tutti e due, il mezzanino sopra le celle a terra"));
	F1.bTwoLayers = true;
	F1.Reachable = PlateUnion(PlateDisk(GroundFan, 2, true), PlateDisk(PlateMezzanineCenter, 1, true));
	F1.OverBudget = PlateUnion(PlateBand(GroundFan, 3, 3, true), PlateBand(PlateMezzanineCenter, 2, 2, true));
	F1.bHover = true;
	F1.Hover = FRTCellId(3, -2, 1);
	F1.Units = { { GroundFan, ERTPlateUnitKind::Friend }, { FRTCellId(1, 0, 1), ERTPlateUnitKind::Enemy },
		{ FRTCellId(-3, 2, 0), ERTPlateUnitKind::Neutral } };
	Scenes.Add(F1);

	FRTPlateScene F2 = F1;
	F2.Id = TEXT("F2");
	F2.Slug = TEXT("due-piani-tasto");
	F2.Title = TEXT("due piani, col tasto tenuto");
	F2.bAllBorders = true;
	Scenes.Add(F2);

	// --- G: il controllo --------------------------------------------------------------------------------------------
	FRTPlateScene G = PlateNew(TEXT("G"), TEXT("controllo"),
		TEXT("controllo: nessuna area, griglia accesa ovunque (board senza velo). Se qui non si vede la griglia, il banco non disegna la mappa"));
	G.Units = { { FRTCellId(-2, 1), ERTPlateUnitKind::Friend }, { FRTCellId(2, -1), ERTPlateUnitKind::Enemy } };
	Scenes.Add(G);

	// --- H e I: due segni che le tavole sopra non mostrano ----------------------------------------------------------
	// La portata dell'azione armata (`Range`, davanti alle unita') e il tiro interrotto (la cella che blocca), che il gioco non
	// mostra insieme alla portata in hover ne' alla mira: stanno su tavole proprie.
	const FRTCellId Shooter(-1, 0);
	FRTPlateScene H = PlateNew(TEXT("H"), TEXT("portata-armata"),
		TEXT("portata dell'azione armata: l'anello 1-3 attorno al tiratore (davanti alle unita'), cursore dentro"));
	H.Range = PlateBand(Shooter, 1, 3);
	H.bHover = true;
	H.Hover = FRTCellId(1, 0);
	H.Units = { { Shooter, ERTPlateUnitKind::Friend }, { FRTCellId(2, -1), ERTPlateUnitKind::Enemy },
		{ FRTCellId(-3, 1), ERTPlateUnitKind::Neutral } };
	Scenes.Add(H);

	FRTPlateScene I = PlateNew(TEXT("I"), TEXT("tiro-interrotto"),
		TEXT("tiro interrotto: la cella che blocca (bordo sottile) e la linea che si ferma li', cursore accanto"));
	I.bSightBlock = true;
	I.SightFrom = FRTCellId(-3, 0);
	I.SightBlockedAt = FRTCellId(0, 0);
	I.bHover = true;
	I.Hover = FRTCellId(1, 0);
	I.Units = { { I.SightFrom, ERTPlateUnitKind::Friend }, { I.SightBlockedAt, ERTPlateUnitKind::Neutral },
		{ FRTCellId(3, 0), ERTPlateUnitKind::Enemy } };
	Scenes.Add(I);

	// --- Z: il controllo positivo delle famiglie ---------------------------------------------------------------------
	// Tre istanze posate a mano, senza presentatore ne' composizione, nelle due famiglie. `Z` e' la mesh delle aree com'e'; `Z2` la stessa
	// prova sul piano del motore (rivolto in su), `Z3` sulla mesh delle aree con le istanze specchiate: separano la mesh dal resto.
	FRTPlateScene Z = PlateNew(TEXT("Z"), TEXT("prova-famiglie"),
		TEXT("controllo positivo: tre istanze posate a mano nelle due famiglie, senza il presentatore ne' la composizione"));
	Z.bProbeFamilies = true;
	Z.Units = { { FRTCellId(2, 0), ERTPlateUnitKind::Friend } };
	Scenes.Add(Z);

	FRTPlateScene Z2 = Z;
	Z2.Id = TEXT("Z2");
	Z2.Slug = TEXT("prova-famiglie-piano-motore");
	Z2.Title = TEXT("controllo positivo: come Z, ma la famiglia dietro usa il piano del motore (rivolto in su) con il materiale dei lati. Le UV del piano del motore "
		"vanno da 0 a 1, quindi la forma e' sbagliata: serve solo a dire se materiale e dati disegnano");
	Z2.bProbeEnginePlane = true;
	Scenes.Add(Z2);

	FRTPlateScene Z3 = Z;
	Z3.Id = TEXT("Z3");
	Z3.Slug = TEXT("prova-famiglie-specchiate");
	Z3.Title = TEXT("controllo positivo: come Z, ma le istanze si posano con la scala Y negativa (specchia il piano e ne inverte il verso: con sei lati accesi la forma resta la stessa)");
	Z3.bProbeMirroredPose = true;
	Scenes.Add(Z3);

	return Scenes;
}

URTHexMapAsset* RTAreaBorderPlates::MakeMap(UObject* Outer, const bool bTwoLayers)
{
	URTHexMapAsset* Map = URTMatchSetupLibrary::MakeFlatArena(Outer, FlatRadius);
	if (Map && bTwoLayers)
	{
		TArray<FRTHexCellData> Upper;
		for (const FRTCellId& Cell : URTHexLibrary::HexArea(PlateMezzanineCenter, PlateMezzanineRadius))
		{
			Upper.Add(FRTHexCellData(Cell));
		}
		Map->UpdateCells(Upper);
	}
	return Map;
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

	Board.SetPreviewReachableCells(Scene.Reachable, Scene.OverBudget);
	Board.SetPreviewRangeCells(Scene.Range);
	Board.SetPreviewFocusAreas(Scene.FocusNormal, Scene.FocusRunOnly);
	Board.SetPreviewSkillRange(Scene.SkillFree, Scene.SkillBlocked, Scene.SkillUnverdicted);
	Board.SetPreviewHitCells(Scene.Hit, Scene.HitAllies);
	Board.SetPreviewPath(Scene.Path);
	Board.SetPreviewAttack(Scene.AttackOrigin, Scene.AttackAim, Scene.bAttack, /*bOriginPredicted=*/ false);
	Board.SetPreviewSightBlock(Scene.bSightBlock, Scene.SightFrom, Scene.SightBlockedAt);
	Board.SetHoveredCell(Scene.Hover, Scene.bHover);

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
		// Tre istanze a mano: lati luminosi (rosso, dietro), lati sottili (verde, dietro), tutti e due (blu, davanti, su una unita').
		const bool bFlip = Scene.bProbeMirroredPose;
		const auto Pose = [&Board, bFlip](const FRTCellId& Cell, const ERTAreaBorderLayer Layer, FTransform& Out)
		{
			const bool bOk = Board.PoseAreaBorderCell(Cell, Layer, Out);
			if (bOk && bFlip)
			{
				Out.SetScale3D(FVector(Out.GetScale3D().X, -Out.GetScale3D().Y, Out.GetScale3D().Z));
			}
			return bOk;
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
		Board.GetAreaBorderFamily(/*bFront=*/ true)->Show({ Make(FRTCellId(2, 0), FLinearColor(0.2f, 0.4f, 1.f), 63, 63, true) }, Pose);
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

	CheckAll(Scene.Reachable, TEXT("raggiungibili"));
	CheckAll(Scene.OverBudget, TEXT("oltre il residuo"));
	CheckAll(Scene.Range, TEXT("portata armata"));
	CheckAll(Scene.FocusNormal, TEXT("fuoco normale"));
	CheckAll(Scene.FocusRunOnly, TEXT("fuoco di corsa"));
	CheckAll(Scene.SkillFree, TEXT("portata libera"));
	CheckAll(Scene.SkillBlocked, TEXT("portata bloccata"));
	CheckAll(Scene.SkillUnverdicted, TEXT("portata senza verdetto"));
	CheckAll(Scene.Hit, TEXT("colpite"));
	CheckAll(Scene.HitAllies, TEXT("alleate colpite"));
	CheckAll(Scene.Path, TEXT("percorso"));
	CheckAll(Scene.Visible, TEXT("in vista"));
	CheckAll(Scene.Explored, TEXT("ricordate"));
	for (const FRTPlateUnit& Unit : Scene.Units)
	{
		Check(Unit.Cell, TEXT("unita'"));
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
