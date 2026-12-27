#pragma once

#include "CoreMinimal.h"
#include "RTMovementProfile.generated.h"

/**
 * Il PROFILO DI MOVIMENTO come entita' ([D-116] · [D-117] · `#653`).
 *
 * 🔴 **E' un tipo, e non uno stile d'azione** (`#653`): un `ActionId` con `MovementStyle::Budget` non ha
 * proprieta', e senza il tipo [D-117] non avrebbe dove scrivere i due budget, ne' la soglia di [#606] il
 * primo dei suoi due numeri.
 *
 * ⚠️ **Non e' un'azione, e i due non vanno fusi.** L'azione dichiara *cosa* l'unita' ha scelto di fare;
 * il profilo dichiara *con quanta misura* il movimento che ne segue viene speso. Un'azione di movimento
 * NOMINA il suo profilo (`FRTActionDef::MovementProfileId`), e il profilo dell'unita' si RICAVA dal piano
 * — non e' un secondo campo da tenere d'accordo con l'azione. Vedi `ProfileForPlan`.
 */
USTRUCT(BlueprintType)
struct FRTMovementProfile
{
	GENERATED_BODY()

	/** Identita' stabile del profilo (`MovementProfile.Move`, `...Sprint`, ...). `NAME_None` = non trovato. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RefactorTactics|Movement")
	FName Id;

	/**
	 * **Passi**: quanto lontano si arriva, in **percentuale del budget base dell'unita'** ([D-412]).
	 * Ogni cella attraversata vale `1` ([D-117] voce 1).
	 *
	 * 🔴 **Un MOLTIPLICATORE e non un assoluto** ([D-412]): `Withdraw` ×0,25 · `Sneak` ×0,5 · `Move` ×1 ·
	 * `Sprint` ×2, cioe' `25` · `50` · `100` · `200` qui. Un assoluto cablerebbe numeri che non seguono
	 * l'eroe: uno `Sprint` da 8 sarebbe piu' lento del `Move` di chi ne vale 9.
	 *
	 * 🔑 **Percentuale intera e non `float`, e non e' pedanteria**: la risoluzione dev'essere deterministica
	 * ([D-096]), e un moltiplicatore in virgola mobile porterebbe l'arrotondamento dell'hardware dentro il
	 * budget. La divisione intera **tronca**, che e' esattamente l'*«arrotondare per difetto»* che [D-412]
	 * prescrive.
	 *
	 * ⚠️ **Il valore `100` NON e' un default innocuo**: e' la dichiarazione «questo profilo vale quanto
	 * l'unita'».
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RefactorTactics|Movement")
	int32 StepBudgetPercent = NeutralPercent;

	/**
	 * **Asperita'**: quanta ne assorbe il movimento ([D-117] voce 2), nella stessa percentuale.
	 *
	 * ⚠️ **Porta lo stesso valore di `StepBudgetPercent`, e non e' una svista.** 🔑 **[D-412] vale su
	 * ENTRAMBI**: il moltiplicatore e' del profilo, non di uno dei due budget. Le due misure le separa il
	 * costo della cella (`FRTHexCellData::TotalMoveCost`, terreno piu' sovrapprezzo di occupazione, [D-629]),
	 * non la percentuale; la funzione di costo che separa anche i VALORI —
	 * `max(0, MoveCost - 1 + MoveCostModifier)` — e' [#666], aperta. Separare qui i CAMPI e' il prerequisito
	 * che `#653` consegna.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RefactorTactics|Movement")
	int32 MoveBudgetPercent = NeutralPercent;

	/**
	 * Quanta stabilita' il profilo CONCEDE, contro il `MinStability` che l'azione RICHIEDE
	 * ([D-116] voce 2, `spec-compatibilita-azioni-movimento.md` §3.2).
	 *
	 * 🔑 **E' una soglia e non una sottrazione**, nella forma che il repository usa gia' per
	 * `PushResistance` ([D-038]): `legale ⇔ Profilo.Stability >= Azione.MinStability`. Quattro numeri qui
	 * piu' uno per azione, invece delle 124 celle di una matrice azione × profilo.
	 *
	 * ⛔ **Il confronto non si fa qui: e' [#606].** Questo campo esiste perche' senza di lui quella issue
	 * non ha dove atterrare — che e' la ragione per cui `#653` la precede.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RefactorTactics|Movement")
	int32 Stability = 0;

	/**
	 * Se il profilo si possa SCEGLIERE in Planning.
	 *
	 * ✅ **`Sneak` e' pianificabile** ([D-412], che chiude `AE-5`): ha i tre numeri — budget ×0,5, cadenza
	 * 1 passo ogni 2 tick, **sempre silenzioso**. Un profilo senza numeri non sarebbe pianificabile senza
	 * inventare quello che manca, ed e' l'unica cosa che questo campo dice: e' `true` per tutto il catalogo.
	 *
	 * ⚠️ **Il campo non decide cosa il giocatore sceglie**: `Still` e `Withdraw` non si scelgono per due
	 * ragioni diverse — il primo e' DERIVATO dall'assenza di waypoint, il secondo e' RISERVATO da chi lo
	 * impone — e nessuna delle due e' «non ha numeri». Le esclusioni vivono in
	 * `URTMovementProfileLibrary::IsDeclarableProfile` ([#1410]).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RefactorTactics|Movement")
	bool bPlannable = true;

	/**
	 * Se questo profilo sia una CORSA: [D-319] dice che «chi ha perso l'equilibrio non corre», e questo
	 * campo e' il soggetto di quella frase ([D-406]).
	 *
	 * 🔑 **Perche' un campo e non lo stile.** [D-319] sceglie lo stile `ERTMovementStyle::Budget` e non
	 * l'`ActionId`, «perche' resti vero per la prossima azione a budget». Ma `Action.Move` e `Action.Sprint`
	 * dichiarano **lo stesso** stile — entrambi `Budget`, e lo asserisce
	 * `Actions.SprintIsAMoveProfileResolvedAfterBlast` — quindi lo stile non distingue il correre dal
	 * camminare. Distinguerebbe solo dentro il ciclo del Dash, dove lo `Sprint` sarebbe l'unica mobilita' a
	 * budget; fuori da quel recinto ([#641]) il criterio di stile rifiuterebbe anche il Move normale — cioe'
	 * renderebbe `Unbalanced` un'immobilizzazione totale, che [D-319] non dice.
	 *
	 * ⛔ **E non e' un `if` sul nome del profilo**, che sarebbe lo stesso difetto con un altro campo: la
	 * proprieta' che [D-319] voleva — una mobilita' nuova si copre **dichiarandola**, non modificando una
	 * condizione — e' conservata perche' il criterio resta un DATO.
	 *
	 * ⚠️ **`Withdraw` e' `false`, e non e' una dimenticanza**: [D-070] lo IMPONE a chi arma l'`Overwatch`,
	 * quindi un criterio che lo rifiutasse lascerebbe uno sbilanciato con lo slot movimento riservato a un
	 * profilo che non gli e' permesso. E' la ragione per cui il criterio non e' «il budget non eredita».
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RefactorTactics|Movement")
	bool bIsRun = false;

	/**
	 * **In quanti sotto-passi di ogni tick questo profilo puo' avanzare** ([D-428], che chiude `SKB-2`).
	 *
	 * 🔑 **Il budget dice QUANTO LONTANO, la cadenza QUANTO IN FRETTA**, e [D-015] chiede a un profilo
	 * entrambe: `D-412` dichiara *«Sprint fino a 2 passi per tick, Sneak 1 ogni 2»*, e il calendario che li
	 * colloca e' [D-428].
	 *
	 * ⛔ **Non viola `MaxGraphTransitionsPerUnitPerMicroStep = 1`**: due passi per tick sono due
	 * **sotto-passi**, mai due archi in uno. E' la lettura che la sorgente stessa autorizza scrivendo
	 * *«risolti separatamente»*.
	 *
	 * `0` = non avanza mai (`Still`). Non e' un valore mancante.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RefactorTactics|Movement")
	int32 StepsPerTick = 1;

	/**
	 * **Ogni quanti tick il profilo e' eleggibile** ([D-428]). `Sneak` vale **2** — un passo ogni due tick,
	 * il numero che `D-412` dichiara — e tutti gli altri **1**.
	 *
	 * ⚠️ **Non e' un contatore per unita', ed e' la differenza che conta**: l'eleggibilita' e'
	 * `(t % TickPeriod) == 0` sull'indice del CALENDARIO, uguale per tutti. Un contatore per unita' avrebbe
	 * uno stato iniziale che dipende da quando quell'unita' entra nella risoluzione — cioe' dall'ordine di
	 * iterazione, che e' [D-293] rovesciata.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RefactorTactics|Movement")
	int32 TickPeriod = 1;

	/**
	 * **Il TETTO di `StepsPerTick`, non la dimensione del tick** ([D-428]).
	 *
	 * ⚠️ **Il gemello che il resolver usa e' `FRTMovementCadence::MaxStepsPerTick`**, e i due numeri sono
	 * deliberatamente in due sedi: qui e' il vincolo di CATALOGO — cosa un profilo puo' dichiarare — e li'
	 * e' il vincolo della RISOLUZIONE. Tenere solo questo obbligherebbe `RTHexSimLibrary.cpp` a includere
	 * l'header delle abilita', cioe' a rimettere la dipendenza che `Cadences` esiste per togliere.
	 *
	 * 🔴 **La dimensione del tick NON e' una costante.** Un tick contiene tanti sotto-passi quanti ne chiede
	 * il profilo piu' veloce **presente nella risoluzione** (`FRTMovementResolutionState::SubStepsPerTick`).
	 * Fissarla a `2` per tutti rallenterebbe il `Move`: potrebbe aprire un arco solo nei sotto-passi pari, e
	 * appena un'altra unita' tenesse vivo un sotto-passo dispari il suo percorso costerebbe il doppio dei
	 * micro-step. Lo misurano `Movement.SameCostSpentArrivesTogether` e `Movement.ShorterMoveArrivesEarlier`.
	 *
	 * ∴ in una partita di soli profili neutri il tick vale **un** sotto-passo e la risoluzione e' quella di
	 * sempre, **per costruzione** e non per compensazione.
	 */
	static constexpr int32 MaxStepsPerTick = 2;

