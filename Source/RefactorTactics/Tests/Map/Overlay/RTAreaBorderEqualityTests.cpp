#include "Misc/AutomationTest.h"
#include "Map/RTCellId.h"
#include "Map/Overlay/RTAreaBorderTypes.h"

#if WITH_DEV_AUTOMATION_TESTS

/**
 * Le due uguaglianze che decidono se lo schermo si aggiorna (#4192): `FRTAreaBorderRequest::operator==` (il presentatore
 * ricompone solo se la richiesta di uno slot e' cambiata) e `FRTAreaBorderInstance::operator==` (riscrive solo la
 * famiglia la cui lista e' cambiata). Un campo che un confronto ignorasse e' un guasto SILENZIOSO: la stessa area che
 * cambia colore o strato e non si ridisegna.
 *
 * Senza mondo, un campo alla volta: due valori uguali sono uguali, e cambiando SOLO quel campo sono diversi, nei due
 * versi. Chi aggiunge un campo a uno dei due tipi deve aggiungerlo all'`operator==` E a questo elenco: l'elenco e'
 * l'unico posto in cui un campo dimenticato diventa un test rosso invece di un ridisegno che non arriva.
 */

namespace
{
	/** `Changed` e' `Base` con UNA sola cosa cambiata: devono risultare diversi, nei due versi. */
	template <typename TValue, typename TChange>
	void AreaBorderEqualityTestExpectDifferent(FAutomationTestBase& Test, const TValue& Base, const TCHAR* What, TChange&& Change)
	{
		TValue Changed = Base;
		Change(Changed);
		Test.TestFalse(*FString::Printf(TEXT("%s: cambiando solo questo, sono diverse"), What), Base == Changed);
		Test.TestFalse(*FString::Printf(TEXT("%s: e il confronto e' simmetrico"), What), Changed == Base);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderEqualityInstanceComparesEveryFieldTest,
	"RefactorTactics.AreaBorder.Equality.InstanceComparesEveryField",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderEqualityInstanceComparesEveryFieldTest::RunTest(const FString&)
{
	// Ogni campo a un valore che non e' quello di default: cambiarlo porta sempre a un valore diverso.
	FRTAreaBorderInstance Base;
	Base.Cell = FRTCellId(1, 2, 0);
	Base.Color = FLinearColor(0.2f, 0.4f, 0.6f, 1.f);
	Base.GlowMask = 5;
	Base.ThinMask = 9;
	Base.bDashed = true;
	Base.Layer = ERTAreaBorderLayer::Cells;
	Base.bFront = true;

	const FRTAreaBorderInstance Copy = Base;
	TestTrue(TEXT("una copia e' uguale"), Base == Copy);
	TestTrue(TEXT("e il confronto e' simmetrico"), Copy == Base);
	TestTrue(TEXT("due istanze di default sono uguali"), FRTAreaBorderInstance() == FRTAreaBorderInstance());

	// L'ELENCO: un campo per riga. Un campo nuovo di `FRTAreaBorderInstance` entra qui e nell'`operator==`.
	AreaBorderEqualityTestExpectDifferent(*this, Base, TEXT("Cell: la coordinata"),
		[](FRTAreaBorderInstance& I) { I.Cell = FRTCellId(2, 2, 0); });
	AreaBorderEqualityTestExpectDifferent(*this, Base, TEXT("Cell: il piano"),
		[](FRTAreaBorderInstance& I) { I.Cell = FRTCellId(1, 2, 1); });
	AreaBorderEqualityTestExpectDifferent(*this, Base, TEXT("Color: il rosso"),
		[](FRTAreaBorderInstance& I) { I.Color.R += 0.01f; });
	AreaBorderEqualityTestExpectDifferent(*this, Base, TEXT("Color: l'alfa"),
		[](FRTAreaBorderInstance& I) { I.Color.A = 0.5f; });
	// Il colore e' ESATTO: una tolleranza nasconderebbe solo un colore cambiato davvero.
	AreaBorderEqualityTestExpectDifferent(*this, Base, TEXT("Color: un soffio"),
		[](FRTAreaBorderInstance& I) { I.Color.B += 1.e-4f; });
	AreaBorderEqualityTestExpectDifferent(*this, Base, TEXT("GlowMask"),
		[](FRTAreaBorderInstance& I) { I.GlowMask = 4; });
	AreaBorderEqualityTestExpectDifferent(*this, Base, TEXT("ThinMask"),
		[](FRTAreaBorderInstance& I) { I.ThinMask = 8; });
	AreaBorderEqualityTestExpectDifferent(*this, Base, TEXT("bDashed"),
		[](FRTAreaBorderInstance& I) { I.bDashed = false; });
	AreaBorderEqualityTestExpectDifferent(*this, Base, TEXT("Layer"),
		[](FRTAreaBorderInstance& I) { I.Layer = ERTAreaBorderLayer::Cursor; });
	AreaBorderEqualityTestExpectDifferent(*this, Base, TEXT("bFront"),
		[](FRTAreaBorderInstance& I) { I.bFront = false; });
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderEqualityRequestComparesEveryFieldTest,
	"RefactorTactics.AreaBorder.Equality.RequestComparesEveryField",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderEqualityRequestComparesEveryFieldTest::RunTest(const FString&)
{
	const FRTCellId A(0, 0, 0);
	const FRTCellId B(1, 0, 0);

	// Ogni campo a un valore che non e' quello di default, i due `TOptional` valorizzati.
	FRTAreaBorderRequest Base;
	Base.Area.Cells = { A, B };
	Base.Area.Meaning = ERTOverlayMeaning::Hover;
	Base.Area.Source = FName(TEXT("Prova"));
	Base.Area.Certainty = ERTOverlayCertainty::Predicted;
	Base.Mode = ERTAreaBorderMode::PerimeterAndCells;
	Base.Layer = ERTAreaBorderLayer::Cursor;
	Base.bDashed = true;
	Base.Edges = { FRTExposedEdge(A, ERTHexDirection::E), FRTExposedEdge(B, ERTHexDirection::W) };
	Base.ColorOverride = FColor(1, 2, 3, 255);
	Base.FrontOverride = true;

	const FRTAreaBorderRequest Copy = Base;
	TestTrue(TEXT("una copia e' uguale"), Base == Copy);
	TestTrue(TEXT("e il confronto e' simmetrico"), Copy == Base);
	TestTrue(TEXT("due richieste di default sono uguali"), FRTAreaBorderRequest() == FRTAreaBorderRequest());

	// L'ELENCO: un campo per riga. Un campo nuovo di `FRTAreaBorderRequest` (o di `FRTOverlayArea`, che la richiesta
	// avvolge) entra qui e nell'`operator==`.
	AreaBorderEqualityTestExpectDifferent(*this, Base, TEXT("Area.Cells: una cella diversa"),
		[](FRTAreaBorderRequest& R) { R.Area.Cells[0] = FRTCellId(5, 5, 0); });
	AreaBorderEqualityTestExpectDifferent(*this, Base, TEXT("Area.Cells: una cella in meno"),
		[](FRTAreaBorderRequest& R) { R.Area.Cells.RemoveAt(1); });
	AreaBorderEqualityTestExpectDifferent(*this, Base, TEXT("Area.Cells: una cella in piu"),
		[](FRTAreaBorderRequest& R) { R.Area.Cells.Add(FRTCellId(5, 5, 0)); });
	AreaBorderEqualityTestExpectDifferent(*this, Base, TEXT("Area.Cells: le stesse in un altro ordine"),
		[](FRTAreaBorderRequest& R) { R.Area.Cells.Swap(0, 1); });
	AreaBorderEqualityTestExpectDifferent(*this, Base, TEXT("Area.Meaning"),
		[](FRTAreaBorderRequest& R) { R.Area.Meaning = ERTOverlayMeaning::Movement; });
	AreaBorderEqualityTestExpectDifferent(*this, Base, TEXT("Area.Source"),
		[](FRTAreaBorderRequest& R) { R.Area.Source = FName(TEXT("Altra")); });
	AreaBorderEqualityTestExpectDifferent(*this, Base, TEXT("Area.Certainty"),
		[](FRTAreaBorderRequest& R) { R.Area.Certainty = ERTOverlayCertainty::Uncertain; });
	AreaBorderEqualityTestExpectDifferent(*this, Base, TEXT("Mode"),
		[](FRTAreaBorderRequest& R) { R.Mode = ERTAreaBorderMode::Perimeter; });
	AreaBorderEqualityTestExpectDifferent(*this, Base, TEXT("Layer"),
		[](FRTAreaBorderRequest& R) { R.Layer = ERTAreaBorderLayer::Base; });
	AreaBorderEqualityTestExpectDifferent(*this, Base, TEXT("bDashed"),
		[](FRTAreaBorderRequest& R) { R.bDashed = false; });
	AreaBorderEqualityTestExpectDifferent(*this, Base, TEXT("Edges: un lato diverso"),
		[&A](FRTAreaBorderRequest& R) { R.Edges[0] = FRTExposedEdge(A, ERTHexDirection::NE); });
	AreaBorderEqualityTestExpectDifferent(*this, Base, TEXT("Edges: un lato in meno"),
		[](FRTAreaBorderRequest& R) { R.Edges.RemoveAt(1); });
	AreaBorderEqualityTestExpectDifferent(*this, Base, TEXT("Edges: gli stessi in un altro ordine"),
		[](FRTAreaBorderRequest& R) { R.Edges.Swap(0, 1); });
	AreaBorderEqualityTestExpectDifferent(*this, Base, TEXT("ColorOverride: un altro colore"),
		[](FRTAreaBorderRequest& R) { R.ColorOverride = FColor(1, 2, 4, 255); });
	AreaBorderEqualityTestExpectDifferent(*this, Base, TEXT("ColorOverride: tolto"),
		[](FRTAreaBorderRequest& R) { R.ColorOverride.Reset(); });
	AreaBorderEqualityTestExpectDifferent(*this, Base, TEXT("FrontOverride: l'altro valore"),
		[](FRTAreaBorderRequest& R) { R.FrontOverride = false; });
	AreaBorderEqualityTestExpectDifferent(*this, Base, TEXT("FrontOverride: tolto"),
		[](FRTAreaBorderRequest& R) { R.FrontOverride.Reset(); });

	// Il verso opposto per i due opzionali: assenti in una, presenti nell'altra.
	FRTAreaBorderRequest Bare = Base;
	Bare.ColorOverride.Reset();
	Bare.FrontOverride.Reset();
	AreaBorderEqualityTestExpectDifferent(*this, Bare, TEXT("ColorOverride: assente contro valorizzato"),
		[](FRTAreaBorderRequest& R) { R.ColorOverride = FColor(0, 0, 0, 255); });
	AreaBorderEqualityTestExpectDifferent(*this, Bare, TEXT("FrontOverride: assente contro valorizzato"),
		[](FRTAreaBorderRequest& R) { R.FrontOverride = false; });
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
