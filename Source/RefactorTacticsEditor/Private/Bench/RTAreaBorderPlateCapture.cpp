#include "Bench/RTAreaBorderPlateCapture.h"

#include "Bench/RTAreaBorderPlateCamera.h"
#include "Bench/RTAreaBorderPlateImage.h"
#include "Bench/RTAreaBorderPlateMesh.h"
#include "Bench/RTAreaBorderPlateReport.h"
#include "Bench/RTAreaBorderPlates.h"

#include "AssetCompilingManager.h"
#include "Commandlets/Commandlet.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/LineBatchComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/Engine.h"
#include "Engine/SceneCapture2D.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformTime.h"
#include "Map/Actor/RTHexMapActor.h"
#include "Map/Actor/RTMapVisuals.h"
#include "Map/Overlay/RTAreaBorderComponent.h"
#include "Map/RTHexLibrary.h"
#include "Map/RTHexMapAsset.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/App.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "RHIGlobals.h"
#include "RenderingThread.h"
#include "ShaderCompiler.h"

DEFINE_LOG_CATEGORY_STATIC(LogRTAreaBorderPlates, Log, All);

namespace
{
	/** L'altezza e la larghezza di un cilindro finto, in scala del cilindro del motore (cento per cento centimetri). */
	const FVector PlateUnitScale(1.2, 1.2, 1.7);
}

FRTAreaBorderPlateCapture::FRTAreaBorderPlateCapture(const FRTPlateCaptureOptions& InOptions)
	: Options(InOptions)
{
}

FRTAreaBorderPlateCapture::~FRTAreaBorderPlateCapture()
{
	Stop();
}

bool FRTAreaBorderPlateCapture::Start(FString& OutError)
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
	FloorActor = Floor;
	Floor->SetMobility(EComponentMobility::Movable);
	Floor->GetStaticMeshComponent()->SetStaticMesh(PlaneMesh.Get());
	Floor->GetStaticMeshComponent()->SetWorldScale3D(FVector(300.0, 300.0, 1.0));
	Floor->GetStaticMeshComponent()->SetMaterial(0, MakeColorMaterial(FLinearColor(0.012f, 0.013f, 0.016f), /*bUnlit=*/ true));
	Floor->GetStaticMeshComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Floor->GetStaticMeshComponent()->SetCastShadow(false);

	const int32 CaptureWidth = Options.Width * Options.SuperSample;
	const int32 CaptureHeight = Options.Height * Options.SuperSample;
	Target.Reset(NewObject<UTextureRenderTarget2D>(GetTransientPackage()));
	Target->ClearColor = FLinearColor::Black;
	Target->bAutoGenerateMips = false;
	Target->InitCustomFormat(CaptureWidth, CaptureHeight, Options.bGameLook ? PF_B8G8R8A8 : PF_FloatRGBA,
		/*bInForceLinearGamma=*/ !Options.bGameLook);
	FlushRenderingCommands();

	CaptureActor = World->SpawnActorDeferred<ASceneCapture2D>(ASceneCapture2D::StaticClass(), FTransform::Identity);
	if (CaptureActor == nullptr)
	{
		OutError = TEXT("non riesco a creare la camera di cattura");
		return false;
	}
	USceneCaptureComponent2D* Capture = CaptureActor->GetCaptureComponent2D();
	// Si scatta a mano, mai da solo: ne' a ogni fotogramma ne' a ogni movimento.
	Capture->bCaptureEveryFrame = false;
	Capture->bCaptureOnMovement = false;
	Capture->bAlwaysPersistRenderingState = true;
	Capture->CaptureSource = Options.bGameLook ? SCS_FinalColorLDR : SCS_SceneColorHDR;
	Capture->TextureTarget = Target.Get();
	Capture->ProjectionType = ECameraProjectionMode::Perspective;
	Capture->FOVAngle = Options.FovDegrees;
	Capture->PostProcessBlendWeight = 1.f;
	Capture->SetShowFlagSettings(RTAreaBorderPlateCamera::ShowFlags(Options.bGameLook));
	CaptureActor->FinishSpawning(FTransform::Identity);

	bStarted = true;
	SettleRendering(TEXT("avvio"));
	return true;
}

void FRTAreaBorderPlateCapture::SettleRendering(const TCHAR* Why)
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

UMaterialInstanceDynamic* FRTAreaBorderPlateCapture::MakeColorMaterial(const FLinearColor& Color, const bool bUnlit)
{
	UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(bUnlit ? FloorBaseMaterial.Get() : BaseMaterial.Get(), GetTransientPackage());
	Material->SetVectorParameterValue(TEXT("Color"), Color);
	return Material;
}

AActor* FRTAreaBorderPlateCapture::SpawnCylinder(const FVector& BaseCenter, const FLinearColor& Color)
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

