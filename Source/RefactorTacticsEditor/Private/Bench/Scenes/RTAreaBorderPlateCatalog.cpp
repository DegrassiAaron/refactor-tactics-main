#include "Bench/Scenes/RTAreaBorderPlateCatalog.h"

#include "Map/RTHexCellData.h"
#include "Map/RTHexLibrary.h"
#include "Map/RTHexMapAsset.h"
#include "Turn/Format/RTMatchSetupLibrary.h"

namespace
{
	/** La cella esiste nella mappa di `MakeMap`? Il piano 0 e' l'esagono pieno, il piano 1 (se c'e') il mezzanino. */
	bool PlateInMap(const FRTCellId& Cell, const bool bTwoLayers)
	{
		if (Cell.Layer == 0)
		{
			return URTHexLibrary::HexDistance(FRTCellId(0, 0, 0), Cell) <= RTAreaBorderPlates::FlatRadius;
		}
		return bTwoLayers && Cell.Layer == 1 && URTHexLibrary::HexDistance(RTAreaBorderPlates::MezzanineCenter, Cell) <= RTAreaBorderPlates::MezzanineRadius;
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

FLinearColor RTAreaBorderPlates::UnitColor(const ERTPlateUnitKind Kind)
{
	switch (Kind)
	{
	case ERTPlateUnitKind::Friend:  return FLinearColor(0.10f, 0.28f, 1.00f);
	case ERTPlateUnitKind::Enemy:   return FLinearColor(1.00f, 0.20f, 0.15f);
	// Un grigio medio: col grigio chiaro di prima il cilindro usciva quasi bianco, e in `A` e `I` si confondeva col cursore.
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
	// La portata dell'azione armata (`Range`) e il tiro interrotto (la cella che blocca), che il gioco non
	// mostra insieme alla portata in hover ne' alla mira: stanno su tavole proprie.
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

URTHexMapAsset* RTAreaBorderPlates::MakeMap(UObject* Outer, const bool bTwoLayers)
{
	URTHexMapAsset* Map = URTMatchSetupLibrary::MakeFlatArena(Outer, FlatRadius);
	if (Map && bTwoLayers)
	{
		TArray<FRTHexCellData> Upper;
		for (const FRTCellId& Cell : URTHexLibrary::HexArea(MezzanineCenter, MezzanineRadius))
		{
			Upper.Add(FRTHexCellData(Cell));
		}
		Map->UpdateCells(Upper);
	}
	return Map;
}
