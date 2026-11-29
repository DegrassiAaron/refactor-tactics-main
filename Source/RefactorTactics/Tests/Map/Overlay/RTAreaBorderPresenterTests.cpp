#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Map/RTCellId.h"
#include "Map/RTHexLibrary.h"
#include "Map/Actor/RTHexMapActor.h"
#include "Map/Actor/RTOverlayPalette.h"
#include "Map/Overlay/RTAreaBorderComponent.h"
#include "Map/Overlay/RTAreaBorderComposer.h"
#include "Map/Overlay/RTAreaBorderPresenter.h"
#include "Map/Overlay/RTAreaBorderSlots.h"
#include "Map/Overlay/RTAreaBorderTypes.h"
#include "Map/Overlay/RTMovementFan.h"
#include "Turn/Format/RTMatchSetupLibrary.h"
#include "Tests/Map/Overlay/RTAreaBorderTestSupport.h"
#include "Tests/Shared/RTWorldFixtures.h"

#if WITH_DEV_AUTOMATION_TESTS

/**
 * Il presentatore delle aree a bordo (#4192) sulla board vera: quando ricompone, quale famiglia riscrive, in che ORDINE
 * mette le richieste. Le uguaglianze che decidono se ricomporre hanno il loro file (`RTAreaBorderEqualityTests.cpp`).
 *
 * I test dell'ordine usano significati a PARI priorita' (`URTOverlayPalette::PriorityFor`) e colori diversi: a parita'
 * decide solo l'ordine degli slot, e il colore dell'istanza dice quale richiesta ha vinto. Se la palette cambia e le
 * premesse non reggono piu', i test lo dicono invece di tacere.
 */

namespace
{
	/** Tutte le istanze della famiglia sono nel colore di `Meaning`, e ce n'e' almeno una. */
	bool AreaBorderPresenterTestAllIn(const URTAreaBorderComponent* Family, const ERTOverlayMeaning Meaning)
	{
		if (!Family || Family->GetShown().Num() == 0)
		{
			return false;
		}
		for (const FRTAreaBorderInstance& Instance : Family->GetShown())
		{
			if (!RTAreaBorderTest::HasColor(Instance, Meaning))
			{
				return false;
			}
		}
		return true;
	}

	/** Le istanze della famiglia davanti (o dietro) che la composizione di `Requests` darebbe. */
	TArray<FRTAreaBorderInstance> AreaBorderPresenterTestExpected(const TArray<FRTAreaBorderRequest>& Requests, const bool bFront)
	{
		TArray<FRTAreaBorderInstance> Out;
		for (const FRTAreaBorderInstance& Instance : URTAreaBorderComposer::Compose(Requests, /*bShowEveryCell=*/ false))
		{
			if (Instance.bFront == bFront)
			{
				Out.Add(Instance);
			}
		}
		return Out;
	}

