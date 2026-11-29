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

namespace
{
	/**
	 * L'ordine di disegno delle due famiglie. Tutte e due hanno un materiale traslucente, e il motore ordina le primitive
	 * traslucenti per `TranslucencySortPriority` (e' il campo piu' significativo della chiave: `Translucent.Priority`
	 * in `MeshPassProcessor.h`) e, a PARITA' di priorita', per distanza dall'origine dei bound di ciascuna
	 * (`MeshDrawCommands.cpp`): l'assenza del test di profondita' nella famiglia davanti non le da' nessun ordine. Senza
	 * una priorita' diversa chi si disegna per ultima la decide la camera, e se e' la famiglia dietro copre il cursore
	 * (davanti) dove le sue linee coincidono con quelle di un'area. Dietro resta al valore di default, cosi' non cambia il
	 * suo ordine rispetto al resto della scena; davanti sta un gradino sopra.
	 *
	 * DENTRO una famiglia l'ordine e' quello delle istanze (Base, poi Cells, poi Cursor): per un materiale traslucente
	 * le istanze instanziate conservano il loro ordine (`bPreserveInstanceOrder`, `InstancedStaticMesh.cpp`).
	 */
	constexpr int32 AreaBorderBehindSortPriority = 0;
	constexpr int32 AreaBorderFrontSortPriority = 1;
	static_assert(AreaBorderFrontSortPriority > AreaBorderBehindSortPriority,
		"La famiglia davanti si disegna dopo quella dietro: serve una priorita' piu' alta.");
}

URTAreaBorderComponent::URTAreaBorderComponent(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetCollisionResponseToAllChannels(ECR_Ignore);
	CastShadow = false;
	// Nel costruttore e non dopo: `AddInstances` alloca i float alla nascita dell'istanza.
	NumCustomDataFloats = RTAreaBorder::NumCustomDataFloats;
}

void URTAreaBorderComponent::SetUpAppearance(const bool bFront)
{
	if (UStaticMesh* Plane = RTAreaBorderMesh::Get())
	{
		SetStaticMesh(Plane);
	}
	// Dopo `SetStaticMesh`, come per la griglia: invertire l'ordine perderebbe l'override.
	if (UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr,
			bFront ? RTAreaBorder::FrontMaterialPath : RTAreaBorder::MaterialPath))
	{
		SetMaterial(0, Material);
	}
	// Una chiamata a ogni ricostruzione della board: `SetTranslucentSortPriority` non fa niente se il valore e' gia' quello.
	SetTranslucentSortPriority(bFront ? AreaBorderFrontSortPriority : AreaBorderBehindSortPriority);
}

void URTAreaBorderComponent::Show(const TArray<FRTAreaBorderInstance>& Instances, const FRTAreaBorderPoseFn& PoseOf)
{
	++ShowCount;
	ClearInstances();

	// `Instances` puo' essere `Shown` stesso (`Show(GetShown(), ...)`): `Shown` si riscrive solo dopo averlo letto tutto.
	TArray<FRTAreaBorderInstance> NowShown;
	NowShown.Reserve(Instances.Num());
	TArray<FTransform> Transforms;
	Transforms.Reserve(Instances.Num());
	for (const FRTAreaBorderInstance& Instance : Instances)
	{
		FTransform Xf;
		if (PoseOf && PoseOf(Instance.Cell, Instance.Layer, Xf))
		{
			Transforms.Add(Xf);
			NowShown.Add(Instance);
		}
	}
	Shown = MoveTemp(NowShown);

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
