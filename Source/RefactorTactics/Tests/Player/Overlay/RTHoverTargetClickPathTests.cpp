// La strada del click sotto il cursore (#3512, fetta 3): prima il corpo che il raggio colpisce, poi il pavimento ([D-128]).
//
// 🔑 `OnSelect` prova l'attore colpito dal raggio (`DispatchUnitClick`) e passa alla cella solo se quel ramo non consuma il click:
// sullo stesso esagono il corpo e il pavimento possono rispondere in modo diverso, e il giudizio sotto il cursore deve rispondere
// come il click in entrambi i casi. Qui si prova anche dove il click e' fermato PRIMA (la barra in sola lettura, la partita non
// presidiata) e la privacy: un nemico che la squadra non conosce e' una cella vuota ([D-225]).
//
// Il raggio si inietta come in `RTHoverTargetBenchTests.cpp`; il banco e' quello dei rifiuti dello slot.

#include "Misc/AutomationTest.h"
#include "Ability/RTActionData.h"
#include "Ability/Catalog/RTHeroCatalogLibrary.h"
#include "Camera/RTCameraGestures.h"
#include "Combat/RTCombatLibrary.h"
#include "Combat/RTHexCombatLibrary.h"
#include "Map/Actor/RTHexMapActor.h"
#include "Player/Overlay/RTHoverTarget.h"
#include "Player/RTPlayerController.h"
#include "Player/RTPointerInteraction.h"
#include "RTGameMode.h"
#include "Unit/RTUnit.h"
#include "Tests/Player/Overlay/RTHoverTargetBenchSupport.h"
#include "Tests/Shared/RTWorldFixtures.h"
#include "Tests/UI/HUD/RTSlotRefusalBenchSupport.h"

#if WITH_DEV_AUTOMATION_TESTS

