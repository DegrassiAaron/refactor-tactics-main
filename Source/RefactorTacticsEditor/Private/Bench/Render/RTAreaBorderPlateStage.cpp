#include "Bench/Render/RTAreaBorderPlateStage.h"

#include "Bench/Render/RTAreaBorderPlateLog.h"
#include "Bench/Scenes/RTAreaBorderPlateApply.h"
#include "Bench/Scenes/RTAreaBorderPlateCatalog.h"
#include "Bench/Scenes/RTAreaBorderPlateScene.h"

#include "AssetCompilingManager.h"
#include "Commandlets/Commandlet.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/LineBatchComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "HAL/PlatformTime.h"
#include "Map/Actor/RTHexMapActor.h"
#include "Map/Actor/RTMapVisuals.h"
#include "Map/RTHexLibrary.h"
#include "Map/RTHexMapAsset.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/App.h"
#include "RHIGlobals.h"
#include "RenderingThread.h"
#include "ShaderCompiler.h"

DEFINE_LOG_CATEGORY(LogRTAreaBorderPlates);

namespace
{
	/** L'altezza e la larghezza di un cilindro finto, in scala del cilindro del motore (cento per cento centimetri). */
	const FVector PlateUnitScale(1.2, 1.2, 1.7);
}

FRTAreaBorderPlateStage::~FRTAreaBorderPlateStage()
{
	Stop();
}

FVector FRTAreaBorderPlateStage::UnitScale()
{
	return PlateUnitScale;
}

