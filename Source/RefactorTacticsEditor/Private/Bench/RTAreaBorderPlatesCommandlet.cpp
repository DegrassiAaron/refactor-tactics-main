#include "Bench/RTAreaBorderPlatesCommandlet.h"

#include "Bench/RTAreaBorderPlateOutput.h"
#include "Bench/Render/RTAreaBorderPlateCapture.h"
#include "Bench/Render/RTAreaBorderPlateImage.h"
#include "Bench/Scenes/RTAreaBorderPlateCatalog.h"
#include "Bench/Scenes/RTAreaBorderPlateText.h"

#include "HAL/FileManager.h"
#include "HAL/PlatformTime.h"
#include "Misc/App.h"
#include "Misc/FileHelper.h"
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

	/**
	 * Le tavole da scattare. Una sigla di `-Scenes` che il catalogo non ha, o che e' una scena di controllo senza `-Controls`, e' un
	 * errore: una sigla sbagliata ignorata in silenzio farebbe credere che la tavola chiesta sia stata scattata.
	 */
	bool PlatesChooseScenes(const FString& Filter, const bool bControls, TArray<FRTPlateScene>& OutScenes, FString& OutError)
	{
		OutScenes = RTAreaBorderPlates::MakeScenes(bControls);
		if (Filter.IsEmpty())
		{
			return true;
		}
		TArray<FString> WantedIds;
		// Senza `bShouldStopOnSeparator` la virgola chiude il valore, e `-Scenes=A,G` vedrebbe la sola `A`: il chiamante ha gia' letto tutto.
		Filter.ParseIntoArray(WantedIds, TEXT(","), /*InCullEmpty=*/ true);

		const TArray<FRTPlateScene> Everything = RTAreaBorderPlates::MakeScenes(/*bControls=*/ true);
		TArray<FString> Problems;
		for (const FString& Id : WantedIds)
		{
			const FRTPlateScene* Scene = Everything.FindByPredicate([&Id](const FRTPlateScene& Candidate) { return Candidate.Id == Id; });
			if (Scene == nullptr)
			{
				Problems.Add(FString::Printf(TEXT("la sigla \"%s\" non e' nel catalogo"), *Id));
			}
			else if (Scene->IsControl() && !bControls)
			{
				Problems.Add(FString::Printf(TEXT("la tavola \"%s\" e' una scena di controllo (scrive istanze a mano): serve anche -Controls"), *Id));
			}
		}
		if (!Problems.IsEmpty())
		{
			OutError = FString::Join(Problems, TEXT("; "));
			return false;
		}
		OutScenes.RemoveAll([&WantedIds](const FRTPlateScene& Scene) { return !WantedIds.Contains(Scene.Id); });
		return true;
	}

	/** Scrive i file di una tavola riuscita. Falso, con il perche', se un file non si scrive. */
	bool PlatesWriteScene(const FRTPlateScene& Scene, const FRTPlateRender& Render, const FRTPlateCaptureOptions& Options,
		FRTPlateOutcome& Outcome, FString& OutError)
	{
		FString Written;
		for (const FRTPlateView& View : Render.Views)
		{
			const FString Name = RTAreaBorderPlateOutput::PngName(Scene, Options, View.Suffix);
			if (!RTAreaBorderPlateImage::SavePng(FPaths::Combine(Options.OutDir, Name), Options.Width, Options.Height, View.Pixels, OutError))
			{
				return false;
			}
			Outcome.Files.Add(Name);
			Written += FString::Printf(TEXT("  - file scritti: %s\n"), *Name);
		}

		const FString TextName = RTAreaBorderPlateOutput::TextName(Scene, Options, /*bFailed=*/ false);
		FString Text = RTAreaBorderPlates::Describe(Scene, Render.Facts, Options.bGameLook);
		Text += TEXT("\nDiagnostica del banco (che cosa la board aveva al momento dello scatto):\n");
		Text += Render.Diagnostics;
		Text += Written;
		if (!FFileHelper::SaveStringToFile(Text, *FPaths::Combine(Options.OutDir, TextName), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
		{
			OutError = FString::Printf(TEXT("non riesco a scrivere %s"), *TextName);
			return false;
		}
		Outcome.Files.Add(TextName);
		return true;
	}

	/** Il testo di una tavola fallita: la causa, e cio' che il banco sapeva. Nessun PNG. */
	void PlatesWriteFailure(const FRTPlateScene& Scene, const FRTPlateRender& Render, const FRTPlateCaptureOptions& Options,
		FRTPlateOutcome& Outcome)
	{
		const FString TextName = RTAreaBorderPlateOutput::TextName(Scene, Options, /*bFailed=*/ true);
		FString Text = FString::Printf(TEXT("TAVOLA %s FALLITA: nessun PNG scritto. Cause:\n"), *Scene.Id);
		for (const FString& Error : Outcome.Errors)
		{
			Text += FString::Printf(TEXT("  - %s\n"), *Error);
		}
		Text += TEXT("\n");
		Text += RTAreaBorderPlates::Describe(Scene, Render.Facts, Options.bGameLook);
		Text += TEXT("\nDiagnostica del banco (che cosa la board aveva al momento dello scatto):\n");
		Text += Render.Diagnostics;
		if (FFileHelper::SaveStringToFile(Text, *FPaths::Combine(Options.OutDir, TextName), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
		{
			Outcome.Files.Add(TextName);
		}
	}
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
	FParse::Value(*Params, TEXT("SuperSample="), Options.SuperSample);
	Options.SuperSample = FMath::Clamp(Options.SuperSample, 1, 4);
	const bool bControls = FParse::Param(*Params, TEXT("Controls"));

	FString SceneFilter;
	// Senza `bShouldStopOnSeparator` la virgola chiude il valore, e `-Scenes=A,G` vedrebbe la sola `A`.
	FParse::Value(*Params, TEXT("Scenes="), SceneFilter, /*bShouldStopOnSeparator=*/ false);
	TArray<FRTPlateScene> Scenes;
	FString ChooseError;
	if (!PlatesChooseScenes(SceneFilter, bControls, Scenes, ChooseError))
	{
		UE_LOG(LogRTAreaBorderPlatesCommandlet, Error, TEXT("-Scenes=%s: %s. Nessuna immagine scritta."), *SceneFilter, *ChooseError);
		return PlatesExitCannotStart;
	}

	const double Begin = FPlatformTime::Seconds();
	FRTAreaBorderPlateCapture Capture(Options);
	FString Error;
	if (!Capture.Start(Error))
	{
		UE_LOG(LogRTAreaBorderPlatesCommandlet, Error, TEXT("Il banco non parte: %s"), *Error);
		return PlatesExitCannotStart;
	}

	// La cartella si svuota dei SOLI file che il banco produce: quelli di un lancio precedente non si mescolano ai nuovi, e una tavola
	// che fallisce non lascia in sede il suo PNG di prima.
	IFileManager::Get().MakeDirectory(*Options.OutDir, /*Tree=*/ true);
	const TArray<FString> Removed = RTAreaBorderPlateOutput::CleanOutputDir(Options.OutDir, RTAreaBorderPlates::MakeScenes(/*bControls=*/ true), Options);
	UE_LOG(LogRTAreaBorderPlatesCommandlet, Display, TEXT("cartella %s: tolti %d file del banco di un lancio precedente"), *Options.OutDir, Removed.Num());

	TArray<FRTPlateOutcome> Outcomes;
	for (const FRTPlateScene& Scene : Scenes)
	{
		FRTPlateOutcome Outcome;
		Outcome.Id = Scene.Id;
		if (Scene.HasLines() && !Options.bGameLook)
		{
			UE_LOG(LogRTAreaBorderPlatesCommandlet, Warning,
				TEXT("tavola %s: imposta linee (percorso, mira, tiro interrotto) che l'aspetto neutro non mostra nel PNG; il testo lo dice, -GameLook le mostra"),
				*Scene.Id);
		}
		const FRTPlateRender Render = Capture.RenderScene(Scene);
		Outcome.Errors = Render.Errors;
		Outcome.Checks = Render.CheckLines;
		if (Render.Passed())
		{
			FString WriteError;
			if (!PlatesWriteScene(Scene, Render, Options, Outcome, WriteError))
			{
				Outcome.Errors.Add(WriteError);
			}
		}
		Outcome.bPassed = Outcome.Errors.IsEmpty();
		if (!Outcome.bPassed)
		{
			// Una tavola che fallisce non lascia nessun PNG: nemmeno quelli che una scrittura a meta' puo' aver gia' fatto.
			for (const FString& File : Outcome.Files)
			{
				if (File.EndsWith(TEXT(".png")))
				{
					IFileManager::Get().Delete(*FPaths::Combine(Options.OutDir, File), /*RequireExists=*/ false, /*EvenReadOnly=*/ true);
				}
			}
			Outcome.Files.Reset();
			PlatesWriteFailure(Scene, Render, Options, Outcome);
			UE_LOG(LogRTAreaBorderPlatesCommandlet, Error, TEXT("Tavola %s FALLITA: %s"), *Scene.Id, *FString::Join(Outcome.Errors, TEXT(" | ")));
		}
		Outcomes.Add(Outcome);
	}
	Capture.Stop();

	const bool bAllPassed = !Outcomes.ContainsByPredicate([](const FRTPlateOutcome& Outcome) { return !Outcome.bPassed; });
	const FString ManifestPath = FPaths::Combine(Options.OutDir, RTAreaBorderPlateOutput::ManifestName(Options));
	if (!FFileHelper::SaveStringToFile(RTAreaBorderPlateOutput::ManifestText(Options, SceneFilter, bControls, Outcomes), *ManifestPath,
			FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
	{
		UE_LOG(LogRTAreaBorderPlatesCommandlet, Error, TEXT("non riesco a scrivere il manifest %s"), *ManifestPath);
		return PlatesExitSceneFailed;
	}

	for (const FRTPlateOutcome& Outcome : Outcomes)
	{
		for (const FString& File : Outcome.Files)
		{
			UE_LOG(LogRTAreaBorderPlatesCommandlet, Display, TEXT("scritto: %s"), *FPaths::Combine(Options.OutDir, File));
		}
	}
	UE_LOG(LogRTAreaBorderPlatesCommandlet, Display, TEXT("Banco di resa: %s, %.1f s, cartella %s"), bAllPassed ? TEXT("tutte le tavole riuscite") : TEXT("ALMENO UNA TAVOLA FALLITA"),
		FPlatformTime::Seconds() - Begin, *Options.OutDir);
	return bAllPassed ? PlatesExitOk : PlatesExitSceneFailed;
}