/**
 * 🔴 **LO STESSO ESAGONO, CORPO E PAVIMENTO, RISPONDE COME IL CLICK**:
 * (a) azione a bersaglio unita', nemico noto in portata: il corpo si', il pavimento no — e il click sul pavimento non dichiara niente;
 * (b) azione ad area, corpo di una propria unita' comandabile: no, anche se il pavimento accetterebbe — il click la seleziona;
 * (c) azione ad area, corpo di un nemico noto: si', come bersaglio UNITA', con le celle che l'attore mostra dopo il click;
 * (d) predittiva, corpo di un nemico noto: si', come bersaglio A TERRA sulla cella del nemico (`HandleClickOnUnit` la manda alla cella);
 *     e no sul corpo di un nemico a due celle, che la porta della cella rifiuta — e il click non pianifica.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTHoverTargetSameHexTest,
	"RefactorTactics.HoverTarget.TheSameHexAnswersLikeTheClickBothWays",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTHoverTargetSameHexTest::RunTest(const FString&)
{
	using namespace RTSlotRefusalBench;
	using namespace RTHoverTargetBench;
	FSlotRefusalBench B;
	if (!TestTrue(TEXT("banco di prova"), SetUpSlotRefusalBench(B)))
	{
		RTWorldFixtures::DestroyWorld(B.World);
		return false;
	}
	ARTUnit* Ally = SpawnSlotRefusalUnit(B.World, B.Mine->TeamId, URTHeroCatalogLibrary::MakeIvrin(), FRTCellId(-2, 1, 0));
	const int32 Area = FindSlotRefusalAreaAction(B.Mine);
	const int32 Intercept = AddSlotRefusalHeroAction(B.Mine, URTHeroCatalogLibrary::MakeIvrin(), TEXT("Hero.Ivrin.InterceptShot"));
	if (!TestNotNull(TEXT("premessa: l'alleata"), Ally)
		|| !TestTrue(TEXT("premessa: l'area e la predittiva nel kit"), Area != INDEX_NONE && Intercept != INDEX_NONE))
	{
		RTWorldFixtures::DestroyWorld(B.World);
		return false;
	}
	const FRTCellId EnemyHex = B.Nemico->Cell;

	// --- (a) bersaglio unita' ------------------------------------------------------------------------------------------------
	B.PC->ArmKitAbility(GSlotRefusalAttacco);
	B.MapActor->SetHoveredCell(EnemyHex, /*bValid=*/ true);
	if (TestEqual(TEXT("(a) premessa: l'azione mira a un'unita'"), B.PC->GetPointerTargetKind(), ERTPointerTargetKind::Unit))
	{
		const FRTHoverTargetView Body = JudgeOnBench(B, B.Nemico);
		const FRTHoverTargetView Floor = JudgeOnBench(B, nullptr);
		TestTrue(TEXT("(a) il corpo del nemico e' accettato, come bersaglio unita'"),
			Body.bAccepted && !Body.bTargetsCell && Body.TargetUnit.Get() == B.Nemico);
		TestFalse(TEXT("(a) il pavimento dello stesso esagono no"), Floor.bAccepted);
		ResetHoverBenchPlan(*this, B.Mine, TEXT("(a) pavimento"));
		B.PC->HandleClickOnCellForTest(EnemyHex);
		TestFalse(TEXT("(a) e il click sul pavimento non dichiara un bersaglio"), DeclaresATarget(B.Mine));
		ResetHoverBenchPlan(*this, B.Mine, TEXT("(a) corpo"));
		B.PC->DispatchUnitClickForTest(B.Nemico, B.Mine);
		TestTrue(TEXT("(a) mentre il click sul corpo lo bersaglia"), DeclaresUnit(B.Mine, B.Nemico));
	}

	// --- (b) area, corpo di una propria unita' comandabile ------------------------------------------------------------------
	ResetHoverBenchPlan(*this, B.Mine, TEXT("(b)"));
	B.PC->ArmKitAbility(Area);
	B.MapActor->SetHoveredCell(Ally->Cell, /*bValid=*/ true);
	if (TestEqual(TEXT("(b) premessa: l'area e' armata"), B.Mine->SelectedAbilityIndex, Area)
		&& TestTrue(TEXT("(b) premessa: il pavimento dell'esagono dell'alleata e' accettato"), JudgeOnBench(B, nullptr).bAccepted))
	{
		TestFalse(TEXT("(b) il corpo dell'alleata comandabile non e' un bersaglio"), JudgeOnBench(B, Ally).bAccepted);
		TestFalse(TEXT("(b) il click sul suo corpo non e' consumato: il click vero la seleziona"),
			B.PC->DispatchUnitClickForTest(Ally, B.Mine));
		TestFalse(TEXT("(b) e non dichiara un bersaglio"), DeclaresATarget(B.Mine));
	}

	// --- (c) area, corpo di un nemico noto: bersaglio UNITA' ---------------------------------------------------------------
	ResetHoverBenchPlan(*this, B.Mine, TEXT("(c)"));
	B.MapActor->SetHoveredCell(EnemyHex, /*bValid=*/ true);
	{
		const FRTHoverTargetView Body = JudgeOnBench(B, B.Nemico);
		const FRTBlastPreview Blast = RTHoverTarget::BlastFor(B.World, *B.Mine, Body);
		TestTrue(TEXT("(c) accettato come bersaglio UNITA'"), Body.ShowsArea() && !Body.bTargetsCell && Body.TargetUnit.Get() == B.Nemico);
		B.PC->DispatchUnitClickForTest(B.Nemico, B.Mine);
		if (TestTrue(TEXT("(c) il click scrive l'unita'"), DeclaresUnit(B.Mine, B.Nemico)))
		{
			TestTrue(TEXT("(c) premessa: l'area ha celle"), Blast.HitCells.Num() > 0);
			BoardShowsBlast(*this, TEXT("(c)"), B.MapActor, Blast);
		}
	}

	// --- (d) predittiva, corpo di un nemico noto: bersaglio A TERRA sulla sua cella ------------------------------------------
	ResetHoverBenchPlan(*this, B.Mine, TEXT("(d)"));
	B.PC->ArmKitAbility(Intercept);
	if (TestEqual(TEXT("(d) premessa: la predittiva e' armata"), B.Mine->SelectedAbilityIndex, Intercept)
		&& TestEqual(TEXT("(d) premessa: mira a una cella"), B.PC->GetPointerTargetKind(), ERTPointerTargetKind::Cell))
	{
		const FRTHoverTargetView Body = JudgeOnBench(B, B.Nemico);
		const FRTBlastPreview Blast = RTHoverTarget::BlastFor(B.World, *B.Mine, Body);
		TestTrue(TEXT("(d) accettato come bersaglio A TERRA, sulla cella del nemico"),
			Body.ShowsArea() && Body.bTargetsCell && Body.TargetCell == EnemyHex && !Body.TargetUnit.IsValid());
		B.PC->DispatchUnitClickForTest(B.Nemico, B.Mine);
		if (TestTrue(TEXT("(d) il click scrive la cella"), DeclaresCell(B.Mine, EnemyHex)))
		{
			TestTrue(TEXT("(d) premessa: l'area ha celle"), Blast.HitCells.Num() > 0);
			BoardShowsBlast(*this, TEXT("(d)"), B.MapActor, Blast);
		}

		// (d') la stessa predittiva sul corpo di un nemico a due celle: la regola della cella la rifiuta, e il click non pianifica.
		const FRTCellId Lontano(-3, 0, 0);
		const URTActionData* A = B.Mine->GetAbility(Intercept);
		const ERTTargetRefusal Rule = URTCombatLibrary::DescribeCellTargetRefusal(B.Map, B.Mine->AimOriginFor(A->Def.ResolutionPhase),
			Lontano, A->RangeCells, A->Def.LineOfSightPolicy, A->Def.MinRangeCells, URTCombatLibrary::CrossLayerAimFor(A->Def)).Refusal;
		MoveSlotRefusalUnit(B.Nemico, Lontano);
		B.MapActor->SetHoveredCell(Lontano, /*bValid=*/ true);
		if (TestTrue(TEXT("(d') premessa: la porta della cella rifiuta la cella del nemico"), Rule != ERTTargetRefusal::None)
			&& ResetHoverBenchPlan(*this, B.Mine, TEXT("(d')")))
		{
			TestFalse(TEXT("(d') il corpo del nemico lontano non e' accettato"), JudgeOnBench(B, B.Nemico).bAccepted);
			B.PC->DispatchUnitClickForTest(B.Nemico, B.Mine);
			TestTrue(TEXT("(d') e il click lascia il piano vuoto"),
				!DeclaresATarget(B.Mine) && B.Mine->GetPlan().PlannedAbilityIndex() == INDEX_NONE);
		}
		MoveSlotRefusalUnit(B.Nemico, EnemyHex);
	}

	RTWorldFixtures::DestroyWorld(B.World);
	return true;
}

