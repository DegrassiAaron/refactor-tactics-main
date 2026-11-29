// Il piano delle aree a bordo riscritto per il banco di resa (#4192, Task 12a), con il verso dei triangoli invertito.
//
// Perche' esiste: la mesh del gioco (`RTAreaBorderMesh::Get`) dichiara "il fronte guarda in alto", ma nel banco i materiali dei lati
// (a una faccia sola) non la disegnano guardandola dall'alto: lo stesso materiale e gli stessi dati per istanza sul piano del motore, che
// guarda in su, disegnano. Questa copia ha le stesse posizioni e le stesse UV e i triangoli girati: con `-PlaneFacingUp` il banco la
// mette al posto di quella del gioco, per far vedere il disegno com'e' pensato. NON e' il gioco: e' un'esclusione del difetto.

#pragma once

#include "CoreMinimal.h"

class UStaticMesh;

namespace RTAreaBorderPlateMesh
{
	/** Una sola per processo. `nullptr` solo se `HexCorners` non risponde con sei angoli. */
	UStaticMesh* FacingUp();
}
