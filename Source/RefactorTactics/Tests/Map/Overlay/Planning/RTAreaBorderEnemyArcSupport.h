#pragma once

#include "CoreMinimal.h"
#include "Components/LineBatchComponent.h"
#include "Misc/AutomationTest.h"
#include "Map/RTCellId.h"
#include "Map/Actor/RTHexMapActor.h"
#include "Map/Overlay/RTAreaBorderTypes.h"
#include "Perception/RTEnemyArcLibrary.h"
#include "Perception/Veil/RTVisibilityBorder.h"
#include "Tests/Map/Overlay/Planning/RTAreaBorderPlanningSupport.h"

#if WITH_DEV_AUTOMATION_TESTS

/**
 * Gli helper dei test dell'arco di vista del nemico sulle famiglie delle aree a bordo (#4192, Task 8): l'arco e' lo slot
 * `EnemyArc`, un tracciato di linee nella famiglia davanti, e questi helper dicono quali istanze deve produrre. Li usano
 * `RTAreaBorderEnemyArcTests.cpp` (la resa, lo stato, il Tick) e `RTEnemyArcTests.cpp` (la scelta di quale arco si vede).
 *
 * Un namespace NOMINATO con funzioni `inline`, come `RTAreaBorderPlanningTest`: nella unity build due namespace anonimi con lo
 * stesso nome collidono, un'entita' sola no. Le maschere si scrivono a mano o con `RTAreaBorderTest::PerimeterOf`/`BitOf`,
 * mai con la composizione che il test deve controllare.
 */
namespace RTAreaBorderEnemyArcTest
{
	/**
	 * Un rosso di prova, scelto dal test: NON e' il colore che il presenter del velo da' all'arco (li' e' `FLinearColor(1, 0.2,
	 * 0.15)` convertito in sRGB, un salmone). Basta che sia diverso dal colore della vista nella palette, per vedere che
	 * la richiesta porta il colore dell'arco e non quello del significato.
	 */
	inline FColor EnemyRed()
	{
		return FColor(255, 51, 38);
	}

	/** Una cella dell'arco mostrato e i suoi lati luminosi, scritti a mano dal test. */
	struct FArcCellWant
	{
		FRTCellId Cell;
		uint8 GlowMask = 0;
	};

	/** L'arco di un nemico che vede `Area`: i lati esposti verso celle della mappa, nel colore dato. */
	inline FRTEnemyArcView MakeArcOver(const ARTHexMapActor& Board, const TArray<FRTCellId>& Area, const FColor& Color)
	{
		FRTEnemyArcView Arc;
		Arc.Edges = URTVisibilityBorderLibrary::ExposedEdgesFacingMapCells(Board.MapAsset, Area);
		Arc.Color = Color;
		return Arc;
	}

	/**
	 * Le istanze che un arco su `Area` deve produrre col suo nemico in `Owner`: una per cella dell'area che ha un lato sul
	 * perimetro (la maschera e' il perimetro, ricalcolato a mano), e la cella del nemico coi sei lati. Presuppone che il nemico
	 * stia FUORI dall'area, e che ogni vicino dell'area sia una cella della mappa (nessun lato filtrato).
	 */
	inline TArray<FArcCellWant> WantsForArcOver(const TArray<FRTCellId>& Area, const FRTCellId& Owner)
	{
		TArray<FArcCellWant> Wants;
		for (const FRTCellId& Cell : Area)
		{
			const uint8 Mask = RTAreaBorderTest::PerimeterOf(Area, Cell);
			if (Mask != 0)
			{
				Wants.Add({ Cell, Mask });
			}
		}
		Wants.Add({ Owner, RTAreaBorderTest::AllSides });
		return Wants;
	}

	/** I segmenti di `Color` che i due line batcher hanno ricevuto: l'arco non ne emette piu' (e' un'istanza). */
	inline int32 SegmentsInColor(const RTAreaBorderPlanningTest::FPlanningRig& Rig, const FColor& Color)
	{
		const FLinearColor Linear(Color);
		int32 Count = 0;
		for (const ULineBatchComponent* Batcher : { Rig.WorldLines, Rig.FrontLines })
		{
			for (const FBatchedLine& Line : Batcher->BatchedLines)
			{
				Count += Line.Color.Equals(Linear) ? 1 : 0;
			}
		}
		return Count;
	}

	/**
	 * Le famiglie mostrano ESATTAMENTE l'arco chiesto: una istanza per cella di `Wants`, nella famiglia davanti e nello strato
	 * `Base`, nel colore dell'arco (e non in quello della vista nella palette), coi lati luminosi attesi, nessun lato sottile,
	 * non tratteggiata. Dietro non c'e' niente, e di istanze non ce n'e' una in piu'. Le celle di `Wants` sono distinte.
	 */
	inline void ExpectArcShown(FAutomationTestBase& Test, const RTAreaBorderPlanningTest::FPlanningRig& Rig, const FString& What,
		const TArray<FArcCellWant>& Wants, const FColor& Color)
	{
		using namespace RTAreaBorderTest;

		const FLinearColor Expected = FLinearColor::FromSRGBColor(Color);
		Test.TestFalse(*FString::Printf(TEXT("%s: premessa, il colore dell'arco non e' quello della vista"), *What),
			SameColor(Expected, ColorOf(ERTOverlayMeaning::Vision)));

		for (const FArcCellWant& Want : Wants)
		{
			const FString Who = FString::Printf(TEXT("%s, su %s"), *What, *Want.Cell.ToString());
			const FRTAreaBorderInstance* Instance = FindInstance(Rig.Front->GetShown(), Want.Cell, ERTAreaBorderLayer::Base);
			if (!Test.TestNotNull(*FString::Printf(TEXT("%s: l'istanza c'e', nella famiglia davanti"), *Who), Instance))
			{
				continue;
			}
			Test.TestTrue(*FString::Printf(TEXT("%s: nel colore dell'arco"), *Who), SameColor(Instance->Color, Expected));
			TestMask(Test, FString::Printf(TEXT("%s: lati luminosi"), *Who), Instance->GlowMask, Want.GlowMask);
			TestMask(Test, FString::Printf(TEXT("%s: lati sottili"), *Who), Instance->ThinMask, 0);
			Test.TestFalse(*FString::Printf(TEXT("%s: non tratteggiata"), *Who), Instance->bDashed);
			Test.TestTrue(*FString::Printf(TEXT("%s: davanti alle unita'"), *Who), Instance->bFront);
		}
		Test.TestEqual(*FString::Printf(TEXT("%s: dietro non c'e' niente"), *What), Rig.Behind->GetShown().Num(), 0);
		Test.TestEqual(*FString::Printf(TEXT("%s: ne' una istanza in piu' ne' una in meno"), *What),
			Rig.Front->GetShown().Num(), Wants.Num());
	}
}

#endif // WITH_DEV_AUTOMATION_TESTS
