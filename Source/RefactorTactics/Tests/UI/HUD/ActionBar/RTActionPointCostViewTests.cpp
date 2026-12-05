// Il costo in Action Point nella vista dello slot (#4207, [D-640]): un fatto di catalogo, uguale per chiunque porti l'azione.
//
// 🔑 **L'oracolo e' il simulatore, non il catalogo riletto**: da un piano vuoto, armare un'azione spende il suo costo
// (`ARTUnit::ActionPointsAfterArming`). Se il numero che la barra mostra e quello che il piano paga divergessero sarebbero due
// economie, e questo file e' il posto dove se ne accorge qualcuno.
//
// ⚠️ **Da un piano VUOTO.** Per un'azione che riserva un profilo di movimento (l'Overwatch, il `Withdraw`) la spesa dopo l'armo
// sottrae i tratti che spariscono: con un percorso gia' pianificato la differenza di spesa non e' il costo. L'oracolo si legge
// sempre a piano vuoto, dove le due cose coincidono; `CatalogActionPointCostIgnoresThePlan` poi mette un piano e chiede che il
// numero mostrato non si muova.

#include "Misc/AutomationTest.h"
#include "Ability/RTActionData.h"
#include "Ability/Catalog/RTCatalogLibrary.h"
#include "Ability/Catalog/RTHeroCatalogLibrary.h"
#include "Ability/RTHeroData.h"
#include "Map/RTCellId.h"
#include "Turn/Actions/RTPlanValidationLibrary.h" // ActionPointsSpent, MakePlanFor: la spesa del piano
#include "UI/HUD/RTHudViewModel.h"
#include "Unit/RTUnit.h"
#include "Tests/Shared/RTWorldFixtures.h"
#include "Kismet/GameplayStatics.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	/** Nomi distinti per file: il progetto usa unity build. */
	ARTUnit* SpawnApCostUnit(UWorld* World, int32 TeamId, const URTHeroData* Hero, const FRTCellId& Cell)
	{
		ARTUnit* U = World->SpawnActorDeferred<ARTUnit>(ARTUnit::StaticClass(), FTransform::Identity);
		if (!U) { return nullptr; }
		U->TeamId = TeamId;
		U->ConfigureFromHeroData(Hero);
		UGameplayStatics::FinishSpawningActor(U, FTransform::Identity);
		U->bIsBotControlled = false;
		U->DispatchBeginPlay();
		U->PlaceOnCell(Cell, FVector::ZeroVector, 100.f, /*LayerHeight=*/ 250.f);
		return U;
	}

	/** La riga di una barra che porta quell'azione, o `nullptr`. */
	const FRTAbilityCooldownView* ApCostRowOf(const TArray<FRTAbilityCooldownView>& Rows, FName ActionId)
	{
		return Rows.FindByPredicate([ActionId](const FRTAbilityCooldownView& R) { return R.ActionId == ActionId; });
	}

	/** La posizione di kit che porta quell'azione, o `INDEX_NONE`. */
	int32 ApCostKitIndexOf(const ARTUnit* Unit, FName ActionId)
	{
		for (int32 i = 0; i < Unit->NumAbilities(); ++i)
		{
			const URTActionData* A = Unit->GetAbility(i);
			if (A && A->Def.ActionId == ActionId) { return i; }
		}
		return INDEX_NONE;
	}
}