void FRTAreaBorderPlateCapture::SpawnUnits(const FRTPlateScene& Scene)
{
	const URTHexMapAsset* Map = Board->MapAsset;
	for (const FRTPlateUnit& Unit : Scene.Units)
	{
		const FRTHexCellData* Data = Map->FindCell(Unit.Cell);
		FVector Base = URTHexLibrary::AxialToWorld(Unit.Cell, Board->GetActorLocation(), Map->HexSize, Map->LayerHeight);
		Base.Z += (Data ? static_cast<double>(Data->Height) : 0.0) + RTCellTopZ;

		FLinearColor Color(0.62f, 0.62f, 0.62f);
		switch (Unit.Kind)
		{
		case ERTPlateUnitKind::Friend:  Color = FLinearColor(0.10f, 0.28f, 1.00f); break;
		case ERTPlateUnitKind::Enemy:   Color = FLinearColor(1.00f, 0.20f, 0.15f); break;
		case ERTPlateUnitKind::Neutral: break;
		}
		if (AActor* Spawned = SpawnCylinder(Base, Color))
		{
			Units.Add(Spawned);
		}
	}
}

void FRTAreaBorderPlateCapture::ClearScene()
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

bool FRTAreaBorderPlateCapture::ReadTarget(TArray<FColor>& OutPixels, float& OutMaxLinear, FString& OutError) const
{
	OutMaxLinear = 0.f;
	return Options.bGameLook ? RTAreaBorderPlateImage::ReadPixels(*Target, OutPixels, OutError)
		: RTAreaBorderPlateImage::ReadLinearPixelsAsSrgb(*Target, OutPixels, OutMaxLinear, OutError);
}

bool FRTAreaBorderPlateCapture::CaptureView(const FString& Path, const float PitchDegrees, FString& OutError, double& OutFractionDrawn)
{
	// I punti da inquadrare: i sei vertici di ogni cella, alla quota della sua faccia superiore.
	const URTHexMapAsset* Map = Board->MapAsset;
	TArray<FVector> Points;
	for (int32 I = 0; I < Board->NumInstanceCells(); ++I)
	{
		const FRTCellId Cell = Board->CellForInstance(I);
		const FRTHexCellData* Data = Map->FindCell(Cell);
		FVector Center = URTHexLibrary::AxialToWorld(Cell, Board->GetActorLocation(), Map->HexSize, Map->LayerHeight);
		Center.Z += (Data ? static_cast<double>(Data->Height) : 0.0) + RTCellTopZ;
		Points.Append(URTHexLibrary::HexCorners(Center, Map->HexSize));
		// Un'unita' e' alta: il suo cappello non deve uscire dal quadro.
		Points.Add(Center + FVector(0.0, 0.0, 100.0 * PlateUnitScale.Z));
	}
	const float Aspect = static_cast<float>(Options.Width) / static_cast<float>(Options.Height);
	FVector Location;
	FRotator Rotation;
	if (!RTAreaBorderPlateCamera::Frame(Points, PitchDegrees, Options.FovDegrees, Aspect, Location, Rotation))
	{
		OutError = TEXT("non trovo un'inquadratura che contenga la mappa");
		return false;
	}
	CaptureActor->SetActorLocationAndRotation(Location, Rotation);
	USceneCaptureComponent2D* Capture = CaptureActor->GetCaptureComponent2D();

	// Il primo scatto prepara lo stato di rendering della camera (la sua storia, le risorse create alla prima richiesta) e si butta.
	TArray<FColor> Raw;
	float MaxLinear = 0.f;
	for (int32 Pass = 0; Pass < 2; ++Pass)
	{
		Capture->CaptureScene();
		FlushRenderingCommands();
		CommandletHelpers::TickEngine(World, 1.0 / 30.0);
		if (!ReadTarget(Raw, MaxLinear, OutError))
		{
			return false;
		}
	}

	TArray<FColor> Pixels;
	RTAreaBorderPlateImage::Downsample(Raw, Target->SizeX, Target->SizeY, Options.SuperSample, Pixels);
	OutFractionDrawn = RTAreaBorderPlateImage::FractionDifferentFromBackground(Pixels, Options.Width, Options.Height);
	if (!RTAreaBorderPlateImage::SavePng(Path, Options.Width, Options.Height, Pixels, OutError))
	{
		return false;
	}
	if (OutFractionDrawn < 0.02)
	{
		OutError = FString::Printf(TEXT("l'immagine e' praticamente vuota (%.4f diverso dal fondo): %s"), OutFractionDrawn, *Path);
		return false;
	}
	return true;
}

void FRTAreaBorderPlateCapture::ApplyMeshOverrides(const FRTPlateScene& Scene)
{
	URTAreaBorderComponent* Behind = Board->GetAreaBorderFamily(/*bFront=*/ false);
	URTAreaBorderComponent* Front = Board->GetAreaBorderFamily(/*bFront=*/ true);
	if (Scene.bProbeEnginePlane)
	{
		// Il piano del motore guarda in su: stesso materiale e stessi dati per istanza, mesh diversa.
		Behind->SetStaticMesh(PlaneMesh.Get());
	}
	else if (Options.bPlaneFacingUp)
	{
		UStaticMesh* FacingUp = RTAreaBorderPlateMesh::FacingUp();
		Behind->SetStaticMesh(FacingUp);
		Front->SetStaticMesh(FacingUp);
	}
}

