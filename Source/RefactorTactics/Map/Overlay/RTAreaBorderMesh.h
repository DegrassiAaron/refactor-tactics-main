#pragma once

#include "CoreMinimal.h"

class UStaticMesh;

/**
 * La mesh del disegno delle aree a bordo (#4192): un esagono piatto con le UV LOCALI, che il materiale legge per
 * decidere quali lati accendere.
 *
 * Non porta il bordo: e' il piano intero della cella. Il disegno del lato lo fa il materiale, a partire dalla UV0 =
 * posizione locale `XY / Radius` — un angolo dell'esagono ha UV `HexCorners(ZeroVector, 1)[i]`, il centro `(0, 0)`.
 * Cosi' la maschera dei lati per istanza (`RTAreaBorderTypes.h`) basta a dire quali lati si vedono, senza una mesh
 * per ogni combinazione.
 */
namespace RTAreaBorderMesh
{
	/** Il circumraggio dell'esagono in uu, la misura del prisma della cella. La UV divide per questo raggio. */
	constexpr float Radius = 50.f;

	/**
	 * La mesh: sette vertici (il centro e i sei angoli di `URTHexLibrary::HexCorners`), sei triangoli, normale verso
	 * l'alto. Una sola per processo, tenuta fuori dalla portata del GC come `ARTHexMapActor::GetCellBorderMesh`.
	 * `nullptr` solo se `HexCorners` non risponde con sei angoli.
	 */
	REFACTORTACTICS_API UStaticMesh* Get();
}