/**
 * 🔴 **LO SLOT PORTA IL COSTO CHE IL PIANO PAGHEREBBE**, per ogni azione di ogni eroe del catalogo.
 *
 * ⚠️ **L'anti-vacuita' sta nei tre costi distinti**: un campo fermo al default direbbe 0 di tutto, e uno fermo a una costante
 * direbbe lo stesso numero di `Wait` (0, D-594), di `Guard` (1) e di un'azione di Blast o di una reazione (2 o piu').
 *
 * ⛔ **Lo 0 di una posizione vuota non e' un costo**: il vuoto si riconosce da `ActionId`, come per ogni altro campo della vista.
 * `Action.Wait` invece costa davvero 0, e ha un `ActionId`.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTApCostSlotCarriesItTest,
	"RefactorTactics.HudViewModel.ActionSlotCarriesItsActionPointCost",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTApCostSlotCarriesItTest::RunTest(const FString&)
{
	UWorld* World = RTWorldFixtures::MakeWorld();
	if (!TestNotNull(TEXT("il mondo di prova esiste"), World)) { return false; }

	const TArray<URTHeroData*> Roster = URTHeroCatalogLibrary::GetHeroRoster();
	if (!TestTrue(TEXT("premessa: il catalogo ha degli eroi"), Roster.Num() > 0))
	{
		RTWorldFixtures::DestroyWorld(World);
		return false;
	}

	bool bVistoZero = false;
	bool bVistoUno = false;
	bool bVistoDueOPiu = false;
	ARTUnit* Ultima = nullptr;
	int32 Colonna = 0;
	for (const URTHeroData* Hero : Roster)
	{
		const FString Eroe = Hero ? Hero->HeroId.ToString() : FString(TEXT("(nullo)"));
		ARTUnit* Unit = Hero ? SpawnApCostUnit(World, 0, Hero, FRTCellId(Colonna++, 0, 0)) : nullptr;
		if (!TestNotNull(*FString::Printf(TEXT("%s: l'unita' esiste"), *Eroe), Unit)) { continue; }
		Ultima = Unit;

		const TArray<FRTAbilityCooldownView> Righe = URTHudViewModel::BuildAbilityCooldowns(Unit);
		TestEqual(*FString::Printf(TEXT("%s: una riga per posizione di kit"), *Eroe), Righe.Num(), Unit->NumAbilities());
		for (int32 i = 0; i < Righe.Num(); ++i)
		{
			const FRTAbilityCooldownView& R = Righe[i];
			if (R.ActionId.IsNone()) { continue; }
			const FString Dove = FString::Printf(TEXT("%s, %s"), *Eroe, *R.ActionId.ToString());

			// L'oracolo: da un piano vuoto (spesa 0), armare l'azione porta la spesa al suo costo.
			const int32 Atteso = Unit->ActionPointsAfterArming(i, /*SpentNow=*/ 0);
			TestEqual(*FString::Printf(TEXT("%s: il costo e' quello che il piano pagherebbe"), *Dove), R.ActionPointCost, Atteso);
			// La riga di catalogo, da sola, dice lo stesso numero: e' lei che lo scrive.
			TestEqual(*FString::Printf(TEXT("%s: la riga di catalogo porta lo stesso costo"), *Dove),
				URTHudViewModel::BuildCatalogActionRow(Unit->GetAbility(i), i, NAME_None).ActionPointCost, Atteso);

			bVistoZero |= Atteso == 0;
			bVistoUno |= Atteso == 1;
			bVistoDueOPiu |= Atteso >= 2;
		}

		// I due valori di D-594 che ogni kit porta, scritti come numeri.
		// ⚠️ La premessa «ogni kit porta Action.Guard» cede quando un eroe avra' la sua Guardia ([D-637]): il test cadra'
		// sulla premessa, per nome, e va riscritto con l'id della Guardia di quell'eroe.
		const FRTAbilityCooldownView* Wait = ApCostRowOf(Righe, FName(TEXT("Action.Wait")));
		const FRTAbilityCooldownView* Guard = ApCostRowOf(Righe, FName(TEXT("Action.Guard")));
		if (TestNotNull(*FString::Printf(TEXT("%s: premessa, il kit porta Action.Wait"), *Eroe), Wait))
		{
			TestEqual(*FString::Printf(TEXT("%s: Wait costa 0"), *Eroe), Wait->ActionPointCost, 0);
		}
		if (TestNotNull(*FString::Printf(TEXT("%s: premessa, il kit porta Action.Guard"), *Eroe), Guard))
		{
			TestEqual(*FString::Printf(TEXT("%s: Guard costa 1"), *Eroe), Guard->ActionPointCost, 1);
		}
	}

	TestTrue(TEXT("premessa: nel catalogo c'e' un'azione che costa 0"), bVistoZero);
	TestTrue(TEXT("premessa: nel catalogo c'e' un'azione che costa 1"), bVistoUno);
	TestTrue(TEXT("premessa: nel catalogo c'e' un'azione che costa 2 o piu'"), bVistoDueOPiu);

	// Una posizione di kit vuota: una riga, senza azione e senza costo.
	if (TestNotNull(TEXT("premessa: almeno un'unita' e' stata creata"), Ultima) && Ultima->NumAbilities() > 0)
	{
		const int32 Vuota = Ultima->NumAbilities() - 1;
		Ultima->Abilities[Vuota] = nullptr;
		const TArray<FRTAbilityCooldownView> Righe = URTHudViewModel::BuildAbilityCooldowns(Ultima);
		if (TestEqual(TEXT("posizione vuota: la riga resta"), Righe.Num(), Ultima->NumAbilities()))
		{
			TestTrue(TEXT("posizione vuota: nessuna azione"), Righe[Vuota].ActionId.IsNone());
			TestEqual(TEXT("posizione vuota: nessun costo"), Righe[Vuota].ActionPointCost, 0);
		}
		TestEqual(TEXT("riga di catalogo senza azione: nessun costo"),
			URTHudViewModel::BuildCatalogActionRow(nullptr, Vuota, NAME_None).ActionPointCost, 0);
	}

	RTWorldFixtures::DestroyWorld(World);
	return true;
}

