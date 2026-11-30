// Le tavole che compongono uno STATO DEL GIOCO in cui i segni si contendono lo schermo (#4192, ondata finale): la mira, la skill in hover, i
// muri sul perimetro; il ventaglio diviso in fasce (#4199); e l'area sotto il cursore (#3512). Ognuna imposta solo cio' che il gioco imposta
// insieme in quello stato, e dice in `GameState` da dove lo sa. Le unita' finte stanno sui perimetri (a cavallo di un lato), perche' chi
// guarda giudichi che cosa il bordo passa davanti al loro corpo e che cosa dietro.

#include "Bench/Scenes/RTAreaBorderPlateCatalog.h"

#include "Bench/Scenes/RTAreaBorderPlateCells.h"
#include "Combat/RTHexCombatLibrary.h"
#include "Map/RTHexLibrary.h"

namespace
{
	/** Una unita' a cavallo di un lato del perimetro di `Area` che guarda verso `Prefer`, se il perimetro ha un lato. */
	void GameAddUnitOnPerimeter(FRTPlateScene& Scene, const TArray<FRTCellId>& Area, const TArray<FRTCellId>& Barrier, const TArray<FRTCellId>& SkipInside,
		const FVector2D& Prefer, const ERTPlateUnitKind Kind)
	{
		TArray<RTAreaBorderPlates::FRTPlateSide> Sides = RTAreaBorderPlates::PlateOuterSides(Area, Barrier);
		Sides.RemoveAll([&SkipInside](const RTAreaBorderPlates::FRTPlateSide& Side) { return SkipInside.Contains(Side.Inside); });
		RTAreaBorderPlates::FRTPlateSide Best;
		if (RTAreaBorderPlates::PlateBestSide(Sides, Prefer, Best))
		{
			Scene.Units.Add(RTAreaBorderPlates::PlateUnitOnSide(Best, Kind));
		}
	}
}

FString RTAreaBorderPlates::AimGameStateText()
{
	return FString(
		TEXT("Come ci si arriva nel gioco: un'azione a bersaglio e' ARMATA e il suo bersaglio e' gia' nel piano (l'azione armata resta nel piano finche' il Back\n")
		TEXT("non la disarma). `RTPlanningPreview::Refresh`, ramo del piano (nessuna sorgente di fuoco ne' di hover su una skill): spegne le aree del fuoco\n")
		TEXT("e la portata a tre stati (`SetPreviewFocusAreas`, `SetPreviewSkillRange` vuoti); con la skill armata (`bMira`) spegne anche il ventaglio\n")
		TEXT("(`SetPreviewMovementFan` vuoto) e accende la portata armata (`SetPreviewRangeCells`), le colpite e le alleate (`SetPreviewHitCells`), l'origine\n")
		TEXT("e la mira (`SetPreviewAttack`). Il percorso e' quello del piano (`SetPreviewPath`): qui nessun movimento pianificato. Il cursore non e' di\n")
		TEXT("questo ramo: lo scrive il controller a ogni fotogramma (`SetHoveredCell`). L'area colpita vive nel ramo del piano e la portata a tre stati\n")
		TEXT("nel ramo della skill in hover: nel gioco non compaiono insieme, e qui non ci sono."));
}

