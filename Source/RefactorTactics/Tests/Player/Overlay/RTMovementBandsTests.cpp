// La fascia di una cella del ventaglio di movimento (`#4199`, fetta 2 di `#4191`): dal costo in Movement Point del
// percorso alla fascia in cui la cella cade, e il ventaglio che le tiene divise.
//
// Il giudizio e' puro: nessun mondo, nessuna unita'. Gli ingressi si costruiscono a mano e i TETTI si leggono dalla
// libreria dei profili, mai si scrivono qui: se un profilo cambia percentuale, i test seguono il dato e continuano a
// provare la regola (a ogni tetto, il costo uguale sta dentro e quello piu' uno sta fuori).

#include "Misc/AutomationTest.h"
#include "Ability/RTMovementProfileLibrary.h"
#include "Map/Overlay/RTMovementFan.h"
#include "Player/Overlay/RTMovementBands.h"
#include "Turn/Resolution/RTHexSim.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	/**
	 * L'unita' dei test: un movimento base che da' tetti tutti interi e distinti. I valori li danno i profili (`FindProfile`,
	 * `MoveBudgetForLegs`), non questo file: la premessa di `CostsSplitAtTheProfileCeilings` controlla che siano positivi e crescenti.
	 */
	constexpr int32 MovBandRange = 6;

	const TCHAR* MovBandName(ERTMoveBand Band)
	{
		switch (Band)
		{
		case ERTMoveBand::Silent:     return TEXT("Silent");
		case ERTMoveBand::Move:       return TEXT("Move");
		case ERTMoveBand::Run:        return TEXT("Run");
		case ERTMoveBand::Chained:    return TEXT("Chained");
		case ERTMoveBand::ChainedAlt: return TEXT("ChainedAlt");
		case ERTMoveBand::Unpaid:     return TEXT("Unpaid");
		default:                      return TEXT("Count");
		}
	}

	/** Il tetto di Movement Point di un profilo per quel movimento base: la stessa lettura che fa il gioco. */
	int32 MovBandCeiling(FName ProfileId, int32 Range)
	{
		return URTMovementProfileLibrary::FindProfile(ProfileId).ResolveMoveBudget(Range);
	}

	/** Il budget di `Legs` tratti senza dichiarazioni ne' riserve: il tetto nudo, piu' un `Move` per ogni tratto in piu'. */
	int32 MovBandLegsBudget(int32 Legs, int32 Range, bool bRunDenied = false)
	{
		return URTMovementProfileLibrary::MoveBudgetForLegs(Legs, Range, NAME_None, NAME_None, bRunDenied);
	}

	RTMovementBands::FRTMoveBandInputs MovBandInputs(int32 Range, int32 PaidBudget)
	{
		RTMovementBands::FRTMoveBandInputs In;
		In.UnitMoveRange = Range;
		In.PaidBudget = PaidBudget;
		return In;
	}

	/** Asserisce la fascia di un costo e, se sbaglia, dice quale costo e quali due fasce. */
	bool MovBandIs(FAutomationTestBase& Test, const TCHAR* What, int32 Cost, const RTMovementBands::FRTMoveBandInputs& In,
		ERTMoveBand Expected)
	{
		const ERTMoveBand Got = RTMovementBands::BandForCost(Cost, In);
		return Test.TestTrue(FString::Printf(TEXT("%s: costo %d, atteso %s, letto %s"), What, Cost, MovBandName(Expected), MovBandName(Got)),
			Got == Expected);
	}
}