/**
 * 🔴 **LA BARRA SENZA UNITA' COMANDATA PORTA IL COSTO DELLE COMUNI** ([D-460]).
 *
 * `BuildIdleBar` copia le Comuni campo per campo, con un elenco positivo: un campo che non e' nell'elenco resta al default. Il
 * costo e' un fatto dell'azione come la ricarica di catalogo, e ci entra; i vuoti di Base e di Kit non hanno un'azione, e non
 * hanno un costo.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTApCostIdleBarTest,
	"RefactorTactics.HudViewModel.IdleBarCommonsCarryTheirActionPointCost",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTApCostIdleBarTest::RunTest(const FString&)
{
	UWorld* World = RTWorldFixtures::MakeWorld();
	if (!TestNotNull(TEXT("il mondo di prova esiste"), World)) { return false; }
	ARTUnit* Fonte = SpawnApCostUnit(World, 0, URTHeroCatalogLibrary::MakeMuiren(), FRTCellId(0, 0, 0));
	if (!TestNotNull(TEXT("l'unita' fonte esiste"), Fonte)) { RTWorldFixtures::DestroyWorld(World); return false; }

	int32 Comuni = 0;
	int32 Vuoti = 0;
	bool bUnaCosta = false;
	for (const FRTAbilityCooldownView& V : URTHudViewModel::BuildIdleBar({ Fonte }))
	{
		if (V.ActionId.IsNone())
		{
			++Vuoti;
			TestEqual(TEXT("un vuoto non ha un costo"), V.ActionPointCost, 0);
			continue;
		}
		const int32 Indice = ApCostKitIndexOf(Fonte, V.ActionId);
		if (!TestNotEqual(*FString::Printf(TEXT("%s: premessa, la Comune e' nel kit dell'unita' fonte"), *V.ActionId.ToString()),
			Indice, (int32)INDEX_NONE))
		{
			continue;
		}
		++Comuni;
		const int32 Atteso = Fonte->ActionPointsAfterArming(Indice, /*SpentNow=*/ 0);
		bUnaCosta |= Atteso > 0;
		TestEqual(*FString::Printf(TEXT("%s: il costo e' quello che il piano pagherebbe"), *V.ActionId.ToString()),
			V.ActionPointCost, Atteso);
	}
	TestTrue(TEXT("premessa: la struttura ha delle Comuni"), Comuni > 0);
	TestTrue(TEXT("premessa: la struttura ha dei vuoti"), Vuoti > 0);
	TestTrue(TEXT("premessa: almeno una Comune costa piu' di 0"), bUnaCosta);

	RTWorldFixtures::DestroyWorld(World);
	return true;
}

