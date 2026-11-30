// Il rifiuto che lo slot armato mostra per cio' che sta sotto il cursore ([D-459], `#3512`, fetta 3): la DECISIONE, separata
// dalla raccolta dei fatti.
//
// Il giudizio e' puro: i fatti si costruiscono a mano, senza mondo, senza unita' e senza controller. Ogni riga parte da fatti
// che darebbero un rifiuto — un'unita' nota sulla cella col suo rifiuto, e un rifiuto di cella DIVERSO — e chiude una porta
// sola: se `Decide` non guardasse quella porta, uscirebbe uno dei due rifiuti, e si saprebbe quale.
//
// Che `Gather` raccolga dal mondo i fatti che la funzione del controller leggeva lo provano i test dello slot col mondo vero
// (`HudViewModel.ArmedSlotTurnsInvalidOnARefusedTargetUnderThePointer`, `HudViewModel.ArmedAreaSlotReadsTheCellGateOfTheClick`).

#include "Misc/AutomationTest.h"
#include "Player/Overlay/RTHoverTarget.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	const TCHAR* HoverTargetRefusalName(ERTTargetRefusal Refusal)
	{
		switch (Refusal)
		{
		case ERTTargetRefusal::None:       return TEXT("None");
		case ERTTargetRefusal::Cover:      return TEXT("Cover");
		case ERTTargetRefusal::Range:      return TEXT("Range");
		case ERTTargetRefusal::Nothing:    return TEXT("Nothing");
		case ERTTargetRefusal::TooClose:   return TEXT("TooClose");
		case ERTTargetRefusal::OtherLayer: return TEXT("OtherLayer");
		default:                           return TEXT("?");
		}
	}

	/** Tutti i rifiuti, `None` compreso: i test che portano un rifiuto li provano uno per uno. */
	const ERTTargetRefusal GHoverTargetRefusals[] = {
		ERTTargetRefusal::None, ERTTargetRefusal::Cover, ERTTargetRefusal::Range,
		ERTTargetRefusal::Nothing, ERTTargetRefusal::TooClose, ERTTargetRefusal::OtherLayer,
	};

	/** Un rifiuto diverso da `Refusal` e diverso da `None`: messo nell'altro campo, dice se `Decide` ha letto quello sbagliato. */
	ERTTargetRefusal HoverTargetOtherRefusal(ERTTargetRefusal Refusal)
	{
		return Refusal == ERTTargetRefusal::OtherLayer ? ERTTargetRefusal::TooClose : ERTTargetRefusal::OtherLayer;
	}

	/**
	 * Fatti che darebbero un rifiuto: input attivo, targeting, un'unita' con un'azione armata, la cella sotto il cursore in
	 * mappa, un'unita' NOTA sulla cella che `RefusalForKnownTarget` rifiuta per copertura, e una cella che la porta del click
	 * rifiuta per portata. Col bersaglio unita' la risposta e' `Cover`, col bersaglio cella `Range`.
	 */
	FRTHoverTargetFacts HoverTargetRefusingFacts(ERTPointerTargetKind Kind)
	{
		FRTHoverTargetFacts Facts;
		Facts.bInputInert = false;
		Facts.Context = ERTPointerContext::Targeting;
		Facts.Kind = Kind;
		Facts.bHasUnit = true;
		Facts.bHasAbility = true;
		Facts.bChargeOrFastMove = false;
		Facts.bHoveredInMap = true;
		Facts.HoveredCell = FRTCellId(1, 0, 0);
		Facts.AimOrigin = FRTCellId(-1, 0, 0);
		Facts.AbilityIndex = 0;
		Facts.bKnownUnitOnCell = true;
		Facts.KnownUnitRefusal = ERTTargetRefusal::Cover;
		Facts.CellRefusal = ERTTargetRefusal::Range;
		return Facts;
	}

	/** Asserisce il rifiuto che `Decide` da' per quei fatti e, se sbaglia, dice quale caso e quali due rifiuti. */
	bool HoverTargetRefusalIs(FAutomationTestBase& Test, const FString& What, const FRTHoverTargetFacts& Facts,
		ERTTargetRefusal Expected)
	{
		const ERTTargetRefusal Got = RTHoverTarget::Decide(Facts).Refusal;
		return Test.TestTrue(FString::Printf(TEXT("%s: atteso %s, letto %s"), *What, HoverTargetRefusalName(Expected),
			HoverTargetRefusalName(Got)), Got == Expected);
	}
}

