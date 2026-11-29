#include "Bench/Render/RTAreaBorderPlateChecks.h"

#include "Bench/Render/RTAreaBorderPlateReport.h"
#include "Bench/Scenes/RTAreaBorderPlateFacts.h"
#include "Map/Actor/RTHexMapActor.h"
#include "Map/RTHexLibrary.h"
#include "Map/RTHexMapAsset.h"

namespace
{
	/** Il punto sta dentro il poligono convesso `Polygon` (in pixel)? */
	bool ChecksInsideConvex(const TArray<FVector2D>& Polygon, const FVector2D& Point)
	{
		bool bAnyPositive = false;
		bool bAnyNegative = false;
		for (int32 I = 0; I < Polygon.Num(); ++I)
		{
			const FVector2D& A = Polygon[I];
			const FVector2D& B = Polygon[(I + 1) % Polygon.Num()];
			const double Cross = (B.X - A.X) * (Point.Y - A.Y) - (B.Y - A.Y) * (Point.X - A.X);
			bAnyPositive = bAnyPositive || Cross > 0.0;
			bAnyNegative = bAnyNegative || Cross < 0.0;
		}
		return !(bAnyPositive && bAnyNegative);
	}

	int32 ChecksColorDistance(const FColor& A, const FColor& B)
	{
		return FMath::Max3(FMath::Abs(static_cast<int32>(A.R) - B.R), FMath::Abs(static_cast<int32>(A.G) - B.G),
			FMath::Abs(static_cast<int32>(A.B) - B.B));
	}

	FString ChecksHexText(const FColor& Color)
	{
		return FString::Printf(TEXT("#%02X%02X%02X"), Color.R, Color.G, Color.B);
	}
}

void RTAreaBorderPlateChecks::VerifyFamilies(const ARTHexMapActor& Board, const FRTPlateBoardFacts& Facts, TArray<FString>& OutErrors)
{
	TArray<FString> UsedBy[2];
	for (const FRTPlateAreaFact& Area : Facts.Areas)
	{
		if (Area.Instances.IsEmpty())
		{
			OutErrors.Add(FString::Printf(TEXT("l'area '%s' (%s) non ha nessuna istanza mostrata: ne' dietro ne' davanti alle unita'"),
				*Area.Label, *UEnum::GetValueAsString(Area.Meaning)));
			continue;
		}
		for (const FRTAreaBorderInstance& Instance : Area.Instances)
		{
			UsedBy[Instance.bFront ? 1 : 0].AddUnique(Area.Label);
		}
	}

	for (int32 Family = 0; Family < 2; ++Family)
	{
		if (UsedBy[Family].IsEmpty())
		{
			continue;
		}
		const FRTPlateFamilyState State = RTAreaBorderPlateReport::FamilyState(Board, /*bFront=*/ Family == 1);
		const FString Who = FString::Printf(TEXT("la famiglia %s (usata da: %s)"), *State.Name, *FString::Join(UsedBy[Family], TEXT(", ")));
		if (State.Shown == 0)
		{
			OutErrors.Add(FString::Printf(TEXT("%s non mostra nessuna istanza"), *Who));
		}
		if (!State.bHasMaterial)
		{
			OutErrors.Add(FString::Printf(TEXT("%s non ha un materiale"), *Who));
		}
		else if (!State.bShaderMapComplete)
		{
			OutErrors.Add(FString::Printf(TEXT("%s: la mappa di shader di %s NON e' completa, il materiale non e' compilato"), *Who, *State.MaterialPath));
		}
		if (!State.bHasProxy)
		{
			OutErrors.Add(FString::Printf(TEXT("%s non ha un proxy di rendering: il componente non disegna"), *Who));
		}
	}
}

bool RTAreaBorderPlateChecks::ProjectToImage(const FRTPlateViewPose& Pose, const FVector& World, FVector2D& OutPixel)
{
	const FRotationMatrix Axes(Pose.Rotation);
	const FVector Forward = Axes.GetScaledAxis(EAxis::X);
	const FVector Right = Axes.GetScaledAxis(EAxis::Y);
	const FVector Up = Axes.GetScaledAxis(EAxis::Z);

	const FVector Offset = World - Pose.Location;
	const double Depth = Offset | Forward;
	if (Depth <= 1.0 || Pose.Width <= 0 || Pose.Height <= 0)
	{
		return false;
	}
	const double TanH = FMath::Tan(FMath::DegreesToRadians(static_cast<double>(Pose.FovDegrees) * 0.5));
	const double TanV = TanH / (static_cast<double>(Pose.Width) / static_cast<double>(Pose.Height));
	const double Nx = (Offset | Right) / (Depth * TanH);
	const double Ny = (Offset | Up) / (Depth * TanV);
	OutPixel = FVector2D((Nx * 0.5 + 0.5) * Pose.Width, (0.5 - Ny * 0.5) * Pose.Height);
	return true;
}

