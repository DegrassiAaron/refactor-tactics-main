// #4199, fetta 2 di #4191 — **le fasce del ventaglio secondo lo stato dell'unita'**: dopo `RTPlanningPreview::Refresh`, su un'unita'
// vera, con lo Sneak dichiarato, con un residuo che paga piu' tratti, col ripiegamento riservato dall'Overwatch, con un'azione a
// bersaglio armata, senza residuo e con la corsa negata. I confini sul costo stanno in `RTMovementFanPreviewTests.cpp`; gli aiuti
// comuni in `RTMovementFanPreviewSupport.h`.
//
// I tetti si leggono dall'unita' (`MoveBudgetForLegs`) e dalla libreria dei profili (`FindProfile(...).ResolveMoveBudget`), mai si
// scrivono qui. Il banco e' quello dell'anteprima del costo (`RTApPreviewBenchSupport.h`): un'arena piatta, dove il costo di una cella
// e' la sua distanza; ogni test lo controlla come premessa sulle celle che legge, cosi' un banco cambiato fa fallire la premessa e non
// l'asserto.

#include "Misc/AutomationTest.h"
#include "Ability/RTActionData.h"
#include "Ability/RTMovementProfileLibrary.h"
#include "Combat/RTCombatLibrary.h"   // UnbalancedDurationTurns: la corsa negata, come la applica `RTUnbalancedProneTests`
#include "Core/RTGameplayTags.h"
#include "Map/RTCellId.h"
#include "Map/RTHexCellData.h"
#include "Map/RTHexLibrary.h"
#include "Map/RTHexMapAsset.h"
#include "Map/Actor/RTHexMapActor.h"
#include "Map/Overlay/RTAreaBorderComponent.h"
#include "Map/Overlay/RTAreaBorderSlots.h"
#include "Map/Overlay/RTMovementFan.h"
#include "Player/Overlay/RTMovementBands.h"
#include "Player/Overlay/RTPlanningPreview.h"
#include "Player/RTPlayerController.h"
#include "Turn/Actions/RTPlanValidationLibrary.h"
#include "UI/HUD/Hover/RTMoveClickLabel.h" // l'etichetta della cella sotto il cursore, nella corsa negata (#4199 F1)
#include "Unit/RTUnit.h"
#include "Tests/Map/Overlay/RTAreaBorderTestSupport.h"
#include "Tests/Shared/RTAbilityFixtures.h"
#include "Tests/UI/HUD/RTApPreviewBenchSupport.h"
#include "Tests/Player/Overlay/RTMovementFanPreviewSupport.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	using RTMovementFanPreview::FanPreviewBandName;
	using RTMovementFanPreview::FanPreviewCeiling;
	using RTMovementFanPreview::FanPreviewRow;
	using RTMovementFanPreview::FanPreviewBandIs;
	using RTMovementFanPreview::FanPreviewCostIs;

	/** Tutte le celle del ventaglio, fascia dopo fascia. */
	TArray<FRTCellId> FanPreviewAllCells(const FRTMovementFan& Fan)
	{
		TArray<FRTCellId> All;
		for (int32 Index = 0; Index < static_cast<int32>(ERTMoveBand::Count); ++Index)
		{
			All.Append(Fan.CellsOf(static_cast<ERTMoveBand>(Index)));
		}
		return All;
	}

	/** Quante istanze della famiglia hanno il colore di una fascia del ventaglio, con la corsa permessa o negata. */
	int32 FanPreviewBandInstances(const URTAreaBorderComponent* Family)
	{
		int32 Count = 0;
		for (const FRTAreaBorderInstance& Instance : Family->GetShown())
		{
			bool bBand = false;
			for (int32 Index = 0; Index < static_cast<int32>(ERTMoveBand::Count); ++Index)
			{
				for (const bool bChainedIsRun : { true, false })
				{
					bBand |= RTAreaBorderTest::HasColor(Instance,
						RTAreaBorderSlots::MeaningForBand(static_cast<ERTMoveBand>(Index), bChainedIsRun));
				}
			}
			Count += bBand ? 1 : 0;
		}
		return Count;
	}

	/** Gli AP di tutte le voci di movimento del piano composto, e il profilo della prima: l'oracolo di cio' che il click ha pianificato. */
	int32 FanPreviewPlannedMoveSpend(const ARTUnit* Unit, FName& OutProfileId)
	{
		int32 Spend = 0;
		OutProfileId = NAME_None;
		for (const FRTPlannedAction& Entry : URTPlanValidationLibrary::MakePlanFor(Unit))
		{
			if (Entry.Def.MovementProfileId.IsNone())
			{
				continue;
			}
			OutProfileId = OutProfileId.IsNone() ? Entry.Def.MovementProfileId : OutProfileId;
			Spend += FMath::Max(0, Entry.Def.ActionPointCost);
		}
		return Spend;
	}

	/** Il nome con cui l'etichetta apre la sua prima riga, prima dei due punti; vuoto senza righe. */
	FString FanPreviewLabelName(const RTMoveClickLabel::FRTMoveClickLabelView& View)
	{
		FString Name;
		FString Rest;
		return View.Lines.Num() > 0 && View.Lines[0].Split(TEXT(":"), &Name, &Rest) ? Name : FString();
	}
}

