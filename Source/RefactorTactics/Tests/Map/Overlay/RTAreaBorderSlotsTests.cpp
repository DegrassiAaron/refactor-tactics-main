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

		/**
		 * La riga impone la profondita' DIETRO le unita' (`FrontOverride = false`); altrimenti non ne impone nessuna e la
		 * prende la palette. Scritto a mano nella tabella, non letto dalla palette: sono le tre portate in hover, che oggi si
		 * disegnano alla profondita' del mondo.
		 */
		bool bForcedBehind;
	};

	const FAreaBorderSlotsTestRow AreaBorderSlotsTestTable[] = {
		{ ERTAreaBorderSlot::Reachable,        ERTAreaBorderMode::Perimeter,         ERTAreaBorderLayer::Base,   false, false },
		{ ERTAreaBorderSlot::OverBudget,       ERTAreaBorderMode::Perimeter,         ERTAreaBorderLayer::Base,   false, false },
		{ ERTAreaBorderSlot::Range,            ERTAreaBorderMode::Perimeter,         ERTAreaBorderLayer::Base,   false, false },
		{ ERTAreaBorderSlot::SkillFree,        ERTAreaBorderMode::Perimeter,         ERTAreaBorderLayer::Base,   false, true  },
		{ ERTAreaBorderSlot::SkillBlocked,     ERTAreaBorderMode::Perimeter,         ERTAreaBorderLayer::Base,   false, true  },
		{ ERTAreaBorderSlot::SkillUnverdicted, ERTAreaBorderMode::Perimeter,         ERTAreaBorderLayer::Base,   true,  true  },
		{ ERTAreaBorderSlot::FocusNormal,      ERTAreaBorderMode::Perimeter,         ERTAreaBorderLayer::Base,   true,  false },
		{ ERTAreaBorderSlot::FocusRun,         ERTAreaBorderMode::Perimeter,         ERTAreaBorderLayer::Base,   true,  false },
		{ ERTAreaBorderSlot::Hit,              ERTAreaBorderMode::PerimeterAndCells, ERTAreaBorderLayer::Cells,  false, false },
		{ ERTAreaBorderSlot::AllyHit,          ERTAreaBorderMode::PerimeterAndCells, ERTAreaBorderLayer::Cells,  false, false },
		{ ERTAreaBorderSlot::PathCells,        ERTAreaBorderMode::EveryCell,         ERTAreaBorderLayer::Cells,  false, false },
		// L'origine e' a lati luminosi e non sottili (Ruling 17): fra due segni della stessa geometria 70 punti RGB non bastano.
		{ ERTAreaBorderSlot::AttackOrigin,     ERTAreaBorderMode::Perimeter,         ERTAreaBorderLayer::Cursor, false, false },
		{ ERTAreaBorderSlot::SightBlock,       ERTAreaBorderMode::EveryCell,         ERTAreaBorderLayer::Cells,  false, false },
		{ ERTAreaBorderSlot::Hover,            ERTAreaBorderMode::EveryCell,         ERTAreaBorderLayer::Cursor, false, false },
		{ ERTAreaBorderSlot::EnemyArc,         ERTAreaBorderMode::Perimeter,         ERTAreaBorderLayer::Base,   false, false },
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

		// Il resto e' l'area data, e nient'altro: il colore resta della palette, la profondita' pure salvo le tre portate, e
		// nessuno slot e' un tracciato finche' chi lo imposta non gli da' i lati (l'arco di vista).
		TestTrue(*FString::Printf(TEXT("%s: le celle dell'area"), *Who), Request.Area.Cells == Area.Cells);
		TestTrue(*FString::Printf(TEXT("%s: il significato dell'area"), *Who), Request.Area.Meaning == Area.Meaning);
		TestTrue(*FString::Printf(TEXT("%s: la fonte dell'area"), *Who), Request.Area.Source == Area.Source);
		TestTrue(*FString::Printf(TEXT("%s: la certezza dell'area"), *Who), Request.Area.Certainty == Area.Certainty);
		TestEqual(*FString::Printf(TEXT("%s: nessun lato dato"), *Who), Request.Edges.Num(), 0);
		TestFalse(*FString::Printf(TEXT("%s: nessun colore proprio"), *Who), Request.ColorOverride.IsSet());
		// La profondita': propria e DIETRO le unita' per le tre portate in hover, nessuna per gli altri (la prende la palette).
		TestEqual(*FString::Printf(TEXT("%s: la profondita' propria c'e' solo se la tabella la impone"), *Who),
			Request.FrontOverride.IsSet(), Row.bForcedBehind);
		if (Row.bForcedBehind && Request.FrontOverride.IsSet())
		{
			TestFalse(*FString::Printf(TEXT("%s: e' dietro le unita'"), *Who), Request.FrontOverride.GetValue());
		}
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
