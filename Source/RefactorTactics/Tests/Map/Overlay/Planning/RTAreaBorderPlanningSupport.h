#pragma once

#include "CoreMinimal.h"
#include "Components/LineBatchComponent.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/Optional.h"
#include "Map/RTCellId.h"
#include "Map/RTHexLibrary.h"
#include "Map/Actor/RTHexMapActor.h"
#include "Map/Actor/RTOverlayArea.h"
#include "Map/Actor/RTOverlayPalette.h"
#include "Map/Overlay/RTAreaBorderComponent.h"
#include "Map/Overlay/RTAreaBorderTypes.h"
#include "Turn/Format/RTMatchSetupLibrary.h"
#include "Tests/Map/Overlay/RTAreaBorderTestSupport.h"
#include "Tests/Shared/RTWorldFixtures.h"

#if WITH_DEV_AUTOMATION_TESTS

/**
 * Gli helper dei test della pianificazione sulle famiglie delle aree a bordo (#4192, Task 6): la board con le sue due
 * famiglie e i due line batcher del suo mondo, e l'oracolo che dice quali istanze un'area deve produrre. Li usano
 * `RTAreaBorderPlanningTests.cpp` (la resa: istanze e segmenti) e `RTAreaBorderPlanningStateTests.cpp` (lo stato: Tick,
 * azzeramento).
 *
 * Un namespace NOMINATO con funzioni `inline`, come `RTAreaBorderTest`: nella unity build due namespace anonimi con lo
 * stesso nome collidono, un'entita' sola no. Il perimetro e le maschere si ricalcolano con gli helper di `RTAreaBorderTest`
 * (`PerimeterOf`, `BitOf`), mai con il compositore.
 */
namespace RTAreaBorderPlanningTest
{
	/** Una board di raggio 7 contiene le quattro isole sotto e le righe dei test, senza uscire dalla mappa. */
	inline constexpr int32 ArenaRadius = 7;

	/**
	 * Il centro dell'isola `Index`: sette celle l'una (il centro e i suoi vicini), cosi' lontane fra loro che nessuna ha un
	 * lato in comune con un'altra. Una contesa fra isole non entra nei conti: la prova e' del setter, non del compositore.
	 */
	inline FRTCellId IslandCenter(const int32 Index)
	{
		static const FRTCellId Centers[] = { FRTCellId(-5, 0, 0), FRTCellId(5, 0, 0), FRTCellId(0, 5, 0), FRTCellId(0, -5, 0) };
		return Centers[Index];
	}

	inline TArray<FRTCellId> IslandOf(const int32 Index)
	{
		return RTAreaBorderTest::SevenAround(IslandCenter(Index));
	}

	/** Cio' che questi test misurano: la board con le sue due famiglie e i due line batcher del suo mondo. */
	struct FPlanningRig
	{
		UWorld* World = nullptr;
		ARTHexMapActor* Board = nullptr;
		ULineBatchComponent* WorldLines = nullptr;
		ULineBatchComponent* FrontLines = nullptr;
		URTAreaBorderComponent* Behind = nullptr;
		URTAreaBorderComponent* Front = nullptr;

		FPlanningRig()
		{
			World = RTWorldFixtures::MakeWorld();
			if (!World)
			{
				return;
			}
			Board = RTAreaBorderTest::SpawnBoard(World, URTMatchSetupLibrary::MakeFlatArena(World, ArenaRadius));
			WorldLines = World->GetLineBatcher(UWorld::ELineBatcherType::World);
			FrontLines = World->GetLineBatcher(UWorld::ELineBatcherType::Foreground);
			Behind = Board ? Board->GetAreaBorderFamily(/*bFront=*/ false) : nullptr;
			Front = Board ? Board->GetAreaBorderFamily(/*bFront=*/ true) : nullptr;
		}

		~FPlanningRig() { RTWorldFixtures::DestroyWorld(World); }
		FPlanningRig(const FPlanningRig&) = delete;
		FPlanningRig& operator=(const FPlanningRig&) = delete;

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

		/** Quante istanze hanno `Cell` nello strato `Layer`, in tutte e due le famiglie: una sola se la contesa ha un vincitore. */
		int32 CountAt(const FRTCellId& Cell, const ERTAreaBorderLayer Layer) const
		{
			int32 Count = 0;
			for (const URTAreaBorderComponent* Family : { Behind, Front })
			{
				for (const FRTAreaBorderInstance& Instance : Family->GetShown())
				{
					Count += (Instance.Cell == Cell && Instance.Layer == Layer) ? 1 : 0;
				}
			}
			return Count;
		}
	};

	/**
	 * Un'area che la tabella degli slot disegna cosi': significato, strato, tratteggio, e quali lati si accendono. La
	 * famiglia attesa e' quella che la palette dice, salvo `ExpectedFront`: un valore scritto a mano dal test, per le aree
	 * la cui profondita' NON viene dalla palette (le tre portate in hover).
	 */
	struct FPlanningWant
	{
		TArray<FRTCellId> Cells;
		ERTOverlayMeaning Meaning = ERTOverlayMeaning::Movement;
		ERTAreaBorderLayer Layer = ERTAreaBorderLayer::Base;
		bool bDashed = false;

		/** I lati luminosi sono il perimetro dell'area. */
		bool bGlow = true;

		/** I lati sottili di ogni cella sono accesi. */
		bool bThin = false;

		/** Se assente, davanti o dietro le unita' lo dice la palette. */
		TOptional<bool> ExpectedFront;

		/** La famiglia attesa scritta a mano: `true` davanti alle unita', `false` dietro. */
		FPlanningWant& InFront(const bool bFront)
		{
			ExpectedFront = bFront;
			return *this;
		}
	};

	inline FPlanningWant MakeWant(const TArray<FRTCellId>& Cells, const ERTOverlayMeaning Meaning,
		const ERTAreaBorderLayer Layer = ERTAreaBorderLayer::Base, const bool bDashed = false, const bool bGlow = true,
		const bool bThin = false)
	{
		FPlanningWant Want;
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
	 * nella famiglia attesa (quella della palette, o quella scritta dal test), col colore del significato e le maschere
	 * attese. Il perimetro e' ricalcolato a mano da `PerimeterOf`, non preso dal compositore. Presuppone aree senza lati in
	 * comune e senza celle in comune nello stesso strato.
	 */
	inline void ExpectShown(FAutomationTestBase& Test, const FPlanningRig& Rig, const FString& What,
		const TArray<FPlanningWant>& Wants)
	{
		using namespace RTAreaBorderTest;

		int32 Expected = 0;
		for (const FPlanningWant& Want : Wants)
		{
			const bool bFront = Want.ExpectedFront.Get(URTOverlayPalette::DrawsThroughUnits(Want.Meaning));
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
				Test.TestEqual(*FString::Printf(TEXT("%s: la profondita' dell'istanza"), *Who), Instance->bFront, bFront);
			}
		}
		Test.TestEqual(*FString::Printf(TEXT("%s: ne' una istanza in piu' ne' una in meno"), *What), Rig.ShownCount(), Expected);
	}

	/** Ogni segmento che il batcher ha ricevuto e' nel colore del significato (e ce n'e' almeno uno). */
	inline bool AllLinesAre(const ULineBatchComponent* Batcher, const ERTOverlayMeaning Meaning)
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

#endif // WITH_DEV_AUTOMATION_TESTS
