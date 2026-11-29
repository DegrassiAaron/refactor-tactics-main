#include "Bench/RTAreaBorderPlatesCommandlet.h"

#include "Bench/RTAreaBorderPlateCapture.h"
#include "Bench/RTAreaBorderPlates.h"

#include "HAL/PlatformTime.h"
#include "Misc/App.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "RHIGlobals.h"

DEFINE_LOG_CATEGORY_STATIC(LogRTAreaBorderPlatesCommandlet, Log, All);

namespace
{
	/** I codici di uscita, uno per ragione: chi lancia il banco li legge senza aprire il log. */
	constexpr int32 PlatesExitOk = 0;
	constexpr int32 PlatesExitSceneFailed = 1;
	constexpr int32 PlatesExitCannotStart = 2;
}

URTAreaBorderPlatesCommandlet::URTAreaBorderPlatesCommandlet()
{
	// Attenzione: `IsClient` VERO, e non e' un dettaglio: l'avvio copia questi flag in `GIsClient`, e `FRendererModule::AllocateScene` crea una
	// scena di rendering vera solo con `GIsClient && FApp::CanEverRender() && !GUsingNullRHI`. Con `IsClient = false` (come gli altri
	// commandlet dell'Editor, che non disegnano) il mondo riceve una `FNULLSceneInterface`: i componenti si registrano, non hanno mai un
	// proxy di rendering e ogni cattura esce nera, senza un errore.
	IsClient = true;
	IsServer = false;
	IsEditor = true;
	LogToConsole = true;
}

int32 URTAreaBorderPlatesCommandlet::Main(const FString& Params)
{
	// Prima di tutto: senza un RHI vero il banco non deve nemmeno partire a meta'. `-nullrhi`, o l'assenza di
	// `-AllowCommandletRendering`, daranno immagini nere o un crash piu' avanti, e il messaggio sarebbe quello sbagliato.
	if (!FApp::CanEverRender() || GUsingNullRHI || !IsAllowCommandletRendering())
	{
		UE_LOG(LogRTAreaBorderPlatesCommandlet, Error,
			TEXT("Il banco di resa ha bisogno del rendering vero: lancialo con -AllowCommandletRendering e senza -nullrhi "
				"(CanEverRender=%d, NullRHI=%d, AllowCommandletRendering=%d). Nessuna immagine scritta."),
			FApp::CanEverRender() ? 1 : 0, GUsingNullRHI ? 1 : 0, IsAllowCommandletRendering() ? 1 : 0);
		return PlatesExitCannotStart;
	}

	FRTPlateCaptureOptions Options;
	if (!FParse::Value(*Params, TEXT("Out="), Options.OutDir) || Options.OutDir.IsEmpty() || FPaths::IsRelative(Options.OutDir))
	{
		UE_LOG(LogRTAreaBorderPlatesCommandlet, Error,
			TEXT("Manca -Out=<cartella assoluta> (ricevuto \"%s\"). Nessuna immagine scritta."), *Options.OutDir);
		return PlatesExitCannotStart;
	}
	FPaths::NormalizeDirectoryName(Options.OutDir);
	Options.bGameLook = FParse::Param(*Params, TEXT("GameLook"));
	Options.bPlaneFacingUp = FParse::Param(*Params, TEXT("PlaneFacingUp"));
	FParse::Value(*Params, TEXT("SuperSample="), Options.SuperSample);
	Options.SuperSample = FMath::Clamp(Options.SuperSample, 1, 4);

	FString SceneFilter;
	// Senza `bShouldStopOnSeparator` la virgola chiude il valore, e `-Scenes=A,G` vedrebbe la sola `A`.
	FParse::Value(*Params, TEXT("Scenes="), SceneFilter, /*bShouldStopOnSeparator=*/ false);
	TArray<FString> WantedIds;
	SceneFilter.ParseIntoArray(WantedIds, TEXT(","), /*InCullEmpty=*/ true);

	TArray<FRTPlateScene> Scenes = RTAreaBorderPlates::MakeScenes();
	if (!WantedIds.IsEmpty())
	{
		Scenes.RemoveAll([&WantedIds](const FRTPlateScene& Scene) { return !WantedIds.Contains(Scene.Id); });
		if (Scenes.IsEmpty())
		{
			UE_LOG(LogRTAreaBorderPlatesCommandlet, Error, TEXT("Nessuna tavola con le sigle date (-Scenes=%s)."), *SceneFilter);
			return PlatesExitCannotStart;
		}
	}

	const double Begin = FPlatformTime::Seconds();
	FRTAreaBorderPlateCapture Capture(Options);
	FString Error;
	if (!Capture.Start(Error))
	{
		UE_LOG(LogRTAreaBorderPlatesCommandlet, Error, TEXT("Il banco non parte: %s"), *Error);
		return PlatesExitCannotStart;
	}

	int32 Failed = 0;
	TArray<FString> Written;
	for (const FRTPlateScene& Scene : Scenes)
	{
		FString SceneError;
		if (!Capture.RenderScene(Scene, Written, SceneError))
		{
			++Failed;
			UE_LOG(LogRTAreaBorderPlatesCommandlet, Error, TEXT("Tavola %s FALLITA: %s"), *Scene.Id, *SceneError);
		}
	}
	Capture.Stop();

	for (const FString& Path : Written)
	{
		UE_LOG(LogRTAreaBorderPlatesCommandlet, Display, TEXT("scritto: %s"), *Path);
	}
	UE_LOG(LogRTAreaBorderPlatesCommandlet, Display, TEXT("Banco di resa: %d tavole richieste, %d fallite, %.1f s, cartella %s"),
		Scenes.Num(), Failed, FPlatformTime::Seconds() - Begin, *Options.OutDir);
	return Failed == 0 ? PlatesExitOk : PlatesExitSceneFailed;
}
