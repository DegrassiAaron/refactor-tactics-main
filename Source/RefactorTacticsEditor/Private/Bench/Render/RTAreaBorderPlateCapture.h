// La CATTURA del banco di resa (#4192, Task 12a): una `SceneCapture2D` su un render target, per salvare PNG con il rendering vero e
// senza finestra ne' input. Il mondo e le unita' sono del palcoscenico (`RTAreaBorderPlateStage.h`).
//
// Come ottiene un RHI un commandlet, e le due condizioni che il motore non dice:
//  - `-AllowCommandletRendering` (letto in `FEngineLoop::PreInit`, `PRIVATE_GAllowCommandletRendering`) fa creare l'RHI vero invece di
//    quello nullo (`RHIInit`: `FApp::CanEverRender`). Il device D3D12 nasce senza swapchain, quindi senza finestra.
//  - il commandlet deve avere `IsClient` VERO: `FEngineLoop` lo copia in `GIsClient`, e `FRendererModule::AllocateScene` crea una scena
//    di rendering vera solo con `GIsClient && FApp::CanEverRender() && !GUsingNullRHI`; altrimenti una `FNULLSceneInterface`, e nessun
//    componente ha mai un proxy.
// `CommandletHelpers::TickEngine(World)` fa girare i fotogrammi del renderer (BeginFrame/EndFrame) che il game loop non da'.

#pragma once

#include "CoreMinimal.h"
#include "Bench/Render/RTAreaBorderPlateStage.h"
#include "UObject/StrongObjectPtr.h"

class ASceneCapture2D;
class UTextureRenderTarget2D;
struct FRTPlateScene;

struct FRTPlateCaptureOptions
{
	/** La cartella dei PNG e dei testi: assoluta, si crea se manca. */
	FString OutDir;

	int32 Width = 1920;
	int32 Height = 1080;

	/** Si cattura a `Width * SuperSample` per lato e si riduce: toglie la scalettatura dei bordi sottili. */
	int32 SuperSample = 2;

	/**
	 * Falso (default): il colore della scena prima di ogni post-processo (`SCS_SceneColorHDR`, esposizione uno), portato a sRGB e
	 * tagliato a uno: il colore a schermo e' quello che il materiale scrive, senza curva del tonemapper ne' bagliore, cosi' un colore
	 * della palette si legge tale e quale. Vero: l'immagine finita del motore (`SCS_FinalColorLDR`, con tonemapper e bagliore), a
	 * esposizione fissa: e' piu' vicina a quella che si vede nel gioco, e sposta i colori. E' anche l'unica via in cui compaiono le linee.
	 */
	bool bGameLook = false;

	/** L'angolo di campo orizzontale, uguale per tutte le tavole. */
	float FovDegrees = 40.f;
};

class FRTAreaBorderPlateCapture
{
public:
	explicit FRTAreaBorderPlateCapture(const FRTPlateCaptureOptions& InOptions);
	~FRTAreaBorderPlateCapture();

	FRTAreaBorderPlateCapture(const FRTAreaBorderPlateCapture&) = delete;
	FRTAreaBorderPlateCapture& operator=(const FRTAreaBorderPlateCapture&) = delete;

	/** Il mondo, le luci, il pavimento, la camera e il render target. Falso, con il perche', se non c'e' un RHI vero. */
	bool Start(FString& OutError);

	/** Costruisce la tavola, la scatta da sopra e di sbieco, e scrive i due PNG e il testo. `OutFiles` ne porta i percorsi. */
	bool RenderScene(const FRTPlateScene& Scene, TArray<FString>& OutFiles, FString& OutError);

	void Stop();

private:
	bool CaptureView(const FString& Path, float PitchDegrees, FString& OutError, double& OutFractionDrawn);

	/** Legge il render target nel modo che la sorgente richiede (RGBA8 o float), a risoluzione piena di cattura. */
	bool ReadTarget(TArray<FColor>& OutPixels, float& OutMaxLinear, FString& OutError) const;

	FRTPlateCaptureOptions Options;

	FRTAreaBorderPlateStage Stage;
	ASceneCapture2D* CaptureActor = nullptr;
	TStrongObjectPtr<UTextureRenderTarget2D> Target;

	bool bStarted = false;
};