/**
 * ⛔ **UN NEMICO CHE LA SQUADRA NON CONOSCE E' UNA CELLA VUOTA** ([D-225]): tre mondi gemelli sulla stessa cella — il nemico noto sotto
 * il raggio, lo stesso nemico reso ignoto sotto il raggio, nessuna unita' — per un'azione a bersaglio unita' e per un'area. Le viste
 * degli ultimi due sono uguali campo per campo, e cosi' le aree. Il controllo positivo: per l'azione a bersaglio unita' la vista del
 * nemico NOTO e' diversa (`EveryViewFieldBreaksEquality` dice che l'uguaglianza guarda ogni campo).
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTHoverTargetUnknownEnemyTest,
	"RefactorTactics.HoverTarget.AnUnknownEnemyIsAnEmptyCell",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTHoverTargetUnknownEnemyTest::RunTest(const FString&)
{
	using namespace RTSlotRefusalBench;
	using namespace RTHoverTargetBench;
	FSlotRefusalBench B;
	if (!TestTrue(TEXT("banco di prova"), SetUpSlotRefusalBench(B)))
	{
		RTWorldFixtures::DestroyWorld(B.World);
		return false;
	}
	const int32 Area = FindSlotRefusalAreaAction(B.Mine);
	const TPair<const TCHAR*, int32> Actions[] = { { TEXT("bersaglio unita'"), GSlotRefusalAttacco }, { TEXT("area"), Area } };
	const FRTCellId Lontano(4, 0, 0); // dove il nemico sta nel mondo «nessuna unita'»: fuori da ogni area di questi casi
	for (const TPair<const TCHAR*, int32>& Entry : Actions)
	{
		const TCHAR* Name = Entry.Key;
		B.PC->ArmKitAbility(Entry.Value);
		if (!TestEqual(FString::Printf(TEXT("%s, premessa: armata"), Name), B.Mine->SelectedAbilityIndex, Entry.Value))
		{
			continue;
		}
		MoveSlotRefusalUnit(B.Nemico, GSlotRefusalInVista);
		B.Nemico->SetKnownToObserver(true);
		B.MapActor->SetHoveredCell(GSlotRefusalInVista, /*bValid=*/ true);
		const FRTHoverTargetView Known = JudgeOnBench(B, B.Nemico);
		B.Nemico->SetKnownToObserver(false);
		const FRTHoverTargetView Unknown = JudgeOnBench(B, B.Nemico);
		const FRTBlastPreview UnknownBlast = RTHoverTarget::BlastFor(B.World, *B.Mine, Unknown);
		B.Nemico->SetKnownToObserver(true);
		MoveSlotRefusalUnit(B.Nemico, Lontano);
		const FRTHoverTargetView Empty = JudgeOnBench(B, nullptr);
		const FRTBlastPreview EmptyBlast = RTHoverTarget::BlastFor(B.World, *B.Mine, Empty);

		TestTrue(FString::Printf(TEXT("%s: nemico ignoto e nessuna unita' danno la stessa vista, campo per campo"), Name), Unknown == Empty);
		TestTrue(FString::Printf(TEXT("%s: e la stessa area"), Name), SameBlast(UnknownBlast, EmptyBlast));
		if (Entry.Value == GSlotRefusalAttacco)
		{
			TestTrue(FString::Printf(TEXT("%s, controllo positivo: il nemico NOTO e' un bersaglio"), Name), Known.bAccepted);
			TestFalse(FString::Printf(TEXT("%s, controllo positivo: e la sua vista e' diversa"), Name), Known == Unknown);
		}
		else
		{
			TestTrue(FString::Printf(TEXT("%s, premessa: senza il nemico l'area c'e', quindi il confronto delle aree non e' vuoto"), Name),
				EmptyBlast.HitCells.Num() > 0);
		}
	}

	RTWorldFixtures::DestroyWorld(B.World);
	return true;
}

