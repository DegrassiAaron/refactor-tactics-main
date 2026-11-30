// #3512, fetta 3 di #4191 -- **il segno del bersaglio rifiutato**. Le regole sono pure (`RTTargetRefusalBadge`) e si provano senza mondo;
// sul banco dei rifiuti dello slot si prova che il segno segue lo slot armato ([D-459]) e che un nemico ignoto e' una cella vuota
// ([D-225]). Il disegno (`RTHoverBox::Draw`, `RTHudTextBox::Draw`) vuole il Canvas di un HUD in un viewport: non si prova senza finestra.

#include "Misc/AutomationTest.h"
#include "Algo/AllOf.h"
#include "Ability/RTActionData.h"
#include "Ability/Catalog/RTHeroCatalogLibrary.h"
#include "Camera/RTCameraGestures.h"
#include "Combat/RTCombatLibrary.h"
#include "Kismet/GameplayStatics.h"
#include "Map/RTCellId.h"
#include "Map/RTHexCellData.h"
#include "Map/RTHexMapAsset.h"
#include "Map/Actor/RTHexMapActor.h"
#include "Player/Overlay/RTHoverTarget.h"
#include "Player/RTPlayerController.h"
#include "Player/RTPointerInteraction.h"
#include "RTGameMode.h"
#include "Turn/RTTurnManager.h"
#include "UI/HUD/RTHudViewModel.h"
#include "UI/HUD/RTScreenHudWidgets.h"
#include "UI/HUD/Hover/RTMoveClickLabel.h"
#include "UI/HUD/Hover/RTTargetRefusalBadge.h"
#include "Unit/RTUnit.h"
#include "Tests/Player/Overlay/RTHoverTargetBenchSupport.h"
#include "Tests/Shared/RTWorldFixtures.h"
#include "Tests/UI/HUD/RTSlotRefusalBenchSupport.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	/** Una riga della tabella scritta a mano: il rifiuto, se lo slot lo mostra come `Invalid` ([D-459]), e la parola del design. */
	struct FRefusalBadgeRow
	{
		ERTTargetRefusal Refusal;
		bool bShows;
		const TCHAR* Word;
	};

	/** ⛔ Scritta qui e non derivata dal codice sotto prova: una tabella ricalcolata dall'implementazione sarebbe verde per definizione. */
	const FRefusalBadgeRow RefusalBadgeTable[] = {
		{ ERTTargetRefusal::None,       false, TEXT("") },
		{ ERTTargetRefusal::Cover,      true,  TEXT("Tiro interrotto") },
		{ ERTTargetRefusal::Range,      true,  TEXT("Fuori portata") },
		{ ERTTargetRefusal::Nothing,    false, TEXT("") },
		{ ERTTargetRefusal::TooClose,   true,  TEXT("Troppo vicino") },
		{ ERTTargetRefusal::OtherLayer, true,  TEXT("Altro piano") },
	};

	const FRefusalBadgeRow* RefusalBadgeRowFor(const ERTTargetRefusal Refusal)
	{
		return MakeArrayView(RefusalBadgeTable).FindByPredicate([Refusal](const FRefusalBadgeRow& Row) { return Row.Refusal == Refusal; });
	}

	FString RefusalBadgeName(const ERTTargetRefusal Refusal)
	{
		return StaticEnum<ERTTargetRefusal>()->GetNameStringByValue(static_cast<int64>(Refusal));
	}

	/**
	 * Ogni valore dell'enum, dalla reflection, e la prova che la tabella li ha tutti e non ne ha altri: un valore aggiunto domani fa
	 * fallire qui, prima di ogni chiamata, invece di passare col default di `Shows`.
	 */
	bool RefusalBadgeEveryValue(FAutomationTestBase& Test, TArray<ERTTargetRefusal>& Out)
	{
		const UEnum* Enum = StaticEnum<ERTTargetRefusal>();
		if (!Test.TestNotNull(TEXT("la reflection conosce ERTTargetRefusal"), Enum)) { return false; }
		TArray<FString> Missing;
		for (int32 i = 0; i < Enum->NumEnums() - 1; ++i) // `- 1`: l'ultima voce e' il `_MAX` che UHT aggiunge
		{
			const ERTTargetRefusal Value = static_cast<ERTTargetRefusal>(Enum->GetValueByIndex(i));
			Out.Add(Value);
			if (!RefusalBadgeRowFor(Value)) { Missing.Add(Enum->GetNameStringByIndex(i)); }
		}
		return Test.TestTrue(*FString::Printf(TEXT("ogni valore ha una riga nella tabella; mancano: [%s]"), *FString::Join(Missing, TEXT(", "))),
				Missing.Num() == 0)
			&& Test.TestEqual(TEXT("e la tabella non ha valori che l'enum non ha"), static_cast<int32>(UE_ARRAY_COUNT(RefusalBadgeTable)), Out.Num());
	}

	/** Una vista col solo rifiuto di portata, sulla cella in mappa, a barra scrivibile e senza dichiarazione: il segno c'e'. */
	FRTHoverTargetView RefusalBadgeRangeView()
	{
		FRTHoverTargetView View;
		View.Refusal = ERTTargetRefusal::Range;
		View.bHoveredInMap = true;
		return View;
	}

	// Il banco: due celle che nessun caso punta e nessuna premessa geometrica usa.
	const FRTCellId RefusalBadgeEmptyCell(-3, 1, 0); // dove il nemico ignoto si sposta, per la cella vuota gemella
	const FRTCellId RefusalBadgeAllyCell(-3, 2, 0);  // l'alleato di un altro gruppo, per la barra in sola lettura
}

