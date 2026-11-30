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
