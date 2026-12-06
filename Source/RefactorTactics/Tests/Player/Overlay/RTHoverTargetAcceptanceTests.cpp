// L'ACCETTAZIONE del click sotto il cursore (#3512, fetta 3): la DECISIONE pura, coi fatti scritti a mano. Il rifiuto dello
// slot ha i suoi in `RTHoverTargetTests.cpp`.
//
// Ogni riga parte dai fatti di un bersaglio che il click poserebbe — a terra, su un'unita', una predittiva sul corpo di un'unita' —
// e chiude una porta sola. Che la regola segua il click vero lo provano i test sul banco (`RTHoverTargetBenchTests.cpp`,
// `RTHoverTargetClickPathTests.cpp`), che la confrontano coi gestori del click.

#include "Misc/AutomationTest.h"
#include "Player/Overlay/RTHoverTarget.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	/** Il nome del rifiuto per il messaggio: la reflection dell'enum, senza una seconda tabella. */
	FString HoverAcceptRefusalName(ERTTargetRefusal Refusal)
	{
		return UEnum::GetValueAsString(Refusal);
	}

	/**
	 * Fatti di un bersaglio A TERRA che il click poserebbe: targeting, un'azione a cella armata, la barra scrivibile, l'unita'
	 * selezionata comandabile, la cella sotto il cursore in mappa e accettata dalla porta della cella. Il raggio non colpisce
	 * nessuno. Il rifiuto per l'unita' sulla cella e' `Cover`: un `Decide` che giudicasse il pavimento con la regola dell'unita'
	 * rifiuterebbe.
	 */
	FRTHoverTargetFacts HoverTargetAcceptedGroundFacts()
	{
		FRTHoverTargetFacts Facts;
		Facts.Context = ERTPointerContext::Targeting;
		Facts.Kind = ERTPointerTargetKind::Cell;
		Facts.bHasUnit = true;
		Facts.bHasAbility = true;
		Facts.AbilityIndex = 1;
		Facts.AimOrigin = FRTCellId(-1, 0, 0);
		Facts.bSelectedCommandable = true;
		Facts.bHasMap = true;
		Facts.bHoveredInMap = true;
		Facts.HoveredCell = FRTCellId(-3, 0, 0);
		Facts.CellRefusal = ERTTargetRefusal::None;
		Facts.bKnownUnitOnCell = true;
		Facts.KnownUnitRefusal = ERTTargetRefusal::Cover;
		return Facts;
	}

	/**
	 * Fatti di un bersaglio-UNITA' che il click poserebbe: il raggio colpisce un'unita' nota, non comandabile e non selezionata,
	 * che `RefusalForKnownTarget` accetta. La cella sotto il cursore, e la cella dell'unita' per la regola della predittiva,
	 * rifiutano per portata: un `Decide` che guardasse il pavimento invece del corpo rifiuterebbe.
	 */
	FRTHoverTargetFacts HoverTargetAcceptedUnitFacts()
	{
		FRTHoverTargetFacts Facts = HoverTargetAcceptedGroundFacts();
		Facts.Kind = ERTPointerTargetKind::Unit;
		Facts.CellRefusal = ERTTargetRefusal::Range;
		Facts.bHasTraceUnit = true;
		Facts.TraceCell = FRTCellId(-2, 0, 0);
		Facts.TraceUnitRefusal = ERTTargetRefusal::None;
		Facts.bTraceCellInMap = true;
		Facts.TraceCellRefusal = ERTTargetRefusal::Range;
		return Facts;
	}

	/** Asserisce che quei fatti non posino il bersaglio. */
	void HoverTargetExpectRefused(FAutomationTestBase& Test, const FString& What, const FRTHoverTargetFacts& Facts)
	{
		Test.TestFalse(FString::Printf(TEXT("%s: il click non poserebbe il bersaglio"), *What), RTHoverTarget::Decide(Facts).bAccepted);
	}

	/** Le uscite che valgono per ogni bersaglio, una per riga, sui fatti di un bersaglio accettato. */
	void HoverTargetExpectEveryCommonGateRefuses(FAutomationTestBase& Test, const TCHAR* Name, const FRTHoverTargetFacts& Accepted)
	{
		FRTHoverTargetFacts F = Accepted;
		F.bInputInert = true;
		HoverTargetExpectRefused(Test, FString::Printf(TEXT("%s, input inerte"), Name), F);
		const ERTPointerContext NotTargeting[] = {
			ERTPointerContext::IdleSelection, ERTPointerContext::Planning, ERTPointerContext::Pathing,
			ERTPointerContext::Facing, ERTPointerContext::ResolutionPlayback, ERTPointerContext::ReactionWindow,
			ERTPointerContext::Modal,
		};
		for (const ERTPointerContext Context : NotTargeting)
		{
			F = Accepted;
			F.Context = Context;
			HoverTargetExpectRefused(Test, FString::Printf(TEXT("%s, contesto %d e non Targeting"), Name, static_cast<int32>(Context)), F);
		}
		F = Accepted;
		F.bHasUnit = false;
		HoverTargetExpectRefused(Test, FString::Printf(TEXT("%s, nessuna unita' selezionata"), Name), F);
		F = Accepted;
		F.bHasAbility = false;
		HoverTargetExpectRefused(Test, FString::Printf(TEXT("%s, nessuna azione armata"), Name), F);
		F = Accepted;
		F.bChargeOrFastMove = true;
		HoverTargetExpectRefused(Test, FString::Printf(TEXT("%s, carica o movimento rapido"), Name), F);
		F = Accepted;
		F.bDockReadOnly = true;
		HoverTargetExpectRefused(Test, FString::Printf(TEXT("%s, barra in sola lettura"), Name), F);
		F = Accepted;
		F.bCameraGesture = true;
		HoverTargetExpectRefused(Test, FString::Printf(TEXT("%s, Ctrl tenuto: gesto della camera"), Name), F);
		F = Accepted;
		F.bSelectedCommandable = false;
		HoverTargetExpectRefused(Test, FString::Printf(TEXT("%s, unita' selezionata che non si comanda"), Name), F);
		F = Accepted;
		F.bHasMap = false;
		HoverTargetExpectRefused(Test, FString::Printf(TEXT("%s, nessuna mappa"), Name), F);
	}

	/** I rifiuti diversi da `None`: ognuno chiude la porta che il campo rappresenta. */
	const ERTTargetRefusal GHoverTargetNotNone[] = {
		ERTTargetRefusal::Cover, ERTTargetRefusal::Range, ERTTargetRefusal::Nothing,
		ERTTargetRefusal::TooClose, ERTTargetRefusal::OtherLayer,
	};
}

