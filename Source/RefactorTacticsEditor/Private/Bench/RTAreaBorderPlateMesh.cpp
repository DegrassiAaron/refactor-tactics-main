#include "Bench/RTAreaBorderPlateMesh.h"

#include "Engine/StaticMesh.h"
#include "Map/Overlay/RTAreaBorderMesh.h"
#include "Map/RTHexLibrary.h"
#include "MeshDescription.h"
#include "StaticMeshAttributes.h"
#include "UObject/StrongObjectPtr.h"

UStaticMesh* RTAreaBorderPlateMesh::FacingUp()
{
	static TStrongObjectPtr<UStaticMesh> Cached;
	if (Cached.IsValid())
	{
		return Cached.Get();
	}

	// Stesse posizioni e stesse UV della mesh del gioco: gli angoli da `HexCorners`, l'UV e' la posizione locale divisa per il raggio.
	const TArray<FVector> Corners = URTHexLibrary::HexCorners(FVector::ZeroVector, RTAreaBorderMesh::Radius);
	if (Corners.Num() != 6)
	{
		return nullptr;
	}

	FMeshDescription Description;
	FStaticMeshAttributes Attributes(Description);
	Attributes.Register();
	TVertexAttributesRef<FVector3f> Positions = Attributes.GetVertexPositions();
	TVertexInstanceAttributesRef<FVector3f> Normals = Attributes.GetVertexInstanceNormals();
	TVertexInstanceAttributesRef<FVector3f> Tangents = Attributes.GetVertexInstanceTangents();
	TVertexInstanceAttributesRef<float> BinormalSigns = Attributes.GetVertexInstanceBinormalSigns();
	TVertexInstanceAttributesRef<FVector2f> UVs = Attributes.GetVertexInstanceUVs();

	const FName SlotName(TEXT("Default"));
	const FPolygonGroupID Group = Description.CreatePolygonGroup();
	Attributes.GetPolygonGroupMaterialSlotNames()[Group] = SlotName;

	auto AddVertex = [&](const FVector2D& Local) -> FVertexInstanceID
	{
		const FVertexID Vertex = Description.CreateVertex();
		Positions[Vertex] = FVector3f(static_cast<float>(Local.X), static_cast<float>(Local.Y), 0.f);
		const FVertexInstanceID Instance = Description.CreateVertexInstance(Vertex);
		Normals[Instance] = FVector3f(0.f, 0.f, 1.f);
		Tangents[Instance] = FVector3f(1.f, 0.f, 0.f);
		BinormalSigns[Instance] = 1.f;
		UVs[Instance] = FVector2f(static_cast<float>(Local.X / RTAreaBorderMesh::Radius), static_cast<float>(Local.Y / RTAreaBorderMesh::Radius));
		return Instance;
	};

	const FVertexInstanceID Center = AddVertex(FVector2D::ZeroVector);
	TArray<FVertexInstanceID, TInlineAllocator<6>> Ring;
	for (const FVector& Corner : Corners)
	{
		Ring.Add(AddVertex(FVector2D(Corner.X, Corner.Y)));
	}

	// L'unica differenza con la mesh del gioco: il ventaglio gira dall'altra parte (`Next` prima di `Edge`).
	for (int32 Edge = 0; Edge < 6; ++Edge)
	{
		const int32 Next = (Edge + 1) % 6;
		const FVertexInstanceID Triangle[3] = { Center, Ring[Next], Ring[Edge] };
		Description.CreateTriangle(Group, Triangle);
	}

	UStaticMesh* Mesh = NewObject<UStaticMesh>(GetTransientPackage(), TEXT("RT_BenchAreaBorderPlaneFacingUp"), RF_Transient);
	FStaticMaterial PlaneSlot;
	PlaneSlot.MaterialSlotName = SlotName;
	PlaneSlot.UVChannelData = FMeshUVChannelInfo(1.f);
	Mesh->GetStaticMaterials().Add(PlaneSlot);

	UStaticMesh::FBuildMeshDescriptionsParams Params;
	Params.bBuildSimpleCollision = false;
	Params.bFastBuild = true;
	Mesh->BuildFromMeshDescriptions({ &Description }, Params);

	Cached.Reset(Mesh);
	return Mesh;
}
