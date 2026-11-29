#pragma once

#include "CoreMinimal.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Ability/RTActionData.h"
#include "Ability/Catalog/RTHeroCatalogLibrary.h"
#include "Map/RTCellId.h"
#include "Map/Actor/RTHexMapActor.h"
#include "Player/RTPlayerController.h"
#include "Turn/RTTurnManager.h"
#include "Turn/Actions/RTPlanValidationLibrary.h"
#include "Turn/Format/RTMatchSetupLibrary.h"
#include "Unit/RTUnit.h"
#include "Tests/Shared/RTAbilityFixtures.h"

#if WITH_DEV_AUTOMATION_TESTS

/**
 * Il banco dei test dell'anteprima del costo (#4155, HUD-AP.3) e del ventaglio diviso in fasce (#4199): un'arena piatta, il manager
 * del turno, un controller e Gadget al centro, selezionata. Lo usano `RTActionPointPreviewTests.cpp`, dove e' nato, i test del
 * ventaglio in `Tests/Player/Overlay/` (`RTMovementFanPreviewTests.cpp`, `RTMovementFanStateTests.cpp`) e quelli dell'etichetta del
 * click sul banco in `Tests/UI/HUD/Hover/` (`RTMoveClickLabelBenchTests.cpp`, `RTMoveClickLabelGuardTests.cpp`).
 *
 * Un namespace NOMINATO con funzioni `inline`, come `RTAreaBorderPlanningTest`: nella unity build due namespace anonimi con lo
 * stesso nome collidono, un'entita' sola no.
 */
namespace RTApPreviewBench
{
	/** Il raggio dell'arena: chi ha bisogno del bordo (un'unita' che parte da li') lo legge da qui. */
	inline constexpr int32 ApPreviewBenchRadius = 12;

	/** Il banco: un esagono piano senza ostacoli, il manager del turno, un controller e Gadget al centro, selezionata. */
	struct FApPreviewBench
	{
		UWorld* World = nullptr;
		ARTHexMapActor* Map = nullptr;
		ARTPlayerController* PC = nullptr;
		ARTUnit* Unit = nullptr;
		int32 Attacco = INDEX_NONE;
		int32 Reazione = INDEX_NONE;
		int32 Scatto = INDEX_NONE;
		int32 Guardia = INDEX_NONE;

		bool IsValid() const
		{
			return World && Map && PC && Unit && Attacco != INDEX_NONE && Reazione != INDEX_NONE && Scatto != INDEX_NONE
				&& Guardia != INDEX_NONE;
		}

		int32 Spent() const
		{
			return URTPlanValidationLibrary::ActionPointsSpent(URTPlanValidationLibrary::MakePlanFor(Unit));
		}
	};

	inline FApPreviewBench MakeApPreviewBench()
	{
		FApPreviewBench B;
		B.World = UWorld::CreateWorld(EWorldType::Game, /*bInformEngineOfWorld=*/ false);
		if (!B.World || !GEngine)
		{
			return B;
		}
		FWorldContext& Ctx = GEngine->CreateNewWorldContext(EWorldType::Game);
		Ctx.SetCurrentWorld(B.World);

		// Senza ostacoli: un muro farebbe rifiutare il waypoint dal pathfinding prima che la regola del budget abbia voce.
		B.Map = B.World->SpawnActor<ARTHexMapActor>();
		if (B.Map)
		{
			B.Map->MapAsset = URTMatchSetupLibrary::MakeFlatArena(B.World, ApPreviewBenchRadius);
		}
		B.World->SpawnActor<ARTTurnManager>(ARTTurnManager::StaticClass());

		ARTUnit* U = B.World->SpawnActorDeferred<ARTUnit>(ARTUnit::StaticClass(), FTransform::Identity);
		if (U)
		{
			U->TeamId = 0;
			U->ConfigureFromHeroData(URTHeroCatalogLibrary::MakeGadget());
			UGameplayStatics::FinishSpawningActor(U, FTransform::Identity);
			U->bIsBotControlled = false;
			U->DispatchBeginPlay();
			U->PlaceOnCell(FRTCellId(0, 0, 0), FVector::ZeroVector, 100.f, /*LayerHeight=*/ 250.f);
		}
		B.Unit = U;
		B.PC = B.World->SpawnActor<ARTPlayerController>();
		if (!B.Unit || !B.PC)
		{
			return B;
		}
		B.PC->SelectActorForTest(B.Unit);

		const FName Base(TEXT("Action.BasicAttack"));
		for (int32 i = 0; i < B.Unit->NumAbilities(); ++i)
		{
			const URTActionData* A = B.Unit->GetAbility(i);
			if (A && (A->Def.ActionId == Base || A->Def.BaseActionId == Base)) { B.Attacco = i; break; }
		}
		// Reazione, scatto e Guard nelle ultime posizioni del kit, lontano dall'attacco base, come in `UnaffordableActionDoesNotArm`.
		TArray<int32> Libere;
		for (int32 i = B.Unit->NumAbilities() - 1; i >= 0 && Libere.Num() < 3; --i)
		{
			if (i != B.Attacco) { Libere.Add(i); }
		}
		if (Libere.Num() == 3)
		{
			B.Reazione = RTAbilityFixtures::AddCoreAbilityInSlot(B.Unit, TEXT("Action.Counter"), Libere[0]);
			B.Scatto = RTAbilityFixtures::AddCoreAbilityInSlot(B.Unit, TEXT("Action.Dodge"), Libere[1]);
			B.Guardia = RTAbilityFixtures::AddCoreAbilityInSlot(B.Unit, TEXT("Action.Guard"), Libere[2]);
		}
		return B;
	}

	inline void DestroyApPreviewBench(FApPreviewBench& B)
	{
		if (B.World && GEngine)
		{
			GEngine->DestroyWorldContext(B.World);
			B.World->DestroyWorld(/*bInformEngineOfWorld=*/ false);
		}
		B = FApPreviewBench();
	}
}

#endif // WITH_DEV_AUTOMATION_TESTS