void RTAreaBorderPlates::AddGameStateScenes(TArray<FRTPlateScene>& Scenes)
{
	// --- J: la mira ---------------------------------------------------------------------------------------------------
	// Cio' che il giocatore vede con la skill armata e il cursore sul bersaglio: la portata armata (un anello 1-3 attorno al tiratore), le
	// celle colpite (il bersaglio e le sue sei vicine) con un'alleata dentro, l'origine (la cella del tiratore), il cursore sul bersaglio e
	// la linea di mira. Il bersaglio e' una CELLA vuota (un'area centrata dove si vuole): su un nemico il cursore accenderebbe anche il suo
	// arco di vista (`UpdateEnemyArcFocus`), che e' un altro segno. L'area colpita esce dall'anello della portata sul lato lontano.
	const FRTCellId Shooter(-2, 0);
	const FRTCellId Target(1, 0);
	const FRTCellId Ally(2, -1);
	FRTPlateScene J = PlateNew(TEXT("J"), TEXT("mira"),
		TEXT("la mira: skill armata e cursore sul bersaglio; portata armata, colpite con un'alleata, origine, mira; due unita' a cavallo dei perimetri"));
	J.Range = PlateBand(Shooter, 1, 3);
	J.Hit = PlateDisk(Target, 1);
	J.HitAllies = { Ally };
	J.bAttack = true;
	J.AttackOrigin = Shooter;
	J.AttackAim = Target;
	J.bHover = true;
	J.Hover = Target;
	J.Units = { { Shooter, ERTPlateUnitKind::Friend }, { Ally, ERTPlateUnitKind::Friend } };
	// Una sul perimetro della portata armata (un lato che non confina con l'area colpita), una sul perimetro dell'area colpita (un lato che non
	// confina con la portata): cosi' ciascun bordo passa sotto il corpo di UNA sola unita'.
	const TArray<FRTCellId> RangeAndHit = PlateUnion(J.Range, J.Hit);
	GameAddUnitOnPerimeter(J, J.Range, PlateUnion(RangeAndHit, { Shooter }), /*SkipInside=*/ J.Hit, FVector2D(0.0, 1.0), ERTPlateUnitKind::Neutral);
	GameAddUnitOnPerimeter(J, J.Hit, RangeAndHit, /*SkipInside=*/ J.Range, FVector2D(1.0, 0.0), ERTPlateUnitKind::Neutral);
	J.GameState = AimGameStateText();
	Scenes.Add(J);

	// --- K: la skill in hover ---------------------------------------------------------------------------------------------
	// Il cursore e' su uno slot della barra delle azioni (nella fascia bassa dell'HUD, fuori dalla scena): nessun'altra sorgente. La portata
	// di UNA skill, a tre stati, attorno a UN'origine: l'anello 1-4 del tiratore diviso in libero (la linea di vista passa), bloccato (la
	// linea e' interrotta: qui un cuneo a sud-est) e senza verdetto (celle che la squadra non vede: l'arco esterno a ovest). Sulla mappa piatta
	// del banco non c'e' un ostacolo che dia davvero quel verdetto: la divisione e' scelta a mano, e la tavola mostra come i tre stati si
	// compongono, non come il classificatore li assegna. I tre stati stanno DIETRO le unita' (la tabella degli slot lo dice).
	const FRTCellId Origin(0, 0);
	const TArray<FRTCellId> Band = PlateBand(Origin, 1, 4);
	FRTPlateScene K = PlateNew(TEXT("K"), TEXT("skill-in-hover"),
		TEXT("la skill in hover: i tre stati della portata da soli (libero, bloccato, senza verdetto), con un'unita' a cavallo del perimetro di ciascuno"));
	for (const FRTCellId& Cell : Band)
	{
		const int32 Distance = URTHexLibrary::HexDistance(Origin, Cell);
		if (Cell.X >= 1 && Cell.Y >= 0 && Distance >= 2)
		{
			K.SkillBlocked.Add(Cell);
		}
		else if (Distance == 4 && Cell.X <= 0)
		{
			K.SkillUnverdicted.Add(Cell);
		}
		else
		{
			K.SkillFree.Add(Cell);
		}
	}
	K.Units = { { Origin, ERTPlateUnitKind::Friend } };
	const TArray<FRTCellId> Everything = PlateUnion(PlateUnion(K.SkillFree, K.SkillBlocked), K.SkillUnverdicted);
	const TArray<FRTCellId> NotAnOutline = PlateUnion(Everything, { Origin });
	GameAddUnitOnPerimeter(K, K.SkillFree, NotAnOutline, TArray<FRTCellId>(), FVector2D(1.0, -1.0), ERTPlateUnitKind::Neutral);
	GameAddUnitOnPerimeter(K, K.SkillBlocked, NotAnOutline, TArray<FRTCellId>(), FVector2D(0.0, 1.0), ERTPlateUnitKind::Neutral);
	GameAddUnitOnPerimeter(K, K.SkillUnverdicted, NotAnOutline, TArray<FRTCellId>(), FVector2D(-1.0, 0.0), ERTPlateUnitKind::Neutral);
	K.GameState = FString(
		TEXT("Come ci si arriva nel gioco: il cursore entra in uno slot della barra (`FRTPlanningOverlayArbiter::SetSkillHover`), l'arbitro dice la\n")
		TEXT("sorgente `SkillHover` e chiama `RTPlanningPreview::Refresh` col ramo della portata: `ClearPlanningPreview()` e poi il solo\n")
		TEXT("`SetPreviewSkillRange(libero, bloccato, senza verdetto)`, e ritorna. Spenti: ventaglio, portata armata, colpite, origine, mira, percorso.\n")
		TEXT("Il cursore sta sulla barra, nella fascia bassa dell'HUD: `DeprojectCursorInsideScene` fallisce e il controller scrive `SetHoveredCell`\n")
		TEXT("non valido, quindi sulla mappa non c'e' il cursore. La divisione dell'anello nei tre stati e' scelta a mano dal banco (la mappa piatta non ha\n")
		TEXT("ostacoli): non e' il verdetto del classificatore, e la tavola prova come i tre stati si compongono e stanno rispetto alle unita'."));
	Scenes.Add(K);

	// --- L: i muri sul perimetro ---------------------------------------------------------------------------------------
	// Un ventaglio di movimento (disco di raggio 2, come in `A` ma senza fascia, percorso e cursore) su una mappa con pannelli di bordo: muri
	// ALTI sui lati del perimetro che guardano +Y (verso la camera obliqua, che sta a sud e guarda a nord) e muri BASSI su quelli che guardano
	// -Y. I lati che guardano est e ovest restano senza pannello. Il pannello sta sul lato, spesso quanto una riga e alto quanto una
	// copertura: dall'alto ne copre una parte, di sbieco copre la striscia che gli sta dietro. La tavola non corregge niente: fa vedere.
	const FRTCellId Fan(0, 0);
	FRTPlateScene L = PlateNew(TEXT("L1"), TEXT("muri-sul-perimetro"),
		TEXT("i muri sul perimetro: un ventaglio di movimento con pannelli di bordo alti sul lato verso la camera obliqua e bassi sul lato opposto"));
	L.Reachable = PlateDisk(Fan, 2);
	L.Units = { { Fan, ERTPlateUnitKind::Friend } };
	for (const RTAreaBorderPlates::FRTPlateSide& Side : PlateOuterSides(L.Reachable, TArray<FRTCellId>()))
	{
		if (Side.Normal.Y > 0.4)
		{
			L.Walls.Add({ Side.Inside, Side.Outside, ERTHexCoverType::High });
		}
		else if (Side.Normal.Y < -0.4)
		{
			L.Walls.Add({ Side.Inside, Side.Outside, ERTHexCoverType::Low });
		}
	}
	L.GameState = FString(
		TEXT("Come ci si arriva nel gioco: un ventaglio (`SetPreviewMovementFan`, ramo del piano di `RTPlanningPreview::Refresh`) su una mappa che ha\n")
		TEXT("coperture sul bordo (`URTHexCoverLibrary::AddCover`): l'attore posa un pannello per ogni copertura (`EdgeFeatures`). Il ventaglio qui e'\n")
		TEXT("un disco di raggio 2 scelto dal banco, non il risultato del calcolo dei costi del gioco: i pannelli stanno su una parte dei suoi lati esterni."));
	Scenes.Add(L);

	// L2 e' la stessa tavola senza i pannelli: il confronto che dice quanto della riga i muri nascondono. Stesso ventaglio, stessa unita', stessa
	// mappa; cambia solo che i lati del perimetro sono nudi.
	FRTPlateScene LNoWalls = L;
	LNoWalls.Id = TEXT("L2");
	LNoWalls.Slug = TEXT("senza-muri");
	LNoWalls.Title = TEXT("la stessa tavola dei muri, senza i pannelli di bordo: il confronto per vedere quanto della riga i muri nascondono");
	LNoWalls.Walls.Reset();
	LNoWalls.GameState = FString(
		TEXT("Come ci si arriva nel gioco: un ventaglio (`SetPreviewMovementFan`, ramo del piano di `RTPlanningPreview::Refresh`) su una mappa piatta,\n")
		TEXT("senza coperture sul bordo. E' il riferimento di L1: stesso ventaglio, stessa unita', nessun pannello."));
	Scenes.Add(LNoWalls);
}