/**
 * 🔴 **LA BARRA DI CHI SI OSSERVA PORTA IL COSTO, E NIENTE DEL BUDGET** ([D-533], `progettazione-hud.md` §19-bis.5).
 *
 * Il costo e' catalogo, pubblico come il kit. «Non pagabile» invece e' piano: dice quanto l'avversario ha gia' speso.
 *
 * ⚠️ **Il controllo positivo e' la meta' del test**: la STESSA unita', a budget 0, letta dalla barra della partita accende
 * `bOverBudget`. Senza quella premessa «nessuno sforamento» sulla barra pubblica sarebbe vero di una funzione che lo copia,
 * perche' non ci sarebbe niente da copiare.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTApCostPublicBarTest,
	"RefactorTactics.HudViewModel.PublicBarCarriesTheActionPointCostAndNoBudget",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTApCostPublicBarTest::RunTest(const FString&)
{
	UWorld* World = RTWorldFixtures::MakeWorld();
	if (!TestNotNull(TEXT("il mondo di prova esiste"), World)) { return false; }
	ARTUnit* Soggetto = SpawnApCostUnit(World, 1, URTHeroCatalogLibrary::MakeMuiren(), FRTCellId(0, 0, 0));
	if (!TestNotNull(TEXT("l'unita' osservata esiste"), Soggetto)) { RTWorldFixtures::DestroyWorld(World); return false; }

	Soggetto->SetActionPointBudget(0); // niente si paga: ogni azione che costa e' oltre il budget

	const TArray<FRTAbilityCooldownView> Partita = URTHudViewModel::BuildAbilityCooldowns(Soggetto);
	if (!TestTrue(TEXT("premessa: nella barra della partita, a budget 0, almeno un'azione e' oltre il budget"),
		Partita.ContainsByPredicate([](const FRTAbilityCooldownView& R) { return R.bOverBudget; })))
	{
		RTWorldFixtures::DestroyWorld(World);
		return false;
	}
	// Spenta per AP non vuol dire senza costo: il tasto spento dice ancora quanto costerebbe. Una vista che nascondesse il
	// numero sotto `bOverBudget` cadrebbe qui, e non negli altri test, che partono da un budget che basta.
	for (int32 i = 0; i < Partita.Num(); ++i)
	{
		if (Partita[i].bOverBudget)
		{
			TestEqual(*FString::Printf(TEXT("posizione %d spenta per AP: porta ancora il suo costo"), i),
				Partita[i].ActionPointCost, Soggetto->ActionPointsAfterArming(i, /*SpentNow=*/ 0));
		}
	}

	const TArray<FRTAbilityCooldownView> Pubblica = URTHudViewModel::BuildPublicBar(Soggetto);
	if (!TestEqual(TEXT("una riga per posizione di kit"), Pubblica.Num(), Soggetto->NumAbilities()))
	{
		RTWorldFixtures::DestroyWorld(World);
		return false;
	}

	bool bUnaCosta = false;
	for (int32 i = 0; i < Pubblica.Num(); ++i)
	{
		const FRTAbilityCooldownView& R = Pubblica[i];
		const FString Dove = FString::Printf(TEXT("posizione %d"), i);
		TestFalse(*FString::Printf(TEXT("%s: nessuno sforamento del budget, che e' del piano"), *Dove), R.bOverBudget);
		if (R.ActionId.IsNone())
		{
			TestEqual(*FString::Printf(TEXT("%s: un vuoto non ha un costo"), *Dove), R.ActionPointCost, 0);
			continue;
		}
		const int32 Atteso = Soggetto->ActionPointsAfterArming(i, /*SpentNow=*/ 0);
		bUnaCosta |= Atteso > 0;
		TestEqual(*FString::Printf(TEXT("%s: il costo di catalogo"), *Dove), R.ActionPointCost, Atteso);
	}
	TestTrue(TEXT("premessa: almeno un'azione del soggetto costa piu' di 0"), bUnaCosta);

	RTWorldFixtures::DestroyWorld(World);
	return true;
}

