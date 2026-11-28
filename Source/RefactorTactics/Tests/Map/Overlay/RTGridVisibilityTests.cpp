#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/World.h"
#include "Map/Actor/RTHexMapActor.h"
#include "Map/Actor/RTLayerPresentation.h"
#include "Map/Overlay/RTGridVisibility.h"
#include "Map/RTHexMapAsset.h"
#include "Perception/RTTeamKnowledge.h"
#include "Perception/Veil/RTVeilTransition.h"
#include "Tests/Shared/RTWorldFixtures.h"
#include "Turn/Format/RTMatchSetupLibrary.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	/** Nomi con prefisso `Gv`: in unity build i test condividono la TU. */
	ARTHexMapActor* GvMakeBoard(UWorld* World, int32 Radius)
	{
		ARTHexMapActor* HexMap = World->SpawnActor<ARTHexMapActor>();
		if (HexMap)
		{
			HexMap->MapAsset = URTMatchSetupLibrary::MakeFlatArena(GetTransientPackage(), Radius);
			HexMap->RebuildInstances();
		}
		return HexMap;
	}

	UInstancedStaticMeshComponent* GvRing(const ARTHexMapActor* HexMap)
	{
		TInlineComponentArray<UInstancedStaticMeshComponent*> Tutte;
		HexMap->GetComponents(Tutte);
		for (UInstancedStaticMeshComponent* C : Tutte)
		{
			if (C && C->GetName() == TEXT("CellBorders"))
			{
				return C;
			}
		}
		return nullptr;
	}

	TArray<FRTCellId> GvAllCells(const ARTHexMapActor& HexMap)
	{
		TArray<FRTCellId> Out;
		for (int32 I = 0; I < HexMap.NumInstanceCells(); ++I)
		{
			Out.Add(HexMap.CellForInstance(I));
		}
		return Out;
	}

	FRTTeamKnowledge GvKnowledge(const TArray<FRTCellId>& Visible, const TArray<FRTCellId>& Explored)
	{
		FRTTeamKnowledge K;
		K.Version = FRTTeamKnowledge::CurrentVersion;
		K.TeamId = 0;
		K.TurnNumber = 1;
		K.VisibleCells = Visible;
		K.ExploredCells = Explored;
		return K;
	}

	/** L'istanza dell'anello di una cella: disco e anello sono uno-a-uno, e il test lo verifica prima di usarlo. */
	int32 GvInstanceOf(const ARTHexMapActor& HexMap, const FRTCellId& Cell)
	{
		for (int32 I = 0; I < HexMap.NumInstanceCells(); ++I)
		{
			if (HexMap.CellForInstance(I) == Cell)
			{
				return I;
			}
		}
		return INDEX_NONE;
	}

	/** Il canale `Channel` dell'anello di `Cell`, o -999 se non c'e': un valore che nessuna maschera ha. */
	float GvChannel(const ARTHexMapActor& HexMap, const FRTCellId& Cell, int32 Channel)
	{
		const UInstancedStaticMeshComponent* Anelli = GvRing(&HexMap);
		const int32 I = GvInstanceOf(HexMap, Cell);
		const int32 Indice = I * (Anelli ? Anelli->NumCustomDataFloats : 0) + Channel;
		return (Anelli && I != INDEX_NONE && Anelli->PerInstanceSMCustomData.IsValidIndex(Indice))
			? Anelli->PerInstanceSMCustomData[Indice] : -999.f;
	}

	/** Il canale 3, la maschera dell'anello. */
	float GvMask(const ARTHexMapActor& HexMap, const FRTCellId& Cell)
	{
		return GvChannel(HexMap, Cell, RTLayerPresentation::FirstChannel);
	}

	bool GvIsDrawn(const UInstancedStaticMeshComponent* C, int32 I)
	{
		FTransform Xf;
		return C && C->GetInstanceTransform(I, Xf, /*bWorldSpace=*/ true) && !Xf.GetScale3D().IsNearlyZero();
	}
}