/**
 * **L'AREA SOTTO IL CURSORE DICE IL CLICK** ([D-128]): dai fatti di un bersaglio accettato — a terra, unita', predittiva sul corpo di
 * un'unita' — togliere una condizione alla volta spegne `bAccepted`. Le premesse asseriscono che i fatti di partenza accettano, e con
 * quale bersaglio: senza, ogni riga potrebbe venire da un `Decide` che non accetta mai.
 *
 * ⛔ E i tre casi in cui «il rifiuto e' `None`» mentirebbe, perche' il click li' non pianifica: fuori da `Targeting`, la cella fuori
 * mappa, un'azione a bersaglio unita' col raggio che non colpisce nessuno.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTHoverTargetAcceptanceTest,
	"RefactorTactics.HoverTarget.DecideAcceptsOnlyWhenEveryConditionHolds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTHoverTargetAcceptanceTest::RunTest(const FString&)
{
	const FRTHoverTargetFacts Ground = HoverTargetAcceptedGroundFacts();
	const FRTHoverTargetView GroundView = RTHoverTarget::Decide(Ground);
	const FRTHoverTargetFacts Unit = HoverTargetAcceptedUnitFacts();
	const FRTHoverTargetView UnitView = RTHoverTarget::Decide(Unit);
	FRTHoverTargetFacts Predictive = HoverTargetAcceptedUnitFacts();
	Predictive.bPredictive = true;
	Predictive.Kind = ERTPointerTargetKind::Cell;
	Predictive.TraceCellRefusal = ERTTargetRefusal::None;
	Predictive.TraceUnitRefusal = ERTTargetRefusal::Cover; // la regola dell'unita' non c'entra piu'
	const FRTHoverTargetView PredictiveView = RTHoverTarget::Decide(Predictive);
	if (!TestTrue(TEXT("premessa: il bersaglio a terra e' accettato, sulla cella sotto il cursore"),
			GroundView.bAccepted && GroundView.bTargetsCell && GroundView.TargetCell == Ground.HoveredCell)
		|| !TestTrue(TEXT("premessa: il bersaglio-unita' e' accettato, sulla cella dell'unita'"),
			UnitView.bAccepted && !UnitView.bTargetsCell && UnitView.TargetCell == Unit.TraceCell)
		|| !TestTrue(TEXT("premessa: la predittiva sul corpo di un'unita' e' accettata A TERRA, sulla cella dell'unita'"),
			PredictiveView.bAccepted && PredictiveView.bTargetsCell && PredictiveView.TargetCell == Predictive.TraceCell))
	{
		return false;
	}
	TestEqual(TEXT("la vista porta l'azione armata"), GroundView.AbilityIndex, Ground.AbilityIndex);
	TestTrue(TEXT("e l'origine di mira e la cella sotto il cursore"),
		GroundView.AimOrigin == Ground.AimOrigin && GroundView.HoveredCell == Ground.HoveredCell && GroundView.bHoveredInMap);

	// --- A terra ----------------------------------------------------------------------------------------------------------
	HoverTargetExpectEveryCommonGateRefuses(*this, TEXT("a terra"), Ground);
	FRTHoverTargetFacts F = Ground;
	F.bHoveredInMap = false;
	HoverTargetExpectRefused(*this, TEXT("a terra, cella sotto il cursore fuori mappa"), F);
	const ERTPointerTargetKind NotCell[] = {
		ERTPointerTargetKind::Unit, ERTPointerTargetKind::None, ERTPointerTargetKind::Edge, ERTPointerTargetKind::Object,
	};
	for (const ERTPointerTargetKind Kind : NotCell)
	{
		F = Ground;
		F.Kind = Kind;
		HoverTargetExpectRefused(*this, FString::Printf(TEXT("a terra, azione di tipo %d e non Cell"), static_cast<int32>(Kind)), F);
	}
	for (const ERTTargetRefusal Refusal : GHoverTargetNotNone)
	{
		F = Ground;
		F.CellRefusal = Refusal;
		HoverTargetExpectRefused(*this, FString::Printf(TEXT("a terra, la cella rifiuta %s"), *HoverAcceptRefusalName(Refusal)), F);
	}

	// --- Il corpo di un'unita' ---------------------------------------------------------------------------------------------
	HoverTargetExpectEveryCommonGateRefuses(*this, TEXT("unita'"), Unit);
	F = Unit;
	F.bTraceCommandable = true;
	HoverTargetExpectRefused(*this, TEXT("unita' comandabile: il click la seleziona"), F);
	TestTrue(TEXT("unita' comandabile: la vista dice che il click la seleziona"), RTHoverTarget::Decide(F).bClickSelectsUnit);
	F = Unit;
	F.bTraceIsSelected = true;
	HoverTargetExpectRefused(*this, TEXT("unita' selezionata"), F);
	TestTrue(TEXT("unita' selezionata: la vista dice che il click non mira"), RTHoverTarget::Decide(F).bClickSelectsUnit);
	// Il controllo: sul corpo di un nemico, e sul pavimento, il click non seleziona.
	TestFalse(TEXT("controllo: sul corpo di un nemico il click mira"), UnitView.bClickSelectsUnit);
	TestFalse(TEXT("controllo: sul pavimento non c'e' un corpo da selezionare"), GroundView.bClickSelectsUnit);
	for (const ERTTargetRefusal Refusal : GHoverTargetNotNone)
	{
		F = Unit;
		F.TraceUnitRefusal = Refusal;
		HoverTargetExpectRefused(*this, FString::Printf(TEXT("unita' che il click rifiuta %s"), *HoverAcceptRefusalName(Refusal)), F);
	}
	// 🔑 Il corpo decide, non il pavimento: col pavimento accettato un'unita' comandabile resta un no.
	F = Unit;
	F.Kind = ERTPointerTargetKind::Cell;
	F.CellRefusal = ERTTargetRefusal::None;
	F.bTraceCommandable = true;
	HoverTargetExpectRefused(*this, TEXT("pavimento accettato, ma il raggio colpisce un'unita' comandabile"), F);

	// --- La predittiva sul corpo: la regola della cella, sulla cella dell'unita' -------------------------------------------
	HoverTargetExpectEveryCommonGateRefuses(*this, TEXT("predittiva"), Predictive);
	F = Predictive;
	F.bTraceCellInMap = false;
	HoverTargetExpectRefused(*this, TEXT("predittiva, la cella dell'unita' fuori mappa"), F);
	for (const ERTPointerTargetKind Kind : NotCell)
	{
		F = Predictive;
		F.Kind = Kind;
		HoverTargetExpectRefused(*this, FString::Printf(TEXT("predittiva di tipo %d e non Cell"), static_cast<int32>(Kind)), F);
	}
	for (const ERTTargetRefusal Refusal : GHoverTargetNotNone)
	{
		F = Predictive;
		F.TraceCellRefusal = Refusal;
		HoverTargetExpectRefused(*this, FString::Printf(TEXT("predittiva, la cella dell'unita' rifiuta %s"),
			*HoverAcceptRefusalName(Refusal)), F);
	}
	F = Predictive;
	F.bTraceCommandable = true;
	HoverTargetExpectRefused(*this, TEXT("predittiva sul corpo di un'unita' comandabile"), F);

	// --- ⛔ Dove il rifiuto e' `None` e il click non pianifica ---------------------------------------------------------------
	FRTHoverTargetFacts Planning = Ground;
	Planning.Context = ERTPointerContext::Planning;
	FRTHoverTargetFacts OffMap = Ground;
	OffMap.bHoveredInMap = false;
	FRTHoverTargetFacts NoBody = Ground;
	NoBody.Kind = ERTPointerTargetKind::Unit;
	NoBody.bKnownUnitOnCell = false;
	const TPair<const TCHAR*, FRTHoverTargetFacts> Lies[] = {
		{ TEXT("fuori da Targeting"), Planning },
		{ TEXT("cella fuori mappa"), OffMap },
		{ TEXT("bersaglio unita' senza un'unita' sotto il raggio"), NoBody },
	};
	for (const TPair<const TCHAR*, FRTHoverTargetFacts>& Lie : Lies)
	{
		const FRTHoverTargetView View = RTHoverTarget::Decide(Lie.Value);
		TestTrue(FString::Printf(TEXT("%s: il rifiuto e' None"), Lie.Key), View.Refusal == ERTTargetRefusal::None);
		TestFalse(FString::Printf(TEXT("%s: e il click non poserebbe niente"), Lie.Key), View.bAccepted);
	}

	// --- `Ctrl` tenuto: il click e' un gesto della camera, e il rifiuto dello slot resta quello di prima ---------------------
	FRTHoverTargetFacts Refusing = Ground;
	Refusing.CellRefusal = ERTTargetRefusal::Range;
	const TPair<const TCHAR*, FRTHoverTargetFacts> WithCtrl[] = {
		{ TEXT("a terra"), Ground }, { TEXT("unita'"), Unit }, { TEXT("predittiva"), Predictive }, { TEXT("a terra, rifiutato"), Refusing },
	};
	for (const TPair<const TCHAR*, FRTHoverTargetFacts>& Entry : WithCtrl)
	{
		FRTHoverTargetFacts Held = Entry.Value;
		Held.bCameraGesture = true;
		const FRTHoverTargetView Without = RTHoverTarget::Decide(Entry.Value);
		const FRTHoverTargetView With = RTHoverTarget::Decide(Held);
		TestFalse(FString::Printf(TEXT("%s, Ctrl tenuto: il click non poserebbe niente"), Entry.Key), With.bAccepted);
		TestTrue(FString::Printf(TEXT("%s, Ctrl tenuto: la vista lo dice"), Entry.Key), With.bCameraGesture);
		TestTrue(FString::Printf(TEXT("%s, Ctrl tenuto: il rifiuto dello slot non cambia (%s)"), Entry.Key,
			*HoverAcceptRefusalName(Without.Refusal)), With.Refusal == Without.Refusal);
	}
	TestTrue(TEXT("premessa: il caso rifiutato porta un rifiuto"), RTHoverTarget::Decide(Refusing).Refusal == ERTTargetRefusal::Range);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
