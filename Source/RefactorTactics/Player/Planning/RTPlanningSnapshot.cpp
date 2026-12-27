#include "Player/Planning/RTPlanningSnapshot.h"
#include "Ability/RTMovementProfileLibrary.h"
#include "Core/RTGameplayTags.h" // Unbalanced: [D-319] abbassa il TETTO, e il tetto si applica qui
#include "Kismet/GameplayStatics.h"
#include "Turn/Actions/RTPlanValidationLibrary.h"
#include "Turn/RTTurnManager.h"
#include "Turn/Resolution/RTHexSim.h"
#include "Unit/RTUnit.h"

bool RTPlanningSnapshot::For(const UObject* WorldContext, const ARTUnit* Unit, FRTHexSnapshot& OutSnapshot,
	int32& OutUnitId, TArray<ARTUnit*>* OutUnits)
{
	OutUnitId = INDEX_NONE;
	ARTTurnManager* TurnManager = Cast<ARTTurnManager>(
		UGameplayStatics::GetActorOfClass(const_cast<UObject*>(WorldContext), ARTTurnManager::StaticClass()));
	if (!TurnManager || !Unit)
	{
		return false;
	}
	// 🔴 **La fotografia della PIANIFICAZIONE si chiede dalla posizione di chi pianifica** ([D-371]).
	//
	// Con quella onnisciente l'anteprima ne erediterebbe l'occupazione: il ventaglio perderebbe
	// **esattamente** le celle dei nemici ignoti — una per nascosto — e il costo del percorso crescerebbe
	// deviando attorno a un corpo che il giocatore non puo' vedere. Non «un'anteprima imprecisa»: una
	// lettura di POSIZIONE.
	//
	// ⚠️ **Il client continua a NON costruirsi uno stato parallelo** (invariante #5): lo snapshot resta
	// chiesto all'autorita', che lo compone per l'osservatore invece di consegnarlo intero.
	TArray<ARTUnit*> Units;
	OutSnapshot = TurnManager->MakeCurrentSnapshot(Units, Unit->TeamId);
	// 🔴 **Il Move del giocatore si pianifica sulla mappa che il giocatore conosce** ([D-372], `#2794`): una cella
	// mai osservata e' libera, non un muro che la sua squadra non ha mai visto. Solo qui: la Resolution resta
	// onnisciente e i bot restano sulla vista autorevole.
	TurnManager->AttachPlanningMap(OutSnapshot, Unit->TeamId);
	// L'UnitId e' l'INDICE nell'array delle unita' vive: va ricalcolato a ogni interazione, non memorizzato.
	OutUnitId = Units.IndexOfByKey(const_cast<ARTUnit*>(Unit));

	// 🔑 **Il TETTO di [D-425], e vive QUI perche' qui si pianifica.** Lo snapshot che il turno usa per
	// risolvere porta la **banda** — quanto l'unita' ha chiesto — e non potrebbe portare altro: e' la
	// misura che descrive un piano gia' scritto. Questo snapshot invece serve a **scrivere** quel piano,
	// e la domanda che gli si fa e' l'altra: *fin dove ho il permesso di arrivare*.
	//
	// ⛔ **Senza questa riga la banda `Sprint` sarebbe irraggiungibile.** Chi non ha ancora pianificato
	// niente ha banda `Still`, cioe' `1×`: il primo clic oltre la portata verrebbe rifiutato, e nessuno
	// potrebbe mai superare `1×` — *«una banda che non e' una banda»*, l'alternativa che [D-425] punto
	// (9) scarta. ⚠️ E si alza il budget della SOLA unita' che sta pianificando: gli altri restano come
	// il turno li vede, perche' e' contro la loro occupazione reale che questo percorso va validato.
	if (OutSnapshot.Units.IsValidIndex(OutUnitId))
	{
		// ➕ **E38 CP 38.16, [D-625] (1): oltre il tetto il percorso si concatena a tratti**, e qui si pianifica fino ai tratti che il
		// budget del turno pagherebbe (`ARTUnit::MaxMoveLegs`). Il residuo non tronca niente ([D-628] lettura (c)): un gesto che non
		// paga lo rifiuta chi lo riceve (`ARTUnit::CanAffordMoving`), col motivo. Con `Sneak` o col `Withdraw` riservato il budget resta
		// il tetto ([D-626] (1)). Sotto, `Base` e' `GetEffectiveMoveRange()`, che `MoveBudgetForLegs` legge.
		const int32 Tratti = Unit->MaxMoveLegs();

		// 🔴 **Il tetto SOSTITUISCE il budget, non lo alza soltanto.**
		//
		// ⛔ **Non e' un `FMath::Max(Planner.MoveBudget, ...)`**: con `Max` il tetto diventa un
		// **pavimento**, quindi dichiarare `Sneak` — che lo DIMEZZA — non toglierebbe niente all'anteprima.
		// Le celle verdi resterebbero quelle del movimento pieno mentre il piano si tronca davvero:
		// l'anteprima mentirebbe sul budget con cui il turno si risolve.
		//
		// 🔑 **E il timore che motiverebbe il `Max`, scavalcare i modificatori, non regge**: `Base` e'
		// `GetEffectiveMoveRange()`, cioe' lo STESSO valore da cui `MakeSimUnit` deriva il budget —
		// `Root` e `Prone` sono gia' dentro. Cio' che il tetto potrebbe scavalcare non esiste: `Slow`
		// non e' una riduzione di budget ma un costo PER CELLA (`MoveCostModifier`), e questa riga non
		// lo tocca.
		FRTHexSimUnit& Planner = OutSnapshot.Units[OutUnitId];
		Planner.MoveBudget = Unit->MoveBudgetForLegs(Tratti);
		Planner.StepBudget = Unit->StepBudgetForLegs(Tratti);
	}
	if (OutUnits)
	{
		// Gli stessi indici dello snapshot: servono a distinguere i NEMICI (che una carica colpisce) dagli
		// ostacoli (che la fermano). ⚠️ La si legge dagli Actor anche se `FRTHexSimUnit::TeamId`
		// esiste (`#2984`): quel campo serve al resolver e sta FUORI da ogni hash, e leggerlo qui
		// legherebbe una decisione di presentazione a un dato che lo snapshot non promette di portare.
		*OutUnits = MoveTemp(Units);
	}
	return OutUnitId != INDEX_NONE;
}

void RTPlanningSnapshot::StartMovementFromPlannedDash(FRTHexSnapshot& Snapshot, int32 UnitId, const ARTUnit* Unit)
{
	if (!Unit || !Snapshot.Units.IsValidIndex(UnitId))
	{
		return;
	}
	const FRTCellId Partenza = Unit->PlannedMoveStartCell();
	FRTHexSimUnit& Chi = Snapshot.Units[UnitId];
	if (Partenza == Chi.Cell)
	{
		return; // nessuno scatto che sposti: lo snapshot e' gia' quello del Move
	}
	// L'occupazione segue la cella: senza, il percorso partirebbe da una cella che lo snapshot dice libera, e la cella lasciata
	// resterebbe un ostacolo per il percorso stesso. Un'altra unita' sulla cella d'arrivo non c'e': il click dello scatto la rifiuta.
	if (const int32* Occupante = Snapshot.Occupancy.Find(Chi.Cell); Occupante && *Occupante == UnitId)
	{
		Snapshot.Occupancy.Remove(Chi.Cell);
	}
	if (!Snapshot.Occupancy.Contains(Partenza))
	{
		Snapshot.Occupancy.Add(Partenza, UnitId);
	}
	Chi.Cell = Partenza;
}
