// L'area sotto il cursore sul CORPO di un'unita', attraverso l'arbitro vero (#3512; [D-128]: l'hover annuncia cio' che il click esegue).
//
// 🔑 **Il raggio si inietta attraverso l'host, non attraverso il controller**: `FRTPlanningOverlayArbiter` parla solo con
// `FRTPlanningOverlayHost`, e l'host di prova qui sotto inoltra ogni domanda al controller del banco tranne una, il giudizio sotto il
// cursore, che e' `Decide(Gather(PC, Unita'))` con l'unita' scelta dal test. Un arbitro locale fa `Update(Host, Board)` e scrive la board
// vera; il controller e i suoi gestori del click non cambiano. Resta senza test il solo raggio vero (`TraceUnitUnderCursor`), che senza
// viewport non colpisce niente. Il pavimento attraverso il controller e' in `RTHoverAreaWiringTests.cpp` e `RTHoverAreaExitTests.cpp`.

#include "Misc/AutomationTest.h"
#include "Ability/RTActionData.h"
#include "Ability/Catalog/RTHeroCatalogLibrary.h"
#include "Combat/RTCombatLibrary.h"
#include "Combat/RTHexCombatLibrary.h"
#include "Map/RTHexCellData.h"
#include "Map/RTHexMapAsset.h"
#include "Map/Actor/RTHexMapActor.h"
#include "Map/Actor/RTOverlayArea.h"
#include "Player/Overlay/RTHoverTarget.h"
#include "Player/Overlay/RTPlanningOverlayArbiter.h"
#include "Player/Overlay/RTPlanningOverlayHost.h"
#include "Player/RTPlayerController.h"
#include "Player/RTPointerInteraction.h"
#include "UI/HUD/Hover/RTTargetRefusalBadge.h"
#include "Unit/RTUnit.h"
#include "Tests/Player/Overlay/RTHoverTargetBenchSupport.h"
#include "Tests/Shared/RTWorldFixtures.h"
#include "Tests/UI/HUD/RTSlotRefusalBenchSupport.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	/**
	 * L'host del banco col raggio iniettato. Ogni domanda va al controller del banco visto dall'interfaccia: i suoi override sono
	 * privati, ma l'eredita' e l'interfaccia sono pubbliche, e la chiamata passa per la tabella virtuale. Tranne il giudizio sotto il
	 * cursore, che e' quello del corpo `UnderRay` (`nullptr`: il cursore sul pavimento).
	 */
	class FHoverAreaBodyHost final : public FRTPlanningOverlayHost
	{
	public:
		explicit FHoverAreaBodyHost(const RTSlotRefusalBench::FSlotRefusalBench& InBench) : Bench(InBench), Inner(*InBench.PC) {}

		/** L'unita' sul cui corpo sta il cursore, cioe' quella che il raggio del click colpirebbe. */
		const ARTUnit* UnderRay = nullptr;

		virtual UWorld* GetOverlayWorld() const override { return Inner.GetOverlayWorld(); }
		virtual const ARTUnit* GetOverlayUnit() const override { return Inner.GetOverlayUnit(); }
		virtual ERTPointerContext GetOverlayPointerContext() const override { return Inner.GetOverlayPointerContext(); }
		virtual ERTPointerTargetKind GetOverlayTargetKind() const override { return Inner.GetOverlayTargetKind(); }
		virtual TOptional<ERTHexDirection> GetOverlayFacingSector() const override { return Inner.GetOverlayFacingSector(); }
		virtual int32 GetOverlayActiveLayer() const override { return Inner.GetOverlayActiveLayer(); }
		virtual int32 GetOverlayObserverTeamId() const override { return Inner.GetOverlayObserverTeamId(); }
		virtual const ARTUnit* GetOverlayInspectedUnit() const override { return Inner.GetOverlayInspectedUnit(); }
		virtual bool IsOverlayInspectorPinned() const override { return Inner.IsOverlayInspectorPinned(); }
		virtual bool DoesOverlayDockFollowInspection() const override { return Inner.DoesOverlayDockFollowInspection(); }
		virtual FRTHoverTargetView GetOverlayHoverTarget() const override { return RTHoverTargetBench::JudgeOnBench(Bench, UnderRay); }

	private:
		const RTSlotRefusalBench::FSlotRefusalBench& Bench;
		const FRTPlanningOverlayHost& Inner;
	};
}

