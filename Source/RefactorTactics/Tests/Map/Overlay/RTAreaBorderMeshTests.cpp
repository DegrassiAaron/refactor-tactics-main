#include "Misc/AutomationTest.h"

#include "Engine/StaticMesh.h"
#include "StaticMeshResources.h"        // FStaticMeshRenderData / FStaticMeshLODResources / i vertex buffer

#include "Map/RTHexLibrary.h"
#include "Map/Overlay/RTAreaBorderMesh.h"

#if WITH_DEV_AUTOMATION_TESTS

/**
 * La mesh del piano esagonale (#4192, terzo mattone del disegno delle aree a bordo).
 *
 * Si legge dal RENDER DATA, che e' cio' che la GPU riceve davvero, e non dalla descrizione da cui nasce: una
 * description che a runtime non si conserva non sarebbe una prova di quello che si disegna.
 *
 * Il materiale legge la UV0 per decidere quali lati accendere: se un angolo ha la UV sbagliata, o la mesh non e'
 * l'esagono di `HexCorners`, i lati si accendono altrove e nessun altro test se ne accorge. Il bordo e' un disegno
 * del materiale: qui si prova solo che la mesh gli dia la base giusta.
 */

namespace
{
	/**
	 * Le UV stanno in half float (`bUseFullPrecisionUVs` e' falso di default): nell'intervallo [0,5 .. 1) lo scarto
	 * massimo e' 2^-12, quindi un millesimo e' largo abbastanza per l'arrotondamento e stretto abbastanza da non
	 * lasciar passare una UV scalata male (la differenza con un raggio sbagliato e' di un ordine di grandezza).
	 */
	constexpr float AreaBorderMeshTestUvTolerance = 1.e-3f;

	/** Le posizioni stanno in float pieno: basta il margine dell'arrotondamento della conversione da double. */
	constexpr float AreaBorderMeshTestPositionTolerance = 1.e-2f;

	/** La LOD 0 della mesh, o `nullptr` se non ha render data. */
	const FStaticMeshLODResources* AreaBorderMeshTestLod(const UStaticMesh* Mesh)
	{
		const FStaticMeshRenderData* Render = Mesh ? Mesh->GetRenderData() : nullptr;
		return (Render && Render->LODResources.Num() > 0) ? &Render->LODResources[0] : nullptr;
	}