void RTAreaBorderPlates::AddMovementBandScenes(TArray<FRTPlateScene>& Scenes)
{
	// --- M1: le fasce del ventaglio ---------------------------------------------------------------------------------------
	// Il ventaglio di un'unita' al centro, diviso come lo divide `RTMovementBands::BuildFan`: il silenzioso (un disco di raggio 1), il
	// movimento, la corsa, due tratti in piu' alternati e l'anello oltre il residuo, una cella di spessore ciascuno. La domanda della tavola
	// sono i confini: su quale delle due celle sta la riga fra due fasce, e se fra i due tratti tratteggiati ce n'e' una. Il cursore sta su
	// una cella della corsa, in alto a destra nell'immagine; un'unita' neutra sta a cavallo del lato fra la cella (0,2) del movimento e la
	// (-1,3) della corsa, in basso, dalla parte della camera obliqua. Dal silenzioso all'anello oltre il residuo le fasce arrivano a
	// distanza 6: la mappa ha raggio 7, e l'anello oltre il residuo ha ancora griglia fuori. Le aree leggono il raggio dalla scena
	// (`PlateSceneBand`), che quindi si fissa per primo.
	const FRTCellId Center(0, 0);
	constexpr int32 BandsMapRadius = 7;
	FRTPlateScene M1 = PlateNew(TEXT("M1"), TEXT("fasce"),
		TEXT("le fasce del ventaglio: silenzioso, movimento e corsa annidati, due tratti in piu' tratteggiati, l'anello oltre il residuo; cursore su una cella della corsa"));
	M1.MapRadius = BandsMapRadius;
	M1.ReachableSilent = PlateSceneDisk(M1, Center, 1);
	M1.Reachable = PlateSceneBand(M1, Center, 2, 2);
	M1.ReachableRun = PlateSceneBand(M1, Center, 3, 3);
	M1.ReachableChained = PlateSceneBand(M1, Center, 4, 4);
	M1.ReachableChainedAlt = PlateSceneBand(M1, Center, 5, 5);
	M1.OverBudget = PlateSceneBand(M1, Center, 6, 6);
	M1.bHover = true;
	M1.Hover = FRTCellId(3, -2);
	M1.Units = { { Center, ERTPlateUnitKind::Friend },
		{ FRTCellId(0, 2), ERTPlateUnitKind::Neutral, /*bOnSide=*/ true, FRTCellId(-1, 3) } };
	M1.GameState = FString(
		TEXT("Come ci si arriva nel gioco: il ramo del piano di `RTPlanningPreview::Refresh`, senza un'azione a bersaglio armata (che spegnerebbe il\n")
		TEXT("ventaglio). Quando il click posa un waypoint il ventaglio arriva al tratto successivo a quelli che il residuo paga. `RTMovementBands::BuildFan`\n")
		TEXT("mette ogni cella nella fascia del suo costo: oltre il residuo quelle del tratto successivo, le pagate coi tetti dei profili dell'unita'\n")
		TEXT("(silenzioso, movimento, corsa, poi i tratti in piu' alternati); `SetPreviewMovementFan` posa il ventaglio intero. Il cursore lo scrive il controller a\n")
		TEXT("ogni fotogramma (`SetHoveredCell`). Le fasce qui sono scelte dal banco e non vengono dal calcolo dei costi: un disco di raggio 1 attorno\n")
		TEXT("all'unita', poi un anello di una cella per fascia. La tavola prova come le fasce si compongono e dove cade la riga fra due, non quali tetti\n")
		TEXT("le separano."));
	Scenes.Add(M1);

	FRTPlateScene M2 = M1;
	M2.Id = TEXT("M2");
	M2.Slug = TEXT("fasce-tasto");
	M2.Title = TEXT("la stessa delle fasce, col tasto tenuto: la griglia ovunque e il bordo sottile su ogni cella delle fasce");
	M2.bAllBorders = true;
	Scenes.Add(M2);

	// --- M3: lo Sneak dichiarato ------------------------------------------------------------------------------------------
	// Con lo Sneak dichiarato il tetto vale sull'intero movimento: ogni cella pagata e' del silenzioso, e il ventaglio e' una sola area
	// gialla. Stessa mappa e stessa unita' di `M1`, per confrontarle alla stessa scala.
	FRTPlateScene M3 = PlateNew(TEXT("M3"), TEXT("sneak-dichiarato"),
		TEXT("Sneak dichiarato: ogni cella pagata cade nella fascia del silenzioso, la sola area gialla"));
	M3.MapRadius = BandsMapRadius;
	M3.ReachableSilent = PlateSceneDisk(M3, Center, 2);
	M3.Units = { { Center, ERTPlateUnitKind::Friend } };
	M3.GameState = FString(
		TEXT("Come ci si arriva nel gioco: l'unita' ha dichiarato lo Sneak (`PlannedMovementProfileId`), e `RTMovementBands::BuildFan` mette ogni cella\n")
		TEXT("pagata nella fascia del silenzioso, perche' il tetto dichiarato vale sull'intero movimento; il ramo del piano di `RTPlanningPreview::Refresh`\n")
		TEXT("la posa con `SetPreviewMovementFan`. Le celle oltre il residuo, che il gioco aggiunge quando il click posa un waypoint, qui non ci sono: la\n")
		TEXT("tavola isola la fascia gialla. Il disco di raggio 2 e' scelto dal banco."));
	Scenes.Add(M3);
}

