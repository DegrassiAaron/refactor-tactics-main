#pragma once

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "Kismet/GameplayStatics.h"
#include "Ability/RTActionData.h"
#include "Ability/Catalog/RTHeroCatalogLibrary.h"
#include "Ability/RTHeroData.h"
#include "Combat/RTCombatLibrary.h"
#include "Map/RTCellId.h"
#include "Map/Actor/RTHexMapActor.h"
#include "Map/RTHexMapAsset.h"
#include "Player/RTPlayerController.h"
#include "Turn/Format/RTMatchSetupLibrary.h"
#include "Turn/RTTurnManager.h"
#include "UI/HUD/RTHudViewModel.h"
#include "UI/HUD/RTScreenHudWidgets.h"
#include "Unit/RTUnit.h"
#include "Tests/Shared/RTWorldFixtures.h"

#if WITH_DEV_AUTOMATION_TESTS

/**
 * Il banco dei rifiuti dello slot ([D-459], #3483): l'arena di `MakeTestArena`, il manager del turno, un controller, la dock, Muiren
 * selezionata e un nemico. E' nato nel namespace anonimo di `Tests/UI/HUD/ActionBar/RTActionSlotRefusalTests.cpp`, che lo usa
 * ancora; lo usano anche i test del giudizio sotto il cursore in `Tests/Player/Overlay/` (#3512).
 *
 * L'arena e' quella di `MakeTestArena`: un muro alla vista lungo `q = 0`, `r = -2..2`. L'attaccante in `(-1,0)` vede `(-2,0)` e non
 * vede `(1,0)` — le premesse lo chiedono al classificatore (`SlotRefusalGeometryHolds`) invece di darlo per scontato.
 *
 * Un namespace NOMINATO con funzioni `inline`, come `RTApPreviewBench`: nella unity build due namespace anonimi con lo stesso nome
 * collidono, un'entita' sola no.
 */
namespace RTSlotRefusalBench
{
	inline ARTUnit* SpawnSlotRefusalUnit(UWorld* World, int32 TeamId, const URTHeroData* Hero, const FRTCellId& Cell)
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

	inline void MoveSlotRefusalUnit(ARTUnit* U, const FRTCellId& Cell)
	{
		U->PlaceOnCell(Cell, FVector::ZeroVector, 100.f, /*LayerHeight=*/ 250.f);
	}

	/** Il mondo minimo in cui «il click rifiuterebbe» ha un senso: mappa, turn manager, controller, dock. */
	struct FSlotRefusalBench
	{
		UWorld* World = nullptr;
		URTHexMapAsset* Map = nullptr;
		ARTHexMapActor* MapActor = nullptr;
		ARTPlayerController* PC = nullptr;
		ARTUnit* Mine = nullptr;
		ARTUnit* Nemico = nullptr;
		URTActionDockWidget* Dock = nullptr;
	};

	inline const FRTCellId GSlotRefusalAttaccante(-1, 0, 0);
	inline const FRTCellId GSlotRefusalInVista(-2, 0, 0);    // adiacente, dalla stessa parte del muro
	inline const FRTCellId GSlotRefusalDietroIlMuro(1, 0, 0); // oltre il muro alla vista

	/** L'attacco base e' il primo del kit di Muiren, ed e' quello che punta un'unita' (`BlindFire`, test 7). */
	inline constexpr int32 GSlotRefusalAttacco = 0;

	inline bool SetUpSlotRefusalBench(FSlotRefusalBench& B)
	{
		B.World = RTWorldFixtures::MakeWorld();
		if (!B.World) { return false; }
		B.Map = URTMatchSetupLibrary::MakeTestArena(B.World);
		B.MapActor = B.World->SpawnActor<ARTHexMapActor>();
		if (!B.MapActor) { return false; }
		B.MapActor->MapAsset = B.Map;
		B.World->SpawnActor<ARTTurnManager>(ARTTurnManager::StaticClass());
		B.Mine = SpawnSlotRefusalUnit(B.World, 0, URTHeroCatalogLibrary::MakeMuiren(), GSlotRefusalAttaccante);
		B.Nemico = SpawnSlotRefusalUnit(B.World, 1, URTHeroCatalogLibrary::MakeGadget(), GSlotRefusalInVista);
		B.PC = B.World->SpawnActor<ARTPlayerController>();
		B.Dock = NewObject<URTActionDockWidget>(B.World);
		if (!B.Mine || !B.Nemico || !B.PC || !B.Dock) { return false; }
		// 🔴 **Il soggetto e' il RIFIUTO oltre il muro, e serve un attacco che la linea la CHIEDA.** Da D-490 (#3608)
		// l'attacco base mira al buio (`BlindAimDirect`): oltre il muro non si rifiuta piu', il colpo parte e il muro
		// lo ferma. Il banco dichiara `Required` sulla PROPRIA copia (`MakeMuiren` crea dati nuovi a ogni chiamata,
		// il kit spedito non cambia), e `SlotRefusalGeometryHolds` misura che il rifiuto c'e'.
		// ⌫ *Fino a #3608 i banchi usavano l'attacco base cosi' com'e'.*
		if (B.Mine->Abilities.IsValidIndex(GSlotRefusalAttacco) && B.Mine->Abilities[GSlotRefusalAttacco])
		{
			B.Mine->Abilities[GSlotRefusalAttacco]->Def.LineOfSightPolicy = ERTLineOfSightPolicy::Required;
		}
		B.PC->SelectActorForTest(B.Mine);
		B.Dock->SetCommandControllerForTest(B.PC);
		B.Dock->SetSelectedUnitForTest(B.Mine);
		B.Nemico->SetKnownToObserver(true);
		return true;
	}

