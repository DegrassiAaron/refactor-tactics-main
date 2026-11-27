#include "Misc/AutomationTest.h"
#include "Map/RTCellId.h"
#include "Map/Overlay/RTAreaBorderSlots.h"
#include "Map/Overlay/RTAreaBorderTypes.h"

#if WITH_DEV_AUTOMATION_TESTS

/**
 * La tabella "slot -> come si disegna" (#4192, spec §5.1). L'oracolo e' la tabella del piano, ricopiata qui riga per
 * riga e NON ricavata da `RequestFor`: una tabella che si confrontasse con se stessa non direbbe niente.
 */

namespace
{
	struct FAreaBorderSlotsTestRow
	{
		ERTAreaBorderSlot Slot;
		ERTAreaBorderMode Mode;
		ERTAreaBorderLayer Layer;
		bool bDashed;
	};

	const FAreaBorderSlotsTestRow AreaBorderSlotsTestTable[] = {
		{ ERTAreaBorderSlot::Reachable,        ERTAreaBorderMode::Perimeter,         ERTAreaBorderLayer::Base,   false },
		{ ERTAreaBorderSlot::OverBudget,       ERTAreaBorderMode::Perimeter,         ERTAreaBorderLayer::Base,   false },
		{ ERTAreaBorderSlot::Range,            ERTAreaBorderMode::Perimeter,         ERTAreaBorderLayer::Base,   false },
		{ ERTAreaBorderSlot::SkillFree,        ERTAreaBorderMode::Perimeter,         ERTAreaBorderLayer::Base,   false },
		{ ERTAreaBorderSlot::SkillBlocked,     ERTAreaBorderMode::Perimeter,         ERTAreaBorderLayer::Base,   false },
		{ ERTAreaBorderSlot::SkillUnverdicted, ERTAreaBorderMode::Perimeter,         ERTAreaBorderLayer::Base,   true  },
		{ ERTAreaBorderSlot::FocusNormal,      ERTAreaBorderMode::Perimeter,         ERTAreaBorderLayer::Base,   true  },
		{ ERTAreaBorderSlot::FocusRun,         ERTAreaBorderMode::Perimeter,         ERTAreaBorderLayer::Base,   true  },
		{ ERTAreaBorderSlot::Hit,              ERTAreaBorderMode::PerimeterAndCells, ERTAreaBorderLayer::Cells,  false },
		{ ERTAreaBorderSlot::AllyHit,          ERTAreaBorderMode::PerimeterAndCells, ERTAreaBorderLayer::Cells,  false },
		{ ERTAreaBorderSlot::PathCells,        ERTAreaBorderMode::EveryCell,         ERTAreaBorderLayer::Cells,  false },
		{ ERTAreaBorderSlot::AttackOrigin,     ERTAreaBorderMode::EveryCell,         ERTAreaBorderLayer::Cells,  false },
		{ ERTAreaBorderSlot::SightBlock,       ERTAreaBorderMode::EveryCell,         ERTAreaBorderLayer::Cells,  false },
		{ ERTAreaBorderSlot::Hover,            ERTAreaBorderMode::EveryCell,         ERTAreaBorderLayer::Cursor, false },
		{ ERTAreaBorderSlot::EnemyArc,         ERTAreaBorderMode::Perimeter,         ERTAreaBorderLayer::Base,   false },
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderSlotsTableMatchesTheSpecTest,
	"RefactorTactics.AreaBorder.Slots.TableMatchesTheSpec",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderSlotsTableMatchesTheSpecTest::RunTest(const FString&)
{
	// La tabella copre ogni slot una volta: uno slot nuovo senza riga e' un rosso qui, non una richiesta di default.
	constexpr int32 NumSlots = static_cast<int32>(ERTAreaBorderSlot::Count);
	TestEqual(TEXT("una riga per slot"), static_cast<int32>(UE_ARRAY_COUNT(AreaBorderSlotsTestTable)), NumSlots);
	for (int32 Slot = 0; Slot < NumSlots; ++Slot)
	{
		int32 Rows = 0;
		for (const FAreaBorderSlotsTestRow& Row : AreaBorderSlotsTestTable)
		{
			Rows += static_cast<int32>(Row.Slot) == Slot ? 1 : 0;
		}
		TestEqual(*FString::Printf(TEXT("lo slot %d ha una riga sola"), Slot), Rows, 1);
	}

	// Un'area qualunque, con un campo diverso dal default dove si puo': la richiesta la porta com'e'.
	FRTOverlayArea Area;
	Area.Cells = { FRTCellId(0, 0, 0), FRTCellId(1, 0, 0) };
	Area.Meaning = ERTOverlayMeaning::Attack;
	Area.Source = FName(TEXT("SlotsTest"));
	Area.Certainty = ERTOverlayCertainty::Predicted;

	for (const FAreaBorderSlotsTestRow& Row : AreaBorderSlotsTestTable)
	{
		const FString Who = FString::Printf(TEXT("slot %d"), static_cast<int32>(Row.Slot));
		const FRTAreaBorderRequest Request = RTAreaBorderSlots::RequestFor(Row.Slot, Area);

		TestTrue(*FString::Printf(TEXT("%s: il modo della tabella"), *Who), Request.Mode == Row.Mode);
		TestTrue(*FString::Printf(TEXT("%s: lo strato della tabella"), *Who), Request.Layer == Row.Layer);
		TestEqual(*FString::Printf(TEXT("%s: il tratteggio della tabella"), *Who), Request.bDashed, Row.bDashed);

		// Il resto e' l'area data, e nient'altro: colore e profondita' restano della palette, e nessuno slot e' un
		// tracciato finche' chi lo imposta non gli da' i lati (l'arco di vista).
		TestTrue(*FString::Printf(TEXT("%s: le celle dell'area"), *Who), Request.Area.Cells == Area.Cells);
		TestTrue(*FString::Printf(TEXT("%s: il significato dell'area"), *Who), Request.Area.Meaning == Area.Meaning);
		TestTrue(*FString::Printf(TEXT("%s: la fonte dell'area"), *Who), Request.Area.Source == Area.Source);
		TestTrue(*FString::Printf(TEXT("%s: la certezza dell'area"), *Who), Request.Area.Certainty == Area.Certainty);
		TestEqual(*FString::Printf(TEXT("%s: nessun lato dato"), *Who), Request.Edges.Num(), 0);
		TestFalse(*FString::Printf(TEXT("%s: nessun colore proprio"), *Who), Request.ColorOverride.IsSet());
		TestFalse(*FString::Printf(TEXT("%s: nessuna profondita' propria"), *Who), Request.FrontOverride.IsSet());
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
