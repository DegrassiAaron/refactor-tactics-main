#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Map/RTCellId.h"
#include "Turn/Actions/RTDeclaredCondition.h"
#include "Turn/RTPlanEntry.h"
#include "RTUnitPlan.generated.h"

class ARTUnit;

/**
 * IL PIANO DI UN'UNITA' PER IL TURNO: SOLO L'INTENTO ([D-608] (4); E50 fetta 2, tappa 3, #4123).
 *
 * E' la sorgente unica del piano ([D-608] (1)): controller, harness e bot lo scrivono attraverso i mutatori di
 * `ARTUnit`, che lo tiene in un membro privato e lo espone in sola lettura (`ARTUnit::GetPlan()`). Le altre forme di
 * piano — `FRTIntentView` per la privacy, `FRTPlannedAction` per il validatore, le anteprime, la decisione del bot —
 * restano tipi distinti e sono proiezioni.
 *
 * 🔑 **La forma e' quella dei campi di `ARTUnit`** ([D-608] (3) e (5)): nomi, tipi e default, con la loro
 * documentazione. La lista di voci (E38 CP 38.12) li tiene come accessori con lo stesso nome.
 *
 * ⛔ **Cosa NON c'e', ed e' deciso**: la mira congelata sta nella copia immutabile al lock-in, `FRTLockedPlan`, con
 * `StableUnitId` (tappa 4, #4127); la cache della carica resta derivata; la memoria del Back va nella sessione di
 * pianificazione (S6). Il bersaglio resta un puntatore: l'id compare solo nella copia al lock-in ([D-608] (2)).
 *
 * 🔒 **Nessun campo e' visibile ai Blueprint**: l'intento e' privato della squadra che lo dichiara (CLAUDE.md §7;
 * #4123).
 */
USTRUCT(meta = (RTServerOnly))
struct REFACTORTACTICS_API FRTUnitPlan
{
	GENERATED_BODY()

	// ---- La lista (E38 CP 38.12, #4113) ------------------------------------------------------------------------------
	//
	// 🔑 **Il piano e' una lista di voci, e la POSIZIONE di una voce e' il suo ordine di dichiarazione** ([D-608] (1),
	// [D-615] (5)). L'ordine si mostra e non decide: nessun resolver lo legge per ordinare o per scegliere un esito, e
	// `MakePlanFor` deriva la banda del movimento da tutte le altre voci, qualunque sia la loro posizione.
	//
	// 🔑 **Una voce per classe CHIUSA, e chiuso e' il solo movimento**, finche' il resolver ne legge una: principale
	// (CP 38.14), reazione (CP 38.15) e scatto (CP 38.16) sono aperte. E' una regola sulla FORMA del piano, non
	// sull'esito. `AddEntry` rifiuta una seconda voce di una classe chiusa; le porte qui sotto SOSTITUISCONO il valore
	// nella voce della loro classe. ➕ **La classe `Prep` e' aperta** (E38 CP 38.13): ne porta quante voci si
	// aggiungono, e nessuna porta qui sotto la scrive.
	//
	// 🔑 **Un accessore dice il valore della voce della sua classe**, o il default del campo se la voce non c'e'. Una
	// voce nasce alla prima scrittura che le da' un valore e si toglie quando torna tutta al default, cosi' la lista
	// non porta voci vuote e un piano senza la voce di una classe legge i default per costruzione.

	/** Le voci, nell'ordine di dichiarazione. */
	const TArray<FRTPlanEntry>& GetEntries() const { return Entries; }

	/**
	 * La posizione della voce di una classe, cioe' il suo ordine di dichiarazione; `INDEX_NONE` se non c'e'. Per la
	 * principale e' la voce a fuoco, se c'e' un fuoco (E38 CP 38.14), altrimenti la prima.
	 */
	int32 DeclarationIndexOf(ERTPlanEntryClass Class) const
	{
		if (Class == ERTPlanEntryClass::Main && FocusedMainId != INDEX_NONE)
		{
			return IndexOfId(FocusedMainId);
		}
		return Entries.IndexOfByPredicate([Class](const FRTPlanEntry& E) { return E.Class == Class; });
	}