/**
 * La maschera dell'anello della griglia (#4192). L'oracolo e' scritto qui a mano, cella per cella, e non ricavato dalla
 * funzione: una funzione confrontata con se stessa non direbbe niente. Ogni riga e' un caso che una scorciatoia
 * sbagliata fa cadere: ignorare il velo, ignorare il tasto, non chiudere il fattore nell'intervallo.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTGridRingMaskFollowsVeilAndKeyTest,
	"RefactorTactics.Grid.RingMaskFollowsVeilObservationAndKey",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTGridRingMaskFollowsVeilAndKeyTest::RunTest(const FString&)
{
	// Senza velo la griglia e' accesa (canale 3 a zero) qualunque sia il fattore: la board non ha celle in vista.
	for (const float Fattore : { -1.f, 0.f, 0.5f, 1.f, 2.f })
	{
		TestEqual(*FString::Printf(TEXT("senza velo il fattore %.1f non spegne la griglia"), Fattore),
			RTGridVisibility::RingMaskFor(false, Fattore, false), 0.f);
		TestEqual(*FString::Printf(TEXT("senza velo, tasto tenuto, fattore %.1f: accesa"), Fattore),
			RTGridVisibility::RingMaskFor(false, Fattore, true), 0.f);
	}

	// Con il velo la cella in vista e' spenta, la ricordata accesa, e in mezzo la dissolvenza.
	TestEqual(TEXT("velata, in vista: l'anello e' nascosto"), RTGridVisibility::RingMaskFor(true, 1.f, false), 1.f);
	TestEqual(TEXT("velata, ricordata: l'anello si vede"), RTGridVisibility::RingMaskFor(true, 0.f, false), 0.f);
	TestEqual(TEXT("velata, a meta' dissolvenza: a meta'"), RTGridVisibility::RingMaskFor(true, 0.5f, false), 0.5f);

	// Il tasto tenuto accende ovunque, in vista o ricordata o a meta' della dissolvenza.
	TestEqual(TEXT("tasto tenuto, in vista: l'anello si vede"), RTGridVisibility::RingMaskFor(true, 1.f, true), 0.f);
	TestEqual(TEXT("tasto tenuto, ricordata: l'anello si vede"), RTGridVisibility::RingMaskFor(true, 0.f, true), 0.f);
	TestEqual(TEXT("tasto tenuto, a meta' dissolvenza: l'anello si vede"), RTGridVisibility::RingMaskFor(true, 0.5f, true), 0.f);

	// Un fattore fuori intervallo si chiude in [0, 1]: il canale e' una trasparenza, non un numero libero.
	TestEqual(TEXT("velata, fattore sopra 1: chiuso a 1"), RTGridVisibility::RingMaskFor(true, 2.5f, false), 1.f);
	TestEqual(TEXT("velata, fattore sotto 0: chiuso a 0"), RTGridVisibility::RingMaskFor(true, -0.5f, false), 0.f);
	return true;
}

/**
 * Sotto un velo che osserva tutte le celle la griglia e' spenta ovunque, e il tasto la riaccende ovunque.
 *
 * 🔑 Gli anelli restano disegnati (scala piena) e coprono ogni cella: la griglia spenta e' la TRASPARENZA dell'istanza
 * (canale 3), non l'assenza dell'istanza, perche' il terreno ricordato la porta come pianta e il tasto la riaccende.
 *
 * Una board mai velata ha la griglia accesa, e una ricostruzione la rimette accesa finche' il velo non ripassa: il fattore
 * che il velo scrive nasce a `-1` e si svuota a ogni ricostruzione, cioe' «cella non ancora giudicata».
 *
 * ⚠️ Il tasto tenuto vale anche per un velo che cambia: una cella che torna in vista (scatto) e una che sfuma (passo
 * della dissolvenza) restano accese finche' il tasto e' giu', e al rilascio seguono il velo.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTGridRingIsMaskedUnderAVeilTest,
	"RefactorTactics.HexMapActor.GridRingIsMaskedOnObservedCellsUnderAVeil",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTGridRingIsMaskedUnderAVeilTest::RunTest(const FString&)
{
	UWorld* World = RTWorldFixtures::MakeWorld();
	if (!TestNotNull(TEXT("mondo di prova"), World)) { return false; }
	ON_SCOPE_EXIT{ RTWorldFixtures::DestroyWorld(World); };

	ARTHexMapActor* HexMap = GvMakeBoard(World, 2); // 19 celle
	const UInstancedStaticMeshComponent* Anelli = HexMap ? GvRing(HexMap) : nullptr;
	if (!TestNotNull(TEXT("board con la griglia"), Anelli)) { return false; }
	const TArray<FRTCellId> Tutte = GvAllCells(*HexMap);
	if (!TestEqual(TEXT("premessa: un anello per cella"), Anelli->GetInstanceCount(), Tutte.Num())
		|| !TestEqual(TEXT("premessa: la board di prova ha diciannove celle"), Tutte.Num(), 19))
	{
		return false;
	}
	const FRTCellId A(0, 0, 0);
	const FRTCellId B(1, 0, 0);
	const FRTCellId C(2, 0, 0);

	// 1. Una board mai velata: nessuna cella in vista o ricordata, la griglia resta accesa, e il tasto non cambia niente.
	TestFalse(TEXT("il tasto nasce rilasciato"), HexMap->IsGridShownEverywhere());
	for (const bool bTasto : { false, true, false })
	{
		HexMap->SetGridShownEverywhere(bTasto);
		TestTrue(TEXT("il getter dice cio' che e' stato impostato"), HexMap->IsGridShownEverywhere() == bTasto);
		for (const FRTCellId& Cella : Tutte)
		{
			TestEqual(*FString::Printf(TEXT("senza velo, tasto %d: la griglia e' accesa (%d,%d)"), bTasto ? 1 : 0, Cella.X, Cella.Y),
				GvMask(*HexMap, Cella), 0.f);
		}
	}

	// 2. Un velo che osserva tutte le celle: gli anelli ci sono ancora tutti, disegnati, e la maschera li nasconde.
	HexMap->ApplyKnowledgeVeil(GvKnowledge(Tutte, Tutte));
	TestEqual(TEXT("gli anelli coprono ancora ogni cella"), Anelli->GetInstanceCount(), Tutte.Num());
	int32 Nascosti = 0;
	int32 Disegnati = 0;
	for (int32 I = 0; I < Anelli->GetInstanceCount(); ++I)
	{
		Disegnati += GvIsDrawn(Anelli, I) ? 1 : 0;
		Nascosti += FMath::IsNearlyEqual(GvMask(*HexMap, HexMap->CellForInstance(I)), 1.f) ? 1 : 0;
	}
	TestEqual(TEXT("ogni anello e' ancora disegnato"), Disegnati, Tutte.Num());
	TestEqual(TEXT("e ha il canale 3 a uno: la griglia e' spenta sulle celle in vista"), Nascosti, Tutte.Num());

	// 3. Il tasto la accende ovunque, e rilasciato la spegne di nuovo.
	HexMap->SetGridShownEverywhere(true);
	TestTrue(TEXT("il tasto e' tenuto"), HexMap->IsGridShownEverywhere());
	int32 Accesi = 0;
	for (const FRTCellId& Cella : Tutte)
	{
		Accesi += FMath::IsNearlyEqual(GvMask(*HexMap, Cella), 0.f) ? 1 : 0;
	}
	TestEqual(TEXT("tasto tenuto: il canale 3 e' zero su ogni anello"), Accesi, Tutte.Num());
	TestEqual(TEXT("e gli anelli sono gli stessi"), Anelli->GetInstanceCount(), Tutte.Num());
	// A valore invariato il tasto non riscrive niente (ne' segna sporca la famiglia): un anello guastato a mano resta com'e'...
	GvRing(HexMap)->SetCustomDataValue(GvInstanceOf(*HexMap, A), RTLayerPresentation::FirstChannel, 0.5f, /*bMarkRenderStateDirty=*/ false);
	HexMap->SetGridShownEverywhere(true);
	TestEqual(TEXT("tasto ripetuto a valore invariato: l'anello guastato non e' riscritto"), GvMask(*HexMap, A), 0.5f);
	// ...e il rilascio, che cambia il valore, riscrive tutti: anche quello guastato torna a uno (controllo qui sotto).
	HexMap->SetGridShownEverywhere(false);
	Nascosti = 0;
	for (const FRTCellId& Cella : Tutte)
	{
		Nascosti += FMath::IsNearlyEqual(GvMask(*HexMap, Cella), 1.f) ? 1 : 0;
	}
	TestEqual(TEXT("tasto rilasciato: il canale 3 torna a uno su ogni anello"), Nascosti, Tutte.Num());

	// 4. Una ricostruzione: le istanze rinascono non giudicate dal velo, quindi con la griglia accesa; il velo che ripassa le spegne.
	HexMap->RebuildInstances();
	TestEqual(TEXT("dopo la ricostruzione gli anelli coprono ogni cella"), Anelli->GetInstanceCount(), Tutte.Num());
	Accesi = 0;
	for (const FRTCellId& Cella : Tutte)
	{
		Accesi += FMath::IsNearlyEqual(GvMask(*HexMap, Cella), 0.f) ? 1 : 0;
	}
	TestEqual(TEXT("ricostruita e non ancora velata: la griglia e' accesa"), Accesi, Tutte.Num());
	HexMap->ApplyKnowledgeVeil(GvKnowledge(Tutte, Tutte));
	Nascosti = 0;
	for (const FRTCellId& Cella : Tutte)
	{
		Nascosti += FMath::IsNearlyEqual(GvMask(*HexMap, Cella), 1.f) ? 1 : 0;
	}
	TestEqual(TEXT("dopo la ricostruzione, velata: lo stesso di prima, canale 3 a uno"), Nascosti, Tutte.Num());

	// 5. Il tasto tenuto mentre il velo cambia. Prima: A in vista, B ricordata, C mai vista. Poi tutte e tre in vista, a tasto giu'.
	HexMap->ApplyKnowledgeVeil(GvKnowledge({ A }, { A, B }));
	FRTVeilTransitionParams Tempi;
	Tempi.RevealSeconds = 0.4f;
	Tempi.HideSeconds = 0.4f;
	HexMap->SetVeilTransitionParams(Tempi);
	static_cast<AActor*>(HexMap)->Tick(10.f); // il velo di prima, a regime
	TestEqual(TEXT("premessa: A in vista, spenta"), GvMask(*HexMap, A), 1.f);
	TestEqual(TEXT("premessa: B ricordata, accesa"), GvMask(*HexMap, B), 0.f);
	TestFalse(TEXT("premessa: C fuori dalla conoscenza, l'anello non si disegna"), GvIsDrawn(Anelli, GvInstanceOf(*HexMap, C)));

	HexMap->SetGridShownEverywhere(true);
	TestFalse(TEXT("il tasto non rivela il terreno che la squadra non conosce: l'anello di C resta non disegnato"),
		GvIsDrawn(Anelli, GvInstanceOf(*HexMap, C)));
	HexMap->ApplyKnowledgeVeil(GvKnowledge({ A, B, C }, { A, B, C }));
	TestEqual(TEXT("tasto giu', C appena rivelata (scatto del velo): accesa"), GvMask(*HexMap, C), 0.f);
	static_cast<AActor*>(HexMap)->Tick(0.1f);
	TestEqual(TEXT("tasto giu', B a meta' dissolvenza: accesa"), GvMask(*HexMap, B), 0.f);
	static_cast<AActor*>(HexMap)->Tick(10.f);
	TestEqual(TEXT("tasto giu', B arrivata in vista: accesa"), GvMask(*HexMap, B), 0.f);
	TestEqual(TEXT("tasto giu', A: accesa"), GvMask(*HexMap, A), 0.f);

	HexMap->SetGridShownEverywhere(false);
	TestEqual(TEXT("rilasciato, A segue il velo: spenta"), GvMask(*HexMap, A), 1.f);
	TestEqual(TEXT("rilasciato, B segue il velo, ora in vista: spenta"), GvMask(*HexMap, B), 1.f);
	TestEqual(TEXT("rilasciato, C segue il velo, ora in vista: spenta"), GvMask(*HexMap, C), 1.f);
	return true;
}