	/** Svuota ogni slot: ogni scenario parte dalla stessa tavola. */
	void AreaBorderPresenterTestClearAll(FRTAreaBorderPresenter& Presenter)
	{
		for (int32 Index = 0; Index < static_cast<int32>(ERTAreaBorderSlot::Count); ++Index)
		{
			Presenter.ClearSlot(static_cast<ERTAreaBorderSlot>(Index));
		}
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderPresenterUnchangedSlotDoesNotRecomposeTest,
	"RefactorTactics.AreaBorder.Presenter.UnchangedSlotDoesNotRecompose",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderPresenterUnchangedSlotDoesNotRecomposeTest::RunTest(const FString&)
{
	using namespace RTAreaBorderTest;

	UWorld* World = RTWorldFixtures::MakeWorld();
	if (!TestNotNull(TEXT("il mondo di prova"), World)) { return false; }
	ON_SCOPE_EXIT { RTWorldFixtures::DestroyWorld(World); };

	ARTHexMapActor* Board = SpawnBoard(World, URTMatchSetupLibrary::MakeFlatArena(World, /*Radius=*/ 2));
	URTAreaBorderComponent* Family = Board ? Board->GetAreaBorderFamily(/*bFront=*/ false) : nullptr;
	if (!TestNotNull(TEXT("la famiglia dietro"), Family)) { return false; }
	FRTAreaBorderPresenter& Presenter = Board->GetAreaBorderPresenter();

	const FRTAreaBorderRequest Request = MakeRequest(ERTOverlayMeaning::Movement, { FRTCellId(0, 0, 0) });
	TestTrue(TEXT("la prima volta la richiesta cambia"), Presenter.SetSlot(ERTAreaBorderSlot::Reachable, Request));
	TestEqual(TEXT("e si posa"), Family->GetInstanceCount(), 1);

	// Il testimone: la famiglia si svuota a mano. Se la seconda chiamata ricomponesse, la riempirebbe di nuovo.
	Family->ClearInstances();
	TestFalse(TEXT("la stessa richiesta non cambia niente"), Presenter.SetSlot(ERTAreaBorderSlot::Reachable, Request));
	TestEqual(TEXT("e non si riposa"), Family->GetInstanceCount(), 0);

	// Controllo positivo: una richiesta diversa ricompone davvero.
	const FRTAreaBorderRequest Wider = MakeRequest(ERTOverlayMeaning::Movement, { FRTCellId(0, 0, 0), FRTCellId(1, 0, 0) });
	TestTrue(TEXT("una richiesta diversa cambia"), Presenter.SetSlot(ERTAreaBorderSlot::Reachable, Wider));
	TestEqual(TEXT("e si posa: due celle"), Family->GetInstanceCount(), 2);

	// Lo stesso per lo svuotamento: il secondo non ha niente da togliere.
	TestTrue(TEXT("svuotare uno slot pieno cambia"), Presenter.ClearSlot(ERTAreaBorderSlot::Reachable));
	TestEqual(TEXT("e la famiglia si svuota"), Family->GetInstanceCount(), 0);
	TestFalse(TEXT("svuotarlo di nuovo non cambia niente"), Presenter.ClearSlot(ERTAreaBorderSlot::Reachable));
	TestFalse(TEXT("e Count non e' uno slot"), Presenter.SetSlot(ERTAreaBorderSlot::Count, Request));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderPresenterUnchangedFamilyIsNotReshownTest,
	"RefactorTactics.AreaBorder.Presenter.UnchangedFamilyIsNotReshown",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderPresenterUnchangedFamilyIsNotReshownTest::RunTest(const FString&)
{
	using namespace RTAreaBorderTest;

	UWorld* World = RTWorldFixtures::MakeWorld();
	if (!TestNotNull(TEXT("il mondo di prova"), World)) { return false; }
	ON_SCOPE_EXIT { RTWorldFixtures::DestroyWorld(World); };

	ARTHexMapActor* Board = SpawnBoard(World, URTMatchSetupLibrary::MakeFlatArena(World, /*Radius=*/ 2));
	URTAreaBorderComponent* Behind = Board ? Board->GetAreaBorderFamily(/*bFront=*/ false) : nullptr;
	URTAreaBorderComponent* Front = Board ? Board->GetAreaBorderFamily(/*bFront=*/ true) : nullptr;
	if (!TestNotNull(TEXT("la famiglia dietro"), Behind) || !TestNotNull(TEXT("la famiglia davanti"), Front))
	{
		return false;
	}
	TestFalse(TEXT("premessa: Movement sta dietro"), URTOverlayPalette::DrawsThroughUnits(ERTOverlayMeaning::Movement));
	TestTrue(TEXT("premessa: Hover sta davanti"), URTOverlayPalette::DrawsThroughUnits(ERTOverlayMeaning::Hover));
	FRTAreaBorderPresenter& Presenter = Board->GetAreaBorderPresenter();

	// Le raggiungibili, dietro: e' la famiglia che puo' contare centinaia di istanze.
	FRTOverlayArea Reach;
	Reach.Cells = SevenAround(FRTCellId(0, 0, 0));
	Reach.Meaning = ERTOverlayMeaning::Movement;
	Presenter.SetSlotArea(ERTAreaBorderSlot::Reachable, Reach);
	if (!TestTrue(TEXT("premessa: le raggiungibili sono dietro"), Behind->GetInstanceCount() > 0)) { return false; }

	// Il cursore cambia cella due volte: si riscrive solo la famiglia davanti, e dietro nessuno tocca niente.
	FRTOverlayArea Hover;
	Hover.Meaning = ERTOverlayMeaning::Hover;
	for (const FRTCellId& Cell : { FRTCellId(1, 0, 0), FRTCellId(2, 0, 0) })
	{
		const int32 BehindBefore = Behind->GetShowCount();
		const int32 FrontBefore = Front->GetShowCount();
		Hover.Cells = { Cell };
		TestTrue(*FString::Printf(TEXT("il cursore su %s cambia lo slot"), *Cell.ToString()),
			Presenter.SetSlotArea(ERTAreaBorderSlot::Hover, Hover));
		TestEqual(*FString::Printf(TEXT("cursore su %s: la famiglia dietro non si riscrive"), *Cell.ToString()),
			Behind->GetShowCount(), BehindBefore);
		TestEqual(*FString::Printf(TEXT("cursore su %s: quella davanti si'"), *Cell.ToString()),
			Front->GetShowCount(), FrontBefore + 1);
		if (TestEqual(*FString::Printf(TEXT("cursore su %s: un'istanza davanti"), *Cell.ToString()), Front->GetInstanceCount(), 1))
		{
			TestTrue(*FString::Printf(TEXT("cursore su %s: sulla sua cella"), *Cell.ToString()), Front->GetShown()[0].Cell == Cell);
		}
	}

	// Il verso opposto: cambiano le raggiungibili, e il cursore davanti resta com'e'.
	{
		const int32 BehindBefore = Behind->GetShowCount();
		const int32 FrontBefore = Front->GetShowCount();
		Reach.Cells = { FRTCellId(0, 0, 0) };
		Presenter.SetSlotArea(ERTAreaBorderSlot::Reachable, Reach);
		TestEqual(TEXT("raggiungibili nuove: dietro si riscrive"), Behind->GetShowCount(), BehindBefore + 1);
		TestEqual(TEXT("raggiungibili nuove: davanti no"), Front->GetShowCount(), FrontBefore);
	}

	// `Repose` e' un'altra cosa: le trasformate cambiano per tutte e due, quindi riposa tutte e due.
	{
		const int32 BehindBefore = Behind->GetShowCount();
		const int32 FrontBefore = Front->GetShowCount();
		Presenter.Repose();
		TestEqual(TEXT("Repose riposa dietro"), Behind->GetShowCount(), BehindBefore + 1);
		TestEqual(TEXT("Repose riposa davanti"), Front->GetShowCount(), FrontBefore + 1);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderPresenterKeepsRequestsUntilBoundTest,
	"RefactorTactics.AreaBorder.Presenter.KeepsRequestsUntilBound",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderPresenterKeepsRequestsUntilBoundTest::RunTest(const FString&)
{
	using namespace RTAreaBorderTest;

	// Slegato: tiene le richieste e risponde come sempre, senza componenti da posare.
	FRTAreaBorderPresenter Loose;
	const FRTAreaBorderRequest Request = MakeRequest(ERTOverlayMeaning::Movement, { FRTCellId(0, 0, 0) });
	TestTrue(TEXT("slegato: la richiesta entra"), Loose.SetSlot(ERTAreaBorderSlot::Reachable, Request));
	TestFalse(TEXT("slegato: la stessa non cambia"), Loose.SetSlot(ERTAreaBorderSlot::Reachable, Request));
	Loose.Repose();   // niente da posare, niente di rotto

	UWorld* World = RTWorldFixtures::MakeWorld();
	if (!TestNotNull(TEXT("il mondo di prova"), World)) { return false; }
	ON_SCOPE_EXIT { RTWorldFixtures::DestroyWorld(World); };

	ARTHexMapActor* Board = SpawnBoard(World, URTMatchSetupLibrary::MakeFlatArena(World, /*Radius=*/ 2));
	URTAreaBorderComponent* Behind = Board ? Board->GetAreaBorderFamily(/*bFront=*/ false) : nullptr;
	URTAreaBorderComponent* Front = Board ? Board->GetAreaBorderFamily(/*bFront=*/ true) : nullptr;
	if (!TestNotNull(TEXT("la famiglia dietro"), Behind) || !TestNotNull(TEXT("la famiglia davanti"), Front))
	{
		return false;
	}

	// Legato, non posa ancora: lo fa il primo `Repose`, con la richiesta tenuta da prima.
	Loose.Bind(Behind, Front, PoseOn(Board));
	TestEqual(TEXT("legarlo non posa"), Behind->GetInstanceCount(), 0);
	Loose.Repose();
	if (TestEqual(TEXT("il primo Repose posa la richiesta tenuta"), Behind->GetInstanceCount(), 1))
	{
		TestTrue(TEXT("sulla sua cella"), Behind->GetShown()[0].Cell == FRTCellId(0, 0, 0));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderPresenterSlotOrderDecidesTiesNotCallOrderTest,
	"RefactorTactics.AreaBorder.Presenter.SlotOrderDecidesTiesNotCallOrder",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderPresenterSlotOrderDecidesTiesNotCallOrderTest::RunTest(const FString&)
{
	using namespace RTAreaBorderTest;

	// Due significati che si contendono la stessa cella a pari priorita', nella stessa famiglia e con colori diversi.
	const ERTOverlayMeaning X = ERTOverlayMeaning::Movement;
	const ERTOverlayMeaning Y = ERTOverlayMeaning::MovementOverBudget;
	if (!TestEqual(TEXT("premessa: stessa priorita'"), URTOverlayPalette::PriorityFor(X), URTOverlayPalette::PriorityFor(Y))
		|| !TestEqual(TEXT("premessa: stessa famiglia"),
			URTOverlayPalette::DrawsThroughUnits(X), URTOverlayPalette::DrawsThroughUnits(Y))
		|| !TestFalse(TEXT("premessa: colori diversi"), SameColor(ColorOf(X), ColorOf(Y))))
	{
		return false;
	}
	const bool bFront = URTOverlayPalette::DrawsThroughUnits(X);

	UWorld* World = RTWorldFixtures::MakeWorld();
	if (!TestNotNull(TEXT("il mondo di prova"), World)) { return false; }
	ON_SCOPE_EXIT { RTWorldFixtures::DestroyWorld(World); };

	ARTHexMapActor* Board = SpawnBoard(World, URTMatchSetupLibrary::MakeFlatArena(World, /*Radius=*/ 2));
	URTAreaBorderComponent* Family = Board ? Board->GetAreaBorderFamily(bFront) : nullptr;
	if (!TestNotNull(TEXT("la famiglia"), Family)) { return false; }
	FRTAreaBorderPresenter& Presenter = Board->GetAreaBorderPresenter();
	const TArray<FRTCellId> Cells = SevenAround(FRTCellId(0, 0, 0));

	// Gli slot sono `Reachable` e `OverBudget`, in quest'ordine nell'enum. Lo scenario dice quale significato sta su
	// ciascuno e quale slot si chiama per primo: il vincitore e' sempre lo slot che viene prima nell'enum.
	struct FScenario
	{
		const TCHAR* Name;
		ERTOverlayMeaning OnReachable;
		ERTOverlayMeaning OnOverBudget;
		bool bReachableFirst;
	};
	const FScenario Scenarios[] = {
		{ TEXT("Reachable=X chiamato prima"), X, Y, true },
		{ TEXT("Reachable=X chiamato dopo"), X, Y, false },
		{ TEXT("Reachable=Y chiamato prima"), Y, X, true },
		{ TEXT("Reachable=Y chiamato dopo"), Y, X, false },
	};
	for (const FScenario& Scenario : Scenarios)
	{
		AreaBorderPresenterTestClearAll(Presenter);
		const FRTAreaBorderRequest ForReachable = MakeRequest(Scenario.OnReachable, Cells);
		const FRTAreaBorderRequest ForOverBudget = MakeRequest(Scenario.OnOverBudget, Cells);
		if (Scenario.bReachableFirst)
		{
			Presenter.SetSlot(ERTAreaBorderSlot::Reachable, ForReachable);
			Presenter.SetSlot(ERTAreaBorderSlot::OverBudget, ForOverBudget);
		}
		else
		{
			Presenter.SetSlot(ERTAreaBorderSlot::OverBudget, ForOverBudget);
			Presenter.SetSlot(ERTAreaBorderSlot::Reachable, ForReachable);
		}

		TestTrue(*FString::Printf(TEXT("%s: vince lo slot che viene prima nell'enum"), Scenario.Name),
			AreaBorderPresenterTestAllIn(Family, Scenario.OnReachable));
		// Lo stesso, dalla composizione data nell'ordine dell'enum: le istanze sono quelle, una per una.
		TestTrue(*FString::Printf(TEXT("%s: le istanze sono quelle della composizione in ordine d'enum"), Scenario.Name),
			Family->GetShown() == AreaBorderPresenterTestExpected({ ForReachable, ForOverBudget }, bFront));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderPresenterAnEmptySlotBetweenDoesNotMoveTheOrderTest,
	"RefactorTactics.AreaBorder.Presenter.AnEmptySlotBetweenDoesNotMoveTheOrder",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderPresenterAnEmptySlotBetweenDoesNotMoveTheOrderTest::RunTest(const FString&)
{
	using namespace RTAreaBorderTest;

	// Tre significati a pari priorita', tutti nella famiglia davanti, con colori tutti diversi: uno per slot.
	const ERTOverlayMeaning A = ERTOverlayMeaning::AbilityRange;
	const ERTOverlayMeaning B = ERTOverlayMeaning::AbilityRangeBlocked;
	const ERTOverlayMeaning C = ERTOverlayMeaning::AbilityRangeUnverdicted;
	if (!TestTrue(TEXT("premessa: stessa priorita'"),
			URTOverlayPalette::PriorityFor(A) == URTOverlayPalette::PriorityFor(B)
			&& URTOverlayPalette::PriorityFor(B) == URTOverlayPalette::PriorityFor(C))
		|| !TestTrue(TEXT("premessa: tutti e tre davanti"),
			URTOverlayPalette::DrawsThroughUnits(A) && URTOverlayPalette::DrawsThroughUnits(B)
			&& URTOverlayPalette::DrawsThroughUnits(C))
		|| !TestTrue(TEXT("premessa: tre colori diversi"),
			!SameColor(ColorOf(A), ColorOf(B)) && !SameColor(ColorOf(B), ColorOf(C)) && !SameColor(ColorOf(A), ColorOf(C))))
	{
		return false;
	}

	UWorld* World = RTWorldFixtures::MakeWorld();
	if (!TestNotNull(TEXT("il mondo di prova"), World)) { return false; }
	ON_SCOPE_EXIT { RTWorldFixtures::DestroyWorld(World); };

	ARTHexMapActor* Board = SpawnBoard(World, URTMatchSetupLibrary::MakeFlatArena(World, /*Radius=*/ 2));
	URTAreaBorderComponent* Family = Board ? Board->GetAreaBorderFamily(/*bFront=*/ true) : nullptr;
	if (!TestNotNull(TEXT("la famiglia davanti"), Family)) { return false; }
	FRTAreaBorderPresenter& Presenter = Board->GetAreaBorderPresenter();
	const TArray<FRTCellId> Cells = SevenAround(FRTCellId(0, 0, 0));

	// `Reachable` < `OverBudget` < `FocusNormal` nell'enum: A sta sul primo, B sul secondo, C sul terzo.
	const FRTAreaBorderRequest ForFirst = MakeRequest(A, Cells);
	const FRTAreaBorderRequest ForMiddle = MakeRequest(B, Cells);
	const FRTAreaBorderRequest ForLast = MakeRequest(C, Cells);
	AreaBorderPresenterTestClearAll(Presenter);

	// Lo slot di mezzo e' vuoto, e si chiama prima l'ultimo: vince il primo.
	Presenter.SetSlot(ERTAreaBorderSlot::FocusNormal, ForLast);
	Presenter.SetSlot(ERTAreaBorderSlot::Reachable, ForFirst);
	TestTrue(TEXT("primo e ultimo, vuoto in mezzo: vince il primo"), AreaBorderPresenterTestAllIn(Family, A));

	// Il mezzo si riempie: il primo vince ancora.
	Presenter.SetSlot(ERTAreaBorderSlot::OverBudget, ForMiddle);
	TestTrue(TEXT("tutti e tre: vince il primo"), AreaBorderPresenterTestAllIn(Family, A));

	// Tolto il primo, tocca a quello di mezzo, non all'ultimo che e' stato chiamato per primo.
	Presenter.ClearSlot(ERTAreaBorderSlot::Reachable);
	TestTrue(TEXT("senza il primo: vince quello di mezzo"), AreaBorderPresenterTestAllIn(Family, B));

	// Vuoti il primo e il mezzo, l'ultimo resta e si vede: un buco davanti non nasconde chi sta dopo.
	Presenter.ClearSlot(ERTAreaBorderSlot::OverBudget);
	TestTrue(TEXT("solo l'ultimo: si vede, dopo due slot vuoti"), AreaBorderPresenterTestAllIn(Family, C));

	// Di nuovo tutti e tre, ma chiamati al contrario, e poi il mezzo si svuota: il primo vince in ogni momento.
	Presenter.SetSlot(ERTAreaBorderSlot::OverBudget, ForMiddle);
	Presenter.SetSlot(ERTAreaBorderSlot::Reachable, ForFirst);
	TestTrue(TEXT("richiamati al contrario: vince il primo"), AreaBorderPresenterTestAllIn(Family, A));
	Presenter.ClearSlot(ERTAreaBorderSlot::OverBudget);
	TestTrue(TEXT("svuotato il mezzo: vince ancora il primo"), AreaBorderPresenterTestAllIn(Family, A));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderPresenterAFanIsComposedOnceTest,
	"RefactorTactics.AreaBorder.Presenter.AFanIsComposedOnce",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderPresenterAFanIsComposedOnceTest::RunTest(const FString&)
{
	using namespace RTAreaBorderTest;

	UWorld* World = RTWorldFixtures::MakeWorld();
	if (!TestNotNull(TEXT("il mondo di prova"), World)) { return false; }
	ON_SCOPE_EXIT { RTWorldFixtures::DestroyWorld(World); };

	ARTHexMapActor* Board = SpawnBoard(World, URTMatchSetupLibrary::MakeFlatArena(World, /*Radius=*/ 2));
	URTAreaBorderComponent* Behind = Board ? Board->GetAreaBorderFamily(/*bFront=*/ false) : nullptr;
	if (!TestNotNull(TEXT("la famiglia dietro"), Behind)) { return false; }
	FRTAreaBorderPresenter& Presenter = Board->GetAreaBorderPresenter();

	// Una cella per fascia, sui sei vicini dell'origine: ogni fascia e' un'area che tocca le altre, e una composizione per slot
	// riscriverebbe la famiglia a ogni slot, perche' a ogni slot la lista cambia. Le quattro tinte del ventaglio stanno dietro.
	const TArray<FRTCellId> Ring = URTHexLibrary::Neighbors(FRTCellId(0, 0, 0));
	constexpr int32 NumBands = static_cast<int32>(ERTMoveBand::Count);
	static_assert(NumBands <= 6, "una fascia per vicino dell'origine: l'anello di un esagono ha sei celle");
	if (!TestTrue(TEXT("premessa: l'anello dell'origine ha una cella per fascia"), Ring.Num() >= NumBands)) { return false; }
	FRTMovementFan Fan;
	for (int32 Band = 0; Band < NumBands; ++Band)
	{
		Fan.Add(static_cast<ERTMoveBand>(Band), Ring[Band]);
		const ERTOverlayMeaning Meaning = RTAreaBorderSlots::MeaningForBand(static_cast<ERTMoveBand>(Band), Fan.bChainedIsRun);
		if (!TestFalse(*FString::Printf(TEXT("premessa: la fascia %d sta dietro"), Band), URTOverlayPalette::DrawsThroughUnits(Meaning)))
		{
			return false;
		}
	}

	const int32 Before = Behind->GetShowCount();
	TestTrue(TEXT("il primo ventaglio cambia gli slot"), Presenter.SetMovementFan(Fan));
	TestEqual(TEXT("un'istanza per fascia nella famiglia dietro"), Behind->GetInstanceCount(), NumBands);
	TestEqual(TEXT("e una sola riscrittura della famiglia"), Behind->GetShowCount(), Before + 1);

	// Lo stesso ventaglio una seconda volta: nessuno slot cambia, e la famiglia non si riscrive. Il `false` e' la guardia stessa: una
	// ricomposizione che non cambia niente non riscrive la famiglia, quindi il conto da solo non la distinguerebbe.
	const int32 Again = Behind->GetShowCount();
	TestFalse(TEXT("lo stesso ventaglio dato due volte non cambia nessuno slot"), Presenter.SetMovementFan(Fan));
	TestEqual(TEXT("lo stesso ventaglio dato due volte non riscrive"), Behind->GetShowCount(), Again);

	// Controllo positivo: una fascia sola cambia, e la famiglia si riscrive una volta, con la cella nuova.
	FRTMovementFan Moved;
	for (int32 Band = 0; Band < NumBands; ++Band)
	{
		const ERTMoveBand MoveBand = static_cast<ERTMoveBand>(Band);
		Moved.Add(MoveBand, MoveBand == ERTMoveBand::Run ? FRTCellId(0, 0, 0) : Ring[Band]);
	}
	TestTrue(TEXT("una fascia cambiata cambia gli slot"), Presenter.SetMovementFan(Moved));
	TestEqual(TEXT("una fascia cambiata riscrive la famiglia una volta"), Behind->GetShowCount(), Again + 1);
	TestNotNull(TEXT("e la fascia spostata si vede sulla sua cella nuova"), FindInstance(Behind->GetShown(), FRTCellId(0, 0, 0)));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderPresenterRecoloredOrRelayeredAreaRewritesTheFamilyTest,
	"RefactorTactics.AreaBorder.Presenter.RecoloredOrRelayeredAreaRewritesTheFamily",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderPresenterRecoloredOrRelayeredAreaRewritesTheFamilyTest::RunTest(const FString&)
{
	using namespace RTAreaBorderTest;

	UWorld* World = RTWorldFixtures::MakeWorld();
	if (!TestNotNull(TEXT("il mondo di prova"), World)) { return false; }
	ON_SCOPE_EXIT { RTWorldFixtures::DestroyWorld(World); };

	ARTHexMapActor* Board = SpawnBoard(World, URTMatchSetupLibrary::MakeFlatArena(World, /*Radius=*/ 2));
	URTAreaBorderComponent* Family = Board ? Board->GetAreaBorderFamily(/*bFront=*/ false) : nullptr;
	if (!TestNotNull(TEXT("la famiglia dietro"), Family)) { return false; }
	FRTAreaBorderPresenter& Presenter = Board->GetAreaBorderPresenter();

	// La stessa area, le stesse celle: cambia una cosa sola per volta, e la famiglia deve vederla. E' il guasto
	// silenzioso che i due confronti (`FRTAreaBorderRequest`, `FRTAreaBorderInstance`) esistono per evitare.
	FRTAreaBorderRequest Request = MakeRequest(ERTOverlayMeaning::Movement, SevenAround(FRTCellId(0, 0, 0)));
	Presenter.SetSlot(ERTAreaBorderSlot::Reachable, Request);
	if (!TestTrue(TEXT("premessa: l'area e' posata"), Family->GetInstanceCount() > 0)) { return false; }

	// Solo il colore.
	const FColor Other(10, 20, 30);
	int32 Before = Family->GetShowCount();
	Request.ColorOverride = Other;
	TestTrue(TEXT("il solo colore cambia la richiesta"), Presenter.SetSlot(ERTAreaBorderSlot::Reachable, Request));
	TestEqual(TEXT("e la famiglia si riscrive"), Family->GetShowCount(), Before + 1);
	TestTrue(TEXT("nel colore nuovo"), Family->GetShown().Num() > 0
		&& SameColor(Family->GetShown()[0].Color, FLinearColor::FromSRGBColor(Other)));

	// Solo lo strato.
	Before = Family->GetShowCount();
	Request.Layer = ERTAreaBorderLayer::Cells;
	TestTrue(TEXT("il solo strato cambia la richiesta"), Presenter.SetSlot(ERTAreaBorderSlot::Reachable, Request));
	TestEqual(TEXT("e la famiglia si riscrive"), Family->GetShowCount(), Before + 1);
	bool bAllInTheNewLayer = Family->GetShown().Num() > 0;
	for (const FRTAreaBorderInstance& Instance : Family->GetShown())
	{
		bAllInTheNewLayer &= Instance.Layer == ERTAreaBorderLayer::Cells;
	}
	TestTrue(TEXT("nello strato nuovo"), bAllInTheNewLayer);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
