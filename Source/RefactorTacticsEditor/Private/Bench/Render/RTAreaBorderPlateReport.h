// Che cosa la board aveva davvero al momento dello scatto (#4192, Task 12a): materiali, mappe di shader, istanze, proxy di rendering. Serve
// al testo accanto ai PNG e ai controlli del banco su se' stesso, non al gioco.

#pragma once

#include "CoreMinimal.h"

class AActor;
class ARTHexMapActor;

/** Lo stato di rendering di una delle due famiglie delle aree. Una famiglia che mostra istanze ma non ha uno di questi non disegna. */
struct FRTPlateFamilyState
{
	/** Il componente e la profondita': `AreaBorders (dietro le unita')`, `AreaBordersFront (davanti alle unita')`. */
	FString Name;

	/** Quante istanze mostra. */
	int32 Shown = 0;

	bool bHasMaterial = false;
	FString MaterialPath;
	bool bShaderMapComplete = false;
	bool bHasProxy = false;
};

namespace RTAreaBorderPlateReport
{
	/** Quanti componenti di `Actor` hanno un proxy di rendering. Senza un proxy un componente non disegna niente. */
	void CountProxies(const AActor* Actor, int32& OutPrimitives, int32& OutWithProxy);

	/** Lo stato di rendering di una famiglia delle aree. Una famiglia che manca alla board ha tutto spento e zero istanze. */
	FRTPlateFamilyState FamilyState(const ARTHexMapActor& Board, bool bFront);

	/** Una riga per famiglia della board: materiale, mappa di shader completa o no, istanze. Le righe di una board non disegnata si vedono qui. */
	FString Materials(const ARTHexMapActor& Board);

	/** Le istanze delle due famiglie delle aree: dietro e davanti alle unita'. */
	FString Families(const ARTHexMapActor& Board);
}