	/** Il profilo neutro: vale quanto l'unita' dichiara. `Move` e' questo ([D-412]). */
	static constexpr int32 NeutralPercent = 100;

	/** Il profilo esiste (`FindProfile` ha trovato qualcosa). */
	bool IsValid() const { return !Id.IsNone(); }

	/** Il budget dei passi per QUESTA unita': la percentuale del profilo, troncata per difetto ([D-412]). */
	int32 ResolveStepBudget(int32 UnitMoveRange) const
	{
		return ScaleBudget(UnitMoveRange, StepBudgetPercent);
	}

	/** Il budget di asperita' per QUESTA unita': stessa percentuale, stesso troncamento ([D-412]). */
	int32 ResolveMoveBudget(int32 UnitMoveRange) const
	{
		return ScaleBudget(UnitMoveRange, MoveBudgetPercent);
	}

private:
	/**
	 * `base × percentuale / 100`, in **aritmetica intera** e con un pavimento a zero.
	 *
	 * 🔑 **Il troncamento E' la regola**, non un effetto collaterale della divisione intera: [D-412]
	 * prescrive di arrotondare **per difetto**, e con operandi non negativi `/` in C++ tronca verso lo zero,
	 * cioe' fa esattamente questo. Scriverlo con un `FMath::FloorToInt` su un `float` darebbe lo stesso
	 * numero e porterebbe la virgola mobile dentro una risoluzione che dev'essere deterministica ([D-096]).
	 *
	 * ⚠️ **Il pavimento a zero protegge da un dato malformato, non da un caso di gioco**: nessun profilo
	 * del catalogo dichiara una percentuale negativa, e se uno lo facesse il posto in cui deve fallire e' il
	 * test del catalogo — qui si evita solo che un budget negativo raggiunga il pathfinding.
	 */
	static int32 ScaleBudget(int32 UnitMoveRange, int32 Percent)
	{
		if (UnitMoveRange <= 0 || Percent <= 0)
		{
			return 0;
		}
		return (UnitMoveRange * Percent) / NeutralPercent;
	}
};