	/** La posizione della voce con quell'identita'; `INDEX_NONE` se non c'e' (E38 CP 38.14). */
	int32 IndexOfId(int32 Id) const
	{
		return Id == INDEX_NONE ? INDEX_NONE : Entries.IndexOfByPredicate([Id](const FRTPlanEntry& E) { return E.Id == Id; });
	}

	/** La voce con quell'identita', o `nullptr`. */
	const FRTPlanEntry* EntryWithId(int32 Id) const
	{
		const int32 At = IndexOfId(Id);
		return At == INDEX_NONE ? nullptr : &Entries[At];
	}

	/** L'identita' della principale che gli accessori leggono: quella a fuoco, o la prima. `INDEX_NONE` se non c'e'. */
	int32 CurrentMainId() const
	{
		const int32 At = DeclarationIndexOf(ERTPlanEntryClass::Main);
		return At == INDEX_NONE ? INDEX_NONE : Entries[At].Id;
	}

	/**
	 * **Il fuoco sulla principale** (E38 CP 38.14, #4115). Il Blast e il Cleanup accettano piu' voci principali della stessa
	 * unita', e i loro pass le visitano una alla volta: col fuoco gli accessori e le porte della principale leggono e
	 * scrivono la voce con quell'identita' invece della prima. `INDEX_NONE` = nessun fuoco, la prima.
	 * Si apre con `ARTUnit::FMainFocus`, mai a mano.
	 */
	void SetMainFocus(int32 Id) { FocusedMainId = Id; }
	int32 GetMainFocus() const { return FocusedMainId; }

	/**
	 * Congela la mira di ogni voce principale con un bersaglio-unita' ([D-415]; E38 CP 38.14): la cella che il bersaglio ha
	 * adesso. La chiama solo `ARTUnit::LockPlan`, sulla copia al lock-in. Definita in `RTUnit.cpp`, dove `ARTUnit` e' completo.
	 */
	void FreezeMainAims();

	/**
	 * Aggiunge una voce in coda. Rifiuta, e lascia il piano com'era, una voce vuota o una seconda voce di una classe chiusa;
	 * le voci `Prep` si aggiungono sempre (E38 CP 38.13).
	 */
	bool AddEntry(const FRTPlanEntry& Entry)
	{
		// Aperte: `Prep` (CP 38.13), la principale (CP 38.14), la reazione (CP 38.15, [D-592]) e lo scatto (CP 38.16,
		// [D-584] (1)). Chiuso il solo movimento, che e' uno. Qui si tiene solo la forma: se una seconda principale sia
		// legale lo dice chi la scrive (`ARTUnit::DeclarePlannedAction`), che conosce la fase dell'azione; che due reazioni
		// stiano insieme lo dice il validatore (una copia con ricarica e' `RepeatedWithCooldown`, [D-614]), e quante ne
		// scattano [D-619]. Due scatti li vieta il validatore ([D-625] (4), `SecondDash`), non la forma del piano: un piano
		// che li porta si svuota al lock-in, come uno oltre il budget.
		const bool bAperta = Entry.Class == ERTPlanEntryClass::Prep || Entry.Class == ERTPlanEntryClass::Main
			|| Entry.Class == ERTPlanEntryClass::Reaction || Entry.Class == ERTPlanEntryClass::Dash;
		if (Entry.IsEmpty() || (!bAperta && DeclarationIndexOf(Entry.Class) != INDEX_NONE))
		{
			return false;
		}
		FRTPlanEntry& Nuova = Entries.Add_GetRef(Entry);
		Nuova.Id = NextEntryId++;
		return true;
	}