// Ogni tetto e' un confine: il costo uguale sta nella fascia che il tetto chiude, quello piu' uno nella successiva.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTMovementBandsCeilingsTest,
	"RefactorTactics.MovementBands.CostsSplitAtTheProfileCeilings",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTMovementBandsCeilingsTest::RunTest(const FString&)
{
	const int32 Sneak = MovBandCeiling(URTMovementProfileLibrary::ProfileSneak, MovBandRange);
	const int32 Walk = MovBandCeiling(URTMovementProfileLibrary::ProfileMove, MovBandRange);
	const int32 FirstLeg = MovBandLegsBudget(1, MovBandRange);
	const int32 TwoLegs = MovBandLegsBudget(2, MovBandRange);
	const int32 Paid = MovBandLegsBudget(3, MovBandRange);

	// Senza tetti distinti e crescenti i confini sotto non separerebbero niente, e il test passerebbe a vuoto.
	if (!TestTrue(TEXT("i tetti sono positivi e crescenti: Sneak < Move < primo tratto < due tratti < tre tratti"),
		0 < Sneak && Sneak < Walk && Walk < FirstLeg && FirstLeg < TwoLegs && TwoLegs < Paid))
	{
		return false;
	}

	const RTMovementBands::FRTMoveBandInputs In = MovBandInputs(MovBandRange, Paid);
	MovBandIs(*this, TEXT("tetto di Sneak"), Sneak, In, ERTMoveBand::Silent);
	MovBandIs(*this, TEXT("oltre il tetto di Sneak"), Sneak + 1, In, ERTMoveBand::Move);
	MovBandIs(*this, TEXT("tetto di Move"), Walk, In, ERTMoveBand::Move);
	MovBandIs(*this, TEXT("oltre il tetto di Move"), Walk + 1, In, ERTMoveBand::Run);
	MovBandIs(*this, TEXT("tetto del primo tratto"), FirstLeg, In, ERTMoveBand::Run);
	MovBandIs(*this, TEXT("oltre il primo tratto"), FirstLeg + 1, In, ERTMoveBand::Chained);
	MovBandIs(*this, TEXT("budget di due tratti"), TwoLegs, In, ERTMoveBand::Chained);
	MovBandIs(*this, TEXT("oltre due tratti"), TwoLegs + 1, In, ERTMoveBand::ChainedAlt);
	MovBandIs(*this, TEXT("budget pagato"), Paid, In, ERTMoveBand::ChainedAlt);
	MovBandIs(*this, TEXT("oltre il budget pagato"), Paid + 1, In, ERTMoveBand::Unpaid);
	return true;
}

// Con lo Sneak dichiarato il tetto vale sull'intero movimento, e tutto cio' che si paga e' silenzioso.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTMovementBandsDeclaredSneakTest,
	"RefactorTactics.MovementBands.DeclaredSneakIsAllSilent",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTMovementBandsDeclaredSneakTest::RunTest(const FString&)
{
	const int32 Sneak = MovBandCeiling(URTMovementProfileLibrary::ProfileSneak, MovBandRange);
	if (!TestTrue(TEXT("lo Sneak ha un tetto positivo"), Sneak > 0))
	{
		return false;
	}

	RTMovementBands::FRTMoveBandInputs In = MovBandInputs(MovBandRange, Sneak);
	In.DeclaredProfileId = URTMovementProfileLibrary::ProfileSneak;
	for (int32 Cost = 0; Cost <= Sneak; ++Cost)
	{
		MovBandIs(*this, TEXT("Sneak dichiarato"), Cost, In, ERTMoveBand::Silent);
	}
	MovBandIs(*this, TEXT("Sneak dichiarato, oltre il tetto"), Sneak + 1, In, ERTMoveBand::Unpaid);

	// Un budget pagato piu' largo del tetto (tre tratti): un costo che senza dichiarazione cadrebbe nella corsa o in un tratto in piu'
	// resta silenzioso. Il controllo e' lo stesso costo senza la dichiarazione.
	const int32 FirstLeg = MovBandLegsBudget(1, MovBandRange);
	const int32 TwoLegs = MovBandLegsBudget(2, MovBandRange);
	RTMovementBands::FRTMoveBandInputs Wide = MovBandInputs(MovBandRange, MovBandLegsBudget(3, MovBandRange));
	MovBandIs(*this, TEXT("controllo: senza dichiarazione, tre tratti pagati"), FirstLeg, Wide, ERTMoveBand::Run);
	MovBandIs(*this, TEXT("controllo: senza dichiarazione, tre tratti pagati"), TwoLegs, Wide, ERTMoveBand::Chained);
	Wide.DeclaredProfileId = URTMovementProfileLibrary::ProfileSneak;
	MovBandIs(*this, TEXT("Sneak dichiarato, tre tratti pagati, costo della corsa"), FirstLeg, Wide, ERTMoveBand::Silent);
	MovBandIs(*this, TEXT("Sneak dichiarato, tre tratti pagati, costo di un tratto in piu'"), TwoLegs, Wide, ERTMoveBand::Silent);
	return true;
}

