#include "Bench/RTAreaBorderPlateOutput.h"

#include "Bench/Render/RTAreaBorderPlateCamera.h"

#include "DataDrivenShaderPlatformInfo.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformProcess.h"
#include "Misc/CommandLine.h"
#include "Misc/DateTime.h"
#include "Misc/Paths.h"
#include "RHIGlobals.h"

namespace
{
	/** Lancia `git` nella cartella del progetto. Falso se non parte o se esce con un errore. */
	bool OutputRunGit(const FString& Arguments, FString& OutText)
	{
		int32 ReturnCode = INDEX_NONE;
		FString StdErr;
		if (!FPlatformProcess::ExecProcess(TEXT("git"), *Arguments, &ReturnCode, &OutText, &StdErr, *FPaths::ProjectDir()) || ReturnCode != 0)
		{
			OutText.Reset();
			return false;
		}
		OutText.TrimStartAndEndInline();
		return true;
	}
}

FString RTAreaBorderPlateOutput::BaseName(const FRTPlateScene& Scene, const FRTPlateCaptureOptions& Options)
{
	return FString::Printf(TEXT("%s%s-%s%s"), Scene.IsControl() ? TEXT("controllo-") : TEXT(""), *Scene.Id, *Scene.Slug, *Options.NameSuffix());
}

FString RTAreaBorderPlateOutput::PngName(const FRTPlateScene& Scene, const FRTPlateCaptureOptions& Options, const FString& ViewSuffix)
{
	return FString::Printf(TEXT("%s-%s.png"), *BaseName(Scene, Options), *ViewSuffix);
}

FString RTAreaBorderPlateOutput::TextName(const FRTPlateScene& Scene, const FRTPlateCaptureOptions& Options, const bool bFailed)
{
	return FString::Printf(TEXT("%s%s.txt"), *BaseName(Scene, Options), bFailed ? TEXT("-FALLITA") : TEXT(""));
}

FString RTAreaBorderPlateOutput::ManifestName(const FRTPlateCaptureOptions& Options)
{
	return FString::Printf(TEXT("manifest%s.txt"), *Options.NameSuffix());
}

TArray<FString> RTAreaBorderPlateOutput::CleanOutputDir(const FString& OutDir, const TArray<FRTPlateScene>& AllScenes, const FRTPlateCaptureOptions& Options)
{
	TSet<FString> Known;
	Known.Add(ManifestName(Options));
	for (const FRTPlateScene& Scene : AllScenes)
	{
		for (const RTAreaBorderPlateCamera::FView& View : RTAreaBorderPlateCamera::Views())
		{
			Known.Add(PngName(Scene, Options, View.Suffix));
		}
		Known.Add(TextName(Scene, Options, /*bFailed=*/ false));
		Known.Add(TextName(Scene, Options, /*bFailed=*/ true));
	}

	TArray<FString> Removed;
	TArray<FString> Present;
	IFileManager::Get().FindFiles(Present, *FPaths::Combine(OutDir, TEXT("*")), /*Files=*/ true, /*Directories=*/ false);
	for (const FString& Name : Present)
	{
		if (Known.Contains(Name) && IFileManager::Get().Delete(*FPaths::Combine(OutDir, Name), /*RequireExists=*/ false, /*EvenReadOnly=*/ true))
		{
			Removed.Add(Name);
		}
	}
	return Removed;
}

FString RTAreaBorderPlateOutput::ManifestText(const FRTPlateCaptureOptions& Options, const FString& SceneFilter, const bool bControls,
	const TArray<FRTPlateOutcome>& Outcomes)
{
	FString Sha;
	FString Branch;
	FString Dirty;
	const bool bGit = OutputRunGit(TEXT("rev-parse HEAD"), Sha) && OutputRunGit(TEXT("rev-parse --abbrev-ref HEAD"), Branch);
	// Le modifiche non committate ai file seguiti: chi legge sa se le immagini vengono da un commit o da un albero in lavorazione.
	const bool bHaveStatus = bGit && OutputRunGit(TEXT("status --porcelain --untracked-files=no"), Dirty);

	FString Out;
	Out += TEXT("Banco di resa delle aree a bordo (RTAreaBorderPlates): manifest di questo lancio.\n");
	Out += TEXT("Non e' la PIE: niente HUD, niente camera di gioco, luci di prova, unita' finte.\n\n");
	Out += FString::Printf(TEXT("Commit: %s\n"), bGit ? *Sha : TEXT("sconosciuto (git non risponde)"));
	Out += FString::Printf(TEXT("Albero: %s\n"), !bHaveStatus ? TEXT("sconosciuto") : (Dirty.IsEmpty() ? TEXT("pulito") : TEXT("SPORCO: ci sono modifiche non committate ai file seguiti")));
	Out += FString::Printf(TEXT("Ramo: %s\n"), bGit ? *Branch : TEXT("sconosciuto"));
	Out += FString::Printf(TEXT("Data e ora (locali): %s\n"), *FDateTime::Now().ToString(TEXT("%Y-%m-%d %H:%M:%S")));
	Out += FString::Printf(TEXT("Riga di comando: %s\n"), FCommandLine::Get());
	Out += FString::Printf(TEXT("Opzioni: aspetto %s; SuperSample %d; -Controls %s; tavole %s\n"),
		Options.bGameLook ? TEXT("del motore (-GameLook)") : TEXT("neutro"), Options.SuperSample, bControls ? TEXT("si") : TEXT("no"),
		SceneFilter.IsEmpty() ? TEXT("tutte quelle del catalogo") : *SceneFilter);
	Out += FString::Printf(TEXT("Cartella: %s\n"), *Options.OutDir);
	Out += FString::Printf(TEXT("Piattaforma di shader: %s (RHI: %s)\n"), *FDataDrivenShaderPlatformInfo::GetName(GMaxRHIShaderPlatform).ToString(),
		*GRHIAdapterName);

	Out += TEXT("\nTavole:\n");
	TArray<FString> Files;
	for (const FRTPlateOutcome& Outcome : Outcomes)
	{
		Out += FString::Printf(TEXT("  - %s: %s\n"), *Outcome.Id, Outcome.bPassed ? TEXT("riuscita") : TEXT("FALLITA, nessun PNG scritto"));
		for (const FString& Error : Outcome.Errors)
		{
			Out += FString::Printf(TEXT("      %s\n"), *Error);
		}
		for (const FString& Check : Outcome.Checks)
		{
			Out += FString::Printf(TEXT("      - %s\n"), *Check);
		}
		Files.Append(Outcome.Files);
	}

	Out += TEXT("\nChe cosa il banco NON prova (vale per ogni tavola, anche quando e' riuscita):\n");
	Out += TEXT("  - l'orientamento dei lati: il controllo dei pixel conferma che un'area si vede, non che i lati accesi siano quelli giusti. Una maschera\n");
	Out += TEXT("    ruotata di 60 gradi lascerebbe le tavole verdi: l'orientamento dei lati lo verifica chi guarda.\n");
	Out += TEXT("  - nell'aspetto -GameLook il controllo dei pixel non gira (riga per riga, qui sopra), e le linee non sono verificate a pixel in nessun aspetto.\n");
	Out += TEXT("  - la resa nel gioco: HUD, camera di gioco, luci e post-processo del livello, unita' vere, input. Non e' la PIE e non ne sostituisce una voce.\n");

	Out += TEXT("\nFile prodotti:\n");
	for (const FString& File : Files)
	{
		Out += FString::Printf(TEXT("  - %s\n"), *File);
	}
	return Out;
}
