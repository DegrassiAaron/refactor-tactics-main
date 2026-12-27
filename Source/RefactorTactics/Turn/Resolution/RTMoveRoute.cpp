#include "Turn/Resolution/RTMoveRoute.h"

TArray<FRTCellId> URTMoveRouteLibrary::VisibleTrailFor(const FRTMoveRoute& Route, int32 ObserverTeamId)
{
	// 🔴 **La regola vive in `ObservedPrefixLength`, non qui** (`#1525`). Il playback, l'altro consumatore
	// della stessa rotta, applica lo stesso troncamento col suo fail-closed: una copia scritta in questa
	// funzione divergerebbe, e la contraddizione che [D-223] nomina (traccia troncata mentre il modello
	// prosegue) tornerebbe dalla porta di servizio.
	const int32 Visible = URTTeamKnowledgeLibrary::ObservedPrefixLength(
		Route.Cells, Route.CellVerdicts, ObserverTeamId);

	TArray<FRTCellId> Trail;
	Trail.Reserve(Visible);
	for (int32 i = 0; i < Visible; ++i)
	{
		Trail.Add(Route.Cells[i]);
	}
	return Trail;
}
