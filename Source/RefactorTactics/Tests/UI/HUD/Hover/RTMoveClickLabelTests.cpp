// #4199, fetta 2 di #4191 -- **l'etichetta del click**: accanto alla cella sotto il cursore, che cosa farebbe il click. Il profilo che
// il piano produrrebbe, gli AP dell'intero movimento, che cosa il profilo comporta, e nella fascia silenziosa il tasto che dichiara
// `Sneak`.
//
// L'oracolo del profilo e della spesa e' il piano DOPO il click vero (`HandleClickOnCellForTest`, poi `MakePlanFor`), non un numero
// scritto qui. Nomi di stato, durate e reazione si leggono dall'azione del catalogo e dal glossario: un test che li scrivesse passerebbe
// anche col catalogo cambiato.

#include "Misc/AutomationTest.h"
#include "Ability/RTMovementProfileLibrary.h"
#include "Map/RTCellId.h"
#include "Map/RTHexCellData.h"
#include "Map/RTHexLibrary.h"
#include "Map/RTHexMapAsset.h"
#include "Map/Actor/RTHexMapActor.h"
#include "Map/Overlay/RTMovementFan.h"
#include "Player/RTPlayerController.h"
#include "Turn/Actions/RTPlanValidationLibrary.h"
#include "UI/HUD/Hover/RTMoveClickLabel.h"
#include "UI/Inspect/RTGlossary.h"
#include "Unit/RTUnit.h"
#include "Tests/Shared/RTAbilityFixtures.h"
#include "Tests/UI/HUD/RTApPreviewBenchSupport.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	using RTMoveClickLabel::FRTMoveClickLabelInputs;
	using RTMoveClickLabel::FRTMoveClickLabelView;

	/**
	 * Gli ingressi di un'etichetta senza mondo: l'azione del profilo dal catalogo, un tratto da 2 AP e il tasto `M`. Il costo del tratto
	 * e il tasto sono ingressi come gli altri: la vista non li legge da nessuna parte.
	 */
	FRTMoveClickLabelInputs ClickLabelInputs(const ERTMoveBand Band, const FName ProfileId, const int32 Legs = 1)
	{
		FRTMoveClickLabelInputs In;
		In.Band = Band;
		In.ProfileId = ProfileId;
		In.ProfileAction = URTMovementProfileLibrary::FindActionForProfile(ProfileId);
		In.Legs = Legs;
		In.ActionPointsPerLeg = 2;
		In.SneakKey = TEXT("M");
		return In;
	}

	/** Le righe in una stringa sola, per i messaggi dei test. */
	FString ClickLabelText(const FRTMoveClickLabelView& View)
	{
		return View.Lines.Num() > 0 ? FString::Join(View.Lines, TEXT(" | ")) : FString(TEXT("(nessuna riga)"));
	}

	bool ClickLabelHasLineStartingWith(const FRTMoveClickLabelView& View, const TCHAR* Prefix)
	{
		return View.Lines.ContainsByPredicate([Prefix](const FString& Line) { return Line.StartsWith(Prefix); });
	}

	/** Il movimento del piano composto: il profilo della prima voce di movimento e gli AP di tutte. */
	struct FClickLabelPlannedMove
	{
		FName ProfileId;
		int32 ActionPoints = 0;
		int32 Entries = 0;
	};

	FClickLabelPlannedMove ClickLabelPlannedMove(const ARTUnit* Unit)
	{
		FClickLabelPlannedMove Out;
		for (const FRTPlannedAction& Entry : URTPlanValidationLibrary::MakePlanFor(Unit))
		{
			if (Entry.Def.MovementProfileId.IsNone())
			{
				continue;
			}
			if (Out.Entries == 0)
			{
				Out.ProfileId = Entry.Def.MovementProfileId;
			}
			Out.ActionPoints += FMath::Max(0, Entry.Def.ActionPointCost);
			++Out.Entries;
		}
		return Out;
	}

	/** La cella a `Steps` passi verso est da `From`. */
	FRTCellId ClickLabelEastOf(const FRTCellId& From, const int32 Steps)
	{
		FRTCellId Cell = From;
		for (int32 k = 0; k < Steps; ++k)
		{
			Cell = URTHexLibrary::Neighbor(Cell, ERTHexDirection::E);
		}
		return Cell;
	}

	/** L'etichetta di una cella del ventaglio dell'attore, come `ForHoveredCell` la comporrebbe senza le guardie del cursore. */
	FRTMoveClickLabelView ClickLabelOfFanCell(const ARTUnit& Unit, const FRTMovementFan& Fan, const FRTCellId& Cell)
	{
		const TOptional<ERTMoveBand> Band = Fan.BandOf(Cell);
		return Band.IsSet() ? RTMoveClickLabel::Build(RTMoveClickLabel::InputsFor(Unit, Band.GetValue(), Fan.CostOf(Cell)))
			: FRTMoveClickLabelView();
	}
}