/**
 * 🔴 **DOVE IL CLICK E' FERMATO PRIMA, L'AREA NON C'E'**: la barra in sola lettura (`IsDockReadOnly`, un nemico fissato nella scheda),
 * `Ctrl` tenuto (il click e' un gesto della camera), il selettore del verso aperto (il contesto e' `Facing`, il click e' una direzione)
 * e la partita non presidiata (`IsPlanningInputInert`, l'autobattle). Su un
 * bersaglio che altrimenti sarebbe accettato — premessa asserita prima, e di nuovo dopo ogni porta tolta — `bAccepted` e' falso col
 * cursore sul pavimento e sul corpo del nemico, e dove la seam lo consente il click non dichiara niente. La vista porta
 * `bDockReadOnly` e `bCameraGesture`.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTHoverTargetUpstreamTest,
	"RefactorTactics.HoverTarget.NoAreaWhereTheClickIsRefusedUpstream",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTHoverTargetUpstreamTest::RunTest(const FString&)
{
	using namespace RTSlotRefusalBench;
	using namespace RTHoverTargetBench;
	FSlotRefusalBench B;
	if (!TestTrue(TEXT("banco di prova"), SetUpSlotRefusalBench(B)))
	{
		RTWorldFixtures::DestroyWorld(B.World);
		return false;
	}
	const int32 Area = FindSlotRefusalAreaAction(B.Mine);
	B.PC->ArmKitAbility(Area);
	const FRTCellId Hex = B.Nemico->Cell;
	B.MapActor->SetHoveredCell(Hex, /*bValid=*/ true);
	const auto Accepts = [&B]() { return JudgeOnBench(B, nullptr).bAccepted && JudgeOnBench(B, B.Nemico).bAccepted; };
	if (!TestEqual(TEXT("premessa: l'area e' armata"), B.Mine->SelectedAbilityIndex, Area)
		|| !TestTrue(TEXT("premessa: pavimento e corpo accettati"), Accepts())
		|| !TestFalse(TEXT("premessa: la barra e' scrivibile"), JudgeOnBench(B, nullptr).bDockReadOnly))
	{
		RTWorldFixtures::DestroyWorld(B.World);
		return false;
	}

	// Il click, sulle due strade, su un piano vuoto: non deve dichiarare niente.
	const auto ClickDeclaresNothing = [this, &B, &Hex](const TCHAR* What)
	{
		ResetHoverBenchPlan(*this, B.Mine, What);
		B.PC->HandleClickOnCellForTest(Hex);
		TestFalse(FString::Printf(TEXT("%s: il click sul pavimento non dichiara niente"), What), DeclaresATarget(B.Mine));
		ResetHoverBenchPlan(*this, B.Mine, What);
		B.PC->DispatchUnitClickForTest(B.Nemico, B.Mine);
		TestFalse(FString::Printf(TEXT("%s: il click sul corpo non dichiara niente"), What), DeclaresATarget(B.Mine));
	};

	// --- La barra in sola lettura: il nemico fissato nella scheda (#3748) ----------------------------------------------------
	B.PC->PinInspectionForTest(B.Nemico);
	if (TestTrue(TEXT("barra: premessa, in sola lettura"), B.PC->IsDockReadOnly()))
	{
		const FRTHoverTargetView Floor = JudgeOnBench(B, nullptr);
		TestFalse(TEXT("barra: il pavimento non e' accettato"), Floor.bAccepted);
		TestTrue(TEXT("barra: e la vista lo dice"), Floor.bDockReadOnly);
		TestFalse(TEXT("barra: il corpo del nemico non e' accettato"), JudgeOnBench(B, B.Nemico).bAccepted);
		ClickDeclaresNothing(TEXT("barra"));
	}
	B.PC->PinInspectionForTest(nullptr);
	if (!TestFalse(TEXT("controllo: sciolta la fissazione la barra torna scrivibile"), B.PC->IsDockReadOnly())
		|| !TestTrue(TEXT("controllo: e il bersaglio torna accettato"), Accepts()))
	{
		RTWorldFixtures::DestroyWorld(B.World);
		return false;
	}

	// --- `Ctrl` tenuto: il click e' un gesto della camera (`OnSelect`, #1772) ------------------------------------------------
	// ⚠️ Qui si prova il solo giudizio: le seam del click partono dopo `OnSelect`, quindi non attraversano la sua uscita del
	// modificatore, e il click non si puo' mettere a confronto.
	B.PC->GetCameraGestures().PressModifier();
	{
		const FRTHoverTargetView Floor = JudgeOnBench(B, nullptr);
		const FRTHoverTargetView Body = JudgeOnBench(B, B.Nemico);
		TestTrue(TEXT("Ctrl: il pavimento non e' accettato e non mostra un'area"), !Floor.bAccepted && !Floor.ShowsArea());
		TestTrue(TEXT("Ctrl: il corpo del nemico non e' accettato e non mostra un'area"), !Body.bAccepted && !Body.ShowsArea());
		TestTrue(TEXT("Ctrl: e la vista lo dice"), Floor.bCameraGesture && Body.bCameraGesture);
	}
	B.PC->GetCameraGestures().ReleaseModifier();
	if (!TestTrue(TEXT("controllo: rilasciato Ctrl il bersaglio torna accettato"), Accepts()))
	{
		RTWorldFixtures::DestroyWorld(B.World);
		return false;
	}

	// --- Il selettore del verso aperto: il contesto e' `Facing`, con l'area ancora armata ---------------------------------------
	// ⚠️ Si confronta col solo click sul pavimento: le seam del click partono dopo il ramo del verso di `OnSelect`, che col selettore
	// aperto si prende il click; `HandleClickOnCell`, in `Facing`, fa della cella una direzione e non un bersaglio.
	B.PC->BeginFacingDeclaration();
	if (TestEqual(TEXT("verso: premessa, il contesto e' Facing"), B.PC->GetPointerContext(), ERTPointerContext::Facing)
		&& TestEqual(TEXT("verso: premessa, l'area resta armata"), B.Mine->SelectedAbilityIndex, Area))
	{
		const FRTHoverTargetView Floor = JudgeOnBench(B, nullptr);
		TestTrue(TEXT("verso: il pavimento non e' accettato e non mostra un'area"), !Floor.bAccepted && !Floor.ShowsArea());
		if (ResetHoverBenchPlan(*this, B.Mine, TEXT("verso")))
		{
			B.PC->HandleClickOnCellForTest(Hex);
			TestFalse(TEXT("verso: il click sul pavimento non dichiara niente"), DeclaresATarget(B.Mine));
		}
	}
	B.PC->EndFacingDeclaration();
	if (!TestTrue(TEXT("controllo: chiuso il selettore il bersaglio torna accettato"), Accepts()))
	{
		RTWorldFixtures::DestroyWorld(B.World);
		return false;
	}

	// --- La partita non presidiata (#971): la modalita' si latcha dalla porta vera, come in `RTAutobattleInputInertTests` -------
	ARTGameMode* GameMode = B.World->SpawnActor<ARTGameMode>();
	if (TestNotNull(TEXT("non presidiata: premessa, il GameMode"), GameMode))
	{
		// L'attivazione della modalita' e' rumorosa per costruzione, due righe `AUTOBATTLE`, come in `JudgeOutsideTargetingIsTheDefaultView`.
		AddExpectedError(TEXT("AUTOBATTLE"), EAutomationExpectedErrorFlags::Contains, 2);
		GameMode->bAutobattle = true;
		GameMode->SetupHexMatch(B.MapActor);
		// ⚠️ L'autobattle passa al bot anche le unita' gia' nel livello (il log lo dice), e una selezionata del bot chiude un'altra
		// porta: `OnSelect` la deseleziona. Qui la si restituisce al giocatore, cosi' a chiudere resta la sola porta dell'input inerte.
		B.Mine->bIsBotControlled = false;
		B.PC->SelectActorForTest(B.Mine);
		B.MapActor->SetHoveredCell(Hex, /*bValid=*/ true);
		// Le premesse: tolta l'inerzia, il bersaglio sarebbe quello accettato prima. Senza, il caso direbbe solo cio' che dice il test puro.
		if (TestTrue(TEXT("non presidiata: premessa, l'input e' inerte"), B.PC->IsPlanningInputInert())
			&& TestEqual(TEXT("non presidiata: premessa, l'area e' ancora armata"), B.Mine->SelectedAbilityIndex, Area)
			&& TestEqual(TEXT("non presidiata: premessa, il contesto e' ancora Targeting"), B.PC->GetPointerContext(), ERTPointerContext::Targeting)
			&& TestEqual(TEXT("non presidiata: premessa, l'area mira a una cella"), B.PC->GetPointerTargetKind(), ERTPointerTargetKind::Cell)
			&& TestTrue(TEXT("non presidiata: premessa, il nemico noto e' ancora sulla cella sotto il cursore"),
				B.Nemico->Cell == Hex && B.Nemico->IsKnownToObserver() && B.MapActor->GetHoveredCell() == Hex)
			&& TestFalse(TEXT("non presidiata: premessa, la barra e' scrivibile"), B.PC->IsDockReadOnly())
			&& TestFalse(TEXT("non presidiata: premessa, la selezionata la comanda il giocatore"), B.Mine->bIsBotControlled))
		{
			TestFalse(TEXT("non presidiata: il pavimento non e' accettato"), JudgeOnBench(B, nullptr).bAccepted);
			TestFalse(TEXT("non presidiata: il corpo del nemico non e' accettato"), JudgeOnBench(B, B.Nemico).bAccepted);
			ClickDeclaresNothing(TEXT("non presidiata"));
		}
	}

	RTWorldFixtures::DestroyWorld(B.World);
	return true;
}