// Il ripiegamento imposto dall'Overwatch e' un movimento ordinario piu' corto: tutto verde, anche dove il costo starebbe
// nel tetto di Sneak. E vince su uno Sneak dichiarato: la riserva non e' una scelta.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTMovementBandsReservedWithdrawTest,
	"RefactorTactics.MovementBands.ReservedWithdrawIsAllMove",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTMovementBandsReservedWithdrawTest::RunTest(const FString&)
{
	const int32 Withdraw = MovBandCeiling(URTMovementProfileLibrary::ProfileWithdraw, MovBandRange);
	const int32 Sneak = MovBandCeiling(URTMovementProfileLibrary::ProfileSneak, MovBandRange);
	// Il caso interessante e' quello in cui il costo cadrebbe in `Silent` se la riserva non ci fosse.
	if (!TestTrue(TEXT("il tetto del ripiegamento e' positivo e sta dentro quello di Sneak"), Withdraw > 0 && Withdraw <= Sneak))
	{
		return false;
	}

	RTMovementBands::FRTMoveBandInputs In = MovBandInputs(MovBandRange, Withdraw);
	In.ReservedProfileId = URTMovementProfileLibrary::ProfileWithdraw;
	for (int32 Cost = 0; Cost <= Withdraw; ++Cost)
	{
		MovBandIs(*this, TEXT("Withdraw riservato"), Cost, In, ERTMoveBand::Move);
	}
	MovBandIs(*this, TEXT("Withdraw riservato, oltre il tetto"), Withdraw + 1, In, ERTMoveBand::Unpaid);

	In.DeclaredProfileId = URTMovementProfileLibrary::ProfileSneak;
	MovBandIs(*this, TEXT("Withdraw riservato e Sneak dichiarato: vince la riserva"), 0, In, ERTMoveBand::Move);

	// Un budget pagato piu' largo del tetto (tre tratti): un costo che senza riserva cadrebbe nella corsa o in un tratto in piu' resta
	// `Move`. Il controllo e' lo stesso costo senza la riserva.
	const int32 FirstLeg = MovBandLegsBudget(1, MovBandRange);
	const int32 TwoLegs = MovBandLegsBudget(2, MovBandRange);
	RTMovementBands::FRTMoveBandInputs Wide = MovBandInputs(MovBandRange, MovBandLegsBudget(3, MovBandRange));
	MovBandIs(*this, TEXT("controllo: senza riserva, tre tratti pagati"), FirstLeg, Wide, ERTMoveBand::Run);
	MovBandIs(*this, TEXT("controllo: senza riserva, tre tratti pagati"), TwoLegs, Wide, ERTMoveBand::Chained);
	Wide.ReservedProfileId = URTMovementProfileLibrary::ProfileWithdraw;
	MovBandIs(*this, TEXT("Withdraw riservato, tre tratti pagati, costo della corsa"), FirstLeg, Wide, ERTMoveBand::Move);
	MovBandIs(*this, TEXT("Withdraw riservato, tre tratti pagati, costo di un tratto in piu'"), TwoLegs, Wide, ERTMoveBand::Move);
	return true;
}

