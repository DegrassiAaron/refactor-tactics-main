#include "Misc/AutomationTest.h"
#include "Map/RTCellId.h"
#include "Map/Actor/RTHexMapActor.h"
#include "Map/Actor/RTOverlayArea.h"
#include "Map/Overlay/RTAreaBorderComponent.h"
#include "Map/Overlay/RTAreaBorderTypes.h"
#include "Tests/Map/Overlay/Planning/RTAreaBorderPlanningSupport.h"

#if WITH_DEV_AUTOMATION_TESTS

/**
 * L'area sotto il cursore (#3512, fetta 3): le celle che l'azione armata colpirebbe sul bersaglio sotto il cursore sono un dato
 * suo della board (`SetPreviewHoverHit`), con due slot suoi, `HoverHit` e `HoverAllyHit`, che la tabella disegna come quelli
 * del bersaglio dichiarato. Qui si prova cio' che passa dall'attore: si disegna come l'anteprima dichiarata, non ne tocca i dati
 * e non ne e' toccata, e una cella fuori mappa non si posa. Chi calcola le celle, e quando, e' dell'arbitro e non di questi test.
 * Il cursore come cella (lo slot `Hover`) e' in `RTAreaBorderHoverTests.cpp`; il rig sta in `RTAreaBorderPlanningSupport.h`.
 */

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderPlanningTheHoverAreaIsDrawnLikeTheDeclaredOneTest,
	"RefactorTactics.AreaBorder.Planning.TheHoverAreaIsDrawnLikeTheDeclaredOne",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderPlanningTheHoverAreaIsDrawnLikeTheDeclaredOneTest::RunTest(const FString&)
{
	using namespace RTAreaBorderTest;
	using namespace RTAreaBorderPlanningTest;

	// Due board costruite allo stesso modo: su una l'anteprima del bersaglio dichiarato, sulla gemella l'area sotto il cursore.
	FPlanningRig Declared;
	FPlanningRig Hovered;
	if (!TestTrue(TEXT("premessa: le due board gemelle, con le loro famiglie"), Declared.IsReady() && Hovered.IsReady()))
	{
		return false;
	}

	// Le colpite con due alleate dentro, come le da' `HexHitCells`: le alleate sono un sottoinsieme delle colpite, e una sta sul
	// perimetro, cosi' la contesa e il lato condiviso entrano nel confronto.
	const TArray<FRTCellId> Hit = IslandOf(0);
	const TArray<FRTCellId> Allies = { IslandCenter(0), Hit[0] };
	Declared.Board->SetPreviewHitCells(Hit, Allies);

	// Controllo positivo: il confronto non e' fra due board vuote, e il fuoco amico c'e'.
	if (!TestEqual(TEXT("controllo: l'anteprima dichiarata ha un'istanza per cella"), Declared.ShownCount(), Hit.Num()))
	{
		return false;
	}
	if (const FRTAreaBorderInstance* AllyMark = Declared.Find(IslandCenter(0), ERTAreaBorderLayer::Cells))
	{
		TestTrue(TEXT("controllo: la cella dell'alleata e' nel colore del fuoco amico"),
			HasColor(*AllyMark, ERTOverlayMeaning::FriendlyFire));
	}
	else
	{
		AddError(TEXT("controllo: la cella dell'alleata ha la sua istanza nello strato Cells"));
	}

	// La certezza oggi non cambia il disegno (il compositore legge il solo significato): le stesse istanze con l'area prevista e
	// con quella confermata. `FRTAreaBorderInstance::operator==` confronta cella, colore, lati luminosi e sottili, tratteggio,
	// strato e profondita'; la famiglia si confronta una per una.
	for (const bool bPredicted : { true, false })
	{
		const FString What = bPredicted ? TEXT("area prevista") : TEXT("area confermata");
		Hovered.Board->SetPreviewHoverHit(Hit, Allies, bPredicted);
		TestEqual(*FString::Printf(TEXT("%s: tante istanze quante la dichiarata"), *What), Hovered.ShownCount(), Declared.ShownCount());
		TestTrue(*FString::Printf(TEXT("%s: dietro le unita', le stesse istanze nello stesso ordine"), *What),
			Hovered.Behind->GetShown() == Declared.Behind->GetShown());
		TestTrue(*FString::Printf(TEXT("%s: davanti alle unita', le stesse istanze nello stesso ordine"), *What),
			Hovered.Front->GetShown() == Declared.Front->GetShown());
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderPlanningTheHoverAreaIsItsOwnDataTest,
	"RefactorTactics.AreaBorder.Planning.TheHoverAreaIsItsOwnData",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderPlanningTheHoverAreaIsItsOwnDataTest::RunTest(const FString&)
{
	using namespace RTAreaBorderPlanningTest;

	FPlanningRig Rig;
	if (!TestTrue(TEXT("premessa: la board, le sue due famiglie e i due line batcher"), Rig.IsReady())) { return false; }
	ARTHexMapActor* Board = Rig.Board;
	const TArray<FRTCellId> Declared = IslandOf(0);
	const TArray<FRTCellId> Hover = IslandOf(1);
	const TArray<FRTCellId> Elsewhere = IslandOf(2);
	const FRTOverlayArea& HoverHit = Board->GetPreviewHoverHitArea();
	const FRTOverlayArea& HoverAlly = Board->GetPreviewHoverAllyArea();

	// L'anteprima dichiarata, poi l'area sotto il cursore su un'altra isola: la seconda non tocca la prima.
	Board->SetPreviewHitCells(Declared, { Declared[0] });
	Board->SetPreviewHoverHit(Hover, { Hover[0] }, /*bPredicted=*/ true);
	TestEqual(TEXT("le colpite dichiarate restano le sue"), Board->NumPreviewHitCells(), Declared.Num());
	TestEqual(TEXT("e cosi' la sua alleata"), Board->NumPreviewAllyHitCells(), 1);
	TestTrue(TEXT("una colpita dichiarata e' ancora colpita"), Board->IsPreviewHitCell(Declared[1]));
	TestTrue(TEXT("e l'alleata dichiarata ancora alleata"), Board->IsPreviewAllyHitCell(Declared[0]));
	for (const FRTCellId& Cell : Hover)
	{
		TestFalse(*FString::Printf(TEXT("%s, sotto il cursore: non e' una colpita dichiarata"), *Cell.ToString()),
			Board->IsPreviewHitCell(Cell));
	}
	TestFalse(TEXT("l'alleata sotto il cursore non e' un'alleata dichiarata"), Board->IsPreviewAllyHitCell(Hover[0]));

	// Le celle sotto il cursore sono quelle date, nei due significati dell'area colpita.
	TestTrue(TEXT("sotto il cursore: le colpite date"), HoverHit.Cells == Hover);
	TestTrue(TEXT("sotto il cursore: le alleate date"), HoverAlly.Cells == TArray<FRTCellId>({ Hover[0] }));
	TestTrue(TEXT("sotto il cursore: le colpite sono un attacco"), HoverHit.Meaning == ERTOverlayMeaning::Attack);
	TestTrue(TEXT("sotto il cursore: le alleate sono fuoco amico"), HoverAlly.Meaning == ERTOverlayMeaning::FriendlyFire);

	// Il conto per significato le somma: e' l'oracolo che i test di azzeramento leggono.
	TestEqual(TEXT("Attack conta le dichiarate e quelle sotto il cursore"),
		Board->NumPlanningPreviewCells(ERTOverlayMeaning::Attack), Declared.Num() + Hover.Num());
	TestEqual(TEXT("FriendlyFire conta le due alleate"), Board->NumPlanningPreviewCells(ERTOverlayMeaning::FriendlyFire), 2);
	TestEqual(TEXT("sulla board le due aree, ciascuna con le sue istanze"), Rig.ShownCount(), Declared.Num() + Hover.Num());

	// Il verso opposto: un'altra anteprima dichiarata non tocca l'area sotto il cursore, nemmeno quando la svuota.
	Board->SetPreviewHitCells(Elsewhere, {});
	TestTrue(TEXT("dichiarata altrove: le colpite sotto il cursore restano"), HoverHit.Cells == Hover);
	TestTrue(TEXT("dichiarata altrove: e le loro alleate"), HoverAlly.Cells == TArray<FRTCellId>({ Hover[0] }));
	Board->SetPreviewHitCells({}, {});
	TestTrue(TEXT("dichiarata spenta: le colpite sotto il cursore restano"), HoverHit.Cells == Hover);
	TestEqual(TEXT("dichiarata spenta: Attack conta le sole sotto il cursore"),
		Board->NumPlanningPreviewCells(ERTOverlayMeaning::Attack), Hover.Num());
	TestEqual(TEXT("dichiarata spenta: sulla board resta l'area sotto il cursore"), Rig.ShownCount(), Hover.Num());

	// E svuotare l'area sotto il cursore non spegne la dichiarata.
	Board->SetPreviewHitCells(Declared, { Declared[0] });
	Board->SetPreviewHoverHit({}, {}, /*bPredicted=*/ false);
	TestEqual(TEXT("sotto il cursore spenta: la dichiarata resta"), Board->NumPreviewHitCells(), Declared.Num());
	TestEqual(TEXT("sotto il cursore spenta: Attack conta le sole dichiarate"),
		Board->NumPlanningPreviewCells(ERTOverlayMeaning::Attack), Declared.Num());
	TestEqual(TEXT("sotto il cursore spenta: sulla board resta la dichiarata"), Rig.ShownCount(), Declared.Num());

	// La certezza: `bPredicted` arriva in tutte e due le aree, nei due valori. Prima il vero: il falso dopo prova che si
	// riscrive, e non che resta il valore di default.
	for (const bool bPredicted : { true, false })
	{
		Board->SetPreviewHoverHit(Hover, { Hover[0] }, bPredicted);
		const ERTOverlayCertainty Expected = bPredicted ? ERTOverlayCertainty::Predicted : ERTOverlayCertainty::Confirmed;
		const TCHAR* What = bPredicted ? TEXT("prevista") : TEXT("confermata");
		TestTrue(*FString::Printf(TEXT("%s: la certezza delle colpite"), What), HoverHit.Certainty == Expected);
		TestTrue(*FString::Printf(TEXT("%s: la certezza delle alleate"), What), HoverAlly.Certainty == Expected);
	}

	// L'azzeramento unico le spegne tutte e due, nel modello e sulla board.
	TestTrue(TEXT("premessa: prima dell'azzeramento le due aree sono accese"),
		Board->NumPreviewHitCells() > 0 && HoverHit.Cells.Num() > 0 && HoverAlly.Cells.Num() > 0);
	Board->ClearPlanningPreview();
	TestEqual(TEXT("azzerata: nessuna colpita dichiarata"), Board->NumPreviewHitCells(), 0);
	TestEqual(TEXT("azzerata: nessuna colpita sotto il cursore"), HoverHit.Cells.Num(), 0);
	TestEqual(TEXT("azzerata: nessuna alleata sotto il cursore"), HoverAlly.Cells.Num(), 0);
	TestEqual(TEXT("azzerata: Attack a zero"), Board->NumPlanningPreviewCells(ERTOverlayMeaning::Attack), 0);
	TestEqual(TEXT("azzerata: FriendlyFire a zero"), Board->NumPlanningPreviewCells(ERTOverlayMeaning::FriendlyFire), 0);
	TestEqual(TEXT("azzerata: nessuna istanza"), Rig.ShownCount(), 0);
	return true;
}

/**
 * **A pari significato la dichiarata vince sull'area sotto il cursore** (#3512): la contesa del compositore premia la priorita' della
 * palette e, a parita', la richiesta che viene prima, e l'ordine delle richieste e' quello degli slot (`ERTAreaBorderSlot`), dove `Hit`
 * viene prima di `HoverHit`. Una board, due aree d'attacco sovrapposte di una riga: la dichiarata su `r = 0` e `r = 1`, quella sotto il
 * cursore su `r = 1` e `r = 2`. Ogni cella in comune ha un'istanza sola, coi lati luminosi del perimetro della DICHIARATA; il lato fra le
 * celle in comune e quelle della sola area sotto il cursore si accende una volta, dalla parte della dichiarata. Se gli slot dell'area
 * sotto il cursore venissero prima di `Hit`, le celle in comune avrebbero il perimetro dell'altra, e quel lato non si accenderebbe.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderPlanningTheDeclaredAreaWinsTiesWithTheHoverAreaTest,
	"RefactorTactics.AreaBorder.Planning.TheDeclaredAreaWinsTiesWithTheHoverArea",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderPlanningTheDeclaredAreaWinsTiesWithTheHoverAreaTest::RunTest(const FString&)
{
	using namespace RTAreaBorderTest;
	using namespace RTAreaBorderPlanningTest;

	FPlanningRig Rig;
	if (!TestTrue(TEXT("premessa: la board, le sue due famiglie e i due line batcher"), Rig.IsReady())) { return false; }
	TArray<FRTCellId> Declared;
	TArray<FRTCellId> Hover;
	TArray<FRTCellId> Shared;
	TArray<FRTCellId> HoverOnly;
	for (int32 Q = -2; Q <= 1; ++Q)
	{
		Declared.Append({ FRTCellId(Q, 0, 0), FRTCellId(Q, 1, 0) });
		Hover.Append({ FRTCellId(Q, 1, 0), FRTCellId(Q, 2, 0) });
		Shared.Add(FRTCellId(Q, 1, 0));
		HoverOnly.Add(FRTCellId(Q, 2, 0));
	}
	// Le premesse: i due perimetri differiscono su ogni cella in comune, cosi' la maschera dice chi l'ha vinta; e fra le celle in comune
	// e quelle della sola area sotto il cursore ci sono lati, cosi' «acceso una volta» ha qualcosa da contare.
	int32 SidesBetween = 0;
	for (const FRTCellId& Cell : Shared)
	{
		TestTrue(*FString::Printf(TEXT("premessa: su %s i due perimetri differiscono"), *Cell.ToString()),
			PerimeterOf(Declared, Cell) != PerimeterOf(Hover, Cell));
		for (const ERTHexDirection Dir : AllDirections)
		{
			SidesBetween += HoverOnly.Contains(URTHexLibrary::Neighbor(Cell, Dir)) ? 1 : 0;
		}
	}
	if (!TestTrue(TEXT("premessa: lati fra le celle in comune e quelle della sola area sotto il cursore"), SidesBetween > 0))
	{
		return false;
	}

	Rig.Board->SetPreviewHitCells(Declared, {});
	Rig.Board->SetPreviewHoverHit(Hover, {}, /*bPredicted=*/ false);

	for (const FRTCellId& Cell : Shared)
	{
		const FString Where = Cell.ToString();
		TestEqual(*FString::Printf(TEXT("%s, in comune: un'istanza sola"), *Where), Rig.CountAt(Cell, ERTAreaBorderLayer::Cells), 1);
		const FRTAreaBorderInstance* Instance = Rig.Find(Cell, ERTAreaBorderLayer::Cells);
		if (!TestNotNull(*FString::Printf(TEXT("%s, in comune: l'istanza c'e'"), *Where), Instance))
		{
			continue;
		}
		TestTrue(*FString::Printf(TEXT("%s, in comune: nel colore dell'attacco"), *Where), HasColor(*Instance, ERTOverlayMeaning::Attack));
		TestMask(*this, FString::Printf(TEXT("%s, in comune: i lati luminosi sono il perimetro della dichiarata"), *Where),
			Instance->GlowMask, PerimeterOf(Declared, Cell));
		for (const ERTHexDirection Dir : AllDirections)
		{
			const FRTCellId Other = URTHexLibrary::Neighbor(Cell, Dir);
			const FRTAreaBorderInstance* OtherInstance = HoverOnly.Contains(Other) ? Rig.Find(Other, ERTAreaBorderLayer::Cells) : nullptr;
			if (!OtherInstance)
			{
				continue;
			}
			uint8 Back = 0; // il lato di `Other` che guarda `Cell`
			for (const ERTHexDirection Toward : AllDirections)
			{
				if (URTHexLibrary::Neighbor(Other, Toward) == Cell)
				{
					Back = BitOf(Toward);
				}
			}
			const bool bDeclaredSide = (Instance->GlowMask & BitOf(Dir)) != 0;
			const bool bHoverSide = (OtherInstance->GlowMask & Back) != 0;
			TestTrue(*FString::Printf(TEXT("%s verso %s: il lato fra le due aree si accende una volta, dalla parte della dichiarata"), *Where,
				*Other.ToString()), bDeclaredSide && !bHoverSide);
		}
	}
	TestEqual(TEXT("una istanza per cella delle due aree, ne' una in piu' ne' una in meno"), Rig.ShownCount(),
		Declared.Num() + HoverOnly.Num());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderPlanningAHoverCellOutsideTheMapIsNotDrawnTest,
	"RefactorTactics.AreaBorder.Planning.AHoverCellOutsideTheMapIsNotDrawn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderPlanningAHoverCellOutsideTheMapIsNotDrawnTest::RunTest(const FString&)
{
	using namespace RTAreaBorderTest;
	using namespace RTAreaBorderPlanningTest;

	FPlanningRig Rig;
	if (!TestTrue(TEXT("premessa: la board, le sue due famiglie e i due line batcher"), Rig.IsReady())) { return false; }
	ARTHexMapActor* Board = Rig.Board;

	// Una cella oltre il raggio della board, e lontana dall'isola: nessun lato in comune, quindi il perimetro dell'isola non cambia.
	const TArray<FRTCellId> Island = IslandOf(0);
	const FRTCellId Outside(ArenaRadius + 10, 0, 0);
	FTransform Pose;
	if (!TestFalse(TEXT("premessa: la board non sa posare la cella, e' fuori dalla mappa"),
			Board->PoseAreaBorderCell(Outside, ERTAreaBorderLayer::Cells, Pose)))
	{
		return false;
	}
	TestTrue(TEXT("controllo: una cella dell'isola invece si posa"), Board->PoseAreaBorderCell(Island[0], ERTAreaBorderLayer::Cells, Pose));

	// La cella fuori mappa fra le colpite e come alleata: il caso peggiore, perche' come alleata vince la contesa della sua cella.
	TArray<FRTCellId> WithOutside = Island;
	WithOutside.Add(Outside);
	Board->SetPreviewHoverHit(WithOutside, { Outside }, /*bPredicted=*/ false);

	// Si copia e basta: l'attore tiene le celle come gli arrivano, e chi le posa salta quella che la mappa non ha.
	TestTrue(TEXT("il dato e' quello dato, la cella fuori mappa compresa"), Board->GetPreviewHoverHitArea().Cells == WithOutside);
	TestEqual(TEXT("la cella fuori mappa non ha istanze, in nessuna famiglia"),
		CountOn(Rig.Behind->GetShown(), Outside) + CountOn(Rig.Front->GetShown(), Outside), 0);
	// E non fa cadere niente: l'isola c'e' intera, coi suoi lati, e non c'e' un'istanza in piu' ne' una in meno. Un errore nel log
	// farebbe fallire il test da se'.
	ExpectShown(*this, Rig, TEXT("l'isola sotto il cursore"),
		{ MakeWant(Island, ERTOverlayMeaning::Attack, ERTAreaBorderLayer::Cells, false, /*bGlow=*/ true, /*bThin=*/ true) });

	// La stessa strada dell'anteprima dichiarata: con le stesse celle, la dichiarata posa esattamente le stesse istanze.
	const TArray<FRTAreaBorderInstance> HoverBehind = Rig.Behind->GetShown();
	const TArray<FRTAreaBorderInstance> HoverFront = Rig.Front->GetShown();
	Board->ClearPlanningPreview();
	Board->SetPreviewHitCells(WithOutside, { Outside });
	TestTrue(TEXT("la dichiarata, con le stesse celle: le stesse istanze dietro"), Rig.Behind->GetShown() == HoverBehind);
	TestTrue(TEXT("e davanti"), Rig.Front->GetShown() == HoverFront);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
