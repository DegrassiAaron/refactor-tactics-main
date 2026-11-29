#include "Bench/Render/RTAreaBorderPlateCamera.h"

namespace
{
	const RTAreaBorderPlateCamera::FView PlateViewTable[] = { { TEXT("top"), -90.f }, { TEXT("obl"), -40.f } };
}

TArrayView<const RTAreaBorderPlateCamera::FView> RTAreaBorderPlateCamera::Views()
{
	return MakeArrayView(PlateViewTable);
}

bool RTAreaBorderPlateCamera::Frame(const TArray<FVector>& Points, const float PitchDegrees, const float HorizontalFovDegrees, const float Aspect,
	FVector& OutLocation, FRotator& OutRotation)
{
	OutRotation = FRotator(PitchDegrees, -90.0, 0.0);
	const FRotationMatrix Axes(OutRotation);
	const FVector Forward = Axes.GetScaledAxis(EAxis::X);
	const FVector Right = Axes.GetScaledAxis(EAxis::Y);
	const FVector Up = Axes.GetScaledAxis(EAxis::Z);

	FBox Box(ForceInit);
	for (const FVector& Point : Points)
	{
		Box += Point;
	}
	const FVector Aim = Box.GetCenter();
	const double TanH = FMath::Tan(FMath::DegreesToRadians(static_cast<double>(HorizontalFovDegrees) * 0.5));
	const double TanV = TanH / static_cast<double>(Aspect);

	for (double Distance = 400.0; Distance < 400000.0; Distance *= 1.01)
	{
		const FVector Eye = Aim - Forward * Distance;
		bool bFits = true;
		for (const FVector& Point : Points)
		{
			const FVector Offset = Point - Eye;
			const double Depth = Offset | Forward;
			if (Depth < 50.0 || FMath::Abs(Offset | Right) > Depth * TanH * 0.95 || FMath::Abs(Offset | Up) > Depth * TanV * 0.92)
			{
				bFits = false;
				break;
			}
		}
		if (bFits)
		{
			OutLocation = Eye;
			return true;
		}
	}
	return false;
}

namespace
{
	/** I nomi dei flag che la cattura spegne. */
	TArray<const TCHAR*> CameraFlagsOff(const bool bGameLook)
	{
		// Sempre spenti: l'esposizione fissa (senza adattamento l'esposizione vale uno), e tutto cio' che cambia da un fotogramma
		// all'altro o dipende da un'immagine precedente.
		TArray<const TCHAR*> Off = { TEXT("EyeAdaptation"), TEXT("MotionBlur"), TEXT("TemporalAA"), TEXT("Fog"), TEXT("Atmosphere"),
			TEXT("VolumetricFog"), TEXT("AmbientOcclusion"), TEXT("ScreenSpaceReflections"), TEXT("DepthOfField"), TEXT("LensFlares"),
			TEXT("Vignette"), TEXT("Grain"), TEXT("SceneColorFringe"), TEXT("DynamicShadows"), TEXT("ContactShadows") };
		if (!bGameLook)
		{
			// Niente curva del tonemapper e niente bagliore del motore: il colore a schermo e' quello che il materiale scrive.
			Off.Append({ TEXT("Tonemapper"), TEXT("Bloom") });
		}
		return Off;
	}
}

TArray<FString> RTAreaBorderPlateCamera::UnknownShowFlags(const bool bGameLook)
{
	TArray<FString> Unknown;
	for (const TCHAR* Name : CameraFlagsOff(bGameLook))
	{
		if (FEngineShowFlags::FindIndexByName(Name) == INDEX_NONE)
		{
			Unknown.Add(Name);
		}
	}
	return Unknown;
}

TArray<FEngineShowFlagsSetting> RTAreaBorderPlateCamera::ShowFlags(const bool bGameLook)
{
	const TArray<const TCHAR*> Off = CameraFlagsOff(bGameLook);
	TArray<FEngineShowFlagsSetting> Settings;
	for (const TCHAR* Name : Off)
	{
		FEngineShowFlagsSetting Setting;
		Setting.ShowFlagName = Name;
		Setting.Enabled = false;
		Settings.Add(Setting);
	}
	return Settings;
}