// Chi ha perso l'equilibrio non corre: il tetto nudo scende a quello di Move, la fascia di corsa non esiste e subito
// oltre il tetto di Move comincia il primo tratto in piu'.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTMovementBandsRunDeniedTest,
	"RefactorTactics.MovementBands.RunDeniedHasNoRunBand",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTMovementBandsRunDeniedTest::RunTest(const FString&)
{
	const int32 Walk = MovBandCeiling(URTMovementProfileLibrary::ProfileMove, MovBandRange);
	const int32 Paid = MovBandLegsBudget(3, MovBandRange, /*bRunDenied=*/ true);
	if (!TestTrue(TEXT("tre tratti a corsa negata pagano piu' di un Move"), Walk > 0 && Paid > Walk))
	{
		return false;
	}

	RTMovementBands::FRTMoveBandInputs In = MovBandInputs(MovBandRange, Paid);
	In.bRunDenied = true;
	bool bAnyRun = false;
	for (int32 Cost = 0; Cost <= Paid; ++Cost)
	{
		bAnyRun |= RTMovementBands::BandForCost(Cost, In) == ERTMoveBand::Run;
	}
	TestFalse(TEXT("a corsa negata nessun costo dal 0 al budget cade nella fascia di corsa"), bAnyRun);

	MovBandIs(*this, TEXT("tetto di Move"), Walk, In, ERTMoveBand::Move);
	MovBandIs(*this, TEXT("oltre il tetto di Move"), Walk + 1, In, ERTMoveBand::Chained);
	MovBandIs(*this, TEXT("oltre il secondo tratto"), MovBandLegsBudget(2, MovBandRange, /*bRunDenied=*/ true) + 1, In,
		ERTMoveBand::ChainedAlt);
	return true;
}

// Senza un budget pagato nessuna cella e' pagata, qualunque cosa dica il profilo: il primo controllo vale prima degli altri.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTMovementBandsNothingPaidTest,
	"RefactorTactics.MovementBands.NothingPaidIsAllUnpaid",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTMovementBandsNothingPaidTest::RunTest(const FString&)
{
	RTMovementBands::FRTMoveBandInputs Plain = MovBandInputs(MovBandRange, INDEX_NONE);
	RTMovementBands::FRTMoveBandInputs Sneaking = Plain;
	Sneaking.DeclaredProfileId = URTMovementProfileLibrary::ProfileSneak;
	RTMovementBands::FRTMoveBandInputs Withdrawing = Plain;
	Withdrawing.ReservedProfileId = URTMovementProfileLibrary::ProfileWithdraw;

	const int32 Beyond = MovBandLegsBudget(3, MovBandRange) + 1;
	for (int32 Cost = 0; Cost <= Beyond; ++Cost)
	{
		MovBandIs(*this, TEXT("niente pagato"), Cost, Plain, ERTMoveBand::Unpaid);
		MovBandIs(*this, TEXT("niente pagato, Sneak dichiarato"), Cost, Sneaking, ERTMoveBand::Unpaid);
		MovBandIs(*this, TEXT("niente pagato, Withdraw riservato"), Cost, Withdrawing, ERTMoveBand::Unpaid);
	}
	return true;
}

