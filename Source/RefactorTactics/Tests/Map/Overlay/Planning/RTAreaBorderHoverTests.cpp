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
 * Il cursore e' lo slot `Hover` (#4192, Task 7): la cella sotto il mouse non e' piu' un contorno giallo a segmenti ma un bordo
 * sottile e neutro, un'istanza dello strato `Cursor` nella famiglia davanti alle unita'. Qui si prova cio' che passa
 * dall'attore: `SetHoveredCell`, che il controller chiama a ogni fotogramma. Il rig sta in `RTAreaBorderPlanningSupport.h`.
 */

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderHoverCursorCellGetsAThinNeutralBorderTest,
	"RefactorTactics.AreaBorder.Hover.CursorCellGetsAThinNeutralBorder",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderHoverCursorCellGetsAThinNeutralBorderTest::RunTest(const FString&)
{
	using namespace RTAreaBorderTest;
	using namespace RTAreaBorderPlanningTest;

	FPlanningRig Rig;
	if (!TestTrue(TEXT("premessa: la board, le sue due famiglie e i due line batcher"), Rig.IsReady())) { return false; }
	ARTHexMapActor* Board = Rig.Board;
	const FRTCellId Cell(2, -1, 0);
	const FRTCellId Other(-3, 2, 0);

	TestTrue(TEXT("premessa: il cursore attraversa le unita', quindi sta nella famiglia davanti"),
		URTOverlayPalette::DrawsThroughUnits(ERTOverlayMeaning::Hover));
	TestEqual(TEXT("premessa: la board nasce senza istanze"), Rig.ShownCount(), 0);

	// Il cursore su una cella: una istanza nello strato `Cursor`, davanti, coi sei lati sottili e nessun lato luminoso.
	Board->SetHoveredCell(Cell, /*bValid=*/ true);
	const FRTAreaBorderInstance* Mark = FindInstance(Rig.Front->GetShown(), Cell, ERTAreaBorderLayer::Cursor);
	if (TestNotNull(TEXT("il cursore e' un'istanza dello strato Cursor, nella famiglia davanti"), Mark))
	{
		TestTrue(TEXT("nel colore di Hover"), HasColor(*Mark, ERTOverlayMeaning::Hover));
		TestMask(*this, TEXT("sei lati sottili"), Mark->ThinMask, AllSides);
		TestMask(*this, TEXT("nessun lato luminoso"), Mark->GlowMask, 0);
		TestFalse(TEXT("non tratteggiato"), Mark->bDashed);
		TestTrue(TEXT("davanti alle unita'"), Mark->bFront);
	}
	TestEqual(TEXT("dietro non c'e' niente"), Rig.Behind->GetShown().Num(), 0);
	TestEqual(TEXT("e il cursore e' l'unica istanza"), Rig.ShownCount(), 1);

	// Disegnato una volta sola: l'istanza, e non piu' un contorno a segmenti nel batcher in primo piano.
	Rig.Frame();
	TestEqual(TEXT("il cursore non e' un segmento nel batcher in primo piano"), Rig.FrontSegments(), 0);
	TestEqual(TEXT("ne' nel batcher normale"), Rig.WorldSegments(), 0);

	// Stessa cella una seconda volta: `SetHoveredCell` gira a ogni fotogramma, e deve costare un confronto. Il presentatore
	// ha gia' la richiesta che l'attore gli ha dato, quindi la stessa richiesta non cambia niente e nessuna famiglia si riscrive.
	const int32 FrontShows = Rig.Front->GetShowCount();
	const int32 BehindShows = Rig.Behind->GetShowCount();
	Board->SetHoveredCell(Cell, /*bValid=*/ true);
	TestEqual(TEXT("stessa cella: la famiglia davanti non si riscrive"), Rig.Front->GetShowCount(), FrontShows);
	TestEqual(TEXT("stessa cella: ne' quella dietro"), Rig.Behind->GetShowCount(), BehindShows);
	TestFalse(TEXT("stessa cella: la richiesta che il presentatore tiene e' gia' quella del cursore, che non cambia niente"),
		Board->GetAreaBorderPresenter().SetSlotArea(ERTAreaBorderSlot::Hover,
			RTAreaBorderSlots::SingleCellArea(ERTOverlayMeaning::Hover, /*bPresent=*/ true, Cell)));

	// Controllo positivo: un'altra cella riscrive la famiglia davanti, e solo quella, e il segno si sposta.
	Board->SetHoveredCell(Other, /*bValid=*/ true);
	TestEqual(TEXT("un'altra cella: la famiglia davanti si riscrive"), Rig.Front->GetShowCount(), FrontShows + 1);
	TestEqual(TEXT("un'altra cella: quella dietro no"), Rig.Behind->GetShowCount(), BehindShows);
	TestNull(TEXT("un'altra cella: sulla prima il segno non c'e' piu'"), Rig.Find(Cell, ERTAreaBorderLayer::Cursor));
	TestNotNull(TEXT("un'altra cella: sulla nuova c'e'"), Rig.Find(Other, ERTAreaBorderLayer::Cursor));
	TestEqual(TEXT("un'altra cella: sempre una sola istanza"), Rig.ShownCount(), 1);

	// Il cursore fuori dalla mappa: la validita' falsa toglie l'istanza.
	Board->SetHoveredCell(Other, /*bValid=*/ false);
	TestEqual(TEXT("cursore non valido: nessuna istanza"), Rig.ShownCount(), 0);

	// E fuori dalla mappa il controller lo ripete a ogni fotogramma, con una cella qualunque: cio' che e' assente non cambia
	// la richiesta, quindi non riscrive niente.
	const int32 FrontShowsOff = Rig.Front->GetShowCount();
	Board->SetHoveredCell(Cell, /*bValid=*/ false);
	Board->SetHoveredCell(FRTCellId(), /*bValid=*/ false);
	TestEqual(TEXT("cursore non valido ripetuto: la famiglia davanti non si riscrive"), Rig.Front->GetShowCount(), FrontShowsOff);
	TestFalse(TEXT("il modello dice quello che gli e' stato detto: il cursore non e' valido"), Board->IsHoveredCellValid());

	// Controllo positivo dei due batcher: ricevono davvero le linee di questo mondo, quindi gli zero qui sopra non sono vuoti.
	Board->SetPreviewPath({ Cell, Other });
	Rig.Frame();
	TestEqual(TEXT("controllo positivo: la polilinea di due celle e' un segmento nel batcher normale"), Rig.WorldSegments(), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderHoverCursorDoesNotEraseAHitCellTest,
	"RefactorTactics.AreaBorder.Hover.CursorDoesNotEraseAHitCell",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderHoverCursorDoesNotEraseAHitCellTest::RunTest(const FString&)
{
	using namespace RTAreaBorderTest;
	using namespace RTAreaBorderPlanningTest;

	FPlanningRig Rig;
	if (!TestTrue(TEXT("premessa: la board, le sue due famiglie e i due line batcher"), Rig.IsReady())) { return false; }
	ARTHexMapActor* Board = Rig.Board;

	// La premessa che rende il caso un caso: l'area colpita e il cursore non sono nello stesso strato, altrimenti la contesa
	// della cella ne lascerebbe uno solo.
	TestTrue(TEXT("premessa: Hover ha priorita' piu' alta di Attack, quindi nello stesso strato il cursore cancellerebbe la cella colpita"),
		URTOverlayPalette::PriorityFor(ERTOverlayMeaning::Hover) > URTOverlayPalette::PriorityFor(ERTOverlayMeaning::Attack));

	const TArray<FRTCellId> Hit = IslandOf(0);
	const FPlanningWant HitWant = MakeWant(Hit, ERTOverlayMeaning::Attack, ERTAreaBorderLayer::Cells, false, /*bGlow=*/ true, /*bThin=*/ true);
	Board->SetPreviewHitCells(Hit, {});

	// Il cursore su una cella del perimetro e sul centro dell'area: in tutti e due i casi la cella colpita c'e' ancora, col suo
	// colore e il suo perimetro, e sopra di lei c'e' il cursore.
	for (const FRTCellId& Under : { Hit[0], IslandCenter(0) })
	{
		const FString Where = FString::Printf(TEXT("cursore su %s, dentro l'area colpita"), *Under.ToString());
		Board->SetHoveredCell(Under, /*bValid=*/ true);
		ExpectShown(*this, Rig, Where,
			{ HitWant, MakeWant({ Under }, ERTOverlayMeaning::Hover, ERTAreaBorderLayer::Cursor, false, /*bGlow=*/ false, /*bThin=*/ true) });
		TestEqual(*FString::Printf(TEXT("%s: la cella colpita ha la sua istanza"), *Where),
			Rig.CountAt(Under, ERTAreaBorderLayer::Cells), 1);
		TestEqual(*FString::Printf(TEXT("%s: e ha anche quella del cursore"), *Where),
			Rig.CountAt(Under, ERTAreaBorderLayer::Cursor), 1);
	}

	// Il cursore se ne va: l'area colpita e' intera, non ha perso la cella che stava sotto.
	Board->SetHoveredCell(Hit[0], /*bValid=*/ false);
	ExpectShown(*this, Rig, TEXT("cursore via: l'area colpita intera"), { HitWant });

	// Il verso opposto: azzerare l'anteprima toglie l'area colpita e lascia il cursore, che non e' anteprima di pianificazione.
	Board->SetHoveredCell(Hit[0], /*bValid=*/ true);
	Board->ClearPlanningPreview();
	ExpectShown(*this, Rig, TEXT("anteprima azzerata: resta il cursore"),
		{ MakeWant({ Hit[0] }, ERTOverlayMeaning::Hover, ERTAreaBorderLayer::Cursor, false, /*bGlow=*/ false, /*bThin=*/ true) });
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderHoverCursorOnTheAttackOriginWinsTest,
	"RefactorTactics.AreaBorder.Hover.CursorOnTheAttackOriginWins",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderHoverCursorOnTheAttackOriginWinsTest::RunTest(const FString&)
{
	using namespace RTAreaBorderTest;
	using namespace RTAreaBorderPlanningTest;

	FPlanningRig Rig;
	if (!TestTrue(TEXT("premessa: la board, le sue due famiglie e i due line batcher"), Rig.IsReady())) { return false; }
	ARTHexMapActor* Board = Rig.Board;

	// L'origine dell'attacco e il cursore stanno nello stesso strato `Cursor`: sulla stessa cella ne resta uno, e vince il
	// piu' urgente. Qui passano tutti e due dai setter veri dell'attore.
	TestTrue(TEXT("premessa: Hover ha priorita' piu' alta di AttackOriginAim"),
		URTOverlayPalette::PriorityFor(ERTOverlayMeaning::Hover) > URTOverlayPalette::PriorityFor(ERTOverlayMeaning::AttackOriginAim));

	const FRTCellId Origin(-2, 1, 0);
	const FRTCellId Elsewhere(2, -1, 0);
	Board->SetPreviewAttack(Origin, FRTCellId(2, 0, 0), /*bValid=*/ true, /*bOriginPredicted=*/ false);
	const FRTAreaBorderInstance* Alone = Rig.Find(Origin, ERTAreaBorderLayer::Cursor);
	if (TestNotNull(TEXT("controllo: da sola l'origine sta nello strato Cursor"), Alone))
	{
		TestTrue(TEXT("controllo: nel colore dell'origine"), HasColor(*Alone, ERTOverlayMeaning::AttackOriginAim));
		TestMask(*this, TEXT("controllo: l'origine ha i sei lati luminosi"), Alone->GlowMask, AllSides);
		TestMask(*this, TEXT("controllo: e nessun lato sottile"), Alone->ThinMask, 0);
	}

	Board->SetHoveredCell(Origin, /*bValid=*/ true);
	TestEqual(TEXT("cursore sull'origine: una sola istanza nello strato Cursor"), Rig.CountAt(Origin, ERTAreaBorderLayer::Cursor), 1);
	TestEqual(TEXT("e non ce ne sono altre"), Rig.ShownCount(), 1);
	if (const FRTAreaBorderInstance* Winner = Rig.Find(Origin, ERTAreaBorderLayer::Cursor))
	{
		TestTrue(TEXT("vince il cursore"), HasColor(*Winner, ERTOverlayMeaning::Hover));
		TestMask(*this, TEXT("e la cella si legge cursore: sei lati sottili"), Winner->ThinMask, AllSides);
		TestMask(*this, TEXT("e nessun lato luminoso"), Winner->GlowMask, 0);
	}

	Board->SetHoveredCell(Elsewhere, /*bValid=*/ true);
	TestEqual(TEXT("cursore altrove: le due istanze, una per cella"), Rig.ShownCount(), 2);
	if (const FRTAreaBorderInstance* Back = Rig.Find(Origin, ERTAreaBorderLayer::Cursor))
	{
		TestTrue(TEXT("sull'origine torna il suo colore"), HasColor(*Back, ERTOverlayMeaning::AttackOriginAim));
		TestMask(*this, TEXT("e la sua forma: sei lati luminosi"), Back->GlowMask, AllSides);
	}
	if (const FRTAreaBorderInstance* Moved = Rig.Find(Elsewhere, ERTAreaBorderLayer::Cursor))
	{
		TestTrue(TEXT("e il cursore sta dov'e' andato"), HasColor(*Moved, ERTOverlayMeaning::Hover));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderHoverCursorAndAttackOriginDifferByShapeTest,
	"RefactorTactics.AreaBorder.Hover.CursorAndAttackOriginDifferByShape",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderHoverCursorAndAttackOriginDifferByShapeTest::RunTest(const FString&)
{
	using namespace RTAreaBorderTest;
	using namespace RTAreaBorderPlanningTest;

	FPlanningRig Rig;
	if (!TestTrue(TEXT("premessa: la board, le sue due famiglie e i due line batcher"), Rig.IsReady())) { return false; }
	ARTHexMapActor* Board = Rig.Board;

	// Ruling 17. Cursore e origine dell'attacco sono bianco e lavanda a 70 punti RGB: se avessero anche la stessa forma si
	// distinguerebbero per la sola tinta, e una linea di pochi pixel non la regge. Il cursore e' una linea sottile, l'origine un
	// esagono luminoso: le maschere sono scritte a mano qui, non ricavate dalla tabella degli slot.
	const FRTCellId Origin(-2, 1, 0);
	const FRTCellId Away(2, -1, 0);
	const ERTHexDirection Toward = ERTHexDirection::E;
	const FRTCellId Next = URTHexLibrary::Neighbor(Origin, Toward);
	Board->SetPreviewAttack(Origin, FRTCellId(2, 0, 0), /*bValid=*/ true, /*bOriginPredicted=*/ false);

	const auto ExpectShapes = [&](const TCHAR* What, const FRTCellId& CursorCell)
	{
		Board->SetHoveredCell(CursorCell, /*bValid=*/ true);
		TestEqual(*FString::Printf(TEXT("%s: due istanze nello strato Cursor, una per cella"), What), Rig.ShownCount(), 2);
		const FRTAreaBorderInstance* Mark = Rig.Find(Origin, ERTAreaBorderLayer::Cursor);
		const FRTAreaBorderInstance* Cursor = Rig.Find(CursorCell, ERTAreaBorderLayer::Cursor);
		if (!TestNotNull(*FString::Printf(TEXT("%s: l'origine c'e'"), What), Mark)
			|| !TestNotNull(*FString::Printf(TEXT("%s: il cursore c'e'"), What), Cursor))
		{
			return;
		}
		TestMask(*this, FString::Printf(TEXT("%s: origine, lati luminosi"), What), Mark->GlowMask, 63);
		TestMask(*this, FString::Printf(TEXT("%s: origine, lati sottili"), What), Mark->ThinMask, 0);
		TestMask(*this, FString::Printf(TEXT("%s: cursore, lati luminosi"), What), Cursor->GlowMask, 0);
		TestMask(*this, FString::Printf(TEXT("%s: cursore, lati sottili"), What), Cursor->ThinMask, 63);
		TestTrue(*FString::Printf(TEXT("%s: le due forme sono diverse"), What),
			Mark->GlowMask != Cursor->GlowMask && Mark->ThinMask != Cursor->ThinMask);
	};

	ExpectShapes(TEXT("cursore lontano"), Away);

	// Celle adiacenti: il cursore e' `EveryCell`, non un'altra area per la regola del lato condiviso, e il lato che i due hanno in
	// comune resta acceso nell'origine.
	ExpectShapes(TEXT("cursore accanto all'origine"), Next);
	if (const FRTAreaBorderInstance* Mark = Rig.Find(Origin, ERTAreaBorderLayer::Cursor))
	{
		TestTrue(TEXT("il lato dell'origine verso il cursore e' acceso"), (Mark->GlowMask & BitOf(Toward)) != 0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderHoverCursorDoesNotKeepTheTickOnTest,
	"RefactorTactics.AreaBorder.Hover.CursorDoesNotKeepTheTickOn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderHoverCursorDoesNotKeepTheTickOnTest::RunTest(const FString&)
{
	using namespace RTAreaBorderPlanningTest;

	FPlanningRig Rig;
	if (!TestTrue(TEXT("premessa: la board, le sue due famiglie e i due line batcher"), Rig.IsReady())) { return false; }
	ARTHexMapActor* Board = Rig.Board;
	const FRTCellId A(1, 0, 0);
	const FRTCellId B(2, 0, 0);

	// Il cursore e' un'istanza, non una linea da riemettere: non chiede il Tick. Se lo chiedesse, ogni partita girerebbe col
	// Tick acceso solo per aspettare un puntatore.
	Board->SetHoveredCell(A, /*bValid=*/ true);
	TestFalse(TEXT("il cursore da solo non accende il Tick"), Board->IsActorTickEnabled());
	TestEqual(TEXT("...e si vede, perche' e' un'istanza"), Rig.ShownCount(), 1);

	// Con una linea che il Tick lo vuole, il cursore non lo tiene acceso quando la linea se ne va. E' il controllo positivo:
	// il Tick si accende davvero, e si spegne perche' non resta altro che il cursore.
	Board->SetPreviewPath({ A, B });
	TestTrue(TEXT("controllo: la polilinea del percorso accende il Tick"), Board->IsActorTickEnabled());
	Board->ClearPlanningPreview();
	TestFalse(TEXT("tolta l'ultima linea il Tick si spegne, col cursore ancora li'"), Board->IsActorTickEnabled());
	TestEqual(TEXT("e il cursore e' ancora li': l'azzeramento non e' suo"), Rig.ShownCount(), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderHoverCursorColourIsNeutralTest,
	"RefactorTactics.AreaBorder.Hover.CursorColourIsNeutral",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderHoverCursorColourIsNeutralTest::RunTest(const FString&)
{
	// Il giallo (`#FFD60A`) si libera per la fascia del silenzioso: il cursore e' un bordo neutro, i tre canali uguali. Che il
	// neutro non si confonda con nessun altro significato lo dice `RefactorTactics.AreaOverlay.PaletteIsDistinguishable`.
	const FColor Cursor = URTOverlayPalette::ColorFor(ERTOverlayMeaning::Hover);
	TestTrue(*FString::Printf(TEXT("il cursore e' neutro: R %d, G %d, B %d uguali"), Cursor.R, Cursor.G, Cursor.B),
		Cursor.R == Cursor.G && Cursor.G == Cursor.B);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