/**
 * **`Shows` e' la regola dello slot**: per ogni valore dell'enum `Shows` e' quello della tabella (vero per `Cover`, `Range`, `TooClose`,
 * `OtherLayer`; falso per `None` e `Nothing`), e un'azione armata, non illegale nel piano, con `bTargetRefused` al valore della tabella e'
 * `Invalid` se e solo se quel valore e' vero. E' la riga che la dock scrive (`URTActionDockWidget::GetActions`).
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTTargetRefusalBadgeShowsIsTheSlotRuleTest,
	"RefactorTactics.TargetRefusalBadge.ShowsIsTheSlotRule",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTTargetRefusalBadgeShowsIsTheSlotRuleTest::RunTest(const FString&)
{
	TArray<ERTTargetRefusal> Values;
	if (!RefusalBadgeEveryValue(*this, Values)) { return false; }
	for (const ERTTargetRefusal Refusal : Values)
	{
		const FRefusalBadgeRow& Row = *RefusalBadgeRowFor(Refusal);
		const FString Name = RefusalBadgeName(Refusal);
		TestEqual(*FString::Printf(TEXT("%s: Shows e' la tabella"), *Name), RTTargetRefusalBadge::Shows(Refusal), Row.bShows);

		FRTAbilityCooldownView Armata;
		Armata.ActionId = TEXT("Action.Guard");
		Armata.bUsableNow = true;
		Armata.bPlanInvalid = false;
		Armata.bTargetRefused = Row.bShows;
		TestEqual(*FString::Printf(TEXT("%s: lo slot armato e' Invalid se e solo se la tabella lo mostra"), *Name),
			URTHudViewModel::ResolveSlotState(Armata, /*bArmed=*/ true) == ERTActionSlotState::Invalid, Row.bShows);
	}
	return true;
}