/**
 * **L'etichetta nomina il profilo che il piano produce, e la spesa del movimento in quel piano.** Su ogni cella pagata del ventaglio
 * l'etichetta si compone prima del click; poi il click vero posa il percorso, e il piano composto e' l'oracolo. Il piano si azzera fra
 * una cella e l'altra.
 *
 * Il sovrapprezzo di occupazione sulla cella al tetto di `Move` separa passi e Movement Point: a passi la cella e' `Move`, a Movement
 * Point e' oltre il tetto, e il piano la legge `Sprint` ([D-629]). Un'etichetta che leggesse la distanza la direbbe `Move`.
 *
 * Sul banco senza riserva fascia e profilo dicono la stessa cosa in ogni cella, quindi un secondo passaggio arma l'Overwatch: la fascia
 * e' `Move` ovunque, il piano produce `Withdraw`, e un profilo letto dalla fascia sbaglierebbe ogni cella.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTMoveClickLabelNamesTheProfileThePlanProducesTest,
	"RefactorTactics.MoveClickLabel.NamesTheProfileThePlanProduces",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTMoveClickLabelNamesTheProfileThePlanProducesTest::RunTest(const FString&)
{
	using namespace RTApPreviewBench;
	using Lib = URTMovementProfileLibrary;
	FApPreviewBench B = MakeApPreviewBench();
	if (!TestTrue(TEXT("il banco esiste"), B.IsValid()) || !TestNotNull(TEXT("la mappa ha l'asset"), B.Map->MapAsset.Get()))
	{
		DestroyApPreviewBench(B);
		return false;
	}
	const int32 Raggio = B.Unit->GetEffectiveMoveRange();
	const int32 Walk = Lib::FindProfile(Lib::ProfileMove).ResolveMoveBudget(Raggio);
	const FRTCellId Cara = ClickLabelEastOf(B.Unit->Cell, Walk);
	const FRTHexCellData* Dati = B.Map->MapAsset->FindCell(Cara);
	if (!TestTrue(TEXT("premessa: il tetto di Move e' positivo"), Walk > 0)
		|| !TestNotNull(TEXT("premessa: la cella al tetto di Move e' nell'arena"), Dati)
		|| !TestEqual(TEXT("premessa: a passi la cella al tetto di Move e' Move"),
			Lib::ProfileForPlannedSteps(Walk, Raggio, NAME_None, NAME_None).Id, Lib::ProfileMove)
		|| !TestEqual(TEXT("premessa: un Movement Point in piu' e' Sprint"),
			Lib::ProfileForPlannedSteps(Walk + 1, Raggio, NAME_None, NAME_None).Id, Lib::ProfileSprint))
	{
		DestroyApPreviewBench(B);
		return false;
	}
	FRTHexCellData Stretta = *Dati;
	Stretta.OccupancySurcharge = 1;
	B.Map->MapAsset->AddOrUpdateCell(Stretta);
	B.PC->RefreshPlanningOverlay(B.Unit);

	// Una copia: ogni click rinfresca il ventaglio dell'attore, e la cella dopo deve leggere quello del piano vuoto.
	const FRTMovementFan Fan = B.Map->GetPreviewMovementFan();
	if (!TestEqual(TEXT("premessa: la cella cara costa il tetto di Move piu' uno"), Fan.CostOf(Cara), Walk + 1)
		|| !TestEqual(TEXT("premessa: e sta a passi pari al tetto"), URTHexLibrary::HexDistance(B.Unit->Cell, Cara), Walk)
		|| !TestTrue(TEXT("premessa: il ventaglio ha celle pagate"), Fan.PaidCells().Num() > 1))
	{
		DestroyApPreviewBench(B);
		return false;
	}

	// Ogni cella pagata di `Ventaglio`: l'etichetta prima del click, il piano dopo. Torna i profili che il piano ha prodotto.
	FName ProfiloDellaCara;
	const auto OgniCellaPagata = [this, &B, &Cara, &ProfiloDellaCara](const TCHAR* Caso, const FRTMovementFan& Ventaglio)
	{
		TSet<FName> Visti;
		int32 Sbagliate = 0;
		int32 Cliccate = 0;
		for (const FRTCellId& Cella : Ventaglio.PaidCells())
		{
			const int32 Costo = Ventaglio.CostOf(Cella);
			const FRTMoveClickLabelView Vista = ClickLabelOfFanCell(*B.Unit, Ventaglio, Cella);
			if (Cella == B.Unit->Cell)
			{
				// La cella da cui si parte: il click apre il verso e non muove. Il piano non ha un movimento da confrontare.
				continue;
			}

			B.PC->HandleClickOnCellForTest(Cella);
			++Cliccate;
			const FClickLabelPlannedMove Piano = ClickLabelPlannedMove(B.Unit);
			const int32 CostoPosato = B.Unit->GetPlan().PlannedPathCost();
			const bool bGiusta = Piano.Entries > 0 && CostoPosato == Costo && Vista.ProfileId == Piano.ProfileId
				&& Vista.ActionPoints == Piano.ActionPoints && Vista.Lines.Num() > 0;
			if (!bGiusta && ++Sbagliate <= 5)
			{
				AddError(FString::Printf(TEXT("%s: %s a costo %d (posato %d): etichetta %s, %d AP [%s]; piano %s, %d AP in %d voci"),
					Caso, *Cella.ToString(), Costo, CostoPosato, *Vista.ProfileId.ToString(), Vista.ActionPoints,
					*ClickLabelText(Vista), *Piano.ProfileId.ToString(), Piano.ActionPoints, Piano.Entries));
			}
			Visti.Add(Piano.ProfileId);
			if (Cella == Cara)
			{
				ProfiloDellaCara = Vista.ProfileId;
			}
			B.Unit->ClearPlannedMove();
		}
		TestTrue(*FString::Printf(TEXT("%s: premessa, il test ha cliccato delle celle"), Caso), Cliccate > 0);
		TestEqual(*FString::Printf(TEXT("%s: su ogni cella pagata l'etichetta nomina il profilo e la spesa del piano dopo il click"), Caso),
			Sbagliate, 0);
		return Visti;
	};

	const TSet<FName> Visti = OgniCellaPagata(TEXT("senza riserva"), Fan);
	TestTrue(TEXT("il profilo Move compare"), Visti.Contains(Lib::ProfileMove));
	TestTrue(TEXT("il profilo Sprint compare"), Visti.Contains(Lib::ProfileSprint));
	TestEqual(TEXT("la cella cara si legge a Movement Point: Sprint"), ProfiloDellaCara, Lib::ProfileSprint);

	// Il profilo non e' la fascia: con il ripiegamento riservato dall'Overwatch ogni cella e' nella fascia `Move` (#4199), e il piano
	// produce `Withdraw`. Un'etichetta che leggesse il profilo dal colore della cella direbbe `Move`.
	const int32 Sentinella = RTAbilityFixtures::AddCoreAbilityInSlot(B.Unit, TEXT("Action.Overwatch"), B.Guardia);
	if (!TestTrue(TEXT("premessa: l'Overwatch e' nel kit"), Sentinella != INDEX_NONE))
	{
		DestroyApPreviewBench(B);
		return false;
	}
	B.PC->SelectAbilityForCurrentForTest(Sentinella);
	B.Unit->SelectAbility(INDEX_NONE);
	B.PC->RefreshPlanningOverlay(B.Unit);
	const FRTMovementFan Riservato = B.Map->GetPreviewMovementFan();
	if (!TestEqual(TEXT("premessa: l'Overwatch riserva il ripiegamento"),
			Lib::ReservedProfileForPlan(URTPlanValidationLibrary::MakePlanFor(B.Unit)), Lib::ProfileWithdraw)
		|| !TestTrue(TEXT("premessa: il ventaglio riservato ha celle pagate oltre quella dell'unita'"), Riservato.PaidCells().Num() > 1)
		|| !TestEqual(TEXT("premessa: ogni cella pagata e' nella fascia Move"), Riservato.CellsOf(ERTMoveBand::Move).Num(),
			Riservato.PaidCells().Num()))
	{
		DestroyApPreviewBench(B);
		return false;
	}
	TestTrue(TEXT("con la riserva il profilo Withdraw compare"), OgniCellaPagata(TEXT("con la riserva"), Riservato).Contains(Lib::ProfileWithdraw));
	DestroyApPreviewBench(B);
	return true;
}

/**
 * **La corsa dice che cosa costa, dai dati**: la seconda riga dell'etichetta di `Sprint` nomina lo stato del primo effetto col nome del
 * glossario, la sua durata e la reazione negata. Una copia dell'azione con un'altra durata e la reazione permessa cambia la riga: la
 * vista legge l'azione, non la ricorda.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTMoveClickLabelTheRunSaysWhatItCostsFromTheDataTest,
	"RefactorTactics.MoveClickLabel.TheRunSaysWhatItCostsFromTheData",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTMoveClickLabelTheRunSaysWhatItCostsFromTheDataTest::RunTest(const FString&)
{
	FRTMoveClickLabelInputs In = ClickLabelInputs(ERTMoveBand::Run, URTMovementProfileLibrary::ProfileSprint);
	if (!TestTrue(TEXT("premessa: l'azione dello Sprint ha effetti"), In.ProfileAction.Effects.Num() > 0)
		|| !TestEqual(TEXT("premessa: il primo e' uno stato"), static_cast<int32>(In.ProfileAction.Effects[0].Effect),
			static_cast<int32>(ERTActionEffect::Status))
		|| !TestTrue(TEXT("premessa: con una durata oltre un turno"), In.ProfileAction.Effects[0].StatusDuration > 1)
		|| !TestFalse(TEXT("premessa: e lo Sprint nega la reazione"), In.ProfileAction.bAllowsReaction))
	{
		return false;
	}
	const FRTActionEffectSpec& Effetto = In.ProfileAction.Effects[0];
	const FString Nome = RTGlossary::NameFor(RTGlossary::KeyForStatus(Effetto.StatusTag)).ToString();
	if (!TestFalse(TEXT("premessa: lo stato ha un nome nel glossario"), Nome.IsEmpty()))
	{
		return false;
	}

	const FRTMoveClickLabelView Vista = RTMoveClickLabel::Build(In);
	if (TestTrue(*FString::Printf(TEXT("ci sono due righe: %s"), *ClickLabelText(Vista)), Vista.Lines.Num() >= 2))
	{
		const FString& Riga = Vista.Lines[1];
		TestTrue(*FString::Printf(TEXT("la seconda riga nomina lo stato col glossario: %s"), *Riga), Riga.Contains(Nome));
		TestTrue(*FString::Printf(TEXT("e la sua durata: %s"), *Riga),
			Riga.Contains(FString::Printf(TEXT("per %d turni"), Effetto.StatusDuration)));
		TestTrue(*FString::Printf(TEXT("e la reazione negata: %s"), *Riga), Riga.Contains(TEXT("nessuna reazione")));
	}

	// La copia: durata 5, reazione permessa.
	In.ProfileAction.Effects[0].StatusDuration = 5;
	In.ProfileAction.bAllowsReaction = true;
	const FRTMoveClickLabelView Copia = RTMoveClickLabel::Build(In);
	if (TestTrue(*FString::Printf(TEXT("copia: ci sono due righe: %s"), *ClickLabelText(Copia)), Copia.Lines.Num() >= 2))
	{
		const FString& Riga = Copia.Lines[1];
		TestTrue(*FString::Printf(TEXT("copia: la riga dice 5 turni: %s"), *Riga), Riga.Contains(TEXT("per 5 turni")));
		TestFalse(*FString::Printf(TEXT("copia: e non dice la reazione negata: %s"), *Riga), Riga.Contains(TEXT("nessuna reazione")));
	}

	// Un turno solo si dice al singolare.
	In.ProfileAction.Effects[0].StatusDuration = 1;
	const FRTMoveClickLabelView UnTurno = RTMoveClickLabel::Build(In);
	if (TestTrue(*FString::Printf(TEXT("un turno: ci sono due righe: %s"), *ClickLabelText(UnTurno)), UnTurno.Lines.Num() >= 2))
	{
		TestTrue(*FString::Printf(TEXT("un turno: %s"), *UnTurno.Lines[1]), UnTurno.Lines[1].EndsWith(TEXT("per 1 turno")));
	}
	return true;
}

/**
 * **Nella fascia silenziosa l'etichetta ricorda il tasto**: col movimento ordinario l'ultima riga dice come andare in silenzio. Con
 * `Sneak` gia' dichiarato il profilo e' quello, e il promemoria non serve.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTMoveClickLabelTheSilentBandRemindsTheKeyTest,
	"RefactorTactics.MoveClickLabel.TheSilentBandRemindsTheKey",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTMoveClickLabelTheSilentBandRemindsTheKeyTest::RunTest(const FString&)
{
	const FRTMoveClickLabelView Mossa = RTMoveClickLabel::Build(ClickLabelInputs(ERTMoveBand::Silent, URTMovementProfileLibrary::ProfileMove));
	if (TestTrue(*FString::Printf(TEXT("Move: ci sono righe: %s"), *ClickLabelText(Mossa)), Mossa.Lines.Num() >= 2))
	{
		TestTrue(*FString::Printf(TEXT("Move: la prima riga e' il movimento: %s"), *Mossa.Lines[0]), Mossa.Lines[0].StartsWith(TEXT("Movimento: ")));
		TestEqual(TEXT("Move: l'ultima riga ricorda il tasto"), Mossa.Lines.Last(), FString(TEXT("In silenzio con M")));
	}

	const FRTMoveClickLabelView Sneak = RTMoveClickLabel::Build(ClickLabelInputs(ERTMoveBand::Silent, URTMovementProfileLibrary::ProfileSneak));
	if (TestTrue(*FString::Printf(TEXT("Sneak: ci sono righe: %s"), *ClickLabelText(Sneak)), Sneak.Lines.Num() >= 1))
	{
		TestTrue(*FString::Printf(TEXT("Sneak: la prima riga e' il silenzio: %s"), *Sneak.Lines[0]), Sneak.Lines[0].StartsWith(TEXT("Silenzioso: ")));
		TestFalse(*FString::Printf(TEXT("Sneak: nessun promemoria: %s"), *ClickLabelText(Sneak)),
			ClickLabelHasLineStartingWith(Sneak, TEXT("In silenzio")));
	}
	return true;
}

/** **I tratti in piu' si contano**: due tratti da 2 AP costano 4, e la riga lo dice. Il controllo e' un tratto solo, che non li nomina. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTMoveClickLabelExtraLegsAreCountedTest,
	"RefactorTactics.MoveClickLabel.ExtraLegsAreCounted",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTMoveClickLabelExtraLegsAreCountedTest::RunTest(const FString&)
{
	const FRTMoveClickLabelView Due = RTMoveClickLabel::Build(ClickLabelInputs(ERTMoveBand::Chained, URTMovementProfileLibrary::ProfileSprint, 2));
	if (TestTrue(*FString::Printf(TEXT("due tratti: ci sono righe: %s"), *ClickLabelText(Due)), Due.Lines.Num() >= 1))
	{
		TestTrue(*FString::Printf(TEXT("due tratti: 4 AP: %s"), *Due.Lines[0]), Due.Lines[0].Contains(TEXT("4 AP")));
		TestTrue(*FString::Printf(TEXT("due tratti: li nomina: %s"), *Due.Lines[0]), Due.Lines[0].Contains(TEXT("(2 tratti)")));
	}
	TestEqual(TEXT("due tratti: la vista porta gli AP"), Due.ActionPoints, 4);

	const FRTMoveClickLabelView Uno = RTMoveClickLabel::Build(ClickLabelInputs(ERTMoveBand::Run, URTMovementProfileLibrary::ProfileSprint, 1));
	if (TestTrue(*FString::Printf(TEXT("controllo, un tratto: ci sono righe: %s"), *ClickLabelText(Uno)), Uno.Lines.Num() >= 1))
	{
		TestEqual(TEXT("controllo, un tratto: 2 AP e nessun conto dei tratti"), Uno.Lines[0], FString(TEXT("Corsa: 2 AP")));
	}
	return true;
}

/**
 * **Dove il residuo non paga, e sulla cella da cui si parte, nessuna etichetta**: in `Unpaid` parla gia' il motivo in basso ([D-631]),
 * e `Still` non e' un movimento. Il controllo e' la stessa cella pagata col movimento ordinario, che l'etichetta ce l'ha.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTMoveClickLabelAnUnpaidCellHasNoLabelTest,
	"RefactorTactics.MoveClickLabel.AnUnpaidCellHasNoLabel",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTMoveClickLabelAnUnpaidCellHasNoLabelTest::RunTest(const FString&)
{
	using Lib = URTMovementProfileLibrary;
	TestTrue(TEXT("controllo: una cella pagata col movimento ha l'etichetta"),
		RTMoveClickLabel::Build(ClickLabelInputs(ERTMoveBand::Move, Lib::ProfileMove)).Lines.Num() > 0);

	const FRTMoveClickLabelView NonPagata = RTMoveClickLabel::Build(ClickLabelInputs(ERTMoveBand::Unpaid, Lib::ProfileMove));
	TestEqual(*FString::Printf(TEXT("Unpaid: nessuna riga: %s"), *ClickLabelText(NonPagata)), NonPagata.Lines.Num(), 0);

	const FRTMoveClickLabelView Ferma = RTMoveClickLabel::Build(ClickLabelInputs(ERTMoveBand::Move, Lib::ProfileStill));
	TestEqual(*FString::Printf(TEXT("Still: nessuna riga: %s"), *ClickLabelText(Ferma)), Ferma.Lines.Num(), 0);
	return true;
}

/**
 * **Con un movimento base di 1 il silenzio non si offre**: il tetto di `Sneak` si tronca a 0, e il promemoria prometterebbe un movimento
 * che non esiste. Su ogni cella del ventaglio nessuna riga comincia con "In silenzio". Il controllo e' lo stesso banco col movimento base
 * di Gadget, dove il promemoria c'e'.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTMoveClickLabelATinyRangeNeverOffersSilenceTest,
	"RefactorTactics.MoveClickLabel.ATinyRangeNeverOffersSilence",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTMoveClickLabelATinyRangeNeverOffersSilenceTest::RunTest(const FString&)
{
	using namespace RTApPreviewBench;
	FApPreviewBench B = MakeApPreviewBench();
	if (!TestTrue(TEXT("il banco esiste"), B.IsValid()))
	{
		DestroyApPreviewBench(B);
		return false;
	}
	const auto CelleCheOffronoIlSilenzio = [&B]()
	{
		const FRTMovementFan& Fan = B.Map->GetPreviewMovementFan();
		int32 Offerte = 0;
		for (int32 Index = 0; Index < static_cast<int32>(ERTMoveBand::Count); ++Index)
		{
			for (const FRTCellId& Cell : Fan.CellsOf(static_cast<ERTMoveBand>(Index)))
			{
				Offerte += ClickLabelHasLineStartingWith(ClickLabelOfFanCell(*B.Unit, Fan, Cell), TEXT("In silenzio")) ? 1 : 0;
			}
		}
		return Offerte;
	};

	B.PC->RefreshPlanningOverlay(B.Unit);
	TestTrue(TEXT("controllo: col movimento base di Gadget il silenzio si offre"), CelleCheOffronoIlSilenzio() > 0);

	// `MoveRange` e' il movimento base dell'unita', pubblico come lo scrivono `RTUnbalancedProneTests`.
	B.Unit->MoveRange = 1;
	if (!TestEqual(TEXT("premessa: il movimento base e' 1"), B.Unit->GetEffectiveMoveRange(), 1)
		|| !TestEqual(TEXT("premessa: il tetto di Sneak si tronca a 0"),
			URTMovementProfileLibrary::FindProfile(URTMovementProfileLibrary::ProfileSneak).ResolveMoveBudget(1), 0))
	{
		DestroyApPreviewBench(B);
		return false;
	}
	B.PC->RefreshPlanningOverlay(B.Unit);
	const FRTMovementFan& Fan = B.Map->GetPreviewMovementFan();
	if (!TestTrue(TEXT("premessa: il ventaglio ha celle pagate oltre quella dell'unita'"), Fan.PaidCells().Num() > 1))
	{
		DestroyApPreviewBench(B);
		return false;
	}
	TestEqual(TEXT("con movimento base 1 nessuna cella offre il silenzio"), CelleCheOffronoIlSilenzio(), 0);
	DestroyApPreviewBench(B);
	return true;
}

/**
 * **Nessuna etichetta dove il click non muove**, con le guardie di `ARTPlayerController::HoveredMoveRefusal`: nessuna unita' selezionata,
 * il cursore fuori dal ventaglio, sulla cella dell'unita', sulla cella finale del percorso pianificato (apre il verso), uno scatto armato
 * (la cella e' la sua meta). Dove la cella e' nel ventaglio, la premessa e' che senza la guardia l'etichetta ci sarebbe. Il controllo
 * positivo e' una cella pagata del ventaglio, che l'etichetta ce l'ha.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTMoveClickLabelNoLabelWhereTheClickDoesNotMoveTest,
	"RefactorTactics.MoveClickLabel.NoLabelWhereTheClickDoesNotMove",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTMoveClickLabelNoLabelWhereTheClickDoesNotMoveTest::RunTest(const FString&)
{
	using namespace RTApPreviewBench;
	FApPreviewBench B = MakeApPreviewBench();
	if (!TestTrue(TEXT("il banco esiste"), B.IsValid()))
	{
		DestroyApPreviewBench(B);
		return false;
	}
	const FRTCellId Pagata(2, 0, 0);
	const auto Etichetta = [&B](const FRTCellId& Cell)
	{
		B.Map->SetHoveredCell(Cell, /*bValid=*/ true);
		return RTMoveClickLabel::ForHoveredCell(*B.PC, *B.Map);
	};
	/** Senza le guardie del cursore: cio' che la cella direbbe se il click la' muovesse. */
	const auto SenzaGuardie = [&B](const FRTCellId& Cell)
	{
		return ClickLabelOfFanCell(*B.Unit, B.Map->GetPreviewMovementFan(), Cell).Lines.Num();
	};

	B.PC->RefreshPlanningOverlay(B.Unit);
	const TOptional<ERTMoveBand> Fascia = B.Map->GetPreviewMovementFan().BandOf(Pagata);
	if (!TestTrue(TEXT("premessa: la cella e' in una fascia pagata"), Fascia.IsSet() && Fascia.GetValue() != ERTMoveBand::Unpaid))
	{
		DestroyApPreviewBench(B);
		return false;
	}

	// --- Il controllo positivo: una cella pagata del ventaglio ------------------------------------------------------------
	const FRTMoveClickLabelView Positiva = Etichetta(Pagata);
	TestTrue(*FString::Printf(TEXT("controllo: sulla cella pagata l'etichetta c'e': %s"), *ClickLabelText(Positiva)), Positiva.Lines.Num() > 0);

	// --- Nessuna unita' selezionata --------------------------------------------------------------------------------------
	B.PC->SelectActorForTest(nullptr);
	TestEqual(TEXT("senza unita' selezionata: nessuna riga"), Etichetta(Pagata).Lines.Num(), 0);
	B.PC->SelectActorForTest(B.Unit);
	TestTrue(TEXT("controllo: riselezionata, l'etichetta torna"), Etichetta(Pagata).Lines.Num() > 0);

	// --- Il cursore fuori dal ventaglio ----------------------------------------------------------------------------------
	const FRTCellId Fuori(30, 0, 0);
	TestFalse(TEXT("premessa: la cella e' fuori dal ventaglio"), B.Map->GetPreviewMovementFan().Contains(Fuori));
	TestEqual(TEXT("fuori dal ventaglio: nessuna riga"), Etichetta(Fuori).Lines.Num(), 0);

	// --- La cella dell'unita' --------------------------------------------------------------------------------------------
	// Con `Sneak` dichiarato la cella da cui si parte ha un profilo, `Sneak`, e senza la guardia avrebbe un'etichetta.
	B.Unit->SetPlannedMovementProfile(URTMovementProfileLibrary::ProfileSneak);
	B.PC->RefreshPlanningOverlay(B.Unit);
	TestTrue(TEXT("premessa: con Sneak la cella dell'unita' avrebbe un'etichetta"), SenzaGuardie(B.Unit->Cell) > 0);
	TestEqual(TEXT("sulla cella dell'unita': nessuna riga"), Etichetta(B.Unit->Cell).Lines.Num(), 0);
	TestTrue(TEXT("controllo: con Sneak una cella pagata ha l'etichetta"), Etichetta(FRTCellId(1, 0, 0)).Lines.Num() > 0);
	B.Unit->SetPlannedMovementProfile(NAME_None);
	B.PC->RefreshPlanningOverlay(B.Unit);

	// --- La cella finale del percorso pianificato ------------------------------------------------------------------------
	B.PC->HandleClickOnCellForTest(Pagata);
	if (TestEqual(TEXT("premessa: il waypoint si posa"), B.Unit->GetPlan().PlannedWaypoints().Num(), 1))
	{
		B.PC->RefreshPlanningOverlay(B.Unit);
		TestTrue(TEXT("premessa: senza la guardia la cella finale avrebbe un'etichetta"), SenzaGuardie(Pagata) > 0);
		TestEqual(TEXT("sulla cella finale del percorso: nessuna riga"), Etichetta(Pagata).Lines.Num(), 0);
		TestTrue(TEXT("controllo: una cella oltre la finale ha l'etichetta"), Etichetta(FRTCellId(4, 0, 0)).Lines.Num() > 0);
	}
	B.Unit->ClearPlannedMove();
	B.PC->RefreshPlanningOverlay(B.Unit);

	// --- Uno scatto armato: la cella e' la sua meta ------------------------------------------------------------------------
	B.Unit->SelectAbility(B.Scatto);
	B.PC->UpdatePlanningOverlay(B.Map);
	TestFalse(TEXT("premessa: con lo scatto armato il click non posa un waypoint"), B.Unit->WaypointClickIsOpen());
	TestTrue(TEXT("premessa: senza la guardia la cella avrebbe un'etichetta"), SenzaGuardie(Pagata) > 0);
	TestEqual(TEXT("scatto armato: nessuna riga"), Etichetta(Pagata).Lines.Num(), 0);
	B.Unit->SelectAbility(INDEX_NONE);
	B.PC->UpdatePlanningOverlay(B.Map);
	TestTrue(TEXT("controllo: disarmato lo scatto l'etichetta torna"), Etichetta(Pagata).Lines.Num() > 0);

	DestroyApPreviewBench(B);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
