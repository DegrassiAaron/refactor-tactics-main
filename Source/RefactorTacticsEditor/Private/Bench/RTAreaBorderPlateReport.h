// Che cosa la board aveva davvero al momento dello scatto (#4192, Task 12a): materiali, mappe di shader, istanze, proxy di rendering. Serve
// al testo accanto ai PNG e al controllo del banco su se' stesso, non al gioco.

#pragma once

#include "CoreMinimal.h"

class AActor;
class ARTHexMapActor;

namespace RTAreaBorderPlateReport
{
	/** Quanti componenti di `Actor` hanno un proxy di rendering. Senza un proxy un componente non disegna niente. */
	void CountProxies(const AActor* Actor, int32& OutPrimitives, int32& OutWithProxy);

	/** Una riga per famiglia della board: materiale, mappa di shader completa o no, istanze. Le righe di una board non disegnata si vedono qui. */
	FString Materials(const ARTHexMapActor& Board);

	/** Le istanze delle due famiglie delle aree: dietro e davanti alle unita'. */
	FString Families(const ARTHexMapActor& Board);
}