/**
 * 🔴 **UN BERSAGLIO-UNITA' ACCENDE LA SUA AREA ATTRAVERSO L'ARBITRO, COME UNA PREVISIONE**: con l'attacco del banco armato (una linea che
 * punta un'unita') e il cursore sul corpo del nemico noto in portata, l'arbitro scrive sulla board le celle di `BlastFor` di quella vista,
 * e le segna `Predicted`: il bersaglio e' un'unita', che puo' spostarsi (`RTHoverTarget::IsPredicted`). Lo scatto non c'entra (premessa):
 * e' la meta' della previsione che i test col cursore sul pavimento non vedono. Il controllo: col cursore sul pavimento della stessa
 * cella un'azione a bersaglio unita' non mira, e la board non mostra niente.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTHoverAreaUnitBodyThroughTheArbiterTest,
	"RefactorTactics.HoverArea.AUnitBodyTargetLightsItsAreaThroughTheArbiter",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTHoverAreaUnitBodyThroughTheArbiterTest::RunTest(const FString&)
{
	using namespace RTSlotRefusalBench;
	using namespace RTHoverTargetBench;
	FSlotRefusalBench B;
	if (!TestTrue(TEXT("banco di prova"), SetUpSlotRefusalBench(B)))
	{
		RTWorldFixtures::DestroyWorld(B.World);
		return false;
	}
	B.PC->ArmKitAbility(GSlotRefusalAttacco);
	const URTActionData* A = B.Mine->GetAbility(GSlotRefusalAttacco);
	// Sul piano attivo la cella sotto il cursore e' quella dell'unita' che il raggio colpisce (`ResolveCellUnderCursor`).
	B.MapActor->SetHoveredCell(B.Nemico->Cell, /*bValid=*/ true);
	const FRTHoverTargetView View = JudgeOnBench(B, B.Nemico);
	const FRTBlastPreview Blast = RTHoverTarget::BlastFor(B.World, *B.Mine, View);
	if (!TestEqual(TEXT("premessa: l'attacco e' armato"), B.Mine->SelectedAbilityIndex, GSlotRefusalAttacco)
		|| !TestEqual(TEXT("premessa: in Targeting"), B.PC->GetPointerContext(), ERTPointerContext::Targeting)
		|| !TestEqual(TEXT("premessa: punta un'unita'"), B.PC->GetPointerTargetKind(), ERTPointerTargetKind::Unit)
		|| !TestTrue(TEXT("premessa: e' una linea"), A && A->Shape == ERTAbilityShape::Line)
		|| !TestTrue(TEXT("premessa: sul corpo del nemico l'area si mostra, col nemico per bersaglio"),
			View.ShowsArea() && !View.bTargetsCell && View.TargetUnit.Get() == B.Nemico)
		|| !TestTrue(TEXT("premessa: l'area ha celle"), Blast.HitCells.Num() > 0)
		|| !TestFalse(TEXT("premessa: l'origine non viene da uno scatto"), Blast.bOriginFromPlannedDash))
	{
		RTWorldFixtures::DestroyWorld(B.World);
		return false;
	}

	FHoverAreaBodyHost Host(B);
	FRTPlanningOverlayArbiter Arbiter;
	Arbiter.Update(Host, B.MapActor);
	BoardHoverIsEmpty(*this, TEXT("controllo, il cursore sul pavimento"), B.MapActor);

	Host.UnderRay = B.Nemico;
	Arbiter.Update(Host, B.MapActor);
	TestTrue(TEXT("la vista dell'arbitro e' quella del corpo"), Arbiter.GetHoverTarget() == View);
	if (BoardHoverIs(*this, TEXT("il corpo del nemico"), B.MapActor, Blast))
	{
		TestTrue(TEXT("le colpite sono una previsione"), B.MapActor->GetPreviewHoverHitArea().Certainty == ERTOverlayCertainty::Predicted);
		TestTrue(TEXT("e le alleate"), B.MapActor->GetPreviewHoverAllyArea().Certainty == ERTOverlayCertainty::Predicted);
	}

	RTWorldFixtures::DestroyWorld(B.World);
	return true;
}

