#include "Bench/Render/RTAreaBorderPlateReport.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PrimitiveComponent.h"
#include "GameFramework/Actor.h"
#include "Map/Actor/RTHexMapActor.h"
#include "Map/Overlay/RTAreaBorderComponent.h"
#include "MaterialShared.h"
#include "Materials/MaterialInterface.h"
#include "RHIGlobals.h"

void RTAreaBorderPlateReport::CountProxies(const AActor* Actor, int32& OutPrimitives, int32& OutWithProxy)
{
	if (Actor == nullptr)
	{
		return;
	}
	TInlineComponentArray<UPrimitiveComponent*> Components;
	Actor->GetComponents(Components);
	for (const UPrimitiveComponent* Component : Components)
	{
		++OutPrimitives;
		OutWithProxy += Component->SceneProxy != nullptr ? 1 : 0;
	}
}

FString RTAreaBorderPlateReport::Materials(const ARTHexMapActor& Board)
{
	FString Out;
	TInlineComponentArray<UPrimitiveComponent*> Components;
	Board.GetComponents(Components);
	for (UPrimitiveComponent* Component : Components)
	{
		const FString Name = Component->GetName();
		if (Name != TEXT("Cells") && Name != TEXT("CellBorders") && Name != TEXT("AreaBorders") && Name != TEXT("AreaBordersFront"))
		{
			continue;
		}
		UMaterialInterface* Material = Component->GetMaterial(0);
		FMaterialResource* Resource = Material ? Material->GetMaterialResource(GMaxRHIShaderPlatform) : nullptr;
		const UInstancedStaticMeshComponent* Instanced = Cast<UInstancedStaticMeshComponent>(Component);
		Out += FString::Printf(TEXT("  - %s: materiale %s, mappa di shader %s, proxy di rendering %s, istanze %d\n"), *Name,
			Material ? *Material->GetPathName() : TEXT("nessuno"),
			(Resource && Resource->IsGameThreadShaderMapComplete()) ? TEXT("completa") : TEXT("NON completa"),
			Component->SceneProxy != nullptr ? TEXT("si'") : TEXT("NO"), Instanced ? Instanced->GetInstanceCount() : 0);
	}
	return Out;
}

FString RTAreaBorderPlateReport::Families(const ARTHexMapActor& Board)
{
	FString Out;
	if (const URTAreaBorderComponent* Behind = Board.GetAreaBorderFamily(/*bFront=*/ false))
	{
		Out += FString::Printf(TEXT("  - istanze delle aree dietro le unita': %d\n"), Behind->GetShown().Num());
	}
	if (const URTAreaBorderComponent* Front = Board.GetAreaBorderFamily(/*bFront=*/ true))
	{
		Out += FString::Printf(TEXT("  - istanze delle aree davanti alle unita': %d\n"), Front->GetShown().Num());
	}
	return Out;
}