void RTAreaBorderPlates::AddHoverAreaScenes(TArray<FRTPlateScene>& Scenes)
{
	// Le celle colpite delle tavole N vengono dalla funzione con cui il gioco le deriva (`URTHexCombatLibrary::HexHitCells`, che
	// `MakeBlastPreview` chiama per l'anteprima dopo il click come per quella sotto il cursore): la forma e' quella del gioco, e il banco
	// sceglie soltanto il tiratore, il bersaglio e il raggio. Le alleate le sceglie il banco, come in C1.

	// --- N1: l'area sotto il cursore, azione ad area ----------------------------------------------------------------------
	// La geometria di C1, per confrontarle alla stessa scala: lo stesso tiratore, la stessa portata, la stessa area di raggio 2 con la stessa
	// alleata; ma il bersaglio non e' dichiarato, e il cursore sta sulla cella che l'area circonda. Il nemico non sta sotto il cursore (in C1
	// sta sul bersaglio): col cursore su un nemico il controller accenderebbe anche il suo arco di vista, un altro segno, che N2 mostra.
	const FRTCellId AreaShooter(-1, 0);
	const FRTCellId AreaTarget(0, 0);
	const FRTCellId AreaAlly(1, -1);
	FRTPlateScene N1 = PlateNew(TEXT("N1"), TEXT("area-sotto-il-cursore"),
		TEXT("l'area sotto il cursore, prima del click: azione ad area armata, portata armata, colpite con un'alleata, cursore sulla cella; nessuna origine, nessuna mira"));
	N1.Range = PlateBand(AreaShooter, 1, 2);
	N1.HoverHit = URTHexCombatLibrary::HexHitCells(ERTAbilityShape::Area, AreaShooter, AreaTarget, /*RangeCells=*/ 2, /*AreaRadius=*/ 2);
	N1.HoverHitAllies = { AreaAlly };
	N1.bHover = true;
	N1.Hover = AreaTarget;
	N1.Units = { { AreaShooter, ERTPlateUnitKind::Friend }, { AreaAlly, ERTPlateUnitKind::Friend }, { FRTCellId(1, 0), ERTPlateUnitKind::Enemy } };
	N1.GameState = FString(
		TEXT("Come ci si arriva nel gioco: un'azione ad area e' ARMATA senza un bersaglio nel piano, e il cursore sta su una cella in portata che il click\n")
		TEXT("accetterebbe. `RTPlanningPreview::Refresh`, ramo del piano: con la skill armata (`bMira`) spegne il ventaglio e accende la portata armata\n")
		TEXT("(`SetPreviewRangeCells`); le colpite, le alleate, l'origine e la mira del bersaglio dichiarato (`SetPreviewHitCells`, `SetPreviewAttack`)\n")
		TEXT("sono vuote, perche' un bersaglio dichiarato non c'e'. Il controller scrive il cursore (`SetHoveredCell`) e poi aggiorna le aree: l'arbitro\n")
		TEXT("(`FRTPlanningOverlayArbiter`), visto che il click poserebbe il bersaglio (`ShowsArea`), scrive nell'area sua le celle che l'azione colpirebbe\n")
		TEXT("li' (`SetPreviewHoverHit`), con la derivazione dell'anteprima dopo il click (`RTHoverTarget::BlastFor`). Il bersaglio e' una cella, e l'origine\n")
		TEXT("e' la cella del tiratore: l'area e' confermata, non prevista. Le celle sono quelle di `URTHexCombatLibrary::HexHitCells` per un'area di\n")
		TEXT("raggio 2 attorno alla cella sotto il cursore, la geometria di C1; l'alleata dentro la sceglie il banco. Il tiratore sta dentro l'area e non e'\n")
		TEXT("fra le alleate: chi tira non lo e' mai della propria azione (`MakeBlastPreview`). Il nemico sta accanto alla cella del cursore, non sotto."));
	Scenes.Add(N1);

	// --- N2: l'area sotto il cursore, azione a linea ----------------------------------------------------------------------
	// Un'azione a linea (a bersaglio unita': una linea non mira a terra) armata, col cursore sul corpo di un nemico noto in portata: le celle
	// della linea dal tiratore al nemico. Col cursore su un nemico in vista il controller accende anche il suo arco di vista: c'e'. Il nemico
	// guarda a est, lontano dal tiratore, ma la vista ravvicinata non dipende dal verso (`URTPerceptionLibrary::CloseAwarenessRange`): l'arco
	// racchiude comunque le celle della linea piu' vicine a lui.
	const FRTCellId LineShooter(-3, 1);
	const FRTCellId LineEnemy(1, -1);
	constexpr int32 LineRange = 4;
	FRTPlateScene N2 = PlateNew(TEXT("N2"), TEXT("linea-sotto-il-cursore"),
		TEXT("l'area sotto il cursore di un'azione a linea: portata armata, le celle della linea dal tiratore al nemico sotto il cursore, l'arco del nemico"));
	N2.Range = PlateBand(LineShooter, 1, LineRange);
	N2.HoverHit = URTHexCombatLibrary::HexHitCells(ERTAbilityShape::Line, LineShooter, LineEnemy, LineRange, /*AreaRadius=*/ 0);
	N2.bHoverHitPredicted = true;
	N2.bHover = true;
	N2.Hover = LineEnemy;
	N2.bEnemyArc = true;
	N2.EnemyCell = LineEnemy;
	N2.EnemyFacing = ERTHexDirection::E;
	N2.EnemyVisionRange = 3;
	N2.Units = { { LineShooter, ERTPlateUnitKind::Friend }, { LineEnemy, ERTPlateUnitKind::Enemy } };
	N2.GameState = FString(
		TEXT("Come ci si arriva nel gioco: un'azione a linea (a bersaglio unita') e' ARMATA senza un bersaglio nel piano, e il cursore sta sul corpo di un\n")
		TEXT("nemico noto in portata: il click lo dichiarerebbe bersaglio. Come in N1 la portata armata e' accesa, il ventaglio spento, e le colpite,\n")
		TEXT("l'origine e la mira dichiarate sono vuote; l'arbitro scrive le celle della linea dall'origine al nemico (`SetPreviewHoverHit`). L'area e'\n")
		TEXT("PREVISTA (`RTHoverTarget::IsPredicted`): il bersaglio e' un'unita', che puo' spostarsi. Colpendo un'unita' la cella del cursore e' la sua, e\n")
		TEXT("col cursore su un nemico in vista il controller accende anche il suo arco di vista (`UpdateEnemyArcFocus`, `SetEnemyArcFocus`): il nemico\n")
		TEXT("guarda lontano dal tiratore, ma la vista ravvicinata non dipende dal verso, e l'arco racchiude anche le celle della linea piu' vicine a lui.\n")
		TEXT("Le celle sono quelle di `URTHexCombatLibrary::HexHitCells` per una linea dal tiratore al nemico, la cella di chi tira esclusa; tiratore,\n")
		TEXT("nemico, portata e verso del nemico li sceglie il banco."));
	Scenes.Add(N2);

	// --- N3: un'azione dichiarata e un'altra armata in hover, insieme ----------------------------------------------------------
	// L'unita' ha nel piano un'azione col bersaglio dichiarato (la sua area, l'origine e la mira, come in C1) e arma un'altra azione, col
	// cursore su una cella: le due aree stanno insieme (Ruling 15). Due aree di raggio 1, i cui centri distano due celle lungo una diagonale,
	// si sovrappongono per una fila di due celle: la fila sotto il bersaglio dichiarato e' quella sopra la cella del cursore. Nella fila sta
	// un'alleata: l'azione dichiarata non ha fuoco amico e quella armata si', quindi per la prima la cella e' colpita, per la seconda alleata.
	const FRTCellId BothShooter(-1, 0);
	const FRTCellId DeclaredTarget(1, -1);
	const FRTCellId HoverTarget(0, 1);
	const FRTCellId SharedAlly(1, 0);
	FRTPlateScene N3 = PlateNew(TEXT("N3"), TEXT("dichiarata-e-sotto-il-cursore"),
		TEXT("un'azione dichiarata e un'altra armata in hover: le due aree colpite insieme, sovrapposte per una fila, con un'alleata nella sovrapposizione"));
	N3.Range = PlateBand(BothShooter, 1, 2);
	N3.Hit = URTHexCombatLibrary::HexHitCells(ERTAbilityShape::Area, BothShooter, DeclaredTarget, /*RangeCells=*/ 2, /*AreaRadius=*/ 1);
	N3.bAttack = true;
	N3.AttackOrigin = BothShooter;
	N3.AttackAim = DeclaredTarget;
	N3.HoverHit = URTHexCombatLibrary::HexHitCells(ERTAbilityShape::Area, BothShooter, HoverTarget, /*RangeCells=*/ 2, /*AreaRadius=*/ 1);
	N3.HoverHitAllies = { SharedAlly };
	N3.bHover = true;
	N3.Hover = HoverTarget;
	N3.Units = { { BothShooter, ERTPlateUnitKind::Friend }, { SharedAlly, ERTPlateUnitKind::Friend }, { DeclaredTarget, ERTPlateUnitKind::Enemy } };
	N3.GameState = FString(
		TEXT("Come ci si arriva nel gioco: l'unita' selezionata ha nel piano un'azione ad area col bersaglio dichiarato (la principale: la sua area e'\n")
		TEXT("l'anteprima dichiarata, `SetPreviewHitCells`, con l'origine e la mira, `SetPreviewAttack`, come in C1), e il giocatore arma un'ALTRA azione\n")
		TEXT("ad area. La portata accesa e' quella dell'azione armata (`SetPreviewRangeCells`). `bTargetDeclared` vale per l'azione armata ed e' falso:\n")
		TEXT("col cursore su una cella che il click accetterebbe l'arbitro scrive anche l'area sotto il cursore (`SetPreviewHoverHit`). Le due aree stanno\n")
		TEXT("insieme sulla board e si disegnano con la stessa riga della tabella degli slot; dove si sovrappongono la cella va a una sola istanza (piu'\n")
		TEXT("sotto, le celle in comune). L'azione dichiarata non ha fuoco amico (`MakeBlastPreview` non segna alleati se `bFriendlyFire` e' falso) e\n")
		TEXT("quella armata si': l'alleata nella sovrapposizione e' solo colpita per la dichiarata e fuoco amico per quella sotto il cursore. Le due aree\n")
		TEXT("di raggio 1, il tiratore, il bersaglio dichiarato col suo nemico e la cella del cursore li sceglie il banco."));
	Scenes.Add(N3);
}