// Un movimento base di 1 tronca il tetto di Sneak a 0: la fascia silenziosa non esiste, e il costo 0 cade nella piu'
// interna che c'e', non in una fascia di tetto zero.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTMovementBandsTinyRangeTest,
	"RefactorTactics.MovementBands.TinyRangeHasNoSilentBand",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTMovementBandsTinyRangeTest::RunTest(const FString&)
{
	constexpr int32 TinyRange = 1;
	const int32 Sneak = MovBandCeiling(URTMovementProfileLibrary::ProfileSneak, TinyRange);
	const int32 Walk = MovBandCeiling(URTMovementProfileLibrary::ProfileMove, TinyRange);
	const int32 Paid = MovBandLegsBudget(3, TinyRange);
	if (!TestTrue(TEXT("con movimento base 1 il tetto di Sneak tronca a 0 e quello di Move no"), Sneak == 0 && Walk > 0))
	{
		return false;
	}

	const RTMovementBands::FRTMoveBandInputs In = MovBandInputs(TinyRange, Paid);
	bool bAnySilent = false;
	for (int32 Cost = 0; Cost <= Paid; ++Cost)
	{
		bAnySilent |= RTMovementBands::BandForCost(Cost, In) == ERTMoveBand::Silent;
	}
	TestFalse(TEXT("nessun costo cade nella fascia silenziosa"), bAnySilent);

	MovBandIs(*this, TEXT("costo 0"), 0, In, ERTMoveBand::Move);
	MovBandIs(*this, TEXT("tetto di Move"), Walk, In, ERTMoveBand::Move);
	MovBandIs(*this, TEXT("oltre il tetto di Move"), Walk + 1, In, ERTMoveBand::Run);
	return true;
}

// Un'unita' senza movimento base ha tutti i tetti a 0 e nessun tratto in piu' esiste: il suo ventaglio e' la sua cella, e non
// deve cadere in una fascia di tratti concatenati.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTMovementBandsImmobileTest,
	"RefactorTactics.MovementBands.AnImmobileUnitStaysInMove",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTMovementBandsImmobileTest::RunTest(const FString&)
{
	constexpr int32 NoRange = 0;
	if (!TestTrue(TEXT("con movimento base 0 il primo tratto non copre niente e nessun tratto in piu' esiste"),
		MovBandLegsBudget(1, NoRange) == 0 && URTMovementProfileLibrary::ExtraMoveLegsForCost(1, NoRange, NAME_None, NAME_None) == 0))
	{
		return false;
	}

	// La cella da cui parte, pagata a budget 0.
	MovBandIs(*this, TEXT("movimento base 0, budget 0"), 0, MovBandInputs(NoRange, 0), ERTMoveBand::Move);

	// Con un budget che li paga, nessun costo diventa un tratto concatenato: restano nel movimento.
	const RTMovementBands::FRTMoveBandInputs Wide = MovBandInputs(NoRange, 3);
	for (int32 Cost = 0; Cost <= 3; ++Cost)
	{
		MovBandIs(*this, TEXT("movimento base 0, budget 3"), Cost, Wide, ERTMoveBand::Move);
	}
	return true;
}