// Ogni uscita `None` della regola, una riga per uscita, ciascuna su fatti che senza quell'uscita darebbero un rifiuto.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTHoverTargetNoneExitsTest,
	"RefactorTactics.HoverTarget.TheRefusalIsNoneWhereTheSlotHasNothingToRefuse",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTHoverTargetNoneExitsTest::RunTest(const FString&)
{
	// Il controllo positivo: senza una porta chiusa i fatti rifiutano. Senza, ogni `None` qui sotto potrebbe venire da un
	// `Decide` che non rifiuta mai.
	if (!HoverTargetRefusalIs(*this, TEXT("premessa: bersaglio unita', tutte le porte aperte"),
			HoverTargetRefusingFacts(ERTPointerTargetKind::Unit), ERTTargetRefusal::Cover)
		|| !HoverTargetRefusalIs(*this, TEXT("premessa: bersaglio cella, tutte le porte aperte"),
			HoverTargetRefusingFacts(ERTPointerTargetKind::Cell), ERTTargetRefusal::Range))
	{
		return false;
	}

	// Le uscite che valgono per ogni bersaglio, provate sui due che altrimenti rifiuterebbero.
	const ERTPointerTargetKind Refusing[] = { ERTPointerTargetKind::Unit, ERTPointerTargetKind::Cell };
	for (const ERTPointerTargetKind Kind : Refusing)
	{
		const TCHAR* KindName = Kind == ERTPointerTargetKind::Unit ? TEXT("unita'") : TEXT("cella");

		FRTHoverTargetFacts Inert = HoverTargetRefusingFacts(Kind);
		Inert.bInputInert = true;
		HoverTargetRefusalIs(*this, FString::Printf(TEXT("bersaglio %s, input inerte"), KindName), Inert, ERTTargetRefusal::None);

		// Ogni contesto che non e' `Targeting`.
		const ERTPointerContext NotTargeting[] = {
			ERTPointerContext::IdleSelection, ERTPointerContext::Planning, ERTPointerContext::Pathing,
			ERTPointerContext::Facing, ERTPointerContext::ResolutionPlayback, ERTPointerContext::ReactionWindow,
			ERTPointerContext::Modal,
		};
		for (const ERTPointerContext Context : NotTargeting)
		{
			FRTHoverTargetFacts Other = HoverTargetRefusingFacts(Kind);
			Other.Context = Context;
			HoverTargetRefusalIs(*this, FString::Printf(TEXT("bersaglio %s, contesto %d e non Targeting"), KindName,
				static_cast<int32>(Context)), Other, ERTTargetRefusal::None);
		}

		FRTHoverTargetFacts NoUnit = HoverTargetRefusingFacts(Kind);
		NoUnit.bHasUnit = false;
		HoverTargetRefusalIs(*this, FString::Printf(TEXT("bersaglio %s, nessuna unita' selezionata"), KindName), NoUnit,
			ERTTargetRefusal::None);

		FRTHoverTargetFacts NoAbility = HoverTargetRefusingFacts(Kind);
		NoAbility.bHasAbility = false;
		HoverTargetRefusalIs(*this, FString::Printf(TEXT("bersaglio %s, nessuna azione armata"), KindName), NoAbility,
			ERTTargetRefusal::None);

		FRTHoverTargetFacts OffMap = HoverTargetRefusingFacts(Kind);
		OffMap.bHoveredInMap = false;
		HoverTargetRefusalIs(*this, FString::Printf(TEXT("bersaglio %s, cella sotto il cursore non in mappa"), KindName), OffMap,
			ERTTargetRefusal::None);
	}

	// Le uscite del bersaglio unita'.
	FRTHoverTargetFacts Charge = HoverTargetRefusingFacts(ERTPointerTargetKind::Unit);
	Charge.bChargeOrFastMove = true;
	HoverTargetRefusalIs(*this, TEXT("bersaglio unita', carica o movimento rapido"), Charge, ERTTargetRefusal::None);

	// ⛔ E' l'uscita della privacy: un'unita' ignota non e' mai fra i fatti, quindi la cella si legge come vuota anche se un
	// rifiuto per l'unita' restasse scritto.
	FRTHoverTargetFacts NoKnownUnit = HoverTargetRefusingFacts(ERTPointerTargetKind::Unit);
	NoKnownUnit.bKnownUnitOnCell = false;
	HoverTargetRefusalIs(*this, TEXT("bersaglio unita', nessuna unita' nota sulla cella"), NoKnownUnit, ERTTargetRefusal::None);

	// Ogni altro tipo di bersaglio ha regole proprie.
	const ERTPointerTargetKind OtherKinds[] = { ERTPointerTargetKind::None, ERTPointerTargetKind::Edge, ERTPointerTargetKind::Object };
	for (const ERTPointerTargetKind Kind : OtherKinds)
	{
		HoverTargetRefusalIs(*this, FString::Printf(TEXT("bersaglio di tipo %d, ne' unita' ne' cella"), static_cast<int32>(Kind)),
			HoverTargetRefusingFacts(Kind), ERTTargetRefusal::None);
	}
	return true;
}