/**
 * La maschera segue la dissolvenza del velo, in tutti e due i versi, e non solo ai due estremi.
 *
 * Due momenti diversi la scrivono: lo scatto del velo (prima scrittura di ogni cella, e ogni passaggio che non sfuma) e il
 * passo della dissolvenza (cio' che si muove fra osservata e ricordata). Il controllo e' sui valori in mezzo: un passo che
 * non scrivesse lascerebbe la maschera dov'era mentre la cella cambia stato.
 *
 * ⚠️ Il controllo positivo e' il primo: subito dopo il velo che toglie A dalla vista la maschera e' ancora quella
 * dell'osservata, perche' la dissolvenza non e' partita.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTGridRingMaskDissolvesTest,
	"RefactorTactics.HexMapActor.GridRingMaskDissolvesWithTheVeilInBothDirections",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTGridRingMaskDissolvesTest::RunTest(const FString&)
{
	UWorld* World = RTWorldFixtures::MakeWorld();
	if (!TestNotNull(TEXT("mondo di prova"), World)) { return false; }
	ON_SCOPE_EXIT{ RTWorldFixtures::DestroyWorld(World); };

	ARTHexMapActor* HexMap = GvMakeBoard(World, 3);
	const FRTCellId A(0, 0, 0);
	const FRTCellId B(1, 0, 0);
	const FRTCellId Mai(3, 0, 0);
	if (!TestTrue(TEXT("premessa: le tre celle hanno un anello"),
		HexMap && GvInstanceOf(*HexMap, A) != INDEX_NONE && GvInstanceOf(*HexMap, B) != INDEX_NONE
		&& GvInstanceOf(*HexMap, Mai) != INDEX_NONE))
	{
		return false;
	}
	FRTVeilTransitionParams Tempi;
	Tempi.RevealSeconds = 0.4f;
	Tempi.HideSeconds = 0.4f;
	HexMap->SetVeilTransitionParams(Tempi);
	const auto InMezzo = [](float Maschera) { return Maschera > 0.001f && Maschera < 0.999f; };
	const UInstancedStaticMeshComponent* Anelli = GvRing(HexMap);
	const int32 IMai = GvInstanceOf(*HexMap, Mai);

	// Lo scatto: la prima stesura scrive la maschera di ogni cella senza dissolvenza.
	HexMap->ApplyKnowledgeVeil(GvKnowledge({ A }, { A, B }));
	TestEqual(TEXT("scatto: la cella in vista ha la griglia spenta"), GvMask(*HexMap, A), 1.f);
	TestEqual(TEXT("scatto: la cella ricordata ha la griglia accesa"), GvMask(*HexMap, B), 0.f);
	// La maschera non rivela cio' che il velo nasconde: una cella mai vista non disegna l'anello, qualunque sia la sua maschera.
	TestFalse(TEXT("scatto: la cella mai vista non disegna l'anello"), GvIsDrawn(Anelli, IMai));

	// Esce dalla vista: la griglia si accende sfumando.
	HexMap->ApplyKnowledgeVeil(GvKnowledge({ B }, { A, B }));
	TestTrue(TEXT("si apre una dissolvenza"), HexMap->GetVeilCellsInTransition() > 0);
	TestEqual(TEXT("subito dopo il velo, A ha ancora la griglia spenta"), GvMask(*HexMap, A), 1.f);
	TestEqual(TEXT("e B, che entra in vista, ha ancora la griglia accesa"), GvMask(*HexMap, B), 0.f);
	static_cast<AActor*>(HexMap)->Tick(0.1f);
	TestTrue(*FString::Printf(TEXT("a meta' strada A e' fra spenta e accesa (%.3f)"), GvMask(*HexMap, A)), InMezzo(GvMask(*HexMap, A)));
	TestTrue(*FString::Printf(TEXT("a meta' strada B e' fra accesa e spenta (%.3f)"), GvMask(*HexMap, B)), InMezzo(GvMask(*HexMap, B)));
	static_cast<AActor*>(HexMap)->Tick(10.f);
	TestEqual(TEXT("alla fine nessuna istanza e' piu' in movimento"), HexMap->GetVeilCellsInTransition(), 0);
	TestEqual(TEXT("A, ricordata, ha la griglia accesa"), GvMask(*HexMap, A), 0.f);
	TestEqual(TEXT("B, in vista, ha la griglia spenta"), GvMask(*HexMap, B), 1.f);
	TestFalse(TEXT("a regime la cella mai vista non disegna ancora l'anello"), GvIsDrawn(Anelli, IMai));

	// E al contrario: rivista, la griglia si spegne sfumando.
	HexMap->ApplyKnowledgeVeil(GvKnowledge({ A }, { A, B }));
	TestEqual(TEXT("rivista, subito dopo il velo, A ha ancora la griglia accesa"), GvMask(*HexMap, A), 0.f);
	TestEqual(TEXT("e B, che esce dalla vista, ancora spenta"), GvMask(*HexMap, B), 1.f);
	static_cast<AActor*>(HexMap)->Tick(0.1f);
	TestTrue(*FString::Printf(TEXT("rivista, a meta' strada A e' fra accesa e spenta (%.3f)"), GvMask(*HexMap, A)), InMezzo(GvMask(*HexMap, A)));
	TestTrue(*FString::Printf(TEXT("e B fra spenta e accesa (%.3f)"), GvMask(*HexMap, B)), InMezzo(GvMask(*HexMap, B)));
	static_cast<AActor*>(HexMap)->Tick(10.f);
	TestEqual(TEXT("rivista, alla fine A ha la griglia spenta"), GvMask(*HexMap, A), 1.f);
	TestEqual(TEXT("e B, ricordata, accesa"), GvMask(*HexMap, B), 0.f);
	TestFalse(TEXT("rivista A e uscita B, la cella mai vista non disegna ancora l'anello"), GvIsDrawn(Anelli, IMai));
	return true;
}

/**
 * La presentazione dei piani riscrive la maschera col velo, e lascia a zero gli altri due canali del trattamento.
 *
 * ⚠️ Il canale 3 dei bordi e' della maschera della griglia, non del trattamento dei piani (che i bordi non ricevono, D-508):
 * il 4 e il 5 restano a zero. Si guasta a mano il canale 3 (e il 4 e il 5) prima di ogni riapplicazione, perche' la
 * maschera non puo' sopravvivere per inerzia: deve essere riscritta da chi riapplica.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTGridRingMaskLayerPresentationTest,
	"RefactorTactics.HexMapActor.GridRingMaskIsRewrittenByTheLayerPresentation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTGridRingMaskLayerPresentationTest::RunTest(const FString&)
{
	UWorld* World = RTWorldFixtures::MakeWorld();
	if (!TestNotNull(TEXT("mondo di prova"), World)) { return false; }
	ON_SCOPE_EXIT{ RTWorldFixtures::DestroyWorld(World); };

	ARTHexMapActor* HexMap = GvMakeBoard(World, 2);
	UInstancedStaticMeshComponent* Anelli = HexMap ? GvRing(HexMap) : nullptr;
	const FRTCellId A(0, 0, 0);
	const FRTCellId B(1, 0, 0);
	if (!TestTrue(TEXT("premessa: gli anelli e le due celle"),
		Anelli && GvInstanceOf(*HexMap, A) != INDEX_NONE && GvInstanceOf(*HexMap, B) != INDEX_NONE))
	{
		return false;
	}
	HexMap->ApplyKnowledgeVeil(GvKnowledge({ A }, { A, B }));

	const int32 Primo = RTLayerPresentation::FirstChannel;
	const auto Guasta = [&]()
	{
		for (const FRTCellId& Cella : { A, B })
		{
			for (int32 C = Primo; C < RTLayerPresentation::NumCustomDataFloats; ++C)
			{
				Anelli->SetCustomDataValue(GvInstanceOf(*HexMap, Cella), C, 0.5f, /*bMarkRenderStateDirty=*/ false);
			}
		}
	};

	Guasta();
	TestTrue(TEXT("la presentazione dei piani si applica"), HexMap->SyncActiveLayerPresentation(0));
	TestEqual(TEXT("A, in vista: la maschera e' riscritta a uno"), GvMask(*HexMap, A), 1.f);
	TestEqual(TEXT("B, ricordata: la maschera e' riscritta a zero"), GvMask(*HexMap, B), 0.f);
	for (const FRTCellId& Cella : { A, B })
	{
		TestEqual(TEXT("il canale 4 dei bordi resta a zero"), GvChannel(*HexMap, Cella, Primo + 1), 0.f);
		TestEqual(TEXT("il canale 5 dei bordi resta a zero"), GvChannel(*HexMap, Cella, Primo + 2), 0.f);
	}
	// Il colore non e' di questo lavoro: B resta nel colore della pianta.
	TestTrue(TEXT("B resta nel colore della pianta"),
		FLinearColor(GvChannel(*HexMap, B, 0), GvChannel(*HexMap, B, 1), GvChannel(*HexMap, B, 2))
			.Equals(ARTHexMapActor::PlanColor(), 1e-3f));

	// Un cambio di piano riapplica tutto, anche a tasto giu': la maschera e' zero ovunque.
	HexMap->SetGridShownEverywhere(true);
	Guasta();
	TestTrue(TEXT("un altro piano riapplica"), HexMap->SyncActiveLayerPresentation(1));
	TestEqual(TEXT("tasto giu', A: la maschera e' riscritta a zero"), GvMask(*HexMap, A), 0.f);
	TestEqual(TEXT("tasto giu', B: la maschera e' riscritta a zero"), GvMask(*HexMap, B), 0.f);
	TestEqual(TEXT("tasto giu', canale 4 a zero"), GvChannel(*HexMap, A, Primo + 1), 0.f);

	HexMap->SetGridShownEverywhere(false);
	Guasta();
	TestTrue(TEXT("e un terzo piano"), HexMap->SyncActiveLayerPresentation(2));
	TestEqual(TEXT("rilasciato, A: riscritta a uno"), GvMask(*HexMap, A), 1.f);
	TestEqual(TEXT("rilasciato, B: riscritta a zero"), GvMask(*HexMap, B), 0.f);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