void RTAreaBorderPlateChecks::VerifyPixels(const ARTHexMapActor& Board, const FRTPlateBoardFacts& Facts, const FRTPlateViewPose& Pose,
	const TCHAR* ViewName, const TArray<FColor>& Pixels, TArray<FString>& OutErrors, FString& OutDiagnostics)
{
	if (Pixels.Num() != Pose.Width * Pose.Height || Board.MapAsset == nullptr)
	{
		OutErrors.Add(FString::Printf(TEXT("immagine %s: i pixel non corrispondono alla risoluzione, non posso controllare le aree"), ViewName));
		return;
	}
	const float HexSize = Board.MapAsset->HexSize;

	for (const FRTPlateAreaFact& Area : Facts.Areas)
	{
		if (Area.Instances.IsEmpty())
		{
			continue;   // l'ha gia' detto `VerifyFamilies`
		}
		const FColor Expected = RTAreaBorderPlates::InstanceColor(Area.Instances[0]);

		// La regione: ogni cella con un'istanza dell'area, il suo esagono un po' allargato, proiettato nell'immagine.
		TSet<int32> Seen;
		int32 Matching = 0;
		int32 Best = 255;
		int32 CellsInRegion = 0;
		TArray<FRTCellId> Cells;
		for (const FRTAreaBorderInstance& Instance : Area.Instances)
		{
			Cells.AddUnique(Instance.Cell);
		}
		for (const FRTCellId& Cell : Cells)
		{
			FTransform Pose3D;
			if (!Board.PoseAreaBorderCell(Cell, Area.Instances[0].Layer, Pose3D))
			{
				continue;
			}
			TArray<FVector2D> Polygon;
			for (const FVector& Corner : URTHexLibrary::HexCorners(Pose3D.GetLocation(), HexSize * 1.04f))
			{
				FVector2D Projected;
				if (ProjectToImage(Pose, Corner, Projected))
				{
					Polygon.Add(Projected);
				}
			}
			if (Polygon.Num() != 6)
			{
				continue;
			}
			++CellsInRegion;
			FVector2D Min = Polygon[0];
			FVector2D Max = Polygon[0];
			for (const FVector2D& Point : Polygon)
			{
				Min.X = FMath::Min(Min.X, Point.X);
				Min.Y = FMath::Min(Min.Y, Point.Y);
				Max.X = FMath::Max(Max.X, Point.X);
				Max.Y = FMath::Max(Max.Y, Point.Y);
			}
			const int32 X0 = FMath::Clamp(FMath::FloorToInt(Min.X), 0, Pose.Width - 1);
			const int32 X1 = FMath::Clamp(FMath::CeilToInt(Max.X), 0, Pose.Width - 1);
			const int32 Y0 = FMath::Clamp(FMath::FloorToInt(Min.Y), 0, Pose.Height - 1);
			const int32 Y1 = FMath::Clamp(FMath::CeilToInt(Max.Y), 0, Pose.Height - 1);
			for (int32 Y = Y0; Y <= Y1; ++Y)
			{
				for (int32 X = X0; X <= X1; ++X)
				{
					const int32 Index = Y * Pose.Width + X;
					if (Seen.Contains(Index) || !ChecksInsideConvex(Polygon, FVector2D(X + 0.5, Y + 0.5)))
					{
						continue;
					}
					Seen.Add(Index);
					const int32 Distance = ChecksColorDistance(Pixels[Index], Expected);
					Best = FMath::Min(Best, Distance);
					Matching += Distance <= RTAreaBorderPlateChecks::ColorTolerance ? 1 : 0;
				}
			}
		}

		OutDiagnostics += FString::Printf(TEXT("  - %s, %s: %d pixel entro %d dal colore atteso %s nella regione delle sue %d celle (scarto minimo %d)\n"),
			ViewName, *Area.Label, Matching, ColorTolerance, *ChecksHexText(Expected), CellsInRegion, Best);
		if (Matching < MinMatchingPixels)
		{
			OutErrors.Add(FString::Printf(TEXT("l'area '%s' non si vede nell'immagine %s: %d pixel entro %d dal colore atteso %s nella regione delle "
				"sue %d celle, ne servono almeno %d (scarto minimo trovato: %d)"),
				*Area.Label, ViewName, Matching, ColorTolerance, *ChecksHexText(Expected), CellsInRegion, MinMatchingPixels, Best));
		}
	}
}
