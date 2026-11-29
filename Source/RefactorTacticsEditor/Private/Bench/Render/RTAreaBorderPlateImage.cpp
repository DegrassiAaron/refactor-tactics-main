#include "Bench/Render/RTAreaBorderPlateImage.h"

#include "Engine/TextureRenderTarget2D.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"
#include "TextureResource.h"

bool RTAreaBorderPlateImage::ReadPixels(UTextureRenderTarget2D& Target, TArray<FColor>& OutPixels, FString& OutError)
{
	FTextureRenderTargetResource* Resource = Target.GameThread_GetRenderTargetResource();
	if (Resource == nullptr)
	{
		OutError = TEXT("il render target non ha una risorsa");
		return false;
	}
	if (!Resource->ReadPixels(OutPixels))
	{
		OutError = TEXT("ReadPixels del render target e' fallita");
		return false;
	}
	const int64 Expected = static_cast<int64>(Target.SizeX) * static_cast<int64>(Target.SizeY);
	if (static_cast<int64>(OutPixels.Num()) != Expected)
	{
		OutError = FString::Printf(TEXT("ReadPixels ha dato %d pixel, ne servivano %lld"), OutPixels.Num(), Expected);
		return false;
	}
	return true;
}

bool RTAreaBorderPlateImage::ReadLinearPixelsAsSrgb(UTextureRenderTarget2D& Target, TArray<FColor>& OutPixels, float& OutMaxLinear,
	FString& OutError)
{
	FTextureRenderTargetResource* Resource = Target.GameThread_GetRenderTargetResource();
	if (Resource == nullptr)
	{
		OutError = TEXT("il render target non ha una risorsa");
		return false;
	}
	TArray<FLinearColor> Linear;
	if (!Resource->ReadLinearColorPixels(Linear))
	{
		OutError = TEXT("ReadLinearColorPixels del render target e' fallita");
		return false;
	}
	const int64 Expected = static_cast<int64>(Target.SizeX) * static_cast<int64>(Target.SizeY);
	if (static_cast<int64>(Linear.Num()) != Expected)
	{
		OutError = FString::Printf(TEXT("ReadLinearColorPixels ha dato %d pixel, ne servivano %lld"), Linear.Num(), Expected);
		return false;
	}
	OutMaxLinear = 0.f;
	OutPixels.SetNumUninitialized(Linear.Num());
	for (int32 I = 0; I < Linear.Num(); ++I)
	{
		const FLinearColor& Pixel = Linear[I];
		OutMaxLinear = FMath::Max(OutMaxLinear, FMath::Max3(Pixel.R, Pixel.G, Pixel.B));
		FLinearColor Clamped(FMath::Clamp(Pixel.R, 0.f, 1.f), FMath::Clamp(Pixel.G, 0.f, 1.f), FMath::Clamp(Pixel.B, 0.f, 1.f), 1.f);
		OutPixels[I] = Clamped.ToFColorSRGB();
	}
	return true;
}

void RTAreaBorderPlateImage::Downsample(const TArray<FColor>& Source, const int32 SourceWidth, const int32 SourceHeight,
	const int32 Factor, TArray<FColor>& OutPixels)
{
	const int32 Width = SourceWidth / Factor;
	const int32 Height = SourceHeight / Factor;
	OutPixels.SetNumUninitialized(Width * Height);
	const int32 Samples = Factor * Factor;
	for (int32 Y = 0; Y < Height; ++Y)
	{
		for (int32 X = 0; X < Width; ++X)
		{
			int32 R = 0;
			int32 G = 0;
			int32 B = 0;
			for (int32 Dy = 0; Dy < Factor; ++Dy)
			{
				for (int32 Dx = 0; Dx < Factor; ++Dx)
				{
					const FColor& Pixel = Source[(Y * Factor + Dy) * SourceWidth + (X * Factor + Dx)];
					R += Pixel.R;
					G += Pixel.G;
					B += Pixel.B;
				}
			}
			OutPixels[Y * Width + X] = FColor(static_cast<uint8>((R + Samples / 2) / Samples),
				static_cast<uint8>((G + Samples / 2) / Samples), static_cast<uint8>((B + Samples / 2) / Samples), 255);
		}
	}
}

double RTAreaBorderPlateImage::FractionDifferentFromBackground(const TArray<FColor>& Pixels, const int32 Width, const int32 Height)
{
	if (Pixels.Num() != Width * Height || Pixels.IsEmpty())
	{
		return 0.0;
	}
	const FColor Background = Pixels[0];
	int64 Different = 0;
	for (const FColor& Pixel : Pixels)
	{
		const int32 Delta = FMath::Abs(static_cast<int32>(Pixel.R) - Background.R) + FMath::Abs(static_cast<int32>(Pixel.G) - Background.G)
			+ FMath::Abs(static_cast<int32>(Pixel.B) - Background.B);
		Different += Delta > 6 ? 1 : 0;
	}
	return static_cast<double>(Different) / static_cast<double>(Pixels.Num());
}

bool RTAreaBorderPlateImage::SavePng(const FString& Path, const int32 Width, const int32 Height, const TArray<FColor>& Pixels,
	FString& OutError)
{
	TArray64<uint8> Png;
	FImageUtils::PNGCompressImageArray(Width, Height, TArrayView64<const FColor>(Pixels.GetData(), Pixels.Num()), Png);
	if (Png.IsEmpty())
	{
		OutError = FString::Printf(TEXT("la compressione PNG non ha dato niente per %s"), *Path);
		return false;
	}
	if (!FFileHelper::SaveArrayToFile(Png, *Path))
	{
		OutError = FString::Printf(TEXT("non riesco a scrivere %s"), *Path);
		return false;
	}
	return true;
}