/**
 * **La fascia silenziosa e' il ventaglio di `Sneak`**: le celle `Silent` senza dichiarazione sono esattamente le celle del ventaglio
 * dopo aver dichiarato `Sneak`, e in quel ventaglio ogni cella e' `Silent` (il tetto dichiarato vale sull'intero movimento).
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTTheSilentBandIsTheSneakFanTest,
	"RefactorTactics.ScreenHud.TheSilentBandIsTheSneakFan",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTTheSilentBandIsTheSneakFanTest::RunTest(const FString&)
{
	using namespace RTApPreviewBench;
	FApPreviewBench B = MakeApPreviewBench();
	if (!TestTrue(TEXT("il banco esiste"), B.IsValid()))
	{
		DestroyApPreviewBench(B);
		return false;
	}
	B.PC->RefreshPlanningOverlay(B.Unit);
	// Una copia: il ventaglio dell'attore cambia al rinfresco dopo.
	const TSet<FRTCellId> Silenziose(B.Map->GetPreviewMovementFan().CellsOf(ERTMoveBand::Silent));

	B.Unit->SetPlannedMovementProfile(URTMovementProfileLibrary::ProfileSneak);
	B.PC->RefreshPlanningOverlay(B.Unit);
	const FRTMovementFan& Sneak = B.Map->GetPreviewMovementFan();
	const TArray<FRTCellId> Tutte = FanPreviewAllCells(Sneak);
	if (!TestTrue(TEXT("premessa: il ventaglio di Sneak ha celle"), Tutte.Num() > 0))
	{
		DestroyApPreviewBench(B);
		return false;
	}
	TestEqual(TEXT("le celle Silent sono tante quante quelle del ventaglio di Sneak"), Silenziose.Num(), Tutte.Num());
	int32 Mancanti = 0;
	for (const FRTCellId& Cell : Tutte)
	{
		Mancanti += Silenziose.Contains(Cell) ? 0 : 1;
	}
	TestEqual(TEXT("ogni cella del ventaglio di Sneak era Silent senza dichiarazione"), Mancanti, 0);
	TestEqual(TEXT("nel ventaglio di Sneak ogni cella e' Silent"), Sneak.CellsOf(ERTMoveBand::Silent).Num(), Sneak.Num());
	DestroyApPreviewBench(B);
	return true;
}

/**
 * **Ogni tratto in piu' ha la sua fascia, e fra due tratti c'e' un bordo**: con un residuo che paga tre tratti, l'ultima cella del
 * secondo tratto e' `Chained`, la prima del terzo `ChainedAlt`, e sulla famiglia dietro il lato fra le due e' acceso.
 *
 * L'unita' parte dal bordo dell'arena: dal centro il terzo tratto costerebbe piu' di quanto l'arena sia lontana.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTEachExtraLegHasItsBandTest,
	"RefactorTactics.ScreenHud.EachExtraLegHasItsBand",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTEachExtraLegHasItsBandTest::RunTest(const FString&)
{
	using namespace RTApPreviewBench;
	FApPreviewBench B = MakeApPreviewBench();
	const URTAreaBorderComponent* Dietro = B.Map ? B.Map->GetAreaBorderFamily(/*bFront=*/ false) : nullptr;
	if (!TestTrue(TEXT("il banco esiste"), B.IsValid()) || !TestNotNull(TEXT("la famiglia dietro"), Dietro))
	{
		DestroyApPreviewBench(B);
		return false;
	}
	const FRTCellId Bordo(-ApPreviewBenchRadius, 0, 0);
	B.Unit->PlaceOnCell(Bordo, FVector::ZeroVector, 100.f, /*LayerHeight=*/ 250.f);
	const int32 OneLeg = B.Unit->MoveBudgetForLegs(1);
	const int32 TwoLegs = B.Unit->MoveBudgetForLegs(2);
	const int32 ThreeLegs = B.Unit->MoveBudgetForLegs(3);
	if (!TestEqual(TEXT("premessa: l'unita' e' sul bordo"), B.Unit->Cell, Bordo)
		|| !TestTrue(TEXT("premessa: i tratti crescono"), 0 < OneLeg && OneLeg < TwoLegs && TwoLegs < ThreeLegs)
		|| !TestTrue(TEXT("premessa: il residuo paga tre tratti"), B.Unit->AffordableMoveLegs() >= 3))
	{
		DestroyApPreviewBench(B);
		return false;
	}
	B.PC->RefreshPlanningOverlay(B.Unit);

	const TArray<FRTCellId> Row = FanPreviewRow(Bordo, TwoLegs + 1);
	const FRTCellId Secondo = Row[TwoLegs];
	const FRTCellId Terzo = Row[TwoLegs + 1];
	// Senza una cella dentro il terzo tratto l'asserto sotto non avrebbe niente da provare: fallisce qui, non passa a vuoto.
	if (!TestTrue(TEXT("premessa: una cella a costo dentro il terzo tratto e' nel ventaglio"),
			B.Map->IsPreviewReachableCell(Terzo) && B.Map->GetPreviewMoveCost(Terzo) == TwoLegs + 1 && TwoLegs + 1 <= ThreeLegs)
		|| !FanPreviewCostIs(*this, B.Map, Secondo, TwoLegs))
	{
		DestroyApPreviewBench(B);
		return false;
	}
	FanPreviewBandIs(*this, TEXT("l'ultima del secondo tratto"), B.Map, Secondo, ERTMoveBand::Chained);
	FanPreviewBandIs(*this, TEXT("la prima del terzo"), B.Map, Terzo, ERTMoveBand::ChainedAlt);

	// Il lato fra le due: e' di `Secondo` verso est, di `Terzo` verso ovest. Acceso, e una volta sola.
	using namespace RTAreaBorderTest;
	const FRTAreaBorderInstance* DiSecondo = FindInstance(Dietro->GetShown(), Secondo);
	const FRTAreaBorderInstance* DiTerzo = FindInstance(Dietro->GetShown(), Terzo);
	const bool bDaSecondo = DiSecondo && (DiSecondo->GlowMask & BitOf(ERTHexDirection::E)) != 0;
	const bool bDaTerzo = DiTerzo && (DiTerzo->GlowMask & BitOf(ERTHexDirection::W)) != 0;
	TestTrue(TEXT("sulla famiglia dietro il lato fra il secondo e il terzo tratto e' acceso"), bDaSecondo || bDaTerzo);
	TestFalse(TEXT("e una volta sola"), bDaSecondo && bDaTerzo);
	DestroyApPreviewBench(B);
	return true;
}