// Col bersaglio unita' e un'unita' nota sulla cella, lo slot porta il rifiuto di quell'unita', qualunque sia: anche `None`, e
// mai quello della cella.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTHoverTargetKnownUnitTest,
	"RefactorTactics.HoverTarget.AKnownUnitOnTheCellCarriesItsRefusal",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTHoverTargetKnownUnitTest::RunTest(const FString&)
{
	for (const ERTTargetRefusal Refusal : GHoverTargetRefusals)
	{
		FRTHoverTargetFacts Facts = HoverTargetRefusingFacts(ERTPointerTargetKind::Unit);
		Facts.KnownUnitRefusal = Refusal;
		Facts.CellRefusal = HoverTargetOtherRefusal(Refusal);
		HoverTargetRefusalIs(*this, FString::Printf(TEXT("unita' nota che rifiuta %s, cella che rifiuta %s"),
			HoverTargetRefusalName(Refusal), HoverTargetRefusalName(Facts.CellRefusal)), Facts, Refusal);
	}
	return true;
}

// Col bersaglio cella lo slot porta il rifiuto della porta del click su una cella, che non guarda chi la occupa: con o senza
// un'unita' nota sopra. E l'uscita della carica e del movimento rapido e' del solo bersaglio unita', come nel click.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTHoverTargetCellTest,
	"RefactorTactics.HoverTarget.ACellCarriesItsRefusal",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTHoverTargetCellTest::RunTest(const FString&)
{
	for (const ERTTargetRefusal Refusal : GHoverTargetRefusals)
	{
		FRTHoverTargetFacts Facts = HoverTargetRefusingFacts(ERTPointerTargetKind::Cell);
		Facts.CellRefusal = Refusal;
		Facts.KnownUnitRefusal = HoverTargetOtherRefusal(Refusal);
		const FString Name = FString::Printf(TEXT("cella che rifiuta %s"), HoverTargetRefusalName(Refusal));
		HoverTargetRefusalIs(*this, Name + FString::Printf(TEXT(", unita' nota sopra che rifiuta %s"),
			HoverTargetRefusalName(Facts.KnownUnitRefusal)), Facts, Refusal);

		FRTHoverTargetFacts Empty = Facts;
		Empty.bKnownUnitOnCell = false;
		Empty.KnownUnitRefusal = ERTTargetRefusal::None;
		HoverTargetRefusalIs(*this, Name + TEXT(", nessuna unita' nota sopra"), Empty, Refusal);

		FRTHoverTargetFacts Charge = Facts;
		Charge.bChargeOrFastMove = true;
		HoverTargetRefusalIs(*this, Name + TEXT(", con una carica o un movimento rapido armati"), Charge, Refusal);
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
