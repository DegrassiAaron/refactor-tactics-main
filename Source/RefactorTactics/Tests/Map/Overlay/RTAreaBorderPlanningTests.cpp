#include "Misc/AutomationTest.h"
#include "Components/LineBatchComponent.h"
#include "Engine/World.h"
#include "Map/RTCellId.h"
#include "Map/RTHexLibrary.h"
#include "Map/Actor/RTHexMapActor.h"
#include "Map/Actor/RTOverlayArea.h"
#include "Map/Actor/RTOverlayPalette.h"
#include "Map/Overlay/RTAreaBorderComponent.h"
#include "Map/Overlay/RTAreaBorderPresenter.h"
#include "Map/Overlay/RTAreaBorderSlots.h"
#include "Map/Overlay/RTAreaBorderTypes.h"
#include "Perception/RTTeamKnowledge.h"
#include "Turn/Format/RTMatchSetupLibrary.h"
#include "Tests/Map/Overlay/RTAreaBorderTestSupport.h"
#include "Tests/Shared/RTWorldFixtures.h"

#if WITH_DEV_AUTOMATION_TESTS

/**
 * Le aree di pianificazione passano dai segmenti alle famiglie di istanze (#4192, Task 6). Si misurano le ISTANZE che le
 * due famiglie mostrano e i SEGMENTI che i due line batcher del mondo ricevono: i test girano con un RHI nullo, e che il
 * materiale li disegni davvero e' della finestra di gioco.
 *
 * Il contratto, in due meta' che si provano insieme: un'area si vede a istanze e NON a segmenti, e le linee che restano
 * (la polilinea del percorso, la linea di mira, il tiro interrotto) restano a segmenti, in numero esatto.
 */

namespace
{
	/** Una board di raggio 7 contiene le quattro isole sotto e le righe dei test, senza uscire dalla mappa. */
	constexpr int32 AreaBorderPlanningArenaRadius = 7;

	/**
	 * Il centro dell'isola `Index`: sette celle l'una (il centro e i suoi vicini), cosi' lontane fra loro che nessuna ha un
	 * lato in comune con un'altra. Una contesa fra isole non entra nei conti: la prova e' del setter, non del compositore.
	 */
	FRTCellId AreaBorderPlanningCenter(const int32 Index)
	{
		static const FRTCellId Centers[] = { FRTCellId(-5, 0, 0), FRTCellId(5, 0, 0), FRTCellId(0, 5, 0), FRTCellId(0, -5, 0) };
		return Centers[Index];
	}

	TArray<FRTCellId> AreaBorderPlanningIsland(const int32 Index)
	{
		return RTAreaBorderTest::SevenAround(AreaBorderPlanningCenter(Index));
	}

	/** Cio' che questi test misurano: la board con le sue due famiglie e i due line batcher del suo mondo. */
	struct FAreaBorderPlanningRig
	{
		UWorld* World = nullptr;
		ARTHexMapActor* Board = nullptr;
		ULineBatchComponent* WorldLines = nullptr;
		ULineBatchComponent* FrontLines = nullptr;
		URTAreaBorderComponent* Behind = nullptr;
		URTAreaBorderComponent* Front = nullptr;

		FAreaBorderPlanningRig()
		{
			World = RTWorldFixtures::MakeWorld();
			if (!World)
			{
				return;
			}
			Board = RTAreaBorderTest::SpawnBoard(World,
				URTMatchSetupLibrary::MakeFlatArena(World, AreaBorderPlanningArenaRadius));
			WorldLines = World->GetLineBatcher(UWorld::ELineBatcherType::World);
			FrontLines = World->GetLineBatcher(UWorld::ELineBatcherType::Foreground);
			Behind = Board ? Board->GetAreaBorderFamily(/*bFront=*/ false) : nullptr;
			Front = Board ? Board->GetAreaBorderFamily(/*bFront=*/ true) : nullptr;
		}

		~FAreaBorderPlanningRig() { RTWorldFixtures::DestroyWorld(World); }
		FAreaBorderPlanningRig(const FAreaBorderPlanningRig&) = delete;
		FAreaBorderPlanningRig& operator=(const FAreaBorderPlanningRig&) = delete;

		bool IsReady() const { return Board && WorldLines && FrontLines && Behind && Front; }

		/** Un fotogramma: i batcher si svuotano e l'attore ticka, la strada del motore. Dopo, si leggono le linee arrivate. */
		void Frame()
		{
			WorldLines->Flush();
			FrontLines->Flush();
			static_cast<AActor*>(Board)->Tick(0.f);
		}

