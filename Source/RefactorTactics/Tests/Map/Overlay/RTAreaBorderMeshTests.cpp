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

	/**
	 * Per ogni triangolo della LOD 0, la componente Z del prodotto vettoriale `(B - A) ^ (C - A)`: due volte l'area, CON
	 * SEGNO, nel piano XY. Il segno e' il verso con cui gira l'ordine dei vertici, ed e' cio' che il culling del
	 * materiale a una faccia legge.
	 */
	TArray<double> AreaBorderMeshTestSignedTwiceAreas(const FStaticMeshLODResources& Lod)
	{
		const FPositionVertexBuffer& Positions = Lod.VertexBuffers.PositionVertexBuffer;
		const FRawStaticIndexBuffer& Indices = Lod.IndexBuffer;

		TArray<double> TwiceAreas;
		for (int32 Triangle = 0; Triangle < Lod.GetNumTriangles(); ++Triangle)
		{
			const FVector A(Positions.VertexPosition(Indices.GetIndex(Triangle * 3)));
			const FVector B(Positions.VertexPosition(Indices.GetIndex(Triangle * 3 + 1)));
			const FVector C(Positions.VertexPosition(Indices.GetIndex(Triangle * 3 + 2)));
			TwiceAreas.Add(((B - A) ^ (C - A)).Z);
		}
		return TwiceAreas;
	}

	/** `+1` se tutti i valori sono positivi, `-1` se tutti negativi, `0` se la lista e' vuota, ha uno zero o ha segni misti. */
	int32 AreaBorderMeshTestUniformSign(const TArray<double>& Values)
	{
		int32 Sign = 0;
		for (const double Value : Values)
		{
			const int32 Here = Value > 0.0 ? 1 : (Value < 0.0 ? -1 : 0);
			if (Here == 0 || (Sign != 0 && Here != Sign))
			{
				return 0;
			}
			Sign = Here;
		}
		return Sign;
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

/**
 * Il piano guarda in su: il suo verso e' quello di un piano del motore che certamente guarda in su.
 *
 * ORACOLO EMPIRICO, e non ricavato a ragionamento. La prima versione di questo test asseriva il segno del prodotto
 * vettoriale che il ragionamento sulla "mano" del sistema di coordinate dava per giusto, e quel ragionamento era
 * sbagliato: la mesh a triangoli girati dalla parte sbagliata passava, e nel gioco non compariva NESSUN bordo, perche'
 * i due materiali delle aree sono a una faccia sola e il culling scarta il piano guardato dall'alto (lo ha mostrato il
 * banco di resa, `-run=RTAreaBorderPlates`, con la prima immagine mai prodotta). Anche la revisione lo aveva confermato
 * a ragionamento.
 *
 * Quindi si MISURA: `/Engine/BasicShapes/Plane` e' il piano che il motore stesso disegna dall'alto (normale +Z, e lo
 * vedono tutti i materiali a una faccia). Se ne legge dal render data il segno della Z del prodotto vettoriale dei
 * triangoli, e si asserisce che quelli della mesh delle aree abbiano lo stesso. Se il motore cambiasse convenzione, il
 * piano del motore cambierebbe con lui e il test lo seguirebbe: la premessa (tutti i triangoli del piano con lo stesso
 * segno, non zero, e normale +Z) si asserisce prima, e se cade il test dice che e' l'oracolo a non reggere.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTAreaBorderMeshFacesUpTest,
	"RefactorTactics.AreaBorder.Mesh.FacesUp",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTAreaBorderMeshFacesUpTest::RunTest(const FString&)
{
	// L'oracolo: il piano del motore, e la premessa che regga.
	const UStaticMesh* EnginePlane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
	const FStaticMeshLODResources* PlaneLod = AreaBorderMeshTestLod(EnginePlane);
	if (!TestNotNull(TEXT("premessa: il piano del motore (/Engine/BasicShapes/Plane) si carica e ha render data"), PlaneLod))
	{
		return true;
	}

	const TArray<double> PlaneTwiceAreas = AreaBorderMeshTestSignedTwiceAreas(*PlaneLod);
	if (!TestTrue(TEXT("premessa: il piano del motore ha dei triangoli"), PlaneTwiceAreas.Num() > 0))
	{
		return true;
	}
	const int32 PlaneSign = AreaBorderMeshTestUniformSign(PlaneTwiceAreas);
	if (!TestTrue(*FString::Printf(TEXT("premessa: tutti i triangoli del piano del motore hanno lo stesso segno, non zero (2 x area con segno: %s)"),
			*FString::JoinBy(PlaneTwiceAreas, TEXT(", "), [](const double Value) { return FString::Printf(TEXT("%.3f"), Value); })),
		PlaneSign != 0))
	{
		return true;
	}
	const FStaticMeshVertexBuffer& PlaneVertices = PlaneLod->VertexBuffers.StaticMeshVertexBuffer;
	for (uint32 Vertex = 0; Vertex < PlaneVertices.GetNumVertices(); ++Vertex)
	{
		const FVector4f Normal = PlaneVertices.VertexTangentZ(Vertex);
		TestTrue(*FString::Printf(TEXT("premessa: il piano del motore, vertice %u: la normale (%.3f, %.3f, %.3f) guarda in su"),
			Vertex, Normal.X, Normal.Y, Normal.Z),
			Normal.Z > 0.99f);
	}

	// La mesh delle aree: ogni triangolo gira come quelli del piano del motore.
	UStaticMesh* Mesh = RTAreaBorderMesh::Get();
	const FStaticMeshLODResources* Lod = AreaBorderMeshTestLod(Mesh);
	if (!TestNotNull(TEXT("la mesh ha render data"), Lod))
	{
		return true;
	}
	if (!TestEqual(TEXT("gli indici sono tre per triangolo"), Lod->IndexBuffer.GetNumIndices(), 18))
	{
		return true;
	}

	const TArray<double> TwiceAreas = AreaBorderMeshTestSignedTwiceAreas(*Lod);
	double Area = 0.0;
	for (int32 Triangle = 0; Triangle < TwiceAreas.Num(); ++Triangle)
	{
		const int32 Sign = TwiceAreas[Triangle] > 0.0 ? 1 : (TwiceAreas[Triangle] < 0.0 ? -1 : 0);
		TestEqual(*FString::Printf(TEXT("il triangolo %d gira come il piano del motore (2 x area con segno %.3f; quello del motore: segno %d)"),
			Triangle, TwiceAreas[Triangle], PlaneSign), Sign, PlaneSign);
		Area += FMath::Abs(TwiceAreas[Triangle]) * 0.5;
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