// Il ventaglio costruito: ogni cella nella sua fascia, il costo e' quello del percorso piu' il costo fino al waypoint, le
// celle pagate tengono l'ordine d'ingresso, e la cella non pagata non e' fra le pagate.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTMovementBandsFanTest,
	"RefactorTactics.MovementBands.FanKeepsOrderAndCosts",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTMovementBandsFanTest::RunTest(const FString&)
{
	constexpr int32 WaypointCost = 2;
	const int32 Paid = MovBandLegsBudget(3, MovBandRange);

	// Una cella per fascia, al costo totale che cade proprio sul confine; `Cost` e' quello del percorso dal waypoint.
	struct FSample { ERTMoveBand Band; FRTCellId Cell; int32 Total; };
	const FSample Silent    { ERTMoveBand::Silent,     FRTCellId(0, 0, 0), MovBandCeiling(URTMovementProfileLibrary::ProfileSneak, MovBandRange) };
	const FSample Move      { ERTMoveBand::Move,       FRTCellId(1, 0, 0), MovBandCeiling(URTMovementProfileLibrary::ProfileMove, MovBandRange) };
	const FSample Run       { ERTMoveBand::Run,        FRTCellId(2, 0, 0), MovBandLegsBudget(1, MovBandRange) };
	const FSample Chained   { ERTMoveBand::Chained,    FRTCellId(3, 0, 0), MovBandLegsBudget(2, MovBandRange) };
	const FSample ChainedAlt{ ERTMoveBand::ChainedAlt, FRTCellId(4, 0, 0), Paid };
	const FSample Unpaid    { ERTMoveBand::Unpaid,     FRTCellId(5, 0, 0), Paid + 1 };

	// Ordine d'ingresso volutamente diverso da quello delle fasce: e' lui che `PaidCells` deve conservare.
	const FSample Entry[] = { Run, Silent, Unpaid, ChainedAlt, Move, Chained };
	TArray<FRTHexReachableCell> Cells;
	for (const FSample& Sample : Entry)
	{
		Cells.Add(FRTHexReachableCell(Sample.Cell, Sample.Total - WaypointCost));
	}

	const RTMovementBands::FRTMoveBandInputs In = MovBandInputs(MovBandRange, Paid);
	const FRTMovementFan Fan = RTMovementBands::BuildFan(Cells, WaypointCost, In);

	TestEqual(TEXT("il ventaglio contiene tutte le celle"), Fan.Num(), 6);
	for (const FSample& Sample : Entry)
	{
		const FString Name = MovBandName(Sample.Band);
		const TArray<FRTCellId>& InBand = Fan.CellsOf(Sample.Band);
		TestTrue(*FString::Printf(TEXT("%s: la fascia ha la sua cella e nessun'altra"), *Name), InBand.Num() == 1 && InBand[0] == Sample.Cell);
		TestTrue(*FString::Printf(TEXT("%s: il ventaglio contiene la cella"), *Name), Fan.Contains(Sample.Cell));
		const TOptional<ERTMoveBand> Found = Fan.BandOf(Sample.Cell);
		TestTrue(*FString::Printf(TEXT("%s: BandOf ritrova la fascia"), *Name), Found.IsSet() && Found.GetValue() == Sample.Band);
		TestEqual(*FString::Printf(TEXT("%s: il costo e' quello del percorso piu' il waypoint"), *Name), Fan.CostOf(Sample.Cell), Sample.Total);
	}

	// Le pagate: ogni fascia tranne `Unpaid`, nell'ordine in cui le celle sono entrate.
	const TArray<FRTCellId> ExpectedPaid = { Run.Cell, Silent.Cell, ChainedAlt.Cell, Move.Cell, Chained.Cell };
	TestTrue(TEXT("PaidCells tiene l'ordine d'ingresso"), Fan.PaidCells() == ExpectedPaid);
	TestFalse(TEXT("la cella non pagata non e' fra le pagate"), Fan.PaidCells().Contains(Unpaid.Cell));

	// Una cella che il ventaglio non ha non ha ne' fascia ne' costo.
	const FRTCellId Outside(9, 9, 0);
	TestFalse(TEXT("una cella fuori dal ventaglio non e' contenuta"), Fan.Contains(Outside));
	TestFalse(TEXT("ne' ha una fascia"), Fan.BandOf(Outside).IsSet());
	TestEqual(TEXT("ne' un costo"), Fan.CostOf(Outside), static_cast<int32>(INDEX_NONE));

	// Un costo non dichiarato resta `INDEX_NONE`, non diventa 0.
	FRTMovementFan Manual;
	Manual.Add(ERTMoveBand::Move, FRTCellId(7, 0, 0));
	TestEqual(TEXT("Add senza costo lascia INDEX_NONE"), Manual.CostOf(FRTCellId(7, 0, 0)), static_cast<int32>(INDEX_NONE));

	// Aggiungere due volte la stessa cella non fa niente la seconda volta: fascia, costo, liste e conteggio restano quelli della prima.
	Manual.Add(ERTMoveBand::Run, FRTCellId(7, 0, 0), 5);
	TestTrue(TEXT("una cella aggiunta due volte resta nella fascia della prima"),
		Manual.BandOf(FRTCellId(7, 0, 0)).IsSet() && Manual.BandOf(FRTCellId(7, 0, 0)).GetValue() == ERTMoveBand::Move);
	TestEqual(TEXT("e conserva il costo della prima"), Manual.CostOf(FRTCellId(7, 0, 0)), static_cast<int32>(INDEX_NONE));
	TestTrue(TEXT("la seconda fascia non la contiene"), Manual.CellsOf(ERTMoveBand::Run).Num() == 0 && Manual.CellsOf(ERTMoveBand::Move).Num() == 1);
	TestTrue(TEXT("le pagate e il conteggio la contano una volta sola"), Manual.PaidCells().Num() == 1 && Manual.Num() == 1);

	// Con la corsa negata i tratti in piu' non sono corsa.
	TestTrue(TEXT("a corsa concessa i tratti in piu' sono corsa"), Fan.bChainedIsRun);
	RTMovementBands::FRTMoveBandInputs Denied = In;
	Denied.bRunDenied = true;
	TestFalse(TEXT("a corsa negata i tratti in piu' sono movimento"), RTMovementBands::BuildFan(Cells, WaypointCost, Denied).bChainedIsRun);

	// Un costo fino al waypoint non noto (`INDEX_NONE`, il «costo ignoto» del codice) vale 0: inoltrato per sbaglio sposterebbe ogni fascia
	// di uno. Il ventaglio e' quello senza waypoint, cella per cella.
	const FRTMovementFan Unknown = RTMovementBands::BuildFan(Cells, INDEX_NONE, In);
	const FRTMovementFan NoWaypoint = RTMovementBands::BuildFan(Cells, 0, In);
	int32 Shifted = 0;
	for (const FSample& Sample : Entry)
	{
		Shifted += (Unknown.BandOf(Sample.Cell) == NoWaypoint.BandOf(Sample.Cell)
			&& Unknown.CostOf(Sample.Cell) == NoWaypoint.CostOf(Sample.Cell)) ? 0 : 1;
	}
	TestEqual(TEXT("un costo del waypoint INDEX_NONE da' il ventaglio senza waypoint: nessuna cella spostata"), Shifted, 0);
	return true;
}