/**
 * ⚡ **FUORI DA `Targeting`, E CON L'INPUT INERTE, `Judge` NON FA IL RAGGIO, E LA VISTA E' QUELLA DI PRIMA** (#3512): l'arbitro lo
 * chiede a ogni tick di tutta la pianificazione. Il raggio non si misura senza viewport; si misura la vista: con niente armato, e con
 * l'input inerte e l'area armata, e' quella di default, ed e' quella che `Decide(Gather(PC))` dava. Il controllo positivo: in `Targeting`,
 * su una cella che il click accetterebbe, `Judge` accetta, ed e' il giudizio del pavimento (il raggio di un banco senza viewport non
 * colpisce niente).
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTHoverTargetJudgeOutsideTargetingTest,
	"RefactorTactics.HoverTarget.JudgeOutsideTargetingIsTheDefaultView",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTHoverTargetJudgeOutsideTargetingTest::RunTest(const FString&)
{
	using namespace RTSlotRefusalBench;
	using namespace RTHoverTargetBench;
	FSlotRefusalBench B;
	if (!TestTrue(TEXT("banco di prova"), SetUpSlotRefusalBench(B)))
	{
		RTWorldFixtures::DestroyWorld(B.World);
		return false;
	}
	const int32 Area = FindSlotRefusalAreaAction(B.Mine);
	const FRTCellId Hex = B.Nemico->Cell; // una cella che il click accetta con l'area armata (`NoAreaWhereTheClickIsRefusedUpstream`)
	B.MapActor->SetHoveredCell(Hex, /*bValid=*/ true);
	if (TestEqual(TEXT("niente armato, premessa: nessuna azione"), B.Mine->SelectedAbilityIndex, INDEX_NONE)
		&& TestTrue(TEXT("niente armato, premessa: fuori da Targeting"), B.PC->GetPointerContext() != ERTPointerContext::Targeting))
	{
		TestTrue(TEXT("niente armato: la vista di default"), RTHoverTarget::Judge(*B.PC) == FRTHoverTargetView());
		TestTrue(TEXT("niente armato: ed e' la vista di prima"), RTHoverTarget::Judge(*B.PC) == JudgeOnBench(B, nullptr));
	}

	B.PC->ArmKitAbility(Area);
	if (TestEqual(TEXT("controllo, premessa: in Targeting"), B.PC->GetPointerContext(), ERTPointerContext::Targeting))
	{
		const FRTHoverTargetView Judged = RTHoverTarget::Judge(*B.PC);
		TestTrue(TEXT("controllo: in Targeting il giudizio mostra l'area"), Judged.ShowsArea());
		TestTrue(TEXT("controllo: ed e' il giudizio del pavimento"), Judged == JudgeOnBench(B, nullptr));
	}

	// L'input inerte, l'altra uscita: la partita non presidiata, latchata dalla porta vera come in `NoAreaWhereTheClickIsRefusedUpstream`.
	ARTGameMode* GameMode = B.World->SpawnActor<ARTGameMode>();
	if (TestNotNull(TEXT("inerte, premessa: il GameMode"), GameMode))
	{
		// L'attivazione della modalita' e' rumorosa per costruzione, due righe `AUTOBATTLE`: l'avviso e' il comportamento voluto, e si dichiara.
		AddExpectedError(TEXT("AUTOBATTLE"), EAutomationExpectedErrorFlags::Contains, 2);
		GameMode->bAutobattle = true;
		GameMode->SetupHexMatch(B.MapActor);
		B.Mine->bIsBotControlled = false;
		B.PC->SelectActorForTest(B.Mine);
		B.MapActor->SetHoveredCell(Hex, /*bValid=*/ true);
		if (TestTrue(TEXT("inerte, premessa: l'input e' inerte"), B.PC->IsPlanningInputInert())
			&& TestEqual(TEXT("inerte, premessa: e il contesto e' ancora Targeting"), B.PC->GetPointerContext(), ERTPointerContext::Targeting))
		{
			TestTrue(TEXT("inerte: la vista di default"), RTHoverTarget::Judge(*B.PC) == FRTHoverTargetView());
			TestTrue(TEXT("inerte: ed e' la vista di prima"), RTHoverTarget::Judge(*B.PC) == JudgeOnBench(B, nullptr));
		}
	}

	RTWorldFixtures::DestroyWorld(B.World);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