		int32 WorldSegments() const { return WorldLines->BatchedLines.Num(); }
		int32 FrontSegments() const { return FrontLines->BatchedLines.Num(); }

		/** Le istanze di tutte e due le famiglie. */
		int32 ShownCount() const { return Behind->GetShown().Num() + Front->GetShown().Num(); }

		/** L'istanza di `Cell` nello strato `Layer`, in qualunque famiglia stia. */
		const FRTAreaBorderInstance* Find(const FRTCellId& Cell, const ERTAreaBorderLayer Layer) const
		{
			const FRTAreaBorderInstance* InBehind = RTAreaBorderTest::FindInstance(Behind->GetShown(), Cell, Layer);
			return InBehind ? InBehind : RTAreaBorderTest::FindInstance(Front->GetShown(), Cell, Layer);
		}
	};

	/** Un'area che la tabella degli slot disegna cosi': significato, strato, tratteggio, e quali lati si accendono. */
	struct FAreaBorderPlanningWant
	{
		TArray<FRTCellId> Cells;
		ERTOverlayMeaning Meaning = ERTOverlayMeaning::Movement;
		ERTAreaBorderLayer Layer = ERTAreaBorderLayer::Base;
		bool bDashed = false;

		/** I lati luminosi sono il perimetro dell'area. */
		bool bGlow = true;

		/** I lati sottili di ogni cella sono accesi. */
		bool bThin = false;
	};

	FAreaBorderPlanningWant AreaBorderPlanningWant(const TArray<FRTCellId>& Cells, const ERTOverlayMeaning Meaning,
		const ERTAreaBorderLayer Layer = ERTAreaBorderLayer::Base, const bool bDashed = false, const bool bGlow = true,
		const bool bThin = false)
	{
		FAreaBorderPlanningWant Want;
		Want.Cells = Cells;
		Want.Meaning = Meaning;
		Want.Layer = Layer;
		Want.bDashed = bDashed;
		Want.bGlow = bGlow;
		Want.bThin = bThin;
		return Want;
	}

	/**
	 * Le famiglie mostrano ESATTAMENTE le istanze che le aree date chiedono: una per cella con almeno un lato da accendere,
	 * nella famiglia che la palette dice (dietro o davanti le unita'), col colore del significato e le maschere attese. Il
	 * perimetro e' ricalcolato a mano da `PerimeterOf`, non preso dal compositore. Presuppone aree senza lati in comune.
	 */
	void AreaBorderPlanningExpect(FAutomationTestBase& Test, const FAreaBorderPlanningRig& Rig, const FString& What,
		const TArray<FAreaBorderPlanningWant>& Wants)
	{
		using namespace RTAreaBorderTest;

		int32 Expected = 0;
		for (const FAreaBorderPlanningWant& Want : Wants)
		{
			const bool bFront = URTOverlayPalette::DrawsThroughUnits(Want.Meaning);
			const URTAreaBorderComponent* Family = bFront ? Rig.Front : Rig.Behind;
			for (const FRTCellId& Cell : Want.Cells)
			{
				const uint8 Glow = Want.bGlow ? PerimeterOf(Want.Cells, Cell) : 0;
				const uint8 Thin = Want.bThin ? AllSides : 0;
				if (Glow == 0 && Thin == 0)
				{
					continue; // niente da accendere: la composizione non produce l'istanza
				}
				++Expected;

				const FString Who = FString::Printf(TEXT("%s, %s su %s"), *What, *UEnum::GetValueAsString(Want.Meaning),
					*Cell.ToString());
				const FRTAreaBorderInstance* Instance = FindInstance(Family->GetShown(), Cell, Want.Layer);
				if (!Test.TestNotNull(*FString::Printf(TEXT("%s: l'istanza c'e', nella famiglia %s"), *Who,
						bFront ? TEXT("davanti") : TEXT("dietro")), Instance))
				{
					continue;
				}
				Test.TestTrue(*FString::Printf(TEXT("%s: il colore del significato"), *Who), HasColor(*Instance, Want.Meaning));
				TestMask(Test, FString::Printf(TEXT("%s: lati luminosi"), *Who), Instance->GlowMask, Glow);
				TestMask(Test, FString::Printf(TEXT("%s: lati sottili"), *Who), Instance->ThinMask, Thin);
				Test.TestEqual(*FString::Printf(TEXT("%s: tratteggio"), *Who), Instance->bDashed, Want.bDashed);
				Test.TestEqual(*FString::Printf(TEXT("%s: davanti alle unita' come dice la palette"), *Who),
					Instance->bFront, bFront);
			}
		}
		Test.TestEqual(*FString::Printf(TEXT("%s: ne' una istanza in piu' ne' una in meno"), *What), Rig.ShownCount(), Expected);
	}

