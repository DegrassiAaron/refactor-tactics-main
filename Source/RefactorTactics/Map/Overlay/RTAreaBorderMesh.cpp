#include "Map/Overlay/RTAreaBorderMesh.h"

#include "Engine/StaticMesh.h"
#include "Map/RTHexLibrary.h"
#include "MeshDescription.h"
#include "StaticMeshAttributes.h"
#include "UObject/StrongObjectPtr.h"

namespace
{
	/**
	 * Il nome che lega la sezione della mesh al suo slot materiale: `BuildFromMeshDescriptions` li accoppia PER NOME
	 * (#1665), quindi qui il `PolygonGroup` e lo `FStaticMaterial` leggono la stessa costante.
	 *
	 * Il valore e' quello di `RTProceduralMeshSlotName` in `RTHexMapActor.cpp`, che ha internal linkage e non si
	 * puo' importare: una copia, con un nome proprio perche' i namespace anonimi delle unity build si fondono con
	 * quello statico del file dell'attore. Il difetto di un nome diverso si vede solo nel cotto (`MaterialIndex = -1`).
	 */
	const FName AreaBorderMeshSlotName(TEXT("Default"));
}

UStaticMesh* RTAreaBorderMesh::Get()
{
	// Una sola per processo, con la disciplina di `ARTHexMapActor::GetCellBorderMesh`: `TStrongObjectPtr` tiene la
	// mesh fuori dalla portata del GC senza `AddToRoot` a mano.
	static TStrongObjectPtr<UStaticMesh> Cached;
	if (Cached.IsValid())
	{
		return Cached.Get();
	}

	// Gli angoli vengono da `HexCorners`, NON da una trigonometria riscritta qui: la mesh deve combaciare con la
	// cella che copre, e il materiale legge le UV supponendo quell'orientamento.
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

	const FPolygonGroupID Group = Description.CreatePolygonGroup();
	Attributes.GetPolygonGroupMaterialSlotNames()[Group] = AreaBorderMeshSlotName;

	// Un vertice e UNA vertex instance ciascuno, centro e sei angoli: tutti i triangoli che li toccano condividono gli
	// stessi attributi, quindi il render data ha sette vertici e non diciotto. L'UV e' la posizione locale divisa per
	// il raggio (centro (0, 0), angolo `i` = `HexCorners(ZeroVector, 1)[i]`): e' quello che il materiale legge.
	// La normale guarda in su, e la tangente segue la U (asse X): una base ortonormale, senza zeri.
	auto AddVertex = [&](const FVector2D& Local) -> FVertexInstanceID
	{
		const FVertexID Vertex = Description.CreateVertex();
		Positions[Vertex] = FVector3f(static_cast<float>(Local.X), static_cast<float>(Local.Y), 0.f);

		const FVertexInstanceID Instance = Description.CreateVertexInstance(Vertex);
		Normals[Instance] = FVector3f(0.f, 0.f, 1.f);
		Tangents[Instance] = FVector3f(1.f, 0.f, 0.f);
		BinormalSigns[Instance] = 1.f;
		UVs[Instance] = FVector2f(static_cast<float>(Local.X / RTAreaBorderMesh::Radius),
			static_cast<float>(Local.Y / RTAreaBorderMesh::Radius));
		return Instance;
	};

	const FVertexInstanceID Center = AddVertex(FVector2D::ZeroVector);
	TArray<FVertexInstanceID, TInlineAllocator<6>> Ring;
	for (const FVector& Corner : Corners)
	{
		Ring.Add(AddVertex(FVector2D(Corner.X, Corner.Y)));
	}

	// Il ventaglio, con l'ordine dei vertici che fa guardare il fronte IN ALTO, dove sta la camera tattica: `{ Center,
	// Ring[Next], Ring[Edge] }`, cioe' il verso di `HexCorners` rovesciato. Non si ricava a ragionamento (la prima
	// versione, `{ Center, Ring[Edge], Ring[Next] }`, era stata ricavata cosi' e la sua revisione l'aveva confermata, ed
	// era rovesciata: i materiali a una faccia la scartavano e nel gioco non compariva nessun bordo): lo fissa
	// `RefactorTactics.AreaBorder.Mesh.FacesUp`, che lo confronta col piano del motore.
	for (int32 Edge = 0; Edge < 6; ++Edge)
	{
		const int32 Next = (Edge + 1) % 6;
		const FVertexInstanceID Triangle[3] = { Center, Ring[Next], Ring[Edge] };
		Description.CreateTriangle(Group, Triangle);
	}

	UStaticMesh* Mesh = NewObject<UStaticMesh>(GetTransientPackage(), TEXT("RT_AreaBorderPlane"), RF_Transient);

	// Slot inizializzato, per la ragione scritta per esteso in `GetCellPrismMesh` (#1665): un `FStaticMaterial()` nudo
	// lascia `UVChannelData.bInitialized = false`, e fuori dall'Editor nessuno lo ripara.
	FStaticMaterial PlaneSlot;
	PlaneSlot.MaterialSlotName = AreaBorderMeshSlotName;   // deve combaciare col PolygonGroup (#1665)
	PlaneSlot.UVChannelData = FMeshUVChannelInfo(1.f);
	Mesh->GetStaticMaterials().Add(PlaneSlot);

	UStaticMesh::FBuildMeshDescriptionsParams Params;
	Params.bBuildSimpleCollision = false;
	Params.bFastBuild = true;
	Mesh->BuildFromMeshDescriptions({ &Description }, Params);

	Cached.Reset(Mesh);
	return Mesh;
}
