// Il PALCOSCENICO del banco di resa (#4192, Task 12a): un mondo transient con la mappa esagonale, le luci di prova, un pavimento scuro e
// le unita' finte. Costruisce la scena di una tavola e aspetta che il renderer l'abbia assestata; la camera e il render target sono
// della cattura (`RTAreaBorderPlateCapture.h`), dove sta anche la spiegazione di come un commandlet ottiene un RHI vero.

#pragma once

#include "CoreMinimal.h"
#include "UObject/StrongObjectPtr.h"

class AActor;
class ARTHexMapActor;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UStaticMesh;
class UWorld;
struct FRTPlateScene;

class FRTAreaBorderPlateStage
{
public:
	FRTAreaBorderPlateStage() = default;
	~FRTAreaBorderPlateStage();

	FRTAreaBorderPlateStage(const FRTAreaBorderPlateStage&) = delete;
	FRTAreaBorderPlateStage& operator=(const FRTAreaBorderPlateStage&) = delete;

	/** Il mondo, le luci e il pavimento. Falso, con il perche', se non c'e' un RHI vero. */
	bool Start(FString& OutError);

	/** Distrugge la board, le unita' e il mondo. Si puo' chiamare piu' volte. */
	void Stop();

	/**
	 * Costruisce la tavola: una board nuova (nessuno stato passa da una tavola alla successiva), le unita' finte, le aree consegnate ai
	 * setter dell'attore e un `Tick` dell'attore, che e' dove emette le linee. Falso, con il perche', se la tavola non si puo' costruire.
	 */
	bool BuildScene(const FRTPlateScene& Scene, FString& OutError);

	/** Aspetta che ogni compilazione in coda (mesh, materiali, shader) finisca, poi fa girare qualche fotogramma del renderer. */
	void SettleRendering(const TCHAR* Why);

	UWorld* GetStageWorld() const { return World; }
	ARTHexMapActor* GetBoard() const { return Board; }

	/** La scala di un cilindro finto rispetto a quello del motore (cento per cento centimetri). */
	static FVector UnitScale();

private:
	/** Distrugge la board e le unita' della tavola precedente e svuota i line batcher. */
	void ClearScene();

	void SpawnUnits(const FRTPlateScene& Scene);
	AActor* SpawnCylinder(const FVector& BaseCenter, const FLinearColor& Color);

	UMaterialInstanceDynamic* MakeColorMaterial(const FLinearColor& Color, bool bUnlit = false);

	UWorld* World = nullptr;
	ARTHexMapActor* Board = nullptr;
	AActor* FloorActor = nullptr;
	TArray<AActor*> Units;

	TStrongObjectPtr<UStaticMesh> CylinderMesh;
	TStrongObjectPtr<UStaticMesh> PlaneMesh;
	TStrongObjectPtr<UMaterialInterface> BaseMaterial;
	TStrongObjectPtr<UMaterialInterface> FloorBaseMaterial;
};
