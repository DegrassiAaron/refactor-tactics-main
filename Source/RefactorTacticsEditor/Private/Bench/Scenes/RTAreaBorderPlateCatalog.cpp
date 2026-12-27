#include "Bench/Scenes/RTAreaBorderPlateCatalog.h"

#include "Bench/Scenes/RTAreaBorderPlateCells.h"
#include "Map/Cover/RTHexCoverLibrary.h"
#include "Map/RTHexCellData.h"
#include "Map/RTHexLibrary.h"
#include "Map/RTHexMapAsset.h"
#include "Turn/Format/RTMatchSetupLibrary.h"

FLinearColor RTAreaBorderPlates::UnitColor(const ERTPlateUnitKind Kind)
{
	switch (Kind)
	{
	case ERTPlateUnitKind::Friend:  return FLinearColor(0.10f, 0.28f, 1.00f);
	case ERTPlateUnitKind::Enemy:   return FLinearColor(1.00f, 0.20f, 0.15f);
	// Un grigio medio: con un grigio chiaro il cilindro uscirebbe quasi bianco, e in `A` e `I` si confonderebbe col
	// cursore.
	case ERTPlateUnitKind::Neutral: return FLinearColor(0.09f, 0.09f, 0.09f);
	}
	return FLinearColor::Black;
}

const TCHAR* RTAreaBorderPlates::UnitKindText(const ERTPlateUnitKind Kind)
{
	switch (Kind)
	{
	case ERTPlateUnitKind::Friend:  return TEXT("alleata (blu)");
	case ERTPlateUnitKind::Enemy:   return TEXT("nemica (rossa)");
	case ERTPlateUnitKind::Neutral: return TEXT("neutra (grigio medio)");
	}
	return TEXT("?");
}

bool RTAreaBorderPlates::IsVisibleInVeil(const FRTCellId& Cell)
{
	return VeilCoefficientQ * Cell.X + VeilCoefficientR * Cell.Y <= VeilLimit;
}

FString RTAreaBorderPlates::VeilRuleText()
{
	const auto Term = [](const int32 Coefficient, const TCHAR* Letter)
	{
		return Coefficient == 1 ? FString(Letter) : FString::Printf(TEXT("%d%s"), Coefficient, Letter);
	};
	return FString::Printf(TEXT("%s + %s <= %d"), *Term(VeilCoefficientQ, TEXT("q")), *Term(VeilCoefficientR, TEXT("r")), VeilLimit);
}