	/** L'indice del vertice che sta in `Position` (nel piano XY e a Z = 0), o `INDEX_NONE`. */
	int32 AreaBorderMeshTestFindVertexAt(const FStaticMeshLODResources& Lod, const FVector& Position)
	{
		const FPositionVertexBuffer& Positions = Lod.VertexBuffers.PositionVertexBuffer;
		for (uint32 Index = 0; Index < Positions.GetNumVertices(); ++Index)
		{
			if (FVector::Dist(FVector(Positions.VertexPosition(Index)), Position) <= AreaBorderMeshTestPositionTolerance)
			{
				return static_cast<int32>(Index);
			}
		}
		return INDEX_NONE;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderMeshIsAHexagonWithLocalUVsTest,
	"RefactorTactics.AreaBorder.Mesh.IsAHexagonWithLocalUVs",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderMeshIsAHexagonWithLocalUVsTest::RunTest(const FString&)
{
	UStaticMesh* Mesh = RTAreaBorderMesh::Get();
	if (!TestNotNull(TEXT("la mesh si costruisce"), Mesh))
	{
		return true;
	}

	// Una sola per processo: due chiamate danno lo stesso oggetto, non due mesh uguali.
	TestTrue(TEXT("due chiamate a Get() danno lo stesso oggetto"), RTAreaBorderMesh::Get() == Mesh);

	const FStaticMeshLODResources* Lod = AreaBorderMeshTestLod(Mesh);
	if (!TestNotNull(TEXT("la mesh ha render data"), Lod))
	{
		return true;
	}

	// Il centro e i sei angoli, e sei triangoli che li uniscono a ventaglio.
	TestEqual(TEXT("sette vertici"), static_cast<int32>(Lod->VertexBuffers.PositionVertexBuffer.GetNumVertices()), 7);
	TestEqual(TEXT("sei triangoli"), Lod->GetNumTriangles(), 6);

	const FStaticMeshVertexBuffer& Vertices = Lod->VertexBuffers.StaticMeshVertexBuffer;
	if (!TestTrue(TEXT("la mesh ha almeno un canale UV"), Vertices.GetNumTexCoords() >= 1))
	{
		return true;
	}

	// Il centro sta in (0, 0) e la sua UV e' (0, 0).
	const int32 Center = AreaBorderMeshTestFindVertexAt(*Lod, FVector::ZeroVector);
	if (TestTrue(TEXT("c'e' un vertice al centro"), Center != INDEX_NONE))
	{
		const FVector2f CenterUv = Vertices.GetVertexUV(Center, 0);
		TestTrue(*FString::Printf(TEXT("la UV del centro e' (0, 0) (e' %s)"), *CenterUv.ToString()),
			CenterUv.Equals(FVector2f::ZeroVector, AreaBorderMeshTestUvTolerance));
	}

	// Ogni angolo ha la UV dell'angolo di `HexCorners` a raggio 1: la posizione locale divisa per il raggio.
	const TArray<FVector> Corners = URTHexLibrary::HexCorners(FVector::ZeroVector, RTAreaBorderMesh::Radius);
	const TArray<FVector> UnitCorners = URTHexLibrary::HexCorners(FVector::ZeroVector, 1.f);
	if (!TestEqual(TEXT("HexCorners da' sei angoli"), Corners.Num(), 6) ||
		!TestEqual(TEXT("HexCorners unitario da' sei angoli"), UnitCorners.Num(), 6))
	{
		return true;
	}

	for (int32 Corner = 0; Corner < 6; ++Corner)
	{
		const int32 Vertex = AreaBorderMeshTestFindVertexAt(*Lod, Corners[Corner]);
		if (!TestTrue(*FString::Printf(TEXT("angolo %d: c'e' un vertice in %s"), Corner, *Corners[Corner].ToString()),
			Vertex != INDEX_NONE))
		{
			continue;
		}

		const FVector2f Uv = Vertices.GetVertexUV(Vertex, 0);
		const FVector2f Expected(static_cast<float>(UnitCorners[Corner].X), static_cast<float>(UnitCorners[Corner].Y));
		TestTrue(*FString::Printf(TEXT("angolo %d: la UV (%s) coincide con HexCorners(0, 1)[%d] (%s)"),
			Corner, *Uv.ToString(), Corner, *Expected.ToString()),
			Uv.Equals(Expected, AreaBorderMeshTestUvTolerance));
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderMeshFacesUpTest,
	"RefactorTactics.AreaBorder.Mesh.FacesUp",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderMeshFacesUpTest::RunTest(const FString&)
{
	UStaticMesh* Mesh = RTAreaBorderMesh::Get();
	const FStaticMeshLODResources* Lod = AreaBorderMeshTestLod(Mesh);
	if (!TestNotNull(TEXT("la mesh ha render data"), Lod))
	{
		return true;
	}

	// Il fronte di una faccia e' dove l'ordine dei vertici gira come quello del piano di `HexCorners`: con le Z verso
	// l'alto, il prodotto vettoriale di due lati ha Z positiva. Una faccia rovesciata sparirebbe a camera tattica,
	// cioe' guardandola dall'alto, e nessun test sui vertici se ne accorgerebbe.
	const FPositionVertexBuffer& Positions = Lod->VertexBuffers.PositionVertexBuffer;
	const FRawStaticIndexBuffer& Indices = Lod->IndexBuffer;
	if (!TestEqual(TEXT("gli indici sono tre per triangolo"), Indices.GetNumIndices(), 18))
	{
		return true;
	}

	double Area = 0.0;
	for (int32 Triangle = 0; Triangle < 6; ++Triangle)
	{
		const FVector A(Positions.VertexPosition(Indices.GetIndex(Triangle * 3)));
		const FVector B(Positions.VertexPosition(Indices.GetIndex(Triangle * 3 + 1)));
		const FVector C(Positions.VertexPosition(Indices.GetIndex(Triangle * 3 + 2)));
		const double TwiceArea = ((B - A) ^ (C - A)).Z;
		TestTrue(*FString::Printf(TEXT("il triangolo %d guarda verso l'alto (2 x area con segno %.3f)"), Triangle, TwiceArea),
			TwiceArea > 0.0);
		Area += TwiceArea * 0.5;
	}

	// I sei triangoli tassellano l'esagono, senza sovrapporsi e senza lasciare buchi: (3 radice di 3 / 2) R^2.
	const double R = RTAreaBorderMesh::Radius;
	const double HexagonArea = 1.5 * FMath::Sqrt(3.0) * R * R;
	TestTrue(*FString::Printf(TEXT("l'area dei triangoli (%.2f) e' quella dell'esagono (%.2f)"), Area, HexagonArea),
		FMath::IsNearlyEqual(Area, HexagonArea, 0.5));

	// E la normale che il materiale e l'illuminazione leggono guarda in su, in ogni vertice.
	const FStaticMeshVertexBuffer& Vertices = Lod->VertexBuffers.StaticMeshVertexBuffer;
	for (uint32 Vertex = 0; Vertex < Vertices.GetNumVertices(); ++Vertex)
	{
		const FVector4f Normal = Vertices.VertexTangentZ(Vertex);
		TestTrue(*FString::Printf(TEXT("vertice %u: la normale (%.3f, %.3f, %.3f) guarda in su"),
			Vertex, Normal.X, Normal.Y, Normal.Z),
			Normal.Z > 0.99f);
	}

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