// `BuildFan` legge i tratti in piu' dai budget che calcola una volta per ventaglio, `BandForCost` li chiede alla libreria per il suo
// costo: le due vie devono dare la stessa fascia a ogni costo, dalla cella di partenza a quella subito oltre il budget pagato, per il
// tetto nudo, a corsa negata, e per i due movimenti base che azzerano un tetto (0 e 1).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTMovementBandsFanAgreesWithBandForCostTest,
	"RefactorTactics.MovementBands.TheFanAgreesWithBandForCost",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTMovementBandsFanAgreesWithBandForCostTest::RunTest(const FString&)
{
	struct FMovBandCase { const TCHAR* Name; int32 Range; bool bRunDenied; int32 PaidBudget; };
	const FMovBandCase Cases[] = {
		{ TEXT("tetto nudo"),      MovBandRange, false, MovBandLegsBudget(3, MovBandRange) },
		{ TEXT("corsa negata"),    MovBandRange, true,  MovBandLegsBudget(3, MovBandRange, /*bRunDenied=*/ true) },
		{ TEXT("movimento base 0"), 0,           false, MovBandLegsBudget(3, MovBandRange) },
		{ TEXT("movimento base 1"), 1,           false, MovBandLegsBudget(3, 1) },
	};
	for (const FMovBandCase& Case : Cases)
	{
		RTMovementBands::FRTMoveBandInputs In = MovBandInputs(Case.Range, Case.PaidBudget);
		In.bRunDenied = Case.bRunDenied;

		// Una cella per costo, dal waypoint (costo 0) a quella subito oltre il budget pagato.
		TArray<FRTHexReachableCell> Cells;
		for (int32 Cost = 0; Cost <= Case.PaidBudget + 1; ++Cost)
		{
			Cells.Add(FRTHexReachableCell(FRTCellId(Cost, 0, 0), Cost));
		}
		const FRTMovementFan Fan = RTMovementBands::BuildFan(Cells, /*WaypointCost=*/ 0, In);

		int32 Disagree = 0;
		bool bSawPaid = false;
		bool bSawUnpaid = false;
		for (const FRTHexReachableCell& Cell : Cells)
		{
			const TOptional<ERTMoveBand> Built = Fan.BandOf(Cell.Cell);
			const ERTMoveBand Alone = RTMovementBands::BandForCost(Cell.Cost, In);
			(Alone == ERTMoveBand::Unpaid ? bSawUnpaid : bSawPaid) = true;
			if (!(Built.IsSet() && Built.GetValue() == Alone) && ++Disagree <= 3)
			{
				AddError(FString::Printf(TEXT("%s: costo %d, BuildFan %s, BandForCost %s"), Case.Name, Cell.Cost,
					Built.IsSet() ? MovBandName(Built.GetValue()) : TEXT("assente"), MovBandName(Alone)));
			}
		}
		TestEqual(*FString::Printf(TEXT("%s: a ogni costo BuildFan e BandForCost danno la stessa fascia"), Case.Name), Disagree, 0);
		// Senza la cella oltre il budget e almeno una pagata il confronto non toccherebbe i due capi della regola.
		TestTrue(*FString::Printf(TEXT("%s: premessa, il confronto vede una cella pagata e una no"), Case.Name), bSawPaid && bSawUnpaid);
	}
	return true;
}

