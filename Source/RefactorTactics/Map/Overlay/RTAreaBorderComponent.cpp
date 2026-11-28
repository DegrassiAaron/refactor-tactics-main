#include "Map/Overlay/RTAreaBorderComponent.h"

#include "Engine/StaticMesh.h"
#include "Map/Actor/RTMapVisuals.h"
#include "Map/Overlay/RTAreaBorderMesh.h"
#include "Materials/MaterialInterface.h"

// La scala planare divide per il raggio della mesh del piano e la porta a `HexSize`: e' giusta solo se quel raggio e'
// quello del prisma della cella, su cui stanno tarate tutte le altre famiglie. Il legame lo tiene il compilatore, qui
// dove le due costanti si vedono entrambe.
static_assert(RTAreaBorderMesh::Radius == RTCellPrismRadius,
	"La mesh del piano delle aree deve avere il raggio del prisma della cella, o la scala planare la sbaglia.");

URTAreaBorderComponent::URTAreaBorderComponent(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetCollisionResponseToAllChannels(ECR_Ignore);
	CastShadow = false;
	// Nel costruttore e non dopo: `AddInstances` alloca i float alla nascita dell'istanza.
	NumCustomDataFloats = RTAreaBorder::NumCustomDataFloats;
}

void URTAreaBorderComponent::SetUpAppearance(const TCHAR* MaterialPath)
{
	if (UStaticMesh* Plane = RTAreaBorderMesh::Get())
	{
		SetStaticMesh(Plane);
	}
	// Dopo `SetStaticMesh`, come per la griglia: invertire l'ordine perderebbe l'override.
	if (UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, MaterialPath))
	{
		SetMaterial(0, Material);
	}
}

void URTAreaBorderComponent::Show(const TArray<FRTAreaBorderInstance>& Instances, const FRTAreaBorderPoseFn& PoseOf)
{
	++ShowCount;
	ClearInstances();
	Shown.Reset();

	TArray<FTransform> Transforms;
	Transforms.Reserve(Instances.Num());
	for (const FRTAreaBorderInstance& Instance : Instances)
	{
		FTransform Xf;
		if (PoseOf && PoseOf(Instance.Cell, Instance.Layer, Xf))
		{
			Transforms.Add(Xf);
			Shown.Add(Instance);
		}
	}

	// Le istanze in un colpo, poi i dati in un colpo: un `SetCustomDataValue` per canale segnerebbe il render state a
	// ogni scrittura.
	AddInstances(Transforms, /*bShouldReturnIndices=*/ false, /*bWorldSpace=*/ true, /*bUpdateNavigation=*/ false);
	if (Shown.Num() > 0)
	{
		TArray<float> Data;
		Data.SetNumZeroed(Shown.Num() * RTAreaBorder::NumCustomDataFloats);
		for (int32 I = 0; I < Shown.Num(); ++I)
		{
			const FRTAreaBorderInstance& Instance = Shown[I];
			float* Floats = &Data[I * RTAreaBorder::NumCustomDataFloats];
			Floats[RTAreaBorder::ColorChannel + 0] = Instance.Color.R;
			Floats[RTAreaBorder::ColorChannel + 1] = Instance.Color.G;
			Floats[RTAreaBorder::ColorChannel + 2] = Instance.Color.B;
			Floats[RTAreaBorder::GlowMaskChannel] = static_cast<float>(
				Instance.GlowMask + (Instance.bDashed ? RTAreaBorder::DashedFlag : 0));
			Floats[RTAreaBorder::ThinMaskChannel] = static_cast<float>(Instance.ThinMask);
		}
		SetCustomData(0, Shown.Num() - 1, Data, /*bMarkRenderStateDirty=*/ false);
	}
	MarkRenderStateDirty();
}

FTransform URTAreaBorderComponent::TransformAt(const FVector& CellCenter, const float HexSize, const ERTAreaBorderLayer Layer)
{
	FVector Location = CellCenter;
	Location.Z += RTLiftAreaBorder + RTLiftAreaBorderLayerStep * static_cast<float>(static_cast<uint8>(Layer));
	const float Planar = HexSize / RTAreaBorderMesh::Radius;
	return FTransform(FRotator::ZeroRotator, Location, FVector(Planar, Planar, 1.f));
}