bool FRTAreaBorderPlateStage::Start(FString& OutError)
{
	if (GEngine == nullptr || !FApp::CanEverRender() || GUsingNullRHI)
	{
		OutError = TEXT("nessun RHI vero in questo processo (serve -AllowCommandletRendering e niente -nullrhi)");
		return false;
	}

	World = UWorld::CreateWorld(EWorldType::Game, /*bInformEngineOfWorld=*/ false);
	if (World == nullptr)
	{
		OutError = TEXT("UWorld::CreateWorld ha dato nullptr");
		return false;
	}
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	// Registra i line batcher del mondo nella scena: le linee del Tick dell'attore passano da li'.
	World->UpdateWorldComponents(/*bRerunConstructionScripts=*/ false, /*bCurrentLevelOnly=*/ false);
	if (World->Scene == nullptr)
	{
		OutError = TEXT("il mondo non ha una scena di rendering");
		return false;
	}

	CylinderMesh.Reset(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")));
	PlaneMesh.Reset(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane")));
	BaseMaterial.Reset(LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")));
	// Il pavimento non prende luce: un materiale senza ombreggiatura, col suo colore tale e quale, perche' lo sfondo sia scuro e neutro.
	FloorBaseMaterial.Reset(LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/EngineMaterials/EmissiveMeshMaterial.EmissiveMeshMaterial")));
	if (!CylinderMesh.IsValid() || !PlaneMesh.IsValid() || !BaseMaterial.IsValid() || !FloorBaseMaterial.IsValid())
	{
		OutError = TEXT("mancano le forme di base del motore (/Engine/BasicShapes)");
		return false;
	}

	// Due luci direzionali senza ombre: la chiave dall'alto e un riempimento opposto, piu' debole. L'esposizione e' uno: una
	// superficie bianca illuminata da pi greco lux rende uno.
	ADirectionalLight* Key = World->SpawnActor<ADirectionalLight>(FVector::ZeroVector, FRotator(-55.0, 25.0, 0.0));
	ADirectionalLight* Fill = World->SpawnActor<ADirectionalLight>(FVector::ZeroVector, FRotator(-40.0, 205.0, 0.0));
	if (Key == nullptr || Fill == nullptr)
	{
		OutError = TEXT("non riesco a creare le luci");
		return false;
	}
	for (ADirectionalLight* Light : { Key, Fill })
	{
		Light->SetMobility(EComponentMobility::Movable);
		Light->GetLightComponent()->SetCastShadows(false);
		Light->GetLightComponent()->SetIntensity(Light == Key ? 3.14159f : 1.4f);
	}

	// Il pavimento: un piano scuro e neutro sotto la mappa, perche' lo sfondo non sia il nero del vuoto.
	AStaticMeshActor* Floor = World->SpawnActor<AStaticMeshActor>(FVector(0.0, 0.0, -60.0), FRotator::ZeroRotator);
	if (Floor == nullptr)
	{
		OutError = TEXT("non riesco a creare il pavimento");
		return false;
	}
	Floor->SetMobility(EComponentMobility::Movable);
	Floor->GetStaticMeshComponent()->SetStaticMesh(PlaneMesh.Get());
	Floor->GetStaticMeshComponent()->SetWorldScale3D(FVector(300.0, 300.0, 1.0));
	Floor->GetStaticMeshComponent()->SetMaterial(0, MakeColorMaterial(FLinearColor(0.012f, 0.013f, 0.016f), /*bUnlit=*/ true));
	Floor->GetStaticMeshComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Floor->GetStaticMeshComponent()->SetCastShadow(false);
	return true;
}

void FRTAreaBorderPlateStage::Stop()
{
	if (World == nullptr)
	{
		return;
	}
	ClearScene();
	FlushRenderingCommands();
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(/*bInformEngineOfWorld=*/ false);
	World = nullptr;
}

void FRTAreaBorderPlateStage::SettleRendering(const TCHAR* Why)
{
	const double Begin = FPlatformTime::Seconds();
	// Le mesh statiche e i materiali si compilano in modo asincrono nell'Editor: finche' una mesh sta compilando il suo componente non
	// ha un proxy di rendering e non disegna niente. Senza il game loop nessuno aspetta, quindi si aspetta qui.
	FAssetCompilingManager::Get().FinishAllCompilation();
	if (GShaderCompilingManager != nullptr)
	{
		GShaderCompilingManager->FinishAllCompilation();
	}
	World->SendAllEndOfFrameUpdates();
	// Qualche fotogramma del renderer: senza il game loop nessuno chiude i fotogrammi, e le risorse create restano in coda.
	for (int32 Frame = 0; Frame < 3; ++Frame)
	{
		CommandletHelpers::TickEngine(World, 1.0 / 30.0);
	}
	FlushRenderingCommands();
	FAssetCompilingManager::Get().FinishAllCompilation();
	if (GShaderCompilingManager != nullptr)
	{
		GShaderCompilingManager->FinishAllCompilation();
	}
	World->SendAllEndOfFrameUpdates();
	FlushRenderingCommands();
	UE_LOG(LogRTAreaBorderPlates, Display, TEXT("rendering assestato (%s): %.2f s"), Why, FPlatformTime::Seconds() - Begin);
}

bool FRTAreaBorderPlateStage::BuildScene(const FRTPlateScene& Scene, FString& OutError)
{
	ClearScene();

	// Una board nuova per tavola: nessuno stato (velo, aree, tasto) passa da una tavola alla successiva.
	URTHexMapAsset* Map = RTAreaBorderPlates::MakeMap(GetTransientPackage(), Scene);
	if (Map == nullptr)
	{
		OutError = TEXT("MakeMap ha dato nullptr (la mappa non nasce, o un muro della tavola non e' accettato)");
		return false;
	}
	Board = World->SpawnActorDeferred<ARTHexMapActor>(ARTHexMapActor::StaticClass(), FTransform::Identity);
	if (Board == nullptr)
	{
		OutError = TEXT("non riesco a creare la board");
		return false;
	}
	Board->MapAsset = Map;
	Board->FinishSpawning(FTransform::Identity);

	TArray<FString> Missing;
	if (!RTAreaBorderPlates::AllCellsExist(*Board, Scene, Missing))
	{
		OutError = FString::Printf(TEXT("la tavola %s nomina celle che la mappa non ha: %s"), *Scene.Id, *FString::Join(Missing, TEXT("; ")));
		return false;
	}

	SpawnUnits(Scene);
	RTAreaBorderPlates::Apply(*Board, Scene);
	// Le linee (percorso, mira, tiro interrotto) l'attore le emette nel suo Tick: qui il mondo non ha un game loop.
	static_cast<AActor*>(Board)->Tick(0.f);
	return true;
}

UMaterialInstanceDynamic* FRTAreaBorderPlateStage::MakeColorMaterial(const FLinearColor& Color, const bool bUnlit)
{
	UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(bUnlit ? FloorBaseMaterial.Get() : BaseMaterial.Get(), GetTransientPackage());
	Material->SetVectorParameterValue(TEXT("Color"), Color);
	return Material;
}

AActor* FRTAreaBorderPlateStage::SpawnCylinder(const FVector& BaseCenter, const FLinearColor& Color)
{
	// Il cilindro del motore e' alto cento, centrato: la base sta a mezza altezza sotto il centro.
	const FVector Center = BaseCenter + FVector(0.0, 0.0, 50.0 * PlateUnitScale.Z);
	AStaticMeshActor* Unit = World->SpawnActor<AStaticMeshActor>(Center, FRotator::ZeroRotator);
	if (Unit == nullptr)
	{
		return nullptr;
	}
	Unit->SetMobility(EComponentMobility::Movable);
	UStaticMeshComponent* Mesh = Unit->GetStaticMeshComponent();
	Mesh->SetStaticMesh(CylinderMesh.Get());
	Mesh->SetWorldScale3D(PlateUnitScale);
	Mesh->SetMaterial(0, MakeColorMaterial(Color));
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(false);
	return Unit;
}

void FRTAreaBorderPlateStage::SpawnUnits(const FRTPlateScene& Scene)
{
	const URTHexMapAsset* Map = Board->MapAsset;
	for (const FRTPlateUnit& Unit : Scene.Units)
	{
		const FRTHexCellData* Data = Map->FindCell(Unit.Cell);
		FVector Base = URTHexLibrary::AxialToWorld(Unit.Cell, Board->GetActorLocation(), Map->HexSize, Map->LayerHeight);
		if (Unit.bOnSide)
		{
			// A cavallo del lato: il punto medio dei due centri e' il punto medio del lato che le due celle condividono.
			Base = (Base + URTHexLibrary::AxialToWorld(Unit.SideToward, Board->GetActorLocation(), Map->HexSize, Map->LayerHeight)) * 0.5;
		}
		Base.Z += (Data ? static_cast<double>(Data->Height) : 0.0) + RTCellTopZ;

		if (AActor* Spawned = SpawnCylinder(Base, RTAreaBorderPlates::UnitColor(Unit.Kind)))
		{
			Units.Add(Spawned);
		}
	}
}

void FRTAreaBorderPlateStage::ClearScene()
{
	if (Board != nullptr)
	{
		Board->Destroy();
		Board = nullptr;
	}
	for (AActor* Unit : Units)
	{
		if (IsValid(Unit))
		{
			Unit->Destroy();
		}
	}
	Units.Reset();
	for (int32 Type = 0; Type < static_cast<int32>(UWorld::ELineBatcherType::NUM); ++Type)
	{
		if (ULineBatchComponent* Batcher = World->GetLineBatcher(static_cast<UWorld::ELineBatcherType>(Type)))
		{
			Batcher->Flush();
		}
	}
}
