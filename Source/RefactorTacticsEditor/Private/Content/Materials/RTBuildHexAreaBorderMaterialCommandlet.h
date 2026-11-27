#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "RTBuildHexAreaBorderMaterialCommandlet.generated.h"

/**
 * Costruisce i due materiali dei lati delle aree a bordo (#4192, D-635) — `M_HexAreaBorder`, col test di profondita',
 * e `M_HexAreaBorderFront`, senza — e li SALVA ai percorsi di `RTAreaBorder`.
 *
 * Perche' generati e non autorati a mano: e' `D-229`, come `M_HexVolume`. Le normali dei sei lati vengono dalla
 * libreria esagonale e diventano costanti nel codice del nodo; scritte a mano in un asset, una seconda numerazione dei
 * lati tornerebbe possibile (#712). E collegare un pin radice fuori dal Material Editor lascia accesa la costante in
 * linea: la ricetta la spegne, e `HexAreaBorder.MaterialMatchesTheRecipe` lo guarda.
 *
 * Uso:
 *
 *     UnrealEditor-Cmd RefactorTactics.uproject -run=RTBuildHexAreaBorderMaterial [-DryRun]
 *
 * `-DryRun` non scrive nulla: stampa i percorsi, le misure, le normali e il codice del nodo.
 */
UCLASS()
class URTBuildHexAreaBorderMaterialCommandlet : public UCommandlet
{
	GENERATED_BODY()

public:
	URTBuildHexAreaBorderMaterialCommandlet();

	virtual int32 Main(const FString& Params) override;
};