	/**
	 * La voce in quella posizione cambia classe e resta dov'e', cioe' conserva il suo ordine di dichiarazione. Serve a
	 * spostare fra le azioni di Prep in piu' una principale di Prep, quando si arma una principale di un'altra fase
	 * (`ARTUnit::DeclarePlannedAction`). Rifiuta, e lascia il piano com'era, una posizione che non c'e' o una classe chiusa
	 * che il piano ha gia'.
	 */
	bool ReclassEntryAt(int32 Position, ERTPlanEntryClass Class)
	{
		if (!Entries.IsValidIndex(Position)
			|| (Class != ERTPlanEntryClass::Prep && Class != Entries[Position].Class && DeclarationIndexOf(Class) != INDEX_NONE))
		{
			return false;
		}
		Entries[Position].Class = Class;
		return true;
	}

	/** Toglie tutte le voci `Prep`; le altre restano nel loro ordine (E38 CP 38.13: il Prep le ha risolte). */
	void RemovePrepEntries() { Entries.RemoveAll([](const FRTPlanEntry& E) { return E.Class == ERTPlanEntryClass::Prep; }); }

	/** Toglie tutte le voci `Reaction`, con le loro condizioni (E38 CP 38.15: la reazione e' una lista). */
	void RemoveReactionEntries() { Entries.RemoveAll([](const FRTPlanEntry& E) { return E.Class == ERTPlanEntryClass::Reaction; }); }

	/** Toglie la voce in quella posizione; le altre restano nel loro ordine. */
	bool RemoveEntryAt(int32 Position)
	{
		if (!Entries.IsValidIndex(Position))
		{
			return false;
		}
		Entries.RemoveAt(Position);
		return true;
	}

	/** Svuota la lista: nessuna voce, quindi ogni accessore della lista torna al default. */
	void ResetEntries() { Entries.Reset(); }

	// ---- Le scritture di un campo della voce: le chiamano solo i mutatori di `ARTUnit` e l'accesso dei test ----------
	void SetPlannedAbilityIndex(int32 V) { Edit(ERTPlanEntryClass::Main).AbilityIndex = V; Prune(); }
	void SetPlannedAttackTarget(ARTUnit* V) { Edit(ERTPlanEntryClass::Main).AttackTarget = V; Prune(); }
	void SetPlannedAttackCell(const FRTCellId& V) { Edit(ERTPlanEntryClass::Main).AttackCell = V; Prune(); }
	void SetAttackTargetsCell(bool V) { Edit(ERTPlanEntryClass::Main).bAttackTargetsCell = V; Prune(); }
	void SetPlannedCoverEdge(ERTHexDirection V) { Edit(ERTPlanEntryClass::Main).CoverEdge = V; Prune(); }
	void SetHasPlannedCoverEdge(bool V) { Edit(ERTPlanEntryClass::Main).bHasCoverEdge = V; Prune(); }
	void SetPlannedDashAbility(int32 V) { Edit(ERTPlanEntryClass::Dash).AbilityIndex = V; Prune(); }
	void SetPlannedDashCell(const FRTCellId& V) { Edit(ERTPlanEntryClass::Dash).DashCell = V; Prune(); }
	void SetPlannedReactionAbility(int32 V) { Edit(ERTPlanEntryClass::Reaction).AbilityIndex = V; Prune(); }
	void SetPlannedReactionCondition(const FRTDeclaredCondition& V) { Edit(ERTPlanEntryClass::Reaction).ReactionCondition = V; Prune(); }
	void SetPlannedPath(const TArray<FRTCellId>& V) { Edit(ERTPlanEntryClass::Movement).Path = V; Prune(); }
	void AddPlannedPathCell(const FRTCellId& V) { Edit(ERTPlanEntryClass::Movement).Path.Add(V); Prune(); }
	void SetPlannedWaypoints(const TArray<FRTCellId>& V) { Edit(ERTPlanEntryClass::Movement).Waypoints = V; Prune(); }
	void AddPlannedWaypoint(const FRTCellId& V) { Edit(ERTPlanEntryClass::Movement).Waypoints.Add(V); Prune(); }
	void PopPlannedWaypoint() { Edit(ERTPlanEntryClass::Movement).Waypoints.Pop(); Prune(); }
	void SetPlannedMovementProfileId(FName V) { Edit(ERTPlanEntryClass::Movement).MovementProfileId = V; Prune(); }
	void SetPlannedPathCost(int32 V) { Edit(ERTPlanEntryClass::Movement).PathCost = V; Prune(); }