/** **Ogni rifiuto mostrato ha la sua parola**: non vuota, solo ASCII, diversa dalle altre, quella del design; i non mostrati non ne hanno. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTTargetRefusalBadgeEveryShownRefusalHasItsWordTest,
	"RefactorTactics.TargetRefusalBadge.EveryShownRefusalHasItsWord",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTTargetRefusalBadgeEveryShownRefusalHasItsWordTest::RunTest(const FString&)
{
	TArray<ERTTargetRefusal> Values;
	if (!RefusalBadgeEveryValue(*this, Values)) { return false; }
	TSet<FString> Seen;
	for (const ERTTargetRefusal Refusal : Values)
	{
		const FString Name = RefusalBadgeName(Refusal);
		const FString Word = RTTargetRefusalBadge::Word(Refusal);
		if (!RTTargetRefusalBadge::Shows(Refusal))
		{
			TestTrue(*FString::Printf(TEXT("%s non si mostra: nessuna parola (%s)"), *Name, *Word), Word.IsEmpty());
			continue;
		}
		const bool bAscii = Algo::AllOf(Word, [](const TCHAR C) { return static_cast<uint32>(C) >= 32 && static_cast<uint32>(C) < 127; });
		TestFalse(*FString::Printf(TEXT("%s si mostra: la parola non e' vuota"), *Name), Word.IsEmpty());
		TestTrue(*FString::Printf(TEXT("%s: la parola e' ASCII (%s)"), *Name, *Word), bAscii);
		TestFalse(*FString::Printf(TEXT("%s: la parola e' sua (%s)"), *Name, *Word), Seen.Contains(Word));
		TestTrue(*FString::Printf(TEXT("%s: e' la parola del design (%s)"), *Name, *Word),
			Word.Equals(RefusalBadgeRowFor(Refusal)->Word, ESearchCase::CaseSensitive));
		Seen.Add(Word);
	}
	TestTrue(TEXT("anti-vacuita': almeno un rifiuto si mostra"), Seen.Num() > 0);
	return true;
}

/** **Solo il rifiuto di portata disegna la linea** dall'origine di mira alla cella sotto il cursore. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTTargetRefusalBadgeOnlyTheRangeRefusalDrawsTheLineTest,
	"RefactorTactics.TargetRefusalBadge.OnlyTheRangeRefusalDrawsTheLine",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTTargetRefusalBadgeOnlyTheRangeRefusalDrawsTheLineTest::RunTest(const FString&)
{
	TArray<ERTTargetRefusal> Values;
	if (!RefusalBadgeEveryValue(*this, Values)) { return false; }
	for (const ERTTargetRefusal Refusal : Values)
	{
		TestEqual(*FString::Printf(TEXT("%s: la linea"), *RefusalBadgeName(Refusal)), RTTargetRefusalBadge::DrawsRangeLine(Refusal),
			Refusal == ERTTargetRefusal::Range);
	}
	return true;
}

/** **Il segno tace dove tace lo slot**: un rifiuto di portata lo mostra; la barra in sola lettura e il bersaglio gia' dichiarato no. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTTargetRefusalBadgeSilentWhereTheSlotIsTest,
	"RefactorTactics.TargetRefusalBadge.TheBadgeIsSilentWhereTheSlotIs",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTTargetRefusalBadgeSilentWhereTheSlotIsTest::RunTest(const FString&)
{
	const FRTHoverTargetView Base = RefusalBadgeRangeView();
	if (!TestTrue(TEXT("premessa: un rifiuto di portata, a barra scrivibile e senza dichiarazione, si mostra"),
		RTTargetRefusalBadge::ShowsFor(Base)))
	{
		return false;
	}
	FRTHoverTargetView ReadOnly = Base;
	ReadOnly.bDockReadOnly = true;
	TestFalse(TEXT("la barra in sola lettura: il segno tace"), RTTargetRefusalBadge::ShowsFor(ReadOnly));
	FRTHoverTargetView Declared = Base;
	Declared.bTargetDeclared = true;
	TestFalse(TEXT("il bersaglio gia' dichiarato: il segno tace"), RTTargetRefusalBadge::ShowsFor(Declared));
	return true;
}

/**
 * **Il segno tace dove il click fa altro**: dove accetterebbe (il corpo di un nemico su un piano diverso da quello attivo, che il click
 * bersaglia mentre la cella sotto il cursore, del piano attivo, rifiuta: la board mostra l'area, e il segno non la smentisce), col
 * modificatore della camera tenuto (il sinistro e' un gesto della camera) e sul corpo di un'unita' che il click seleziona invece di mirare.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTTargetRefusalBadgeSilentWhereTheClickDoesSomethingElseTest,
	"RefactorTactics.TargetRefusalBadge.TheBadgeIsSilentWhereTheClickDoesSomethingElse",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTTargetRefusalBadgeSilentWhereTheClickDoesSomethingElseTest::RunTest(const FString&)
{
	const FRTHoverTargetView Base = RefusalBadgeRangeView();
	if (!TestTrue(TEXT("premessa: il rifiuto di portata si mostra"), RTTargetRefusalBadge::ShowsFor(Base)))
	{
		return false;
	}
	FRTHoverTargetView Accepted = Base;
	Accepted.bAccepted = true;
	TestFalse(TEXT("il click accetterebbe: il segno tace"), RTTargetRefusalBadge::ShowsFor(Accepted));
	FRTHoverTargetView Camera = Base;
	Camera.bCameraGesture = true;
	TestFalse(TEXT("il modificatore della camera tenuto: il segno tace"), RTTargetRefusalBadge::ShowsFor(Camera));
	FRTHoverTargetView Selects = Base;
	Selects.bClickSelectsUnit = true;
	TestFalse(TEXT("il click selezionerebbe l'unita' sotto il cursore: il segno tace"), RTTargetRefusalBadge::ShowsFor(Selects));
	return true;
}

/**
 * 🔴 **SUL BANCO IL SEGNO SEGUE LO SLOT ARMATO**: in ogni caso `ShowsFor` della vista dell'arbitro (`GetHoverTargetView` dopo
 * `UpdatePlanningOverlay`) coincide con lo stato `Invalid` dello slot armato letto dalla dock. Prima di ogni dichiarazione: il bersaglio
 * accettato; il nemico noto dietro il muro; ⛔ lo stesso mondo col nemico ignoto, che tace come la cella vuota e ne ha la stessa vista
 * ([D-225]); il cursore non valido; l'azione disarmata; la barra in sola lettura; e per ultima la partita non presidiata, che non si toglie.
 * Due eccezioni dichiarate, dove lo slot resta `Invalid` e il segno tace: col modificatore della camera tenuto (il click sarebbe un gesto
 * della camera), e a bersaglio dichiarato col cursore su un nemico fuori portata.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTTargetRefusalBadgeFollowsTheSlotTest,
	"RefactorTactics.TargetRefusalBadge.TheBadgeFollowsTheSlotOnTheBench",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTTargetRefusalBadgeFollowsTheSlotTest::RunTest(const FString&)
{
	using namespace RTSlotRefusalBench;
	FSlotRefusalBench B;
	if (!TestTrue(TEXT("banco di prova"), SetUpSlotRefusalBench(B)))
	{
		RTWorldFixtures::DestroyWorld(B.World);
		return false;
	}
	ARTTurnManager* TM = Cast<ARTTurnManager>(UGameplayStatics::GetActorOfClass(B.World, ARTTurnManager::StaticClass()));
	URTActionData* Attacco = B.Mine->Abilities.IsValidIndex(GSlotRefusalAttacco) ? B.Mine->Abilities[GSlotRefusalAttacco].Get() : nullptr;
	B.PC->ArmKitAbility(GSlotRefusalAttacco);
	if (!TestNotNull(TEXT("premessa: il manager del turno"), TM) || !TestNotNull(TEXT("premessa: l'attacco"), Attacco)
		|| !TestEqual(TEXT("premessa: l'attacco e' armato"), B.Mine->SelectedAbilityIndex, GSlotRefusalAttacco)
		|| !TestEqual(TEXT("premessa: e punta un'unita'"), B.PC->GetPointerTargetKind(), ERTPointerTargetKind::Unit)
		|| !SlotRefusalGeometryHolds(*this, B, Attacco))
	{
		RTWorldFixtures::DestroyWorld(B.World);
		return false;
	}
	// La dock col suo contesto di partita, come in gioco: senza il manager del turno la sua sola lettura (il cancello `Live`) non si accende.
	B.Dock->SetMatchContextForTest(TM, B.Mine->TeamId);

	// Lo slot armato come lo legge la dock; senza un'azione armata nella barra (disarmata, sola lettura) nessuno slot e' armato.
	const auto SlotInvalid = [&B]()
	{
		const TArray<FRTAbilityCooldownView> Righe = B.Dock->GetActions();
		const int32 Armata = B.Dock->GetArmedActionIndex();
		return Righe.IsValidIndex(Armata) && URTHudViewModel::ResolveSlotState(Righe[Armata], /*bArmed=*/ true) == ERTActionSlotState::Invalid;
	};
	// Un aggiornamento dell'arbitro, poi la vista che l'HUD legge: quella da cui il segno si disegna.
	const auto ArbiterView = [&B]()
	{
		B.PC->UpdatePlanningOverlay();
		return B.PC->GetHoverTargetView();
	};
	const auto Follows = [this, &SlotInvalid, &ArbiterView](const TCHAR* What, const bool bExpected)
	{
		const bool bShows = RTTargetRefusalBadge::ShowsFor(ArbiterView());
		TestEqual(FString::Printf(TEXT("%s: il segno segue lo slot armato"), What), bShows, SlotInvalid());
		TestEqual(FString::Printf(TEXT("%s: il segno"), What), bShows, bExpected);
	};

	// --- 1. il bersaglio accettato: niente da rifiutare -------------------------------------------------------------------------
	B.MapActor->SetHoveredCell(GSlotRefusalInVista, /*bValid=*/ true);
	Follows(TEXT("1, accettato"), false);

	// --- 2. il nemico NOTO dietro il muro: lo slot e' Invalid, e il segno c'e' ---------------------------------------------------
	MoveSlotRefusalUnit(B.Nemico, GSlotRefusalDietroIlMuro);
	B.MapActor->SetHoveredCell(GSlotRefusalDietroIlMuro, /*bValid=*/ true);
	Follows(TEXT("2, noto dietro il muro"), true);
	TestEqual(TEXT("2: il motivo e' la linea interrotta"), B.PC->GetHoverTargetView().Refusal, ERTTargetRefusal::Cover);
	// Il segno e l'etichetta del movimento non stanno insieme: in `Targeting` l'etichetta non ha righe.
	TestEqual(TEXT("2: l'etichetta del movimento tace"), RTMoveClickLabel::ForHoveredCell(*B.PC, *B.MapActor).Lines.Num(), 0);

	// --- 2-bis. eccezione: `Ctrl` tenuto. Il rifiuto dello slot non cambia, il segno tace ---------------------------------------
	B.PC->GetCameraGestures().PressModifier();
	const bool bShowsWithCtrl = RTTargetRefusalBadge::ShowsFor(ArbiterView());
	if (TestTrue(TEXT("2-bis: premessa, il modificatore e' tenuto"), B.PC->GetCameraGestures().IsModifierDown()))
	{
		TestTrue(TEXT("2-bis, Ctrl: lo slot resta Invalid"), SlotInvalid());
		TestFalse(TEXT("2-bis, Ctrl: il segno tace, il click sarebbe un gesto della camera"), bShowsWithCtrl);
	}
	B.PC->GetCameraGestures().ReleaseModifier(); // prima di ogni uscita: il modificatore e' stato del controller
	Follows(TEXT("2-bis, rilasciato"), true);

	// --- 3. ⛔ lo STESSO mondo col nemico ignoto: tace come sulla cella vuota, con la stessa vista ([D-225]) -----------------------
	B.Nemico->SetKnownToObserver(false);
	if (TestTrue(TEXT("3: premessa, il nemico e' vivo sulla cella sotto il cursore, dietro il muro, e solo ignoto"),
		B.Nemico->IsAlive() && B.Nemico->Cell == GSlotRefusalDietroIlMuro && B.MapActor->GetHoveredCell() == GSlotRefusalDietroIlMuro
			&& B.MapActor->IsHoveredCellValid() && !B.Nemico->IsKnownToObserver()))
	{
		Follows(TEXT("3, ignoto"), false);
		const FRTHoverTargetView Ignoto = B.PC->GetHoverTargetView();
		MoveSlotRefusalUnit(B.Nemico, RefusalBadgeEmptyCell);
		Follows(TEXT("3, la cella vuota"), false);
		TestTrue(TEXT("3: col nemico ignoto la vista e' quella della cella vuota, campo per campo"), Ignoto == B.PC->GetHoverTargetView());
		MoveSlotRefusalUnit(B.Nemico, GSlotRefusalDietroIlMuro);
	}
	B.Nemico->SetKnownToObserver(true);
	Follows(TEXT("3, controllo: di nuovo noto"), true);

	// --- 4. il cursore non valido ---------------------------------------------------------------------------------------------
	B.MapActor->SetHoveredCell(GSlotRefusalDietroIlMuro, /*bValid=*/ false);
	Follows(TEXT("4, cursore non valido"), false);
	B.MapActor->SetHoveredCell(GSlotRefusalDietroIlMuro, /*bValid=*/ true);

	// --- 5. l'azione disarmata: ricliccare lo slot armato disarma (D-128) -----------------------------------------------------
	B.PC->ArmKitAbility(GSlotRefusalAttacco);
	if (TestEqual(TEXT("5: premessa, niente armato"), B.Mine->SelectedAbilityIndex, (int32)INDEX_NONE))
	{
		Follows(TEXT("5, disarmata"), false);
	}
	B.PC->ArmKitAbility(GSlotRefusalAttacco);
	Follows(TEXT("5, controllo: riarmata"), true);

	// --- 6. la barra in sola lettura: un alleato di un altro gruppo fissato nella scheda (#3748) -------------------------------
	// Un id suo: i soggetti del banco hanno tutti l'id di default, e il cancello `Live` della dock cerca per id.
	ARTUnit* Altro = SpawnSlotRefusalUnit(B.World, B.Mine->TeamId, URTHeroCatalogLibrary::MakeGadget(), RefusalBadgeAllyCell);
	if (TestNotNull(TEXT("6: premessa, l'alleato"), Altro))
	{
		Altro->StableUnitId = 77;
		Altro->ControlGroup = B.Mine->ControlGroup + 1;
		B.PC->PinInspectionForTest(Altro);
		if (TestTrue(TEXT("6: premessa, la barra e' in sola lettura per il controller"), B.PC->IsDockReadOnly())
			&& TestEqual(TEXT("6: premessa, e per la dock"), B.Dock->GetArmedActionIndex(), (int32)INDEX_NONE)
			&& TestEqual(TEXT("6: premessa, l'attacco resta armato"), B.Mine->SelectedAbilityIndex, GSlotRefusalAttacco))
		{
			Follows(TEXT("6, sola lettura"), false);
		}
		B.PC->PinInspectionForTest(nullptr);
	}
	Follows(TEXT("6, controllo: sciolta la fissazione"), true);

	// --- 7. eccezione: a bersaglio DICHIARATO, il cursore su un nemico fuori portata. Lo slot e' Invalid, il segno tace ------------
	// L'arena ha raggio 4 e dall'attaccante nessuna cella supera la portata 5 dell'attacco base: la si accorcia sulla copia del banco
	// (`MakeMuiren` crea dati nuovi a ogni chiamata), e la cella lontana la sceglie il classificatore.
	Attacco->RangeCells = 2;
	const FRTHexCellData* LontanaData = B.Map->Cells.FindByPredicate([&B, Attacco](const FRTHexCellData& C)
	{
		return C.Id != GSlotRefusalAttaccante && URTCombatLibrary::ClassifyHexTargeting(B.Map, GSlotRefusalAttaccante, C.Id,
			Attacco->RangeCells, Attacco->Def.LineOfSightPolicy) == ERTHexTargetReason::OutOfRange;
	});
	const bool bLontana = LontanaData != nullptr;
	const FRTCellId Lontana = bLontana ? LontanaData->Id : FRTCellId();
	MoveSlotRefusalUnit(B.Nemico, GSlotRefusalInVista);
	B.MapActor->SetHoveredCell(GSlotRefusalInVista, /*bValid=*/ true);
	B.PC->HandleClickOnUnitForTest(B.Nemico);
	if (TestTrue(TEXT("7: premessa, una cella fuori portata"), bLontana)
		&& TestTrue(TEXT("7: premessa, il click ha dichiarato l'attacco sul nemico"),
			B.Mine->GetPlan().PlannedAttackTarget() == B.Nemico && B.Mine->GetPlan().PlannedAbilityIndex() == GSlotRefusalAttacco)
		&& TestEqual(TEXT("7: premessa, e l'attacco resta armato"), B.Mine->SelectedAbilityIndex, GSlotRefusalAttacco))
	{
		MoveSlotRefusalUnit(B.Nemico, Lontana);
		B.MapActor->SetHoveredCell(Lontana, /*bValid=*/ true);
		const FRTHoverTargetView View = ArbiterView();
		if (TestTrue(TEXT("7: premessa, la vista dice il bersaglio dichiarato e il rifiuto di portata"),
			View.bTargetDeclared && View.Refusal == ERTTargetRefusal::Range))
		{
			TestTrue(TEXT("7, dichiarato: lo slot armato e' Invalid"), SlotInvalid());
			TestFalse(TEXT("7, dichiarato: il segno tace"), RTTargetRefusalBadge::ShowsFor(View));
		}
	}

	// --- 8. la partita non presidiata (#971), per ultima perche' non si toglie ------------------------------------------------
	// Prima il controllo: tolta la dichiarazione, lo stesso nemico fuori portata accende slot e segno.
	if (RTHoverTargetBench::ResetHoverBenchPlan(*this, B.Mine, TEXT("8")))
	{
		Follows(TEXT("8, controllo: fuori portata e senza dichiarazione"), true);
	}
	// La modalita' si latcha dalla porta vera, come in `HoverTarget.JudgeOutsideTargetingIsTheDefaultView`: due righe `AUTOBATTLE`.
	AddExpectedError(TEXT("AUTOBATTLE"), EAutomationExpectedErrorFlags::Contains, 2);
	ARTGameMode* GameMode = B.World->SpawnActor<ARTGameMode>();
	if (TestNotNull(TEXT("8: premessa, il GameMode"), GameMode))
	{
		GameMode->bAutobattle = true;
		GameMode->SetupHexMatch(B.MapActor);
		B.Mine->bIsBotControlled = false; // l'autobattle passa al bot anche le unita' del livello: la selezionata torna al giocatore
		B.PC->SelectActorForTest(B.Mine);
		B.MapActor->SetHoveredCell(Lontana, /*bValid=*/ true);
		if (TestTrue(TEXT("8: premessa, l'input e' inerte"), B.PC->IsPlanningInputInert())
			&& TestEqual(TEXT("8: premessa, l'attacco e' ancora armato"), B.Mine->SelectedAbilityIndex, GSlotRefusalAttacco)
			&& TestFalse(TEXT("8: premessa, la barra e' scrivibile"), B.PC->IsDockReadOnly()))
		{
			Follows(TEXT("8, non presidiata"), false);
		}
	}

	RTWorldFixtures::DestroyWorld(B.World);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