// Con lo Sneak dichiarato il ventaglio e' della fascia silenziosa anche quando il tetto di Sneak tronca a 0: il ventaglio e' allora la
// sola cella dell'unita', e il disegno vuole che con lo Sneak dichiarato si veda l'area gialla da sola. Senza la dichiarazione, allo
// stesso movimento base, la fascia silenziosa non esiste (`TinyRangeHasNoSilentBand`).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTMovementBandsDeclaredSneakAtZeroTest,
	"RefactorTactics.MovementBands.ADeclaredSneakIsYellowEvenAtZero",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTMovementBandsDeclaredSneakAtZeroTest::RunTest(const FString&)
{
	constexpr int32 TinyRange = 1;
	const int32 Sneak = MovBandCeiling(URTMovementProfileLibrary::ProfileSneak, TinyRange);
	// Il budget pagato e' quello che il gioco darebbe a un tratto sotto lo Sneak dichiarato: il tetto dichiarato.
	const int32 Paid = URTMovementProfileLibrary::MoveBudgetForLegs(1, TinyRange, URTMovementProfileLibrary::ProfileSneak, NAME_None);
	if (!TestEqual(TEXT("premessa: con movimento base 1 il tetto di Sneak tronca a 0"), Sneak, 0)
		|| !TestEqual(TEXT("premessa: e lo Sneak dichiarato paga quel tetto"), Paid, Sneak))
	{
		return false;
	}

	RTMovementBands::FRTMoveBandInputs In = MovBandInputs(TinyRange, Paid);
	In.DeclaredProfileId = URTMovementProfileLibrary::ProfileSneak;
	MovBandIs(*this, TEXT("Sneak dichiarato a tetto 0, la cella di partenza"), 0, In, ERTMoveBand::Silent);
	MovBandIs(*this, TEXT("Sneak dichiarato a tetto 0, oltre"), 1, In, ERTMoveBand::Unpaid);

	const FRTCellId Start(0, 0, 0);
	const FRTMovementFan Fan = RTMovementBands::BuildFan({ FRTHexReachableCell(Start, 0) }, /*WaypointCost=*/ 0, In);
	TestTrue(TEXT("il ventaglio e' la cella dell'unita', nella fascia silenziosa"),
		Fan.Num() == 1 && Fan.CellsOf(ERTMoveBand::Silent) == TArray<FRTCellId>({ Start }));

	// Il controllo: senza la dichiarazione la stessa cella cade nella fascia piu' interna che c'e', il movimento.
	MovBandIs(*this, TEXT("controllo: senza dichiarazione, la cella di partenza"), 0, MovBandInputs(TinyRange, MovBandLegsBudget(1, TinyRange)),
		ERTMoveBand::Move);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