	/** Cella di destinazione pianificata per il turno corrente (default = cella attuale). */
	UPROPERTY()
	FRTCellId PlannedCell;

	/** Abilita' pianificata per il turno (INDEX_NONE = nessun attacco). */
	int32 PlannedAbilityIndex() const { return Of(ERTPlanEntryClass::Main).AbilityIndex; }

	/** Bersaglio dell'attacco pianificato per il turno (nullo = nessun attacco). */
	const TObjectPtr<ARTUnit>& PlannedAttackTarget() const { return Of(ERTPlanEntryClass::Main).AttackTarget; }

	/**
	 * Cella bersagliata dall'azione principale, in alternativa a `PlannedAttackTarget`: le aree si centrano
	 * su una CELLA, che puo' essere vuota (`Gadget.Overload` su un varco, una cella conduttiva senza nessuno
	 * sopra). Valida solo con `bAttackTargetsCell`.
	 *
	 * E' il bersaglio-cella della pianificazione (CP 8.3); dal mouse lo dichiara `HandleTargetCell` del controller.
	 */
	const FRTCellId& PlannedAttackCell() const { return Of(ERTPlanEntryClass::Main).AttackCell; }

	/**
	 * Bordo bersagliato dalle azioni che agiscono su una STRUTTURA di bordo (CP 9.5: `Action.CreateCover`,
	 * `Riktor.Reconfigure`). Valido solo con `bHasPlannedCoverEdge`.
	 *
	 * Serve un dato in piu' perche' una copertura sta su un BORDO, e una cella ne ha sei: con portata 3 la
	 * coppia (chi la erige, cella bersaglio) non basta a determinarlo — a portata 1 sarebbe bastata, ma il
	 * catalogo azioni dichiara 3. E' l'equivalente per i bordi di `PlannedAttackCell`; dal mouse lo dichiara
	 * `HandleTargetEdge` del controller, via `ARTUnit::DeclarePlannedCoverEdge`.
	 */
	ERTHexDirection PlannedCoverEdge() const { return Of(ERTPlanEntryClass::Main).CoverEdge; }

	/**
	 * Vero se il piano dichiara `PlannedCoverEdge`. Serve un flag e non basta un valore di riposo: le sei
	 * direzioni sono tutte legittime, quindi nessuna puo' fare da «nessuna» senza diventare un caso speciale
	 * che il giocatore non puo' dedurre.
	 */
	bool bHasPlannedCoverEdge() const { return Of(ERTPlanEntryClass::Main).bHasCoverEdge; }

	/**
	 * Vero se l'azione principale mira a `PlannedAttackCell` invece che a un'unita'.
	 *
	 * Serve un flag e non basta «target nullo»: nel resolver `TargetUnitId == INDEX_NONE` significa gia'
	 * **bersaglio perso** (eliminato o mai valido), che degrada al fallback. Senza distinguerle, mirare a una
	 * cella verrebbe letto come un errore di pianificazione.
	 *
	 * ⛔ **NON scriverlo a mano dal codice di gioco: usa `DeclareAttackOnCell` / `DeclareAttackOnUnit` /
	 * `ClearPlannedAttack`** (`#2884`). Questo campo e `PlannedAttackTarget` sono **mutuamente esclusivi**, e
	 * un'esclusivita' lasciata a una convenzione invece che a una funzione si romperebbe: un gesto accende il flag,
	 * un altro scrive il bersaglio **senza spegnerlo**.
	 */
	bool bAttackTargetsCell() const { return Of(ERTPlanEntryClass::Main).bAttackTargetsCell; }

	/**
	 * Percorso composito pianificato (waypoint risolti in celle, From = Cell incluso).
	 * Vuoto o < 2 celle = nessun movimento composito (si usa PlannedCell come destinazione singola).
	 */
	const TArray<FRTCellId>& PlannedPath() const { return Of(ERTPlanEntryClass::Movement).Path; }

