#include "Bench/Render/RTAreaBorderPlateCapture.h"

#include "Bench/Render/RTAreaBorderPlateCamera.h"
#include "Bench/Render/RTAreaBorderPlateImage.h"
#include "Bench/Render/RTAreaBorderPlateLog.h"
#include "Bench/Render/RTAreaBorderPlateReport.h"
#include "Bench/Scenes/RTAreaBorderPlateScene.h"

#include "Commandlets/Commandlet.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/Engine.h"
#include "Engine/SceneCapture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "HAL/PlatformTime.h"
#include "Map/Actor/RTHexMapActor.h"
#include "Map/Actor/RTMapVisuals.h"
#include "Map/RTHexLibrary.h"
#include "Map/RTHexMapAsset.h"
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
	// Un nome di flag che il motore non conosce lo ignora in silenzio: il banco girerebbe con un flag acceso che crede spento.
	const TArray<FString> UnknownFlags = RTAreaBorderPlateCamera::UnknownShowFlags(Options.bGameLook);
	if (!UnknownFlags.IsEmpty())
	{
		OutError = FString::Printf(TEXT("flag di mostra che il motore non conosce (verrebbero ignorati): %s"), *FString::Join(UnknownFlags, TEXT(", ")));
		return false;
	}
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

bool FRTAreaBorderPlateCapture::ReadTarget(TArray<FColor>& OutPixels, FString& OutError) const
{
	return Options.bGameLook ? RTAreaBorderPlateImage::ReadPixels(*Target, OutPixels, OutError)
		: RTAreaBorderPlateImage::ReadLinearPixelsAsSrgb(*Target, OutPixels, OutError);
}

bool FRTAreaBorderPlateCapture::CaptureView(const float PitchDegrees, FRTPlateView& OutView, FString& OutError)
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

	// Il primo scatto prepara lo stato di rendering della camera (la sua storia, le risorse create alla prima richiesta) e si butta senza
	// leggerlo; il secondo si legge.
	TArray<FColor> Raw;
	for (int32 Pass = 0; Pass < 2; ++Pass)
	{
		Capture->CaptureScene();
		FlushRenderingCommands();
		CommandletHelpers::TickEngine(World, 1.0 / 30.0);
	}
	if (!ReadTarget(Raw, OutError))
	{
		return false;
	}

	RTAreaBorderPlateImage::Downsample(Raw, Target->SizeX, Target->SizeY, Options.SuperSample, OutView.Pixels);
	OutView.FractionDrawn = RTAreaBorderPlateImage::FractionDifferentFromBackground(OutView.Pixels, Options.Width, Options.Height);
	OutView.Pose.Location = Location;
	OutView.Pose.Rotation = Rotation;
	OutView.Pose.FovDegrees = Options.FovDegrees;
	OutView.Pose.Width = Options.Width;
	OutView.Pose.Height = Options.Height;
	return true;
}