	/** La riga del kit che la dock consegna allo slot: la stessa strada del gioco, non una vista costruita. */
	inline FRTAbilityCooldownView SlotRefusalRow(const FSlotRefusalBench& B, int32 Index)
	{
		const TArray<FRTAbilityCooldownView> Righe = B.Dock->GetActions();
		return Righe.IsValidIndex(Index) ? Righe[Index] : FRTAbilityCooldownView();
	}

	/**
	 * Un'azione del kit di un altro eroe, IN CODA al kit dell'unita' (#3512): serve un'azione che Muiren non ha — un colpo singolo
	 * su un'unita', una predittiva — senza spostare l'attaccante del banco, su cui stanno le premesse geometriche. Il puntatore si
	 * copia com'e', come fa `ARTUnit::ConfigureFromHeroData`; `INDEX_NONE` se l'eroe non la dichiara.
	 *
	 * ⚠️ In coda, l'azione non ha una casella di ricarica (`AddCoreAbilityInSlot` spiega perche'): si arma e si pianifica, ma un
	 * test che ne misurasse la ricarica non vedrebbe niente.
	 */
	inline int32 AddSlotRefusalHeroAction(ARTUnit* Unit, const URTHeroData* Hero, const FName& ActionId)
	{
		if (!Unit || !Hero) { return INDEX_NONE; }
		for (URTActionData* A : Hero->Actions)
		{
			if (A && A->Def.ActionId == ActionId)
			{
				Unit->Abilities.Add(A);
				return Unit->Abilities.Num() - 1;
			}
		}
		return INDEX_NONE;
	}

	/** La prima azione ad area del kit che mira a una cella, come la cerca `HudViewModel.ArmedAreaSlotReadsTheCellGateOfTheClick`. */
	inline int32 FindSlotRefusalAreaAction(const ARTUnit* Unit)
	{
		for (int32 i = 0; Unit && i < Unit->NumAbilities(); ++i)
		{
			const URTActionData* A = Unit->GetAbility(i);
			if (A && !A->bSelfTarget && A->Shape == ERTAbilityShape::Area && A->Def.StructureOp == ERTStructureOp::None)
			{
				return i;
			}
		}
		return INDEX_NONE;
	}

	/** Le premesse geometriche, chieste al classificatore: senza, un verde potrebbe venire da un'arena diversa. */
	inline bool SlotRefusalGeometryHolds(FAutomationTestBase& Test, const FSlotRefusalBench& B, const URTActionData* A)
	{
		const ERTHexTargetReason InVista = URTCombatLibrary::ClassifyHexTargeting(B.Map, GSlotRefusalAttaccante,
			GSlotRefusalInVista, A->RangeCells, A->Def.LineOfSightPolicy);
		const ERTHexTargetReason Dietro = URTCombatLibrary::ClassifyHexTargeting(B.Map, GSlotRefusalAttaccante,
			GSlotRefusalDietroIlMuro, A->RangeCells, A->Def.LineOfSightPolicy);
		const bool bInVista = Test.TestEqual(TEXT("premessa: il bersaglio adiacente e' accettato"),
			InVista, ERTHexTargetReason::Ok);
		const bool bDietro = Test.TestTrue(TEXT("premessa: il bersaglio oltre il muro e' rifiutato"),
			Dietro != ERTHexTargetReason::Ok);
		return bInVista && bDietro;
	}
}

#endif // WITH_DEV_AUTOMATION_TESTS