	/**
	 * Waypoint cliccati dal giocatore (esclusa la cella di partenza), da cui deriva PlannedPath.
	 * Vive sull'unita' cosi' la riselezione ne preserva l'editing (aggiungi/annulla step).
	 */
	const TArray<FRTCellId>& PlannedWaypoints() const { return Of(ERTPlanEntryClass::Movement).Waypoints; }

	/** Il costo in Movement Point di `PlannedPath`, letto quando il percorso si e' composto (E38 CP 38.16): `FRTPlanEntry::PathCost`. */
	int32 PlannedPathCost() const { return Of(ERTPlanEntryClass::Movement).PathCost; }

	/**
	 * Il profilo di movimento **DICHIARATO** per questo turno — `MovementProfile.Sneak`, o vuoto
	 * (`#1410`, [D-425]). Vive accanto ai waypoint perche' come loro si edita fino al lock-in.
	 *
	 * Per [D-425] l'andatura non si dichiara: `Move` e `Sprint` si **leggono** da quanto si e' pianificato,
	 * `Still` e' l'assenza di piano, e il `Withdraw` lo **impone** l'`Overwatch` e si legge dal piano
	 * (`ReservedProfileForPlan`), non da qui.
	 *
	 * 🔑 **Cio' che sta qui e' un TETTO, non un'etichetta** ([D-425] punto (2)): dichiarare `Sneak`
	 * dimezza la distanza pianificabile. E' l'unica cosa che il giocatore dichiara sullo slot movimento, ed
	 * e' il motivo per cui il campo esiste.
	 *
	 * 🔑 **`NAME_None` significa «nessuna dichiarazione», e lo traduce chi legge.** Il campo nasce vuoto —
	 * e' il default di un `FName`, e un'unita' deserializzata da un salvataggio precedente lo troverebbe
	 * vuoto comunque — quindi la traduzione sta in `CeilingProfile`, in un punto solo: vuoto ⇒ il tetto
	 * nudo, `2×`.
	 *
	 * ⛔ **`Still`, `Move`, `Sprint` e `Withdraw` NON si scrivono qui.** I primi tre sono derivati e il
	 * quarto e' imposto: scriverne uno darebbe due modi di dire la stessa cosa — questo campo e la sua
	 * derivazione — che possono contraddirsi.
	 *
	 * ⛔ **Non e' replicato, come `PlannedWaypoints` e `PlannedCell` qui sopra, e non e' un dettaglio.**
	 * La dichiarazione e' intento di pianificazione: dire a un avversario *«questo sguscia»* prima del
	 * lock-in gli anticipa la distanza che quell'unita' puo' coprire, cioe' esattamente l'informazione che
	 * la simultaneita' esiste per nascondere.
	 */
	FName PlannedMovementProfileId() const { return Of(ERTPlanEntryClass::Movement).MovementProfileId; }

	/**
	 * Rotazione DICHIARATA in pianificazione (D-020, #291): «finito il movimento, guarda di la'».
	 *
	 * Il flag separato dal valore ha la stessa ragione di `bAttackTargetsCell`: `E` e' una direzione legittima
	 * e non puo' fare da «non dichiarato». Il resolver la consuma a fine Move — dopo l'orientamento derivato,
	 * che e' il `Current` su cui si misura la legalita' — e la azzera: una dichiarazione vale per il turno in
	 * cui e' stata fatta, come ogni altro pezzo del piano.
	 */
	UPROPERTY()
	bool bDeclaresPlannedFacing = false;

	UPROPERTY()
	ERTHexDirection PlannedFacing = ERTHexDirection::E;

	/** Abilita' di scatto pianificata per il turno (INDEX_NONE = nessuno scatto). Si risolve in fase Dash. */
	int32 PlannedDashAbility() const { return Of(ERTPlanEntryClass::Dash).AbilityIndex; }

	/** Cella di destinazione dello scatto pianificato (valida solo se PlannedDashAbility e' impostata). */
	const FRTCellId& PlannedDashCell() const { return Of(ERTPlanEntryClass::Dash).DashCell; }