/**
 * ⛔ **SUL CORPO DI UN'UNITA' CHE IL CLICK SELEZIONA NON CI SONO NE' L'AREA NE' IL SEGNO**: il click su un'unita' che si comanda la
 * seleziona (`ResolveOutcome` risponde `Select`) e non mira, anche con un'azione armata.
 *
 * - Una compagna comandabile fuori portata dell'attacco armato (accorciato sulla copia del banco). Sul piano attivo la cella sotto il
 *   cursore e' la sua, e per cella la regola dello slot la rifiuta per portata (premessa: lo slot resta `Invalid`, [D-459]); la vista
 *   dice che il click la seleziona, e il segno tace. Il click vero non e' consumato da `DispatchUnitClick` e non dichiara niente.
 * - La selezionata, con un'area armata a portata minima: la sua cella e' troppo vicina, e il segno tace lo stesso. La selezionata del
 *   banco si comanda anche: il termine «o la selezionata» da solo, per una selezionata che non si comanda, lo fissa il test puro di
 *   `Decide` in `RTHoverTargetAcceptanceTests.cpp`, non questo.
 * - La compagna attraverso l'arbitro: la board non mostra niente, e la vista che l'HUD legge non accende il segno. Il controllo: col
 *   cursore sul pavimento della stessa cella, senza corpo, la vista e' quella dello slot e il segno c'e'.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTHoverAreaABodyTheClickSelectsTest,
	"RefactorTactics.HoverArea.ABodyTheClickSelectsShowsNeitherAreaNorSign",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTHoverAreaABodyTheClickSelectsTest::RunTest(const FString&)
{
	using namespace RTSlotRefusalBench;
	using namespace RTHoverTargetBench;
	FSlotRefusalBench B;
	if (!TestTrue(TEXT("banco di prova"), SetUpSlotRefusalBench(B)))
	{
		RTWorldFixtures::DestroyWorld(B.World);
		return false;
	}
	URTActionData* Attacco = B.Mine->Abilities.IsValidIndex(GSlotRefusalAttacco) ? B.Mine->Abilities[GSlotRefusalAttacco].Get() : nullptr;
	B.PC->ArmKitAbility(GSlotRefusalAttacco);
	if (!TestNotNull(TEXT("premessa: l'attacco"), Attacco)
		|| !TestEqual(TEXT("premessa: l'attacco e' armato"), B.Mine->SelectedAbilityIndex, GSlotRefusalAttacco)
		|| !TestEqual(TEXT("premessa: punta un'unita'"), B.PC->GetPointerTargetKind(), ERTPointerTargetKind::Unit))
	{
		RTWorldFixtures::DestroyWorld(B.World);
		return false;
	}
	// L'arena ha raggio 4 e la portata dell'attacco base la copre tutta: la si accorcia sulla copia del banco (`MakeMuiren` crea dati
	// nuovi a ogni chiamata), e la cella lontana la sceglie il classificatore, come in `TargetRefusalBadge.TheBadgeFollowsTheSlotOnTheBench`.
	Attacco->RangeCells = 2;
	const FRTHexCellData* LontanaData = B.Map->Cells.FindByPredicate([&B, Attacco](const FRTHexCellData& C)
	{
		return C.Id != GSlotRefusalAttaccante && C.Id != B.Nemico->Cell && URTCombatLibrary::ClassifyHexTargeting(B.Map,
			GSlotRefusalAttaccante, C.Id, Attacco->RangeCells, Attacco->Def.LineOfSightPolicy) == ERTHexTargetReason::OutOfRange;
	});
	ARTUnit* Ally = LontanaData ? SpawnSlotRefusalUnit(B.World, B.Mine->TeamId, URTHeroCatalogLibrary::MakeIvrin(), LontanaData->Id) : nullptr;
	if (!TestNotNull(TEXT("premessa: la compagna, su una cella fuori portata"), Ally))
	{
		RTWorldFixtures::DestroyWorld(B.World);
		return false;
	}
	B.MapActor->SetHoveredCell(Ally->Cell, /*bValid=*/ true);

	// --- La compagna comandabile: il giudizio col raggio iniettato, poi il click vero ------------------------------------------
	const FRTHoverTargetView Body = JudgeOnBench(B, Ally);
	if (TestEqual(TEXT("compagna, premessa: per cella la regola dello slot la rifiuta per portata"), Body.Refusal, ERTTargetRefusal::Range))
	{
		TestTrue(TEXT("compagna: la vista dice che il click la seleziona"), Body.bClickSelectsUnit);
		TestFalse(TEXT("compagna: il click non mira"), Body.bAccepted);
		TestFalse(TEXT("compagna: il segno tace"), RTTargetRefusalBadge::ShowsFor(Body));
	}
	if (ResetHoverBenchPlan(*this, B.Mine, TEXT("compagna")))
	{
		TestFalse(TEXT("compagna: il click non e' consumato da DispatchUnitClick, il click vero la seleziona"),
			B.PC->DispatchUnitClickForTest(Ally, B.Mine));
		TestFalse(TEXT("compagna: e non dichiara un bersaglio"), DeclaresATarget(B.Mine));
	}

	// --- La selezionata, con un'area a portata minima: la sua cella e' troppo vicina --------------------------------------------
	const int32 Area = FindSlotRefusalAreaAction(B.Mine);
	if (TestTrue(TEXT("selezionata, premessa: il kit ha un'azione ad area"), Area != INDEX_NONE))
	{
		B.Mine->Abilities[Area]->Def.MinRangeCells = 1; // copia del banco: vedi sopra
		B.PC->ArmKitAbility(Area);
		B.MapActor->SetHoveredCell(B.Mine->Cell, /*bValid=*/ true);
		const FRTHoverTargetView Own = JudgeOnBench(B, B.Mine);
		if (TestEqual(TEXT("selezionata, premessa: l'area e' armata"), B.Mine->SelectedAbilityIndex, Area)
			&& TestEqual(TEXT("selezionata, premessa: la sua cella e' troppo vicina"), Own.Refusal, ERTTargetRefusal::TooClose))
		{
			TestTrue(TEXT("selezionata: la vista dice che il click non mira"), Own.bClickSelectsUnit);
			TestFalse(TEXT("selezionata: il segno tace"), RTTargetRefusalBadge::ShowsFor(Own));
			if (ResetHoverBenchPlan(*this, B.Mine, TEXT("selezionata")))
			{
				TestFalse(TEXT("selezionata: il click non e' consumato da DispatchUnitClick"), B.PC->DispatchUnitClickForTest(B.Mine, B.Mine));
				TestFalse(TEXT("selezionata: e non dichiara un bersaglio"), DeclaresATarget(B.Mine));
			}
		}
		B.PC->ArmKitAbility(GSlotRefusalAttacco);
		B.MapActor->SetHoveredCell(Ally->Cell, /*bValid=*/ true);
	}

	// --- La compagna attraverso l'arbitro ---------------------------------------------------------------------------------------
	FHoverAreaBodyHost Host(B);
	FRTPlanningOverlayArbiter Arbiter;
	Host.UnderRay = Ally;
	Arbiter.Update(Host, B.MapActor);
	if (TestEqual(TEXT("arbitro, premessa: l'attacco e' di nuovo armato"), B.Mine->SelectedAbilityIndex, GSlotRefusalAttacco)
		&& TestTrue(TEXT("arbitro, premessa: la vista porta il rifiuto dello slot"), Arbiter.GetHoverTarget().Refusal != ERTTargetRefusal::None))
	{
		BoardHoverIsEmpty(*this, TEXT("arbitro, il corpo della compagna"), B.MapActor);
		TestFalse(TEXT("arbitro: il segno tace"), RTTargetRefusalBadge::ShowsFor(Arbiter.GetHoverTarget()));
	}
	// Controllo positivo del MECCANISMO, non un comportamento voluto: sul pavimento dell'esagono della compagna il segno compare perche'
	// il silenzio vale per il corpo e lo slot giudica la cella, anche se li' il click non bersaglia. E' un limite dichiarato in [D-635] (12).
	Host.UnderRay = nullptr;
	Arbiter.Update(Host, B.MapActor);
	TestTrue(TEXT("controllo, il pavimento della stessa cella: il segno c'e'"), RTTargetRefusalBadge::ShowsFor(Arbiter.GetHoverTarget()));

	RTWorldFixtures::DestroyWorld(B.World);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