TArray<FRTPlateScene> RTAreaBorderPlates::MakeScenes(const bool bControls)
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

	// --- C: l'attacco pianificato, con l'azione ancora armata -------------------------------------------------------------
	// E' lo stato del gioco che `AimGameStateText` descrive: portata armata, colpite con un'alleata, origine, mira e cursore; il ventaglio e
	// la portata a tre stati sono spenti. C1 e C2 variano solo dove sta l'origine (il tiratore) rispetto all'area colpita, che ha raggio 2:
	// a distanza 1 dal bersaglio sta DENTRO l'area (una cella interna), a distanza 2 sta SUL BORDO (una cella dell'anello esterno).
	const FRTCellId Target(0, 0);
	const FRTCellId Ally(1, -1);
	const FRTCellId ShooterInside(-1, 0);
	FRTPlateScene C1 = PlateNew(TEXT("C1"), TEXT("attacco-origine-dentro"),
		TEXT("attacco pianificato, azione armata: l'origine (il tiratore) sta DENTRO l'area colpita; portata armata, colpite con un'alleata, mira, cursore adiacente"));
	C1.Range = PlateBand(ShooterInside, 1, 2);
	C1.Hit = PlateDisk(Target, 2);
	C1.HitAllies = { Ally };
	C1.bAttack = true;
	C1.AttackOrigin = ShooterInside;
	C1.AttackAim = Target;
	C1.bHover = true;
	C1.Hover = FRTCellId(-2, 0);
	C1.Units = { { ShooterInside, ERTPlateUnitKind::Friend }, { Ally, ERTPlateUnitKind::Friend }, { Target, ERTPlateUnitKind::Enemy } };
	C1.GameState = AimGameStateText();
	Scenes.Add(C1);

	const FRTCellId ShooterEdge(-2, 0);
	FRTPlateScene C2 = C1;
	C2.Id = TEXT("C2");
	C2.Slug = TEXT("attacco-origine-sul-bordo");
	C2.Title = TEXT("attacco pianificato, azione armata: l'origine (il tiratore) sta SUL BORDO dell'area colpita (una cella dell'anello esterno), cursore adiacente fuori");
	C2.Range = PlateBand(ShooterEdge, 1, 2);
	C2.AttackOrigin = ShooterEdge;
	C2.Hover = FRTCellId(-3, 0);
	C2.Units = { { ShooterEdge, ERTPlateUnitKind::Friend }, { Ally, ERTPlateUnitKind::Friend }, { Target, ERTPlateUnitKind::Enemy } };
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
		if (IsVisibleInVeil(Cell))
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
	F1.Reachable = PlateUnion(PlateDisk(GroundFan, 2, true), PlateDisk(MezzanineCenter, 1, true));
	F1.OverBudget = PlateUnion(PlateBand(GroundFan, 3, 3, true), PlateBand(MezzanineCenter, 2, 2, true));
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
	// La portata dell'azione armata da sola (`Range`, senza un bersaglio pianificato) e il tiro interrotto (la cella che blocca): stanno su
	// tavole proprie.
	const FRTCellId Shooter(-1, 0);
	FRTPlateScene H = PlateNew(TEXT("H"), TEXT("portata-armata"),
		TEXT("portata dell'azione armata: l'anello 1-3 attorno al tiratore, cursore dentro"));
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

	// --- J, K, L: gli stati del gioco in cui i segni si contendono lo schermo, e le unita' e i muri che i bordi incontrano ---------
	AddGameStateScenes(Scenes);

	// --- M: il ventaglio diviso in fasce (#4199) ------------------------------------------------------------------------------
	AddMovementBandScenes(Scenes);

	// --- N: l'area sotto il cursore (#3512) -----------------------------------------------------------------------------------
	AddHoverAreaScenes(Scenes);

	// --- Z: il controllo positivo delle famiglie ---------------------------------------------------------------------
	// Tre istanze posate a mano, senza presentatore ne' composizione, nelle due famiglie, sulla mesh delle aree com'e'. Se queste si vedono
	// e le aree no, il difetto sta a monte (presentatore o composizione); se non si vedono, la famiglia (mesh, materiale, dati) non disegna.
	// Solo con `-Controls`: scrive istanze a mano, e un suo PNG perfetto non dice come disegna il gioco.
	if (bControls)
	{
		FRTPlateScene Z = PlateNew(TEXT("Z"), TEXT("prova-famiglie"),
			TEXT("controllo positivo: tre istanze posate a mano nelle due famiglie, senza il presentatore ne' la composizione"));
		Z.bProbeFamilies = true;
		Z.Units = { { FRTCellId(2, 0), ERTPlateUnitKind::Friend } };
		Scenes.Add(Z);
	}

	return Scenes;
}

URTHexMapAsset* RTAreaBorderPlates::MakeMap(UObject* Outer, const FRTPlateScene& Scene)
{
	URTHexMapAsset* Map = URTMatchSetupLibrary::MakeFlatArena(Outer, Scene.MapRadius);
	if (Map && Scene.bTwoLayers)
	{
		TArray<FRTHexCellData> Upper;
		for (const FRTCellId& Cell : URTHexLibrary::HexArea(MezzanineCenter, MezzanineRadius))
		{
			Upper.Add(FRTHexCellData(Cell));
		}
		Map->UpdateCells(Upper);
	}
	// I muri sull'asset, come li erige il gioco: l'attore li posa da solo come pannelli di bordo. Il numero della direzione e' l'indice del
	// vicino nell'anello di `Neighbors`, la stessa lettura che `AddCover` fa del suo `Edge`.
	for (const FRTPlateWall& Wall : Scene.Walls)
	{
		const int32 EdgeIndex = Map ? URTHexLibrary::Neighbors(Wall.Cell).IndexOfByKey(Wall.Toward) : INDEX_NONE;
		if (EdgeIndex == INDEX_NONE || !URTHexCoverLibrary::AddCover(Map, Wall.Cell, static_cast<ERTHexDirection>(EdgeIndex), Wall.Type, /*Integrity=*/ 100))
		{
			return nullptr;
		}
	}
	return Map;
}