bool FRTAreaBorderPlateCapture::RenderScene(const FRTPlateScene& Scene, TArray<FString>& OutFiles, FString& OutError)
{
	if (!bStarted)
	{
		OutError = TEXT("Start non e' stata chiamata");
		return false;
	}
	const double Begin = FPlatformTime::Seconds();
	ClearScene();

	// Una board nuova per tavola: nessuno stato (velo, aree, tasto) passa da una tavola alla successiva.
	URTHexMapAsset* Map = RTAreaBorderPlates::MakeMap(GetTransientPackage(), Scene.bTwoLayers);
	if (Map == nullptr)
	{
		OutError = TEXT("MakeMap ha dato nullptr");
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
	ApplyMeshOverrides(Scene);
	SettleRendering(*Scene.Id);

	// Il controllo del banco su se' stesso: una board senza un solo proxy di rendering da' immagini nere, e nere vuol dire "il banco
	// non disegna", non "la scena e' vuota". Succede con una scena nulla (`IsClient` falso nel commandlet, `-nullrhi`).
	int32 Primitives = 0;
	int32 WithProxy = 0;
	RTAreaBorderPlateReport::CountProxies(Board, Primitives, WithProxy);
	if (WithProxy == 0)
	{
		OutError = FString::Printf(TEXT("nessuno dei %d componenti della board ha un proxy di rendering: la scena di rendering del mondo "
			"non e' una scena vera (il commandlet deve avere IsClient vero e un RHI vero)"), Primitives);
		return false;
	}

	IFileManager::Get().MakeDirectory(*Options.OutDir, /*Tree=*/ true);
	const FString BaseName = FString::Printf(TEXT("%s-%s"), *Scene.Id, *Scene.Slug);
	FString Diagnostics;
	bool bOk = true;
	for (const RTAreaBorderPlateCamera::FView& View : RTAreaBorderPlateCamera::Views())
	{
		const FString Path = FPaths::Combine(Options.OutDir, FString::Printf(TEXT("%s-%s.png"), *BaseName, View.Suffix));
		FString Error;
		double Fraction = 0.0;
		const bool bCaptured = CaptureView(Path, View.PitchDegrees, Error, Fraction);
		Diagnostics += FString::Printf(TEXT("  - %s: %s, %.1f%% dell'immagine diverso dal fondo%s%s\n"), View.Suffix, *FPaths::GetCleanFilename(Path),
			Fraction * 100.0, bCaptured ? TEXT("") : TEXT(" - FALLITA: "), *Error);
		if (bCaptured)
		{
			OutFiles.Add(Path);
		}
		else
		{
			OutError += Error + TEXT(" ");
			bOk = false;
		}
	}

	const FString TextPath = FPaths::Combine(Options.OutDir, BaseName + TEXT(".txt"));
	FString Text = RTAreaBorderPlates::Describe(Scene);
	Text += TEXT("\nDiagnostica del banco (che cosa la board aveva al momento dello scatto):\n");
	Text += RTAreaBorderPlateReport::Materials(*Board);
	Text += RTAreaBorderPlateReport::Families(*Board);
	Text += FString::Printf(TEXT("  - piano delle aree: %s\n"),
		Scene.bProbeEnginePlane ? TEXT("quello del motore (prova)")
			: (Options.bPlaneFacingUp ? TEXT("quello del BANCO, a triangoli girati (-PlaneFacingUp): NON e' il gioco") : TEXT("quello del gioco, com'e'")));
	Text += TEXT("  - immagini:\n") + Diagnostics;
	Text += FString::Printf(TEXT("  - risoluzione %dx%d, cattura a %dx, angolo di campo %.0f gradi, aspetto %s\n"), Options.Width, Options.Height,
		Options.SuperSample, Options.FovDegrees,
		Options.bGameLook ? TEXT("del motore (immagine finita, tonemapper e bagliore)") : TEXT("neutro (colore della scena prima del post-processo, sRGB tagliato a uno)"));
	if (FFileHelper::SaveStringToFile(Text, *TextPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
	{
		OutFiles.Add(TextPath);
	}
	else
	{
		OutError += FString::Printf(TEXT("non riesco a scrivere %s "), *TextPath);
		bOk = false;
	}

	UE_LOG(LogRTAreaBorderPlates, Display, TEXT("tavola %s: %s in %.2f s, proxy %d/%d"), *Scene.Id, bOk ? TEXT("ok") : TEXT("FALLITA"),
		FPlatformTime::Seconds() - Begin, WithProxy, Primitives);
	return bOk;
}

void FRTAreaBorderPlateCapture::Stop()
{
	if (World == nullptr)
	{
		return;
	}
	ClearScene();
	FlushRenderingCommands();
	CaptureActor = nullptr;
	Target.Reset();
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(/*bInformEngineOfWorld=*/ false);
	World = nullptr;
	bStarted = false;
}