	/**
	 * Reazione pianificata per il turno (INDEX_NONE = nessuna reazione pronta), slot indipendente da
	 * Movimento e Principale (CP 5.1, epic E5). Non ha una cella o un bersaglio: il trigger dichiarato
	 * dall'abilita' (`FRTActionDef::ReactionTrigger`) e' valutato sullo snapshot del Blast, non scelto qui.
	 */
	int32 PlannedReactionAbility() const { return Of(ERTPlanEntryClass::Reaction).AbilityIndex; }

	/**
	 * La condizione dichiarata sulla reazione armata ([D-109]). Vuota = nessuna: si risponde a ogni trigger.
	 *
	 * Si scrive SOLO da `SetPlannedReactionCondition`, che la valida: un campo pubblico scrivibile a mano
	 * rimetterebbe in gioco proprio cio' che il validator esiste per impedire — una condizione che nessuna
	 * funzione sa valutare, scoperta al trigger invece che in pianificazione.
	 */
	const FRTDeclaredCondition& PlannedReactionCondition() const { return Of(ERTPlanEntryClass::Reaction).ReactionCondition; }

	/**
	 * Ordine di rimozione dichiarato per `Action.Cleanse` (CP 5.2): si purifica il PRIMO stato di questa lista
	 * che l'unita' possiede davvero, e uno solo.
	 *
	 * La scelta e' del giocatore ed e' fatta in PIANIFICAZIONE, mai a runtime: il catalogo lo pretende
	 * esplicitamente ("nessuna scelta implicita"), perche' un'euristica automatica ("togli il piu' dannoso")
	 * renderebbe l'esito impredicibile — e la predizione e' un pilastro di prodotto. Lista vuota = nessuna
	 * scelta dichiarata = nessuna rimozione (fail-closed): il Cleanse risolve senza effetto e lo registra,
	 * invece di indovinare per conto del giocatore.
	 */
	UPROPERTY()
	TArray<FGameplayTag> PlannedCleansePriority;

private:
	/** E38 CP 38.13: i test scrivono le forme che nessun produttore scrive (due voci di una classe chiusa). */
	friend struct FRTUnitPlanTestAccess;

	/** Le voci, nell'ordine di dichiarazione: si toccano solo dalle porte qui sopra. */
	UPROPERTY()
	TArray<FRTPlanEntry> Entries;

	/** La prossima identita' di voce (E38 CP 38.14): cresce e basta, cosi' un'identita' non torna su un'altra voce. */
	UPROPERTY()
	int32 NextEntryId = 0;

	/** Il fuoco sulla principale (vedi `SetMainFocus`). Non e' un dato del piano: lo apre un pass, per una visita. */
	int32 FocusedMainId = INDEX_NONE;

	/** La voce di una classe, o la voce vuota (i default dei campi) se non c'e'. */
	const FRTPlanEntry& Of(ERTPlanEntryClass Class) const
	{
		static const FRTPlanEntry Vuota;
		const int32 At = DeclarationIndexOf(Class);
		return At == INDEX_NONE ? Vuota : Entries[At];
	}

	/**
	 * La voce di una classe, creata in coda se non c'e': la prima scrittura e' la sua dichiarazione. Col fuoco sulla
	 * principale si scrive la voce a fuoco; se un pass l'ha gia' consumata, la scrittura crea una voce nuova, che `Prune`
	 * toglie se torna al default.
	 */
	FRTPlanEntry& Edit(ERTPlanEntryClass Class)
	{
		const int32 At = DeclarationIndexOf(Class);
		if (At != INDEX_NONE)
		{
			return Entries[At];
		}
		FRTPlanEntry& Nuova = Entries.AddDefaulted_GetRef();
		Nuova.Class = Class;
		Nuova.Id = NextEntryId++;
		return Nuova;
	}

	/** Le voci tornate tutte al default escono; le altre restano nel loro ordine (`RemoveAll` e' stabile). */
	void Prune() { Entries.RemoveAll([](const FRTPlanEntry& E) { return E.IsEmpty(); }); }
};
