#include "Bench/Render/RTAreaBorderPlateCapture.h"

#include "Bench/Render/RTAreaBorderPlateCamera.h"
#include "Bench/Render/RTAreaBorderPlateImage.h"
#include "Bench/Render/RTAreaBorderPlateLog.h"
#include "Bench/Render/RTAreaBorderPlateReport.h"
#include "Bench/Scenes/RTAreaBorderPlateScene.h"
#include "Bench/Scenes/RTAreaBorderPlateText.h"

#include "Commandlets/Commandlet.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/Engine.h"
#include "Engine/SceneCapture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformTime.h"
#include "Map/Actor/RTHexMapActor.h"
#include "Map/Actor/RTMapVisuals.h"
#include "Map/RTHexLibrary.h"
#include "Map/RTHexMapAsset.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "RenderingThread.h"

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
	if (!Stage.Start(OutError))
	{
		return false;
	}
	UWorld* World = Stage.GetStageWorld();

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
	Stage.SettleRendering(TEXT("avvio"));
	return true;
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
	const ARTHexMapActor* Board = Stage.GetBoard();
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
		Points.Add(Center + FVector(0.0, 0.0, 100.0 * FRTAreaBorderPlateStage::UnitScale().Z));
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
	UWorld* World = Stage.GetStageWorld();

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

bool FRTAreaBorderPlateCapture::RenderScene(const FRTPlateScene& Scene, TArray<FString>& OutFiles, FString& OutError)
{
	if (!bStarted)
	{
		OutError = TEXT("Start non e' stata chiamata");
		return false;
	}
	const double Begin = FPlatformTime::Seconds();

	if (!Stage.BuildScene(Scene, OutError))
	{
		return false;
	}
	Stage.SettleRendering(*Scene.Id);
	const ARTHexMapActor* Board = Stage.GetBoard();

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
	Text += TEXT("  - piano delle aree: quello del gioco, com'e'\n");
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
	if (Stage.GetStageWorld() == nullptr)
	{
		return;
	}
	CaptureActor = nullptr;
	Target.Reset();
	Stage.Stop();
	bStarted = false;
}