/**
 * Guardia — **il ripiegamento riservato dall'Overwatch e' un movimento ordinario piu' corto**: con `Action.Overwatch` nel piano (come lo
 * arma `RefactorTactics.PlayerInput.ArmingAReserveDropsTheExtraLegs`) ogni cella del ventaglio e' `Move`. Il controllo e' lo stesso
 * banco prima dell'armo: il ventaglio va oltre il tetto del ripiegamento, e dopo no.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAReservedWithdrawShowsOnlyMoveTest,
	"RefactorTactics.ScreenHud.AReservedWithdrawShowsOnlyMove",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAReservedWithdrawShowsOnlyMoveTest::RunTest(const FString&)
{
	using namespace RTApPreviewBench;
	FApPreviewBench B = MakeApPreviewBench();
	const int32 Sentinella = B.IsValid() ? RTAbilityFixtures::AddCoreAbilityInSlot(B.Unit, TEXT("Action.Overwatch"), B.Guardia) : INDEX_NONE;
	if (!TestTrue(TEXT("il banco esiste"), B.IsValid()) || !TestTrue(TEXT("l'Overwatch e' nel kit"), Sentinella != INDEX_NONE))
	{
		DestroyApPreviewBench(B);
		return false;
	}
	const int32 Ripiegamento = FanPreviewCeiling(URTMovementProfileLibrary::ProfileWithdraw, *B.Unit);
	const FRTCellId Oltre = FanPreviewRow(B.Unit->Cell, Ripiegamento + 1)[Ripiegamento + 1];
	B.PC->RefreshPlanningOverlay(B.Unit);
	TestTrue(TEXT("controllo: senza la riserva il ventaglio va oltre il tetto del ripiegamento"), B.Map->IsPreviewReachableCell(Oltre));

	B.PC->SelectAbilityForCurrentForTest(Sentinella);
	B.Unit->SelectAbility(INDEX_NONE);
	if (!TestTrue(TEXT("premessa: l'Overwatch e' nel piano"), B.Unit->IsAbilityInPlan(Sentinella))
		|| !TestEqual(TEXT("premessa: e riserva il ripiegamento"),
			URTMovementProfileLibrary::ReservedProfileForPlan(URTPlanValidationLibrary::MakePlanFor(B.Unit)),
			URTMovementProfileLibrary::ProfileWithdraw)
		|| !TestTrue(TEXT("premessa: il residuo paga il movimento"), B.Unit->AffordableMoveLegs() >= 1))
	{
		DestroyApPreviewBench(B);
		return false;
	}
	B.PC->RefreshPlanningOverlay(B.Unit);

	const FRTMovementFan& Fan = B.Map->GetPreviewMovementFan();
	TestTrue(TEXT("premessa: il ventaglio ha celle"), Fan.Num() > 0);
	TestEqual(TEXT("con la riserva ogni cella del ventaglio e' Move"), Fan.CellsOf(ERTMoveBand::Move).Num(), Fan.Num());
	TestFalse(TEXT("e il ventaglio si ferma al tetto del ripiegamento"), B.Map->IsPreviewReachableCell(Oltre));
	DestroyApPreviewBench(B);
	return true;
}

/**
 * Guardia — **in targeting la portata prende il posto del ventaglio** (`#3507`): con un'azione a bersaglio armata il ventaglio
 * dell'attore e' vuoto e la famiglia dietro non ha istanze nel colore di nessuna fascia. Il controllo e' lo stesso banco senza
 * l'azione armata.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAnArmedTargetHidesTheBandsTest,
	"RefactorTactics.ScreenHud.AnArmedTargetHidesTheBands",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAnArmedTargetHidesTheBandsTest::RunTest(const FString&)
{
	using namespace RTApPreviewBench;
	FApPreviewBench B = MakeApPreviewBench();
	const URTAreaBorderComponent* Dietro = B.Map ? B.Map->GetAreaBorderFamily(/*bFront=*/ false) : nullptr;
	if (!TestTrue(TEXT("il banco esiste"), B.IsValid()) || !TestNotNull(TEXT("la famiglia dietro"), Dietro))
	{
		DestroyApPreviewBench(B);
		return false;
	}
	const URTActionData* Attacco = B.Unit->GetAbility(B.Attacco);
	if (!TestTrue(TEXT("premessa: l'attacco base chiede un bersaglio, con una portata"),
		Attacco && RTPlanningPreview::ChiedeUnBersaglio(*Attacco) && Attacco->RangeCells > 0))
	{
		DestroyApPreviewBench(B);
		return false;
	}
	B.PC->RefreshPlanningOverlay(B.Unit);
	TestTrue(TEXT("controllo: senza un'azione armata il ventaglio ha celle"), B.Map->GetPreviewMovementFan().Num() > 0);
	TestTrue(TEXT("controllo: e la famiglia dietro le disegna"), FanPreviewBandInstances(Dietro) > 0);

	B.Unit->SelectAbility(B.Attacco);
	B.PC->RefreshPlanningOverlay(B.Unit);
	TestTrue(TEXT("premessa: la portata e' accesa"), B.Map->NumPlanningPreviewCells(ERTOverlayMeaning::AbilityRange) > 0);
	TestEqual(TEXT("con il bersaglio armato il ventaglio e' vuoto"), B.Map->GetPreviewMovementFan().Num(), 0);
	TestEqual(TEXT("e la famiglia dietro non ha istanze delle fasce"), FanPreviewBandInstances(Dietro), 0);
	DestroyApPreviewBench(B);
	return true;
}

