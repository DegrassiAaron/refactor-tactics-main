#pragma once

#include "CoreMinimal.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Map/Overlay/RTAreaBorderTypes.h"
#include "RTAreaBorderComponent.generated.h"

/**
 * Una FAMIGLIA di istanze del disegno a bordo (#4192): posa le istanze che la composizione le da', una per cella, con
 * i cinque dati per istanza che il materiale dei lati legge (`RTAreaBorder`). Non decide niente: cosa disegnare lo dice
 * `URTAreaBorderComposer`, dove la cella sta lo dice la funzione di posa di chi conosce la mappa.
 *
 * L'attore ne ha due, una per profondita': dietro le unita' e davanti (`FRTAreaBorderPresenter` le divide).
 *
 * Senza collisione, senza ombra, e lo fissa il costruttore della classe e non chi la crea: e' uno strumento di lettura
 * come la griglia, e il raycast di selezione vuole un solo componente collidibile (`HexMap.OnlyTheCellsComponentIsClickable`).
 */
UCLASS(ClassGroup = Rendering)
class REFACTORTACTICS_API URTAreaBorderComponent : public UInstancedStaticMeshComponent
{
	GENERATED_BODY()

public:
	URTAreaBorderComponent(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	/**
	 * La mesh del piano esagonale (`RTAreaBorderMesh::Get`), il materiale della famiglia (`RTAreaBorder::MaterialPath`
	 * dietro le unita', `FrontMaterialPath` davanti) e la sua priorita' di ordinamento traslucido: la famiglia davanti si
	 * disegna DOPO quella dietro, sempre (vedi `.cpp`). Fuori dal costruttore per la ragione della griglia: la mesh e' una
	 * `UObject` costruita a runtime, e il costruttore del CDO non e' il posto.
	 */
	void SetUpAppearance(bool bFront);

	/**
	 * Sostituisce tutte le istanze con `Instances`, nell'ordine dato. Le celle per cui `PoseOf` risponde `false` (la mappa
	 * non le ha) si saltano: nessuna istanza, e i dati delle altre restano sulle loro. Un solo `MarkRenderStateDirty`.
	 */
	void Show(const TArray<FRTAreaBorderInstance>& Instances, const FRTAreaBorderPoseFn& PoseOf);

	/** Le istanze posate, una per istanza della componente e nello stesso ordine: quelle date a `Show` meno le saltate. */
	const TArray<FRTAreaBorderInstance>& GetShown() const { return Shown; }

	/** Quante volte `Show` ha riscritto la famiglia: cresce e basta. Per i test, che vedono cosi' una famiglia non toccata. */
	int32 GetShowCount() const { return ShowCount; }

	/**
	 * La posa di un'istanza nello strato `Layer` della cella il cui centro POSATO (piano e `Height` compresi) e'
	 * `CellCenter`: la quota dello strato sopra la faccia, e la scala planare che porta la mesh a `HexSize`.
	 */
	static FTransform TransformAt(const FVector& CellCenter, float HexSize, ERTAreaBorderLayer Layer);

private:
	TArray<FRTAreaBorderInstance> Shown;
	int32 ShowCount = 0;
};