	/** Ogni segmento che il batcher ha ricevuto e' nel colore del significato. */
	bool AreaBorderPlanningAllLinesAre(const ULineBatchComponent* Batcher, const ERTOverlayMeaning Meaning)
	{
		const FLinearColor Color(URTOverlayPalette::ColorFor(Meaning));
		bool bAll = Batcher->BatchedLines.Num() > 0;
		for (const FBatchedLine& Line : Batcher->BatchedLines)
		{
			bAll &= Line.Color.Equals(Color);
		}
		return bAll;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderPlanningAreasBecomeInstancesNotLinesTest,
	"RefactorTactics.AreaBorder.Planning.AreasBecomeInstancesNotLines",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderPlanningAreasBecomeInstancesNotLinesTest::RunTest(const FString&)
{
	using namespace RTAreaBorderTest;

	FAreaBorderPlanningRig Rig;
	if (!TestTrue(TEXT("premessa: la board, le sue due famiglie e i due line batcher"), Rig.IsReady())) { return false; }

	const TArray<FRTCellId> Island0 = AreaBorderPlanningIsland(0);
	const TArray<FRTCellId> Island1 = AreaBorderPlanningIsland(1);
	const TArray<FRTCellId> Island2 = AreaBorderPlanningIsland(2);
	const ERTAreaBorderLayer Cells = ERTAreaBorderLayer::Cells;

	// Ogni setter da solo, con celle note: le istanze sono quelle della tabella degli slot (il tratteggio e lo strato li
	// decide lei, il colore e la profondita' la palette) e i segmenti che i due batcher ricevono sono zero.
	const auto RunCase = [&](const TCHAR* What, const TFunction<void()>& Call, const TArray<FAreaBorderPlanningWant>& Wants)
	{
		Rig.Board->ClearPlanningPreview();
		if (!TestEqual(*FString::Printf(TEXT("%s: premessa, si parte da zero istanze"), What), Rig.ShownCount(), 0))
		{
			return;
		}
		Call();
		AreaBorderPlanningExpect(*this, Rig, What, Wants);

		Rig.Frame();
		TestEqual(*FString::Printf(TEXT("%s: nessun segmento nel batcher normale"), What), Rig.WorldSegments(), 0);
		TestEqual(*FString::Printf(TEXT("%s: nessun segmento nel batcher in primo piano"), What), Rig.FrontSegments(), 0);
	};

	RunCase(TEXT("SetPreviewReachableCells"), [&] { Rig.Board->SetPreviewReachableCells(Island0, Island1); },
		{ AreaBorderPlanningWant(Island0, ERTOverlayMeaning::Movement),
		  AreaBorderPlanningWant(Island1, ERTOverlayMeaning::MovementOverBudget) });

	RunCase(TEXT("SetPreviewRangeCells"), [&] { Rig.Board->SetPreviewRangeCells(Island0); },
		{ AreaBorderPlanningWant(Island0, ERTOverlayMeaning::AbilityRange) });

	// Le due aree del fuoco: stesso significato, tutte e due tratteggiate (sono previsioni).
	RunCase(TEXT("SetPreviewFocusAreas"), [&] { Rig.Board->SetPreviewFocusAreas(Island0, Island1); },
		{ AreaBorderPlanningWant(Island0, ERTOverlayMeaning::Movement, ERTAreaBorderLayer::Base, /*bDashed=*/ true),
		  AreaBorderPlanningWant(Island1, ERTOverlayMeaning::Movement, ERTAreaBorderLayer::Base, /*bDashed=*/ true) });

	// I tre stati della portata: tratteggiato solo quello senza verdetto, e il colore dice gli altri due.
	RunCase(TEXT("SetPreviewSkillRange"), [&] { Rig.Board->SetPreviewSkillRange(Island0, Island1, Island2); },
		{ AreaBorderPlanningWant(Island0, ERTOverlayMeaning::AbilityRange),
		  AreaBorderPlanningWant(Island1, ERTOverlayMeaning::AbilityRangeBlocked),
		  AreaBorderPlanningWant(Island2, ERTOverlayMeaning::AbilityRangeUnverdicted, ERTAreaBorderLayer::Base,
			/*bDashed=*/ true) });

	// Le colpite stanno nello strato `Cells`, col perimetro luminoso e i lati sottili di ogni cella.
	RunCase(TEXT("SetPreviewHitCells"), [&] { Rig.Board->SetPreviewHitCells(Island0, Island1); },
		{ AreaBorderPlanningWant(Island0, ERTOverlayMeaning::Attack, Cells, false, /*bGlow=*/ true, /*bThin=*/ true),
		  AreaBorderPlanningWant(Island1, ERTOverlayMeaning::FriendlyFire, Cells, false, /*bGlow=*/ true, /*bThin=*/ true) });

	// Il fuoco amico resta visibile: le alleate sono un SOTTOINSIEME delle colpite (`SetPreviewHitCells`), e la cella con
	// l'alleato esce una volta sola, col colore del fuoco amico. Un disegno che le lasciasse tutte e due la nasconderebbe
	// sotto il rosso, e l'avviso che deve arrivare prima del lock-in non arriverebbe.
	{
		const FRTCellId Center = AreaBorderPlanningCenter(0);
		Rig.Board->ClearPlanningPreview();
		Rig.Board->SetPreviewHitCells(Island0, { Center });
		TestEqual(TEXT("colpite con un'alleata: una istanza per cella, non una di piu' per l'alleata"),
			Rig.ShownCount(), Island0.Num());
		for (const FRTCellId& Cell : Island0)
		{
			const bool bAlly = Cell == Center;
			const FRTAreaBorderInstance* Instance = Rig.Find(Cell, Cells);
			if (!TestNotNull(*FString::Printf(TEXT("%s: l'istanza c'e'"), *Cell.ToString()), Instance)) { continue; }
			TestTrue(*FString::Printf(TEXT("%s: %s"), *Cell.ToString(), bAlly ? TEXT("fuoco amico") : TEXT("attacco")),
				HasColor(*Instance, bAlly ? ERTOverlayMeaning::FriendlyFire : ERTOverlayMeaning::Attack));
			TestMask(*this, FString::Printf(TEXT("%s: lati luminosi"), *Cell.ToString()), Instance->GlowMask,
				bAlly ? AllSides : PerimeterOf(Island0, Cell));
			TestMask(*this, FString::Printf(TEXT("%s: lati sottili"), *Cell.ToString()), Instance->ThinMask, AllSides);
		}
	}

	// Controllo positivo: i due batcher di QUESTO mondo ricevono davvero le linee, quindi gli zero qui sopra non sono vuoti.
	Rig.Board->ClearPlanningPreview();
	Rig.Board->SetPreviewPath({ AreaBorderPlanningCenter(0), Island0[0] });
	Rig.Frame();
	TestEqual(TEXT("controllo positivo: una polilinea di due celle e' un segmento nel batcher normale"),
		Rig.WorldSegments(), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderPlanningLinesThatStayAreCountedExactlyTest,
	"RefactorTactics.AreaBorder.Planning.LinesThatStayAreCountedExactly",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderPlanningLinesThatStayAreCountedExactlyTest::RunTest(const FString&)
{
	using namespace RTAreaBorderTest;

	FAreaBorderPlanningRig Rig;
	if (!TestTrue(TEXT("premessa: la board, le sue due famiglie e i due line batcher"), Rig.IsReady())) { return false; }

	const ERTAreaBorderLayer Cells = ERTAreaBorderLayer::Cells;
	const TArray<FRTCellId> Row = { FRTCellId(-3, 0, 0), FRTCellId(-2, 0, 0), FRTCellId(-1, 0, 0), FRTCellId(0, 0, 0) };
	const FRTCellId Origin(-2, 1, 0);
	const FRTCellId Aim(2, 0, 0);
	const FRTCellId SightFrom(-3, 2, 0);
	const FRTCellId SightStop(1, 0, 0);

	// Il percorso: la polilinea e' `N - 1` segmenti nel batcher normale, le celle sono `N` istanze nello strato `Cells`.
	// Nessun'altra linea: il contorno di ogni cella non e' piu' un segmento.
	Rig.Board->SetPreviewPath(Row);
	AreaBorderPlanningExpect(*this, Rig, TEXT("percorso di N celle"),
		{ AreaBorderPlanningWant(Row, ERTOverlayMeaning::PathTrace, Cells, false, /*bGlow=*/ false, /*bThin=*/ true) });
	Rig.Frame();
	TestEqual(TEXT("percorso di N celle: N - 1 segmenti, la sola polilinea"), Rig.WorldSegments(), Row.Num() - 1);
	TestEqual(TEXT("percorso: niente nel batcher in primo piano"), Rig.FrontSegments(), 0);
	TestTrue(TEXT("percorso: la polilinea ha il colore del percorso"),
		AreaBorderPlanningAllLinesAre(Rig.WorldLines, ERTOverlayMeaning::PathTrace));

	// Il bordo: una cella sola e' una istanza e nessun segmento.
	Rig.Board->SetPreviewPath({ Row[0] });
	Rig.Frame();
	TestEqual(TEXT("percorso di una cella: nessun segmento"), Rig.WorldSegments(), 0);
	TestEqual(TEXT("percorso di una cella: una istanza"), Rig.ShownCount(), 1);
	Rig.Board->ClearPlanningPreview();

	// L'attacco con l'origine CERTA: la linea di mira e' un segmento in primo piano (attraversa le unita'), l'origine e' una
	// istanza. L'origine PREVISTA spezza la linea: otto tratti, quattro disegnati, e il numero non dipende dalla distanza.
	constexpr int32 PredictedAimSegments = 4;
	Rig.Board->SetPreviewAttack(Origin, Aim, /*bValid=*/ true, /*bOriginPredicted=*/ false);
	AreaBorderPlanningExpect(*this, Rig, TEXT("attacco con origine certa"),
		{ AreaBorderPlanningWant({ Origin }, ERTOverlayMeaning::AttackOriginAim, Cells, false, /*bGlow=*/ false, /*bThin=*/ true) });
	Rig.Frame();
	TestEqual(TEXT("origine certa: un segmento, la linea di mira, in primo piano"), Rig.FrontSegments(), 1);
	TestEqual(TEXT("origine certa: niente nel batcher normale"), Rig.WorldSegments(), 0);
	TestTrue(TEXT("origine certa: la linea ha il colore della mira"),
		AreaBorderPlanningAllLinesAre(Rig.FrontLines, ERTOverlayMeaning::AttackOriginAim));

	Rig.Board->SetPreviewAttack(Origin, Aim, /*bValid=*/ true, /*bOriginPredicted=*/ true);
	AreaBorderPlanningExpect(*this, Rig, TEXT("attacco con origine prevista"),
		{ AreaBorderPlanningWant({ Origin }, ERTOverlayMeaning::AttackOriginAim, Cells, false, /*bGlow=*/ false, /*bThin=*/ true) });
	Rig.Frame();
	TestEqual(TEXT("origine prevista: i soli tratti della linea di mira, in primo piano"),
		Rig.FrontSegments(), PredictedAimSegments);
	TestEqual(TEXT("origine prevista: niente nel batcher normale"), Rig.WorldSegments(), 0);

	// Un attacco non valido non ha ne' linea ne' origine.
	Rig.Board->SetPreviewAttack(Origin, Aim, /*bValid=*/ false, /*bOriginPredicted=*/ false);
	Rig.Frame();
	TestEqual(TEXT("attacco non valido: nessuna istanza"), Rig.ShownCount(), 0);
	TestEqual(TEXT("attacco non valido: nessun segmento"), Rig.FrontSegments() + Rig.WorldSegments(), 0);

	// Il tiro interrotto: la linea e' un segmento in primo piano, la cella che blocca e' una istanza.
	Rig.Board->SetPreviewSightBlock(/*bBlocked=*/ true, SightFrom, SightStop);
	AreaBorderPlanningExpect(*this, Rig, TEXT("tiro interrotto"),
		{ AreaBorderPlanningWant({ SightStop }, ERTOverlayMeaning::Vision, Cells, false, /*bGlow=*/ false, /*bThin=*/ true) });
	Rig.Frame();
	TestEqual(TEXT("tiro interrotto: la sola linea del tiro, in primo piano"), Rig.FrontSegments(), 1);
	TestEqual(TEXT("tiro interrotto: niente nel batcher normale"), Rig.WorldSegments(), 0);
	TestTrue(TEXT("tiro interrotto: la linea ha il colore della vista"),
		AreaBorderPlanningAllLinesAre(Rig.FrontLines, ERTOverlayMeaning::Vision));

	Rig.Board->SetPreviewSightBlock(/*bBlocked=*/ false, SightFrom, SightStop);
	Rig.Frame();
	TestEqual(TEXT("tiro non interrotto: nessuna istanza"), Rig.ShownCount(), 0);
	TestEqual(TEXT("tiro non interrotto: nessun segmento"), Rig.FrontSegments() + Rig.WorldSegments(), 0);

	// Tutte e tre insieme (celle distinte): le linee si sommano e le istanze pure, senza che una tolga qualcosa all'altra.
	const TArray<FRTCellId> ShortRow = { Row[0], Row[1], Row[2] };
	Rig.Board->SetPreviewPath(ShortRow);
	Rig.Board->SetPreviewAttack(Origin, Aim, /*bValid=*/ true, /*bOriginPredicted=*/ false);
	Rig.Board->SetPreviewSightBlock(/*bBlocked=*/ true, SightFrom, SightStop);
	AreaBorderPlanningExpect(*this, Rig, TEXT("percorso, attacco e tiro interrotto insieme"),
		{ AreaBorderPlanningWant(ShortRow, ERTOverlayMeaning::PathTrace, Cells, false, /*bGlow=*/ false, /*bThin=*/ true),
		  AreaBorderPlanningWant({ Origin }, ERTOverlayMeaning::AttackOriginAim, Cells, false, /*bGlow=*/ false, /*bThin=*/ true),
		  AreaBorderPlanningWant({ SightStop }, ERTOverlayMeaning::Vision, Cells, false, /*bGlow=*/ false, /*bThin=*/ true) });
	Rig.Frame();
	TestEqual(TEXT("insieme: la polilinea nel batcher normale"), Rig.WorldSegments(), ShortRow.Num() - 1);
	TestEqual(TEXT("insieme: la mira e il tiro interrotto in primo piano"), Rig.FrontSegments(), 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderPlanningAreasAloneDoNotTurnTheTickOnTest,
	"RefactorTactics.AreaBorder.Planning.AreasAloneDoNotTurnTheTickOn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderPlanningAreasAloneDoNotTurnTheTickOnTest::RunTest(const FString&)
{
	FAreaBorderPlanningRig Rig;
	if (!TestTrue(TEXT("premessa: la board, le sue due famiglie e i due line batcher"), Rig.IsReady())) { return false; }

	const TArray<FRTCellId> Island0 = AreaBorderPlanningIsland(0);
	const TArray<FRTCellId> Island1 = AreaBorderPlanningIsland(1);
	const TArray<FRTCellId> Island2 = AreaBorderPlanningIsland(2);
	ARTHexMapActor* Board = Rig.Board;

	TestFalse(TEXT("premessa: la board nasce a Tick spento"), Board->IsActorTickEnabled());

	// Controllo: l'interruttore risponde. Il cursore e' disegnato ancora a segmenti, quindi accende il Tick.
	Board->SetHoveredCell(Island0[0], /*bValid=*/ true);
	TestTrue(TEXT("controllo: il cursore, che si disegna ancora a segmenti, accende il Tick"), Board->IsActorTickEnabled());
	Board->SetHoveredCell(Island0[0], /*bValid=*/ false);
	TestFalse(TEXT("controllo: tolto il cursore il Tick si spegne"), Board->IsActorTickEnabled());

	// Le sole aree: le raggiungibili (come chiede il Task), e ciascun'altra area migrata da sola. Ora le disegnano le
	// famiglie, che si riscrivono quando una richiesta cambia: niente da rifare a ogni fotogramma.
	Board->SetPreviewReachableCells(Island0);
	TestFalse(TEXT("le sole raggiungibili non accendono il Tick"), Board->IsActorTickEnabled());
	TestTrue(TEXT("...e ci sono: le famiglie le mostrano"), Rig.ShownCount() > 0);
	Board->ClearPlanningPreview();

	Board->SetPreviewReachableCells({}, Island0);
	TestFalse(TEXT("le sole oltre il residuo"), Board->IsActorTickEnabled());
	Board->ClearPlanningPreview();
	Board->SetPreviewRangeCells(Island0);
	TestFalse(TEXT("la sola portata armata"), Board->IsActorTickEnabled());
	Board->ClearPlanningPreview();
	Board->SetPreviewFocusAreas(Island0, Island1);
	TestFalse(TEXT("le due aree del fuoco"), Board->IsActorTickEnabled());
	Board->ClearPlanningPreview();
	Board->SetPreviewSkillRange(Island0, Island1, Island2);
	TestFalse(TEXT("i tre stati della portata"), Board->IsActorTickEnabled());
	Board->ClearPlanningPreview();
	Board->SetPreviewHitCells(Island0, Island1);
	TestFalse(TEXT("le colpite e le alleate"), Board->IsActorTickEnabled());
	Board->ClearPlanningPreview();

	// Le linee che restano si ridisegnano a ogni fotogramma, quindi il Tick serve: toglierle da `HasAnythingToDraw`
	// le farebbe sparire dal gioco, perche' il test del line batcher chiama `Tick` a mano e non se ne accorgerebbe.
	Board->SetPreviewPath({ Island0[0], Island0[1] });
	TestTrue(TEXT("il percorso, con la sua polilinea, accende il Tick"), Board->IsActorTickEnabled());
	Board->ClearPlanningPreview();
	Board->SetPreviewAttack(Island0[0], Island1[0], /*bValid=*/ true, /*bOriginPredicted=*/ false);
	TestTrue(TEXT("la mira accende il Tick"), Board->IsActorTickEnabled());
	Board->ClearPlanningPreview();
	Board->SetPreviewSightBlock(/*bBlocked=*/ true, Island0[0], Island1[0]);
	TestTrue(TEXT("il tiro interrotto accende il Tick"), Board->IsActorTickEnabled());
	Board->ClearPlanningPreview();
	TestFalse(TEXT("controllo: azzerata l'anteprima il Tick si spegne"), Board->IsActorTickEnabled());

	// La dissolvenza del velo e' lavoro per fotogramma: un setter di un'area, che ricalcola l'interruttore, non deve
	// spegnerla a meta'. Il velo con la memoria attenuata (la meccanica dissolve, come nei test del velo).
	Board->SetVeilMemoryAttenuatedForTest(true);
	Board->RebuildInstances();
	const FRTCellId Cell(0, 0, 0);
	const auto Knowledge = [](const TArray<FRTCellId>& Visible, const TArray<FRTCellId>& Explored)
	{
		FRTTeamKnowledge K;
		K.Version = FRTTeamKnowledge::CurrentVersion;
		K.TeamId = 0;
		K.TurnNumber = 1;
		K.VisibleCells = Visible;
		K.ExploredCells = Explored;
		return K;
	};
	Board->ApplyKnowledgeVeil(Knowledge({ Cell }, { Cell }));
	Board->ApplyKnowledgeVeil(Knowledge({}, { Cell }));
	if (!TestTrue(TEXT("premessa: la dissolvenza del velo e' in corso"), Board->GetVeilCellsInTransition() > 0)) { return false; }
	TestTrue(TEXT("premessa: il Tick e' acceso dalla dissolvenza"), Board->IsActorTickEnabled());

	Board->SetPreviewReachableCells(Island0);
	TestTrue(TEXT("con la dissolvenza in corso un'area impostata non spegne il Tick"), Board->IsActorTickEnabled());

	int32 Steps = 0;
	while (Board->GetVeilCellsInTransition() > 0 && Steps < 600)
	{
		Board->TickActor(1.f / 60.f, LEVELTICK_All, Board->PrimaryActorTick);
		++Steps;
	}
	TestEqual(TEXT("la dissolvenza arriva in fondo"), Board->GetVeilCellsInTransition(), 0);
	TestTrue(TEXT("e le raggiungibili sono ancora impostate"), Board->NumPreviewReachableCells() > 0);
	TestFalse(TEXT("finita la dissolvenza il Tick si spegne: le raggiungibili da sole non lo tengono acceso"),
		Board->IsActorTickEnabled());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderPlanningClearLeavesNoPlanningInstancesTest,
	"RefactorTactics.AreaBorder.Planning.ClearLeavesNoPlanningInstances",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderPlanningClearLeavesNoPlanningInstancesTest::RunTest(const FString&)
{
	using namespace RTAreaBorderTest;

	FAreaBorderPlanningRig Rig;
	if (!TestTrue(TEXT("premessa: la board, le sue due famiglie e i due line batcher"), Rig.IsReady())) { return false; }

	// Il cursore e l'arco di vista NON sono anteprima di pianificazione: li tengono altri, e `ClearPlanningPreview` non li
	// tocca. Si impostano per primi, e le famiglie cosi' come stanno sono il testimone di cio' che deve restare.
	const FRTCellId HoverCell(3, -1, 0);
	FRTOverlayArea Hover;
	Hover.Meaning = ERTOverlayMeaning::Hover;
	Hover.Cells = { HoverCell };
	FRTOverlayArea Arc;
	Arc.Meaning = ERTOverlayMeaning::Vision;
	Arc.Cells = SevenAround(FRTCellId(-3, 3, 0));
	FRTAreaBorderPresenter& Presenter = Rig.Board->GetAreaBorderPresenter();
	Presenter.SetSlotArea(ERTAreaBorderSlot::Hover, Hover);
	Presenter.SetSlotArea(ERTAreaBorderSlot::EnemyArc, Arc);
	const TArray<FRTAreaBorderInstance> BehindOnlyHoverAndArc = Rig.Behind->GetShown();
	const TArray<FRTAreaBorderInstance> FrontOnlyHoverAndArc = Rig.Front->GetShown();
	if (!TestTrue(TEXT("premessa: il cursore e l'arco si vedono"),
			BehindOnlyHoverAndArc.Num() + FrontOnlyHoverAndArc.Num() > 0))
	{
		return false;
	}

	// Ogni slot di pianificazione, dal suo setter: ventaglio e oltre il residuo, portata armata, le due del fuoco, i tre
	// stati della portata, colpite e alleate, percorso, origine dell'attacco e cella che blocca il tiro.
	const TArray<FRTCellId> Island0 = AreaBorderPlanningIsland(0);
	const TArray<FRTCellId> Island1 = AreaBorderPlanningIsland(1);
	const TArray<FRTCellId> Island2 = AreaBorderPlanningIsland(2);
	const TArray<FRTCellId> Island3 = AreaBorderPlanningIsland(3);
	ARTHexMapActor* Board = Rig.Board;
	Board->SetPreviewReachableCells(Island0, Island1);
	Board->SetPreviewRangeCells(Island2);
	Board->SetPreviewFocusAreas(Island3, Island0);
	Board->SetPreviewSkillRange(Island1, Island2, Island3);
	Board->SetPreviewHitCells(Island0, { Island0[0] });
	Board->SetPreviewPath({ Island1[0], Island1[1], Island1[2] });
	Board->SetPreviewAttack(Island2[0], Island3[0], /*bValid=*/ true, /*bOriginPredicted=*/ false);
	Board->SetPreviewSightBlock(/*bBlocked=*/ true, Island3[1], Island0[2]);
	TestTrue(TEXT("premessa: le famiglie mostrano piu' del solo cursore e arco"),
		Rig.ShownCount() > BehindOnlyHoverAndArc.Num() + FrontOnlyHoverAndArc.Num());

	Board->ClearPlanningPreview();

	// Restano ESATTAMENTE le istanze di prima: nessuna di pianificazione, e nessuna in meno fra quelle che non lo sono.
	TestTrue(TEXT("dietro: restano solo quelle dell'arco di vista"), Rig.Behind->GetShown() == BehindOnlyHoverAndArc);
	TestTrue(TEXT("davanti: resta solo quella del cursore"), Rig.Front->GetShown() == FrontOnlyHoverAndArc);

	// E non ritornano: un secondo azzeramento non cambia niente.
	Board->ClearPlanningPreview();
	TestEqual(TEXT("un secondo azzeramento lascia le istanze com'erano"), Rig.ShownCount(),
		BehindOnlyHoverAndArc.Num() + FrontOnlyHoverAndArc.Num());

	// I conti dell'attore dicono lo stesso: niente area di pianificazione rimasta nel modello.
	TestEqual(TEXT("e il modello e' vuoto"), Board->NumPreviewReachableCells() + Board->NumPreviewHitCells()
		+ Board->NumPreviewAllyHitCells() + Board->NumPreviewPathCells(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderPlanningOneCellAreaIsTheCellOrNothingTest,
	"RefactorTactics.AreaBorder.Planning.OneCellAreaIsTheCellOrNothing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderPlanningOneCellAreaIsTheCellOrNothingTest::RunTest(const FString&)
{
	// L'origine dell'attacco e la cella che blocca il tiro sono una cella piu' un flag nell'attore: la funzione ne fa
	// un'area da passare allo slot, e il flag falso e' l'area vuota (che svuota lo slot).
	const FRTCellId Cell(2, -1, 0);
	const FRTOverlayArea Present = RTAreaBorderSlots::SingleCellArea(ERTOverlayMeaning::AttackOriginAim, true, Cell);
	TestTrue(TEXT("presente: la sola cella data"), Present.Cells == TArray<FRTCellId>({ Cell }));
	TestTrue(TEXT("presente: nel significato dato"), Present.Meaning == ERTOverlayMeaning::AttackOriginAim);

	const FRTOverlayArea Absent = RTAreaBorderSlots::SingleCellArea(ERTOverlayMeaning::Vision, false, Cell);
	TestEqual(TEXT("assente: nessuna cella, anche se una cella e' data"), Absent.Cells.Num(), 0);
	TestTrue(TEXT("assente: il significato resta quello dato"), Absent.Meaning == ERTOverlayMeaning::Vision);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