/**
 * 🔴 **IL COSTO MOSTRATO NON DIPENDE DAL PIANO** ([D-533], `progettazione-hud.md` §19-bis.5).
 *
 * E' la prova per VALORE dell'eccezione `ActionPointCost` in `Privacy.ActionPointsLiveOnlyInTheCommandedView`. Gli altri test di
 * questo file partono da un piano vuoto, e li' «il costo» e «quanto salirebbe la spesa» sono lo stesso numero: una barra pubblica
 * che scrivesse la seconda passerebbe, e di un nemico osservato direbbe il piano.
 *
 * 🔑 **Le due premesse separano i due numeri**: con una principale nel piano, un'altra principale la SOSTITUISCE e la spesa sale
 * meno del suo costo; con un percorso di due tratti, l'Overwatch riserva il `Withdraw` e il tratto oltre il primo SPARISCE.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTApCostIgnoresThePlanTest,
	"RefactorTactics.HudViewModel.CatalogActionPointCostIgnoresThePlan",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTApCostIgnoresThePlanTest::RunTest(const FString&)
{
	UWorld* World = RTWorldFixtures::MakeWorld();
	if (!TestNotNull(TEXT("il mondo di prova esiste"), World)) { return false; }
	ARTUnit* Soggetto = SpawnApCostUnit(World, 1, URTHeroCatalogLibrary::MakeMuiren(), FRTCellId(0, 0, 0));
	if (!TestNotNull(TEXT("l'unita' esiste"), Soggetto)) { RTWorldFixtures::DestroyWorld(World); return false; }

	// --- piano vuoto: il costo di ogni posizione, detto dal simulatore ---------------------------------------------
	TArray<int32> Costi;
	for (int32 i = 0; i < Soggetto->NumAbilities(); ++i)
	{
		Costi.Add(Soggetto->ActionPointsAfterArming(i, /*SpentNow=*/ 0));
	}

	// --- il piano: una principale a bersaglio che costa, e un percorso di due tratti -------------------------------
	const int32 Overwatch = ApCostKitIndexOf(Soggetto, FName(TEXT("Action.Overwatch")));
	TArray<int32> PrincipaliABersaglio;
	for (int32 i = 0; i < Soggetto->NumAbilities(); ++i)
	{
		const URTActionData* A = Soggetto->GetAbility(i);
		if (A && A->Def.Slot == ERTActionSlot::Main && !A->bSelfTarget && !URTCatalogLibrary::IsFastMovement(A->Def) && Costi[i] > 0)
		{
			PrincipaliABersaglio.Add(i);
		}
	}
	if (!TestTrue(TEXT("premessa: l'Overwatch e' nel kit e costa"), Overwatch != INDEX_NONE && Costi[Overwatch] > 0)
		|| !TestTrue(TEXT("premessa: due principali a bersaglio che costano"), PrincipaliABersaglio.Num() >= 2))
	{
		RTWorldFixtures::DestroyWorld(World);
		return false;
	}
	const int32 Pianificata = PrincipaliABersaglio[0];
	const int32 Altra = PrincipaliABersaglio[1];
	Soggetto->SetPlannedMainAction(Pianificata);

	const int32 CostoPercorso = Soggetto->MoveBudgetForLegs(1) + 1; // un passo oltre il primo tratto
	TArray<FRTCellId> Percorso;
	for (int32 X = 0; X <= CostoPercorso; ++X) { Percorso.Add(FRTCellId(X, 0, 0)); }
	Soggetto->SetPlannedMove({ Percorso.Last() }, Percorso, CostoPercorso);

	const int32 Spesa = URTPlanValidationLibrary::ActionPointsSpent(URTPlanValidationLibrary::MakePlanFor(Soggetto));
	if (!TestEqual(TEXT("premessa: il percorso e' di due tratti"), Soggetto->PlannedMoveLegs(), 2)
		|| !TestTrue(TEXT("premessa: il piano spende"), Spesa > 0)
		|| !TestNotEqual(TEXT("premessa: per un'altra principale la spesa sale di un numero diverso dal costo"),
			Soggetto->ActionPointsAfterArming(Altra, Spesa) - Spesa, Costi[Altra])
		|| !TestNotEqual(TEXT("premessa: per l'Overwatch la spesa sale di un numero diverso dal costo"),
			Soggetto->ActionPointsAfterArming(Overwatch, Spesa) - Spesa, Costi[Overwatch]))
	{
		RTWorldFixtures::DestroyWorld(World);
		return false;
	}

	// --- le due barre dicono ancora il costo di catalogo ------------------------------------------------------------
	const TArray<FRTAbilityCooldownView> Pubblica = URTHudViewModel::BuildPublicBar(Soggetto);
	const TArray<FRTAbilityCooldownView> Partita = URTHudViewModel::BuildAbilityCooldowns(Soggetto);
	if (TestEqual(TEXT("barra pubblica: una riga per posizione"), Pubblica.Num(), Costi.Num())
		&& TestEqual(TEXT("barra della partita: una riga per posizione"), Partita.Num(), Costi.Num()))
	{
		for (int32 i = 0; i < Costi.Num(); ++i)
		{
			TestEqual(*FString::Printf(TEXT("barra pubblica, posizione %d: il costo non segue il piano"), i),
				Pubblica[i].ActionPointCost, Costi[i]);
			TestEqual(*FString::Printf(TEXT("barra della partita, posizione %d: il costo non segue il piano"), i),
				Partita[i].ActionPointCost, Costi[i]);
		}
	}

	RTWorldFixtures::DestroyWorld(World);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