FRTPlateRender FRTAreaBorderPlateCapture::RenderScene(const FRTPlateScene& Scene)
{
	FRTPlateRender Result;
	if (!bStarted)
	{
		Result.Errors.Add(TEXT("Start non e' stata chiamata"));
		return Result;
	}
	const double Begin = FPlatformTime::Seconds();

	FString BuildError;
	if (!Stage.BuildScene(Scene, BuildError))
	{
		Result.Errors.Add(BuildError);
		return Result;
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
		Result.Errors.Add(FString::Printf(TEXT("nessuno dei %d componenti della board ha un proxy di rendering: la scena di rendering del mondo "
			"non e' una scena vera (il commandlet deve avere IsClient vero e un RHI vero)"), Primitives));
		return Result;
	}

	// Che cosa la board riporta e mostra: il testo lo dice da qui, e la tavola fallisce se cio' che ha chiesto non e' cio' che la board ha.
	Result.Facts = RTAreaBorderPlates::ReadBoard(*Board, Scene);
	for (const FString& Mismatch : Result.Facts.Mismatches)
	{
		Result.Errors.Add(FString::Printf(TEXT("la tavola e la board non coincidono: %s"), *Mismatch));
	}
	if (!Result.Facts.Unclaimed.IsEmpty())
	{
		Result.Errors.Add(FString::Printf(TEXT("la board mostra %d istanze che nessuna area della tavola spiega"), Result.Facts.Unclaimed.Num()));
	}
	RTAreaBorderPlateChecks::VerifyFamilies(*Board, Result.Facts, Result.Errors);
	Result.CheckLines.Add(TEXT("coerenza fra la tavola e la board (celle di ogni area, famiglie, strati, muri): eseguita"));
	Result.CheckLines.Add(TEXT("struttura delle famiglie (istanze, materiale, mappa di shader completa, proxy di rendering): eseguita"));

	FString ViewLines;
	FString PixelLines;
	for (const RTAreaBorderPlateCamera::FView& View : RTAreaBorderPlateCamera::Views())
	{
		FRTPlateView Shot;
		Shot.Suffix = View.Suffix;
		FString Error;
		if (!CaptureView(View.PitchDegrees, Shot, Error))
		{
			Result.Errors.Add(FString::Printf(TEXT("immagine %s: %s"), View.Suffix, *Error));
			ViewLines += FString::Printf(TEXT("  - %s: FALLITA: %s\n"), View.Suffix, *Error);
			continue;
		}
		ViewLines += FString::Printf(TEXT("  - %s: %.1f%% dell'immagine diverso dal fondo\n"), View.Suffix, Shot.FractionDrawn * 100.0);
		if (Shot.FractionDrawn < 0.02)
		{
			Result.Errors.Add(FString::Printf(TEXT("immagine %s: praticamente vuota (%.4f diverso dal fondo)"), View.Suffix, Shot.FractionDrawn));
		}
		// Nell'aspetto di gioco il tonemapper e il bagliore spostano i colori: il confronto con quello della palette non vale.
		if (!Options.bGameLook)
		{
			RTAreaBorderPlateChecks::VerifyPixels(*Board, Result.Facts, Shot.Pose, View.Suffix, Shot.Pixels, Result.Errors, PixelLines);
		}
		Result.Views.Add(MoveTemp(Shot));
	}

	// Il manifest dice, tavola per tavola, che cosa il banco ha controllato e che cosa no: nell'aspetto di gioco il controllo dei pixel non gira.
	if (Options.bGameLook)
	{
		Result.CheckLines.Add(TEXT("controllo dei pixel per area: NON ESEGUITO (aspetto -GameLook: il tonemapper e il bagliore spostano i colori, e il confronto con la palette non vale)"));
	}
	else
	{
		int32 AreasWithInstances = 0;
		for (const FRTPlateAreaFact& Area : Result.Facts.Areas)
		{
			AreasWithInstances += Area.Instances.IsEmpty() ? 0 : 1;
		}
		Result.CheckLines.Add(FString::Printf(TEXT("controllo dei pixel per area: eseguito (aree controllate: %d, immagini: %d; tolleranza %d per canale, almeno %d pixel per area)"),
			AreasWithInstances, RTAreaBorderPlateCamera::Views().Num(), RTAreaBorderPlateChecks::ColorTolerance, RTAreaBorderPlateChecks::MinMatchingPixels));
	}
	if (Scene.HasLines())
	{
		Result.CheckLines.Add(Options.bGameLook
			? TEXT("linee (percorso, mira, tiro interrotto): impostate, compaiono nell'immagine; NON verificate a pixel (le guarda chi guarda)")
			: TEXT("linee (percorso, mira, tiro interrotto): impostate, NON compaiono nell'immagine neutra e non sono verificate a pixel"));
	}
	Result.CheckLines.Add(TEXT("orientamento dei lati accesi: NON verificato dal banco (il controllo dei pixel dice che un'area si vede, non che i lati accesi siano quelli giusti): lo verifica chi guarda"));

	Result.Diagnostics += RTAreaBorderPlateReport::Materials(*Board);
	Result.Diagnostics += RTAreaBorderPlateReport::Families(*Board);
	Result.Diagnostics += TEXT("  - piano delle aree: quello del gioco, com'e'\n");
	Result.Diagnostics += Options.bGameLook
		? TEXT("  - controllo dei pixel per area: non applicato nell'aspetto del motore (tonemapper e bagliore spostano i colori)\n")
		: FString::Printf(TEXT("  - controllo dei pixel per area (tolleranza %d per canale, almeno %d pixel):\n"),
			RTAreaBorderPlateChecks::ColorTolerance, RTAreaBorderPlateChecks::MinMatchingPixels) + PixelLines;
	Result.Diagnostics += TEXT("  - immagini:\n") + ViewLines;
	Result.Diagnostics += FString::Printf(TEXT("  - risoluzione %dx%d, cattura a %dx, angolo di campo %.0f gradi, aspetto %s\n"), Options.Width, Options.Height,
		Options.SuperSample, Options.FovDegrees,
		Options.bGameLook ? TEXT("del motore (immagine finita, tonemapper e bagliore)") : TEXT("neutro (colore della scena prima del post-processo, sRGB tagliato a uno)"));

	UE_LOG(LogRTAreaBorderPlates, Display, TEXT("tavola %s: %s in %.2f s, proxy %d/%d"), *Scene.Id, Result.Passed() ? TEXT("ok") : TEXT("FALLITA"),
		FPlatformTime::Seconds() - Begin, WithProxy, Primitives);
	return Result;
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