/**
 * Guardia — **un residuo che non paga il primo tratto lascia il ventaglio intero `Unpaid`** (come il blocco a budget 0 di
 * `FanPaysTheLegsTheResidualCovers`). Il controllo e' il budget di partenza, che paga.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTNoResidualMakesTheWholeFanUnpaidTest,
	"RefactorTactics.ScreenHud.NoResidualMakesTheWholeFanUnpaid",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTNoResidualMakesTheWholeFanUnpaidTest::RunTest(const FString&)
{
	using namespace RTApPreviewBench;
	FApPreviewBench B = MakeApPreviewBench();
	if (!TestTrue(TEXT("il banco esiste"), B.IsValid()))
	{
		DestroyApPreviewBench(B);
		return false;
	}
	B.PC->RefreshPlanningOverlay(B.Unit);
	TestTrue(TEXT("controllo: col budget di partenza il ventaglio ha celle pagate"), B.Map->GetPreviewMovementFan().PaidCells().Num() > 0);

	B.Unit->SetActionPointBudget(0);
	if (!TestEqual(TEXT("premessa: a budget 0 il residuo non paga nessun tratto"), B.Unit->AffordableMoveLegs(), 0))
	{
		DestroyApPreviewBench(B);
		return false;
	}
	B.PC->RefreshPlanningOverlay(B.Unit);
	const FRTMovementFan& Fan = B.Map->GetPreviewMovementFan();
	TestTrue(TEXT("premessa: il ventaglio ha celle"), Fan.Num() > 0);
	TestEqual(TEXT("ogni cella del ventaglio e' Unpaid"), Fan.CellsOf(ERTMoveBand::Unpaid).Num(), Fan.Num());
	DestroyApPreviewBench(B);
	return true;
}

/**
 * **Con la corsa negata non c'e' fascia di corsa, sull'unita' vera** (`Unbalanced`, [D-319]): sbilanciata come la sbilancia
 * `RTUnbalancedProneTests`, nessuna cella del ventaglio e' `Run`, i tratti in piu' sono movimento (`bChainedIsRun` falso), e la cella
 * subito oltre il tetto di `Move` sta in un tratto in piu'. L'etichetta la nomina come la cella al tetto di `Move`, col profilo del
 * movimento e con gli AP che il piano tiene dopo il click vero.
 *
 * Se l'anteprima dimenticasse lo stato, l'estensione del ventaglio resterebbe giusta (la legge l'unita'), ma quelle celle sarebbero blu
 * mentre l'etichetta dice movimento: colore ed etichetta in disaccordo, e niente rosso. Il controllo e' lo stesso banco prima dello stato,
 * dove quella cella e' `Run`.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTADeniedRunHasNoRunBandTest,
	"RefactorTactics.ScreenHud.ADeniedRunHasNoRunBand",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTADeniedRunHasNoRunBandTest::RunTest(const FString&)
{
	using namespace RTApPreviewBench;
	FApPreviewBench B = MakeApPreviewBench();
	if (!TestTrue(TEXT("il banco esiste"), B.IsValid()))
	{
		DestroyApPreviewBench(B);
		return false;
	}
	const int32 Walk = FanPreviewCeiling(URTMovementProfileLibrary::ProfileMove, *B.Unit);
	if (!TestTrue(TEXT("premessa: il tetto di Move e' sotto il primo tratto"), 0 < Walk && Walk < B.Unit->MoveBudgetForLegs(1)))
	{
		DestroyApPreviewBench(B);
		return false;
	}
	const TArray<FRTCellId> Row = FanPreviewRow(B.Unit->Cell, Walk + 1);
	const FRTCellId AlTetto = Row[Walk];
	const FRTCellId Oltre = Row[Walk + 1];

	// Il controllo: a corsa concessa la cella subito oltre il tetto di Move e' nella corsa, e i tratti in piu' sono corsa.
	B.PC->RefreshPlanningOverlay(B.Unit);
	FanPreviewCostIs(*this, B.Map, Oltre, Walk + 1);
	FanPreviewBandIs(*this, TEXT("controllo: a corsa concessa, oltre il tetto di Move"), B.Map, Oltre, ERTMoveBand::Run);
	TestTrue(TEXT("controllo: a corsa concessa i tratti in piu' sono corsa"), B.Map->GetPreviewMovementFan().bChainedIsRun);

	B.Unit->ApplyStatus(TAG_Status_Unbalanced, URTCombatLibrary::UnbalancedDurationTurns);
	if (!TestTrue(TEXT("premessa: l'unita' e' sbilanciata"), B.Unit->HasStatus(TAG_Status_Unbalanced))
		|| !TestTrue(TEXT("premessa: il residuo paga due tratti"), B.Unit->AffordableMoveLegs() >= 2))
	{
		DestroyApPreviewBench(B);
		return false;
	}
	B.PC->RefreshPlanningOverlay(B.Unit);
	const FRTMovementFan& Fan = B.Map->GetPreviewMovementFan();
	if (!TestTrue(TEXT("premessa: il ventaglio va oltre il tetto di Move"), Fan.Contains(Oltre)))
	{
		DestroyApPreviewBench(B);
		return false;
	}
	TestEqual(TEXT("a corsa negata nessuna cella e' nella fascia di corsa"), Fan.CellsOf(ERTMoveBand::Run).Num(), 0);
	TestFalse(TEXT("a corsa negata i tratti in piu' sono movimento"), Fan.bChainedIsRun);
	FanPreviewCostIs(*this, B.Map, Oltre, Walk + 1);
	FanPreviewBandIs(*this, TEXT("a corsa negata, oltre il tetto di Move"), B.Map, Oltre, ERTMoveBand::Chained);

	// L'etichetta della cella sotto il cursore, come la compone l'HUD: quella al tetto di Move e' il confronto del nome.
	B.Map->SetHoveredCell(AlTetto, /*bValid=*/ true);
	const RTMoveClickLabel::FRTMoveClickLabelView DelTetto = RTMoveClickLabel::ForHoveredCell(*B.PC, *B.Map);
	B.Map->SetHoveredCell(Oltre, /*bValid=*/ true);
	const RTMoveClickLabel::FRTMoveClickLabelView DiOltre = RTMoveClickLabel::ForHoveredCell(*B.PC, *B.Map);
	if (!TestEqual(TEXT("premessa: al tetto di Move l'etichetta e' del movimento"), DelTetto.ProfileId, URTMovementProfileLibrary::ProfileMove)
		|| !TestFalse(TEXT("premessa: e ha un nome"), FanPreviewLabelName(DelTetto).IsEmpty()))
	{
		DestroyApPreviewBench(B);
		return false;
	}
	TestEqual(TEXT("oltre il tetto di Move l'etichetta e' del movimento"), DiOltre.ProfileId, URTMovementProfileLibrary::ProfileMove);
	TestEqual(TEXT("e lo chiama come la cella al tetto"), FanPreviewLabelName(DiOltre), FanPreviewLabelName(DelTetto));

	// Il piano dopo il click vero: il profilo e la spesa che l'etichetta ha detto.
	B.PC->HandleClickOnCellForTest(Oltre);
	if (TestEqual(TEXT("premessa: il click posa il waypoint"), B.Unit->GetPlan().PlannedWaypoints().Num(), 1))
	{
		FName Profilo;
		const int32 Spesa = FanPreviewPlannedMoveSpend(B.Unit, Profilo);
		TestEqual(TEXT("il piano muove col profilo del movimento"), Profilo, URTMovementProfileLibrary::ProfileMove);
		TestEqual(TEXT("e spende per il movimento gli AP dell'etichetta"), DiOltre.ActionPoints, Spesa);
	}
	DestroyApPreviewBench(B);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
