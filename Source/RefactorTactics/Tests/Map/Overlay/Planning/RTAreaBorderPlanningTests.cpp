#include "Misc/AutomationTest.h"
#include "Map/RTCellId.h"
#include "Map/Actor/RTHexMapActor.h"
#include "Map/Actor/RTOverlayArea.h"
#include "Map/Actor/RTOverlayPalette.h"
#include "Map/Overlay/RTAreaBorderPresenter.h"
#include "Map/Overlay/RTAreaBorderSlots.h"
#include "Map/Overlay/RTAreaBorderTypes.h"
#include "Tests/Map/Overlay/Planning/RTAreaBorderPlanningSupport.h"

#if WITH_DEV_AUTOMATION_TESTS

/**
 * Le aree di pianificazione passano dai segmenti alle famiglie di istanze (#4192, Task 6): la RESA. Si misurano le ISTANZE
 * che le due famiglie mostrano e i SEGMENTI che i due line batcher del mondo ricevono: i test girano con un RHI nullo, e che
 * il materiale le disegni davvero e' della finestra di gioco. Il rig e l'oracolo stanno in `RTAreaBorderPlanningSupport.h`;
 * lo stato (Tick, azzeramento) e' in `RTAreaBorderPlanningStateTests.cpp`.
 *
 * Il contratto, in tre meta' che si provano insieme: un'area si vede a istanze e NON a segmenti; le linee che restano (la
 * polilinea del percorso, la linea di mira, il tiro interrotto) restano a segmenti, in numero esatto; e quando piu' segni
 * cadono sulla stessa cella, cio' che resta leggibile e' fissato da un test, non lasciato alla palette.
 */

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderPlanningAreasBecomeInstancesNotLinesTest,
	"RefactorTactics.AreaBorder.Planning.AreasBecomeInstancesNotLines",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderPlanningAreasBecomeInstancesNotLinesTest::RunTest(const FString&)
{
	using namespace RTAreaBorderTest;
	using namespace RTAreaBorderPlanningTest;

	FPlanningRig Rig;
	if (!TestTrue(TEXT("premessa: la board, le sue due famiglie e i due line batcher"), Rig.IsReady())) { return false; }

	const TArray<FRTCellId> Island0 = IslandOf(0);
	const TArray<FRTCellId> Island1 = IslandOf(1);
	const TArray<FRTCellId> Island2 = IslandOf(2);
	const ERTAreaBorderLayer Cells = ERTAreaBorderLayer::Cells;

	// Ogni setter da solo, con celle note: le istanze sono quelle della tabella degli slot (il tratteggio e lo strato li
	// decide lei, il colore e la profondita' la palette) e i segmenti che i due batcher ricevono sono zero.
	const auto RunCase = [&](const TCHAR* What, const TFunction<void()>& Call, const TArray<FPlanningWant>& Wants)
	{
		Rig.Board->ClearPlanningPreview();
		if (!TestEqual(*FString::Printf(TEXT("%s: premessa, si parte da zero istanze"), What), Rig.ShownCount(), 0))
		{
			return;
		}
		Call();
		ExpectShown(*this, Rig, What, Wants);

		Rig.Frame();
		TestEqual(*FString::Printf(TEXT("%s: nessun segmento nel batcher normale"), What), Rig.WorldSegments(), 0);
		TestEqual(*FString::Printf(TEXT("%s: nessun segmento nel batcher in primo piano"), What), Rig.FrontSegments(), 0);
	};

	RunCase(TEXT("SetPreviewReachableCells"), [&] { Rig.Board->SetPreviewReachableCells(Island0, Island1); },
		{ MakeWant(Island0, ERTOverlayMeaning::Movement),
		  MakeWant(Island1, ERTOverlayMeaning::MovementOverBudget) });

	RunCase(TEXT("SetPreviewRangeCells"), [&] { Rig.Board->SetPreviewRangeCells(Island0); },
		{ MakeWant(Island0, ERTOverlayMeaning::AbilityRange) });

	// Le due aree del fuoco: stesso significato, tutte e due tratteggiate (sono previsioni).
	RunCase(TEXT("SetPreviewFocusAreas"), [&] { Rig.Board->SetPreviewFocusAreas(Island0, Island1); },
		{ MakeWant(Island0, ERTOverlayMeaning::Movement, ERTAreaBorderLayer::Base, /*bDashed=*/ true),
		  MakeWant(Island1, ERTOverlayMeaning::Movement, ERTAreaBorderLayer::Base, /*bDashed=*/ true) });

	// I tre stati della portata: tratteggiato solo quello senza verdetto, e il colore dice gli altri due. Tutti e tre DIETRO
	// le unita', come oggi: il vecchio disegno li faceva alla profondita' del mondo, e la palette risponderebbe «davanti».
	// La famiglia e' scritta a mano (`InFront(false)`), non letta dalla palette: se la palette cambia, o la tabella la segue
	// per sbaglio, il test lo dice.
	RunCase(TEXT("SetPreviewSkillRange"), [&] { Rig.Board->SetPreviewSkillRange(Island0, Island1, Island2); },
		{ MakeWant(Island0, ERTOverlayMeaning::AbilityRange).InFront(false),
		  MakeWant(Island1, ERTOverlayMeaning::AbilityRangeBlocked).InFront(false),
		  MakeWant(Island2, ERTOverlayMeaning::AbilityRangeUnverdicted, ERTAreaBorderLayer::Base, /*bDashed=*/ true)
			.InFront(false) });

	// Le colpite stanno nello strato `Cells`, col perimetro luminoso e i lati sottili di ogni cella.
	RunCase(TEXT("SetPreviewHitCells"), [&] { Rig.Board->SetPreviewHitCells(Island0, Island1); },
		{ MakeWant(Island0, ERTOverlayMeaning::Attack, Cells, false, /*bGlow=*/ true, /*bThin=*/ true),
		  MakeWant(Island1, ERTOverlayMeaning::FriendlyFire, Cells, false, /*bGlow=*/ true, /*bThin=*/ true) });

	// Il fuoco amico resta visibile: le alleate sono un SOTTOINSIEME delle colpite (`SetPreviewHitCells`), e la cella con
	// l'alleato esce una volta sola, col colore del fuoco amico. Un disegno che le lasciasse tutte e due la nasconderebbe
	// sotto il rosso, e l'avviso che deve arrivare prima del lock-in non arriverebbe.
	{
		const FRTCellId Center = IslandCenter(0);
		Rig.Board->ClearPlanningPreview();
		Rig.Board->SetPreviewHitCells(Island0, { Center });
		TestEqual(TEXT("colpite con un'alleata: una istanza per cella, non una di piu' per l'alleata"),
			Rig.ShownCount(), Island0.Num());
		for (const FRTCellId& Cell : Island0)
		{
			const bool bAlly = Cell == Center;
			const FRTAreaBorderInstance* Instance = Rig.Find(Cell, Cells);
			if (!TestNotNull(*FString::Printf(TEXT("%s: l'istanza c'e'"), *Cell.ToString()), Instance)) { continue; }
			TestTrue(*FString::Printf(TEXT("%s: %s"), *Cell.ToString(), bAlly ? TEXT("fuoco amico") : TEXT("attacco")),
				HasColor(*Instance, bAlly ? ERTOverlayMeaning::FriendlyFire : ERTOverlayMeaning::Attack));
			TestMask(*this, FString::Printf(TEXT("%s: lati luminosi"), *Cell.ToString()), Instance->GlowMask,
				bAlly ? AllSides : PerimeterOf(Island0, Cell));
			TestMask(*this, FString::Printf(TEXT("%s: lati sottili"), *Cell.ToString()), Instance->ThinMask, AllSides);
		}
	}

	// Controllo positivo: i due batcher di QUESTO mondo ricevono davvero le linee, quindi gli zero qui sopra non sono vuoti.
	Rig.Board->ClearPlanningPreview();
	Rig.Board->SetPreviewPath({ IslandCenter(0), Island0[0] });
	Rig.Frame();
	TestEqual(TEXT("controllo positivo: una polilinea di due celle e' un segmento nel batcher normale"),
		Rig.WorldSegments(), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderPlanningLinesThatStayAreCountedExactlyTest,
	"RefactorTactics.AreaBorder.Planning.LinesThatStayAreCountedExactly",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderPlanningLinesThatStayAreCountedExactlyTest::RunTest(const FString&)
{
	using namespace RTAreaBorderTest;
	using namespace RTAreaBorderPlanningTest;

	FPlanningRig Rig;
	if (!TestTrue(TEXT("premessa: la board, le sue due famiglie e i due line batcher"), Rig.IsReady())) { return false; }

	const ERTAreaBorderLayer Cells = ERTAreaBorderLayer::Cells;
	const TArray<FRTCellId> Row = { FRTCellId(-3, 0, 0), FRTCellId(-2, 0, 0), FRTCellId(-1, 0, 0), FRTCellId(0, 0, 0) };
	const FRTCellId Origin(-2, 1, 0);
	const FRTCellId Aim(2, 0, 0);
	const FRTCellId SightFrom(-3, 2, 0);
	const FRTCellId SightStop(1, 0, 0);

	// Il percorso: la polilinea e' `N - 1` segmenti nel batcher normale, le celle sono `N` istanze nello strato `Cells`.
	// Nessun'altra linea: il contorno di ogni cella non e' piu' un segmento.
	Rig.Board->SetPreviewPath(Row);
	ExpectShown(*this, Rig, TEXT("percorso di N celle"),
		{ MakeWant(Row, ERTOverlayMeaning::PathTrace, Cells, false, /*bGlow=*/ false, /*bThin=*/ true) });
	Rig.Frame();
	TestEqual(TEXT("percorso di N celle: N - 1 segmenti, la sola polilinea"), Rig.WorldSegments(), Row.Num() - 1);
	TestEqual(TEXT("percorso: niente nel batcher in primo piano"), Rig.FrontSegments(), 0);
	TestTrue(TEXT("percorso: la polilinea ha il colore del percorso"),
		AllLinesAre(Rig.WorldLines, ERTOverlayMeaning::PathTrace));

	// Il bordo: una cella sola e' una istanza e nessun segmento.
	Rig.Board->SetPreviewPath({ Row[0] });
	Rig.Frame();
	TestEqual(TEXT("percorso di una cella: nessun segmento"), Rig.WorldSegments(), 0);
	TestEqual(TEXT("percorso di una cella: una istanza"), Rig.ShownCount(), 1);
	Rig.Board->ClearPlanningPreview();

	// L'attacco con l'origine CERTA: la linea di mira e' un segmento in primo piano (attraversa le unita'), l'origine e' una
	// istanza nello strato `Cursor`. L'origine PREVISTA spezza la linea: otto tratti, quattro disegnati, e il numero non dipende dalla distanza.
	constexpr int32 PredictedAimSegments = 4;
	Rig.Board->SetPreviewAttack(Origin, Aim, /*bValid=*/ true, /*bOriginPredicted=*/ false);
	ExpectShown(*this, Rig, TEXT("attacco con origine certa"),
		{ MakeWant({ Origin }, ERTOverlayMeaning::AttackOriginAim, ERTAreaBorderLayer::Cursor, false, /*bGlow=*/ true, /*bThin=*/ false) });
	Rig.Frame();
	TestEqual(TEXT("origine certa: un segmento, la linea di mira, in primo piano"), Rig.FrontSegments(), 1);
	TestEqual(TEXT("origine certa: niente nel batcher normale"), Rig.WorldSegments(), 0);
	TestTrue(TEXT("origine certa: la linea ha il colore della mira"),
		AllLinesAre(Rig.FrontLines, ERTOverlayMeaning::AttackOriginAim));

	Rig.Board->SetPreviewAttack(Origin, Aim, /*bValid=*/ true, /*bOriginPredicted=*/ true);
	ExpectShown(*this, Rig, TEXT("attacco con origine prevista"),
		{ MakeWant({ Origin }, ERTOverlayMeaning::AttackOriginAim, ERTAreaBorderLayer::Cursor, false, /*bGlow=*/ true, /*bThin=*/ false) });
	Rig.Frame();
	TestEqual(TEXT("origine prevista: i soli tratti della linea di mira, in primo piano"),
		Rig.FrontSegments(), PredictedAimSegments);
	TestEqual(TEXT("origine prevista: niente nel batcher normale"), Rig.WorldSegments(), 0);

	// Un attacco non valido non ha ne' linea ne' origine.
	Rig.Board->SetPreviewAttack(Origin, Aim, /*bValid=*/ false, /*bOriginPredicted=*/ false);
	Rig.Frame();
	TestEqual(TEXT("attacco non valido: nessuna istanza"), Rig.ShownCount(), 0);
	TestEqual(TEXT("attacco non valido: nessun segmento"), Rig.FrontSegments() + Rig.WorldSegments(), 0);

	// Il tiro interrotto: la linea e' un segmento in primo piano, la cella che blocca e' una istanza.
	Rig.Board->SetPreviewSightBlock(/*bBlocked=*/ true, SightFrom, SightStop);
	ExpectShown(*this, Rig, TEXT("tiro interrotto"),
		{ MakeWant({ SightStop }, ERTOverlayMeaning::Vision, Cells, false, /*bGlow=*/ false, /*bThin=*/ true) });
	Rig.Frame();
	TestEqual(TEXT("tiro interrotto: la sola linea del tiro, in primo piano"), Rig.FrontSegments(), 1);
	TestEqual(TEXT("tiro interrotto: niente nel batcher normale"), Rig.WorldSegments(), 0);
	TestTrue(TEXT("tiro interrotto: la linea ha il colore della vista"),
		AllLinesAre(Rig.FrontLines, ERTOverlayMeaning::Vision));

	Rig.Board->SetPreviewSightBlock(/*bBlocked=*/ false, SightFrom, SightStop);
	Rig.Frame();
	TestEqual(TEXT("tiro non interrotto: nessuna istanza"), Rig.ShownCount(), 0);
	TestEqual(TEXT("tiro non interrotto: nessun segmento"), Rig.FrontSegments() + Rig.WorldSegments(), 0);

	// Tutte e tre insieme (celle distinte): le linee si sommano e le istanze pure, senza che una tolga qualcosa all'altra.
	const TArray<FRTCellId> ShortRow = { Row[0], Row[1], Row[2] };
	Rig.Board->SetPreviewPath(ShortRow);
	Rig.Board->SetPreviewAttack(Origin, Aim, /*bValid=*/ true, /*bOriginPredicted=*/ false);
	Rig.Board->SetPreviewSightBlock(/*bBlocked=*/ true, SightFrom, SightStop);
	ExpectShown(*this, Rig, TEXT("percorso, attacco e tiro interrotto insieme"),
		{ MakeWant(ShortRow, ERTOverlayMeaning::PathTrace, Cells, false, /*bGlow=*/ false, /*bThin=*/ true),
		  MakeWant({ Origin }, ERTOverlayMeaning::AttackOriginAim, ERTAreaBorderLayer::Cursor, false, /*bGlow=*/ true, /*bThin=*/ false),
		  MakeWant({ SightStop }, ERTOverlayMeaning::Vision, Cells, false, /*bGlow=*/ false, /*bThin=*/ true) });
	Rig.Frame();
	TestEqual(TEXT("insieme: la polilinea nel batcher normale"), Rig.WorldSegments(), ShortRow.Num() - 1);
	TestEqual(TEXT("insieme: la mira e il tiro interrotto in primo piano"), Rig.FrontSegments(), 2);
	return true;
}

/**
 * La contesa delle celle fra i segni di una cella (#4192, Ruling 13). Il vecchio disegno annidava i contorni a scale diverse,
 * quindi piu' significati si leggevano sulla stessa cella; il nuovo ha UN vincitore per cella e per strato. Qui si fissa cosa
 * resta leggibile quando i segni coincidono, passando dai setter veri dell'attore.
 *
 * Le priorita' della palette da cui dipende l'esito sono asserite a parte: se la palette cambia, il test lo dice.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderPlanningOriginInsideTheHitAreaKeepsBothMarksTest,
	"RefactorTactics.AreaBorder.Planning.OriginInsideTheHitAreaKeepsBothMarks",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderPlanningOriginInsideTheHitAreaKeepsBothMarksTest::RunTest(const FString&)
{
	using namespace RTAreaBorderTest;
	using namespace RTAreaBorderPlanningTest;

	FPlanningRig Rig;
	if (!TestTrue(TEXT("premessa: la board, le sue due famiglie e i due line batcher"), Rig.IsReady())) { return false; }

	// La premessa che rende il caso un caso: l'area colpita batterebbe l'origine, se stessero nello stesso strato.
	TestTrue(TEXT("premessa: Attack ha priorita' piu' alta di AttackOriginAim, quindi nello stesso strato l'origine sparirebbe"),
		URTOverlayPalette::PriorityFor(ERTOverlayMeaning::Attack) > URTOverlayPalette::PriorityFor(ERTOverlayMeaning::AttackOriginAim));

	// `HexHitCells` con forma `Area` non esclude l'origine: la cella da cui si attacca sta dentro l'area colpita.
	const TArray<FRTCellId> Hit = IslandOf(0);
	const FRTCellId Origin = IslandCenter(0);
	const FRTCellId Aim = IslandCenter(1);
	Rig.Board->SetPreviewHitCells(Hit, {});
	Rig.Board->SetPreviewAttack(Origin, Aim, /*bValid=*/ true, /*bOriginPredicted=*/ false);

	// Sulla cella d'origine ci sono tutte e due: l'area colpita nello strato `Cells`, l'origine nello strato `Cursor`.
	const FRTAreaBorderInstance* AreaMark = Rig.Find(Origin, ERTAreaBorderLayer::Cells);
	const FRTAreaBorderInstance* OriginMark = Rig.Find(Origin, ERTAreaBorderLayer::Cursor);
	if (TestNotNull(TEXT("sulla cella d'origine c'e' l'istanza dell'area colpita, nello strato Cells"), AreaMark))
	{
		TestTrue(TEXT("e ha il colore dell'attacco: la cella resta dentro la zona rossa"), HasColor(*AreaMark, ERTOverlayMeaning::Attack));
	}
	if (TestNotNull(TEXT("sulla cella d'origine c'e' ANCHE l'istanza dell'origine, nello strato Cursor"), OriginMark))
	{
		TestTrue(TEXT("e ha il colore dell'origine: la cella si legge «da qui parte l'attacco»"),
			HasColor(*OriginMark, ERTOverlayMeaning::AttackOriginAim));
		TestMask(*this, TEXT("l'origine ha i sei lati luminosi (Ruling 17)"), OriginMark->GlowMask, AllSides);
		TestMask(*this, TEXT("e nessun lato sottile, senza il tasto"), OriginMark->ThinMask, 0);
	}
	TestEqual(TEXT("una sola istanza dell'area colpita sulla cella d'origine"), Rig.CountAt(Origin, ERTAreaBorderLayer::Cells), 1);
	TestEqual(TEXT("una sola istanza dell'origine sulla cella d'origine"), Rig.CountAt(Origin, ERTAreaBorderLayer::Cursor), 1);

	// Il perimetro rosso e' intatto: l'origine si aggiunge, non toglie niente all'area colpita.
	for (const FRTCellId& Cell : Hit)
	{
		const FRTAreaBorderInstance* Instance = Rig.Find(Cell, ERTAreaBorderLayer::Cells);
		if (TestNotNull(*FString::Printf(TEXT("%s: l'area colpita c'e' ancora"), *Cell.ToString()), Instance))
		{
			TestMask(*this, FString::Printf(TEXT("%s: il perimetro dell'area colpita"), *Cell.ToString()), Instance->GlowMask,
				PerimeterOf(Hit, Cell));
		}
	}
	TestEqual(TEXT("e non c'e' altro: le celle colpite piu' l'origine"), Rig.ShownCount(), Hit.Num() + 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderPlanningPathUnderTheHitAreaLosesItsCellMarkNotItsLineTest,
	"RefactorTactics.AreaBorder.Planning.PathUnderTheHitAreaLosesItsCellMarkNotItsLine",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderPlanningPathUnderTheHitAreaLosesItsCellMarkNotItsLineTest::RunTest(const FString&)
{
	using namespace RTAreaBorderTest;
	using namespace RTAreaBorderPlanningTest;

	FPlanningRig Rig;
	if (!TestTrue(TEXT("premessa: la board, le sue due famiglie e i due line batcher"), Rig.IsReady())) { return false; }

	TestTrue(TEXT("premessa: Attack ha priorita' piu' alta di PathTrace, quindi sulla cella condivisa vince l'area colpita"),
		URTOverlayPalette::PriorityFor(ERTOverlayMeaning::Attack) > URTOverlayPalette::PriorityFor(ERTOverlayMeaning::PathTrace));

	// Un percorso che attraversa l'area colpita: le prime due celle sono colpite, la terza no.
	const TArray<FRTCellId> Hit = IslandOf(0);
	const FRTCellId Shared0 = IslandCenter(0);
	const FRTCellId Shared1(-4, 0, 0);
	const FRTCellId Free(-3, 0, 0);
	if (!TestTrue(TEXT("premessa: le prime due celle del percorso sono colpite, la terza no"),
			Hit.Contains(Shared0) && Hit.Contains(Shared1) && !Hit.Contains(Free)))
	{
		return false;
	}
	const TArray<FRTCellId> Path = { Shared0, Shared1, Free };
	Rig.Board->SetPreviewHitCells(Hit, {});
	Rig.Board->SetPreviewPath(Path);

	for (const FRTCellId& Cell : { Shared0, Shared1 })
	{
		TestEqual(*FString::Printf(TEXT("%s: nello strato Cells una sola istanza (il segno del percorso cede)"), *Cell.ToString()),
			Rig.CountAt(Cell, ERTAreaBorderLayer::Cells), 1);
		const FRTAreaBorderInstance* Instance = Rig.Find(Cell, ERTAreaBorderLayer::Cells);
		if (TestNotNull(*FString::Printf(TEXT("%s: l'istanza c'e'"), *Cell.ToString()), Instance))
		{
			TestTrue(*FString::Printf(TEXT("%s: e vince l'area colpita, che e' piu' urgente"), *Cell.ToString()),
				HasColor(*Instance, ERTOverlayMeaning::Attack));
		}
	}
	const FRTAreaBorderInstance* FreeMark = Rig.Find(Free, ERTAreaBorderLayer::Cells);
	if (TestNotNull(TEXT("fuori dall'area colpita il segno del percorso c'e'"), FreeMark))
	{
		TestTrue(TEXT("nel colore del percorso"), HasColor(*FreeMark, ERTOverlayMeaning::PathTrace));
	}
	TestEqual(TEXT("istanze: le celle colpite piu' la cella libera del percorso"), Rig.ShownCount(), Hit.Num() + 1);

	// L'informazione del percorso si conserva: la polilinea ha tutti i suoi segmenti, anche sotto l'area colpita.
	Rig.Frame();
	TestEqual(TEXT("la polilinea ha tutti i suoi N - 1 segmenti"), Rig.WorldSegments(), Path.Num() - 1);
	TestTrue(TEXT("nel colore del percorso"), AllLinesAre(Rig.WorldLines, ERTOverlayMeaning::PathTrace));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderPlanningPathAndOriginOnTheSameCellKeepBothTest,
	"RefactorTactics.AreaBorder.Planning.PathAndOriginOnTheSameCellKeepBoth",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderPlanningPathAndOriginOnTheSameCellKeepBothTest::RunTest(const FString&)
{
	using namespace RTAreaBorderTest;
	using namespace RTAreaBorderPlanningTest;

	FPlanningRig Rig;
	if (!TestTrue(TEXT("premessa: la board, le sue due famiglie e i due line batcher"), Rig.IsReady())) { return false; }

	// Chi pianifica una carica parte dal percorso e spara dalla sua cella d'arrivo: l'origine sta sul percorso.
	const TArray<FRTCellId> Path = { FRTCellId(-3, 0, 0), FRTCellId(-2, 0, 0), FRTCellId(-1, 0, 0) };
	const FRTCellId Origin = Path[1];
	Rig.Board->SetPreviewPath(Path);
	Rig.Board->SetPreviewAttack(Origin, FRTCellId(2, 0, 0), /*bValid=*/ true, /*bOriginPredicted=*/ false);

	// Strati diversi: nessuno dei due vince sull'altro, e la cella porta il segno del percorso e quello dell'origine.
	const FRTAreaBorderInstance* PathMark = Rig.Find(Origin, ERTAreaBorderLayer::Cells);
	const FRTAreaBorderInstance* OriginMark = Rig.Find(Origin, ERTAreaBorderLayer::Cursor);
	if (TestNotNull(TEXT("sulla cella condivisa c'e' il segno del percorso, nello strato Cells"), PathMark))
	{
		TestTrue(TEXT("nel colore del percorso"), HasColor(*PathMark, ERTOverlayMeaning::PathTrace));
	}
	if (TestNotNull(TEXT("e c'e' il segno dell'origine, nello strato Cursor"), OriginMark))
	{
		TestTrue(TEXT("nel colore dell'origine"), HasColor(*OriginMark, ERTOverlayMeaning::AttackOriginAim));
		TestMask(*this, TEXT("con i sei lati luminosi"), OriginMark->GlowMask, AllSides);
		TestMask(*this, TEXT("e nessun lato sottile"), OriginMark->ThinMask, 0);
	}
	TestEqual(TEXT("istanze: le tre del percorso piu' l'origine"), Rig.ShownCount(), Path.Num() + 1);

	Rig.Frame();
	TestEqual(TEXT("la polilinea ha i suoi N - 1 segmenti"), Rig.WorldSegments(), Path.Num() - 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderPlanningCursorOnTheOriginTakesTheCursorLayerTest,
	"RefactorTactics.AreaBorder.Planning.CursorOnTheOriginTakesTheCursorLayer",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderPlanningCursorOnTheOriginTakesTheCursorLayerTest::RunTest(const FString&)
{
	using namespace RTAreaBorderTest;
	using namespace RTAreaBorderPlanningTest;

	FPlanningRig Rig;
	if (!TestTrue(TEXT("premessa: la board, le sue due famiglie e i due line batcher"), Rig.IsReady())) { return false; }

	TestTrue(TEXT("premessa: Hover ha priorita' piu' alta di AttackOriginAim, quindi nello strato Cursor il cursore vince"),
		URTOverlayPalette::PriorityFor(ERTOverlayMeaning::Hover) > URTOverlayPalette::PriorityFor(ERTOverlayMeaning::AttackOriginAim));

	// Il caso si fissa al presentatore, che e' dove la contesa si decide; dall'attore, con `SetHoveredCell`, lo prova
	// `Hover.CursorOnTheAttackOriginWins`. Gli slot si impostano dalla porta del presentatore.
	FRTAreaBorderPresenter& Presenter = Rig.Board->GetAreaBorderPresenter();
	const FRTCellId Origin(-2, 1, 0);
	const FRTCellId Elsewhere(2, -1, 0);
	Presenter.SetSlotArea(ERTAreaBorderSlot::AttackOrigin,
		RTAreaBorderSlots::SingleCellArea(ERTOverlayMeaning::AttackOriginAim, true, Origin));

	// Controllo: da solo, l'origine e' una istanza dello strato Cursor, nel suo colore.
	const FRTAreaBorderInstance* Alone = Rig.Find(Origin, ERTAreaBorderLayer::Cursor);
	if (TestNotNull(TEXT("controllo: da sola l'origine sta nello strato Cursor"), Alone))
	{
		TestTrue(TEXT("controllo: nel colore dell'origine"), HasColor(*Alone, ERTOverlayMeaning::AttackOriginAim));
	}

	// Il cursore sulla stessa cella: una sola istanza nello strato Cursor, e nel colore del cursore.
	FRTOverlayArea Hover;
	Hover.Meaning = ERTOverlayMeaning::Hover;
	Hover.Cells = { Origin };
	Presenter.SetSlotArea(ERTAreaBorderSlot::Hover, Hover);
	TestEqual(TEXT("cursore sull'origine: una sola istanza nello strato Cursor"), Rig.CountAt(Origin, ERTAreaBorderLayer::Cursor), 1);
	TestEqual(TEXT("e non ce ne sono altre"), Rig.ShownCount(), 1);
	if (const FRTAreaBorderInstance* Winner = Rig.Find(Origin, ERTAreaBorderLayer::Cursor))
	{
		TestTrue(TEXT("vince il cursore: puntare proprio la cella d'origine e' un gesto, e il cursore e' piu' urgente"),
			HasColor(*Winner, ERTOverlayMeaning::Hover));
	}

	// Il cursore se ne va: l'origine ricompare, e il cursore sta dove l'hai portato.
	Hover.Cells = { Elsewhere };
	Presenter.SetSlotArea(ERTAreaBorderSlot::Hover, Hover);
	TestEqual(TEXT("cursore altrove: le due istanze, una per cella"), Rig.ShownCount(), 2);
	if (const FRTAreaBorderInstance* Back = Rig.Find(Origin, ERTAreaBorderLayer::Cursor))
	{
		TestTrue(TEXT("sull'origine torna il suo colore"), HasColor(*Back, ERTOverlayMeaning::AttackOriginAim));
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
