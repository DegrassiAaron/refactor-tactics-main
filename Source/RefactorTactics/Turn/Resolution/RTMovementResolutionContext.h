#pragma once

#include "CoreMinimal.h"
#include "Turn/Resolution/RTHexSim.h" // FRTMovementResolutionState e FRTHexSnapshot: stanno entrambe qui
#include "Turn/Reaction/RTReactionOpportunityTypes.h" // FRTReactionOpportunity: cio' che una finestra offre

class ARTUnit;


/**
 * Un trigger dell'Overwatch gia' appaiato al suo armamento, in attesa di essere risolto (`#2679` fetta 2).
 *
 * 🔑 **Perche' l'`ArmedIndex` viaggia con l'opportunity invece di essere ricercato al momento.** Un lookup
 * al momento confronterebbe l'opportunity con la lista dei `Watchers`, che e' costruita dallo stato
 * **corrente**. Fra un trigger e il successivo la resolution puo' sospendersi per una finestra, e al rientro
 * quella lista sarebbe diversa — una charge spesa, un'unita' ferma. Appaiare una volta sola, prima di
 * cominciare a consumare, e' cio' che tiene l'ordine totale di ADR-0004 §4 uguale a se stesso attraverso una
 * sospensione.
 */
struct FRTPendingReactionTrigger
{
	/** Cio' che viene offerto a chi decide. */
	FRTReactionOpportunity Opportunity;

	/** L'armamento da cui nasce, indice in `ARTTurnManager::ArmedOverwatches`. */
	int32 ArmedIndex = INDEX_NONE;

	/**
	 * Chi e' entrato nella zona a quel passo: `FRTOverwatchTrigger::TargetUnitIds`, copiato (`#3667`).
	 *
	 * Viaggia col trigger per la stessa ragione di `ArmedIndex`: fra l'appaiamento e il consumo puo' passare
	 * una finestra, e chi apre la successiva deve poter dire CHI l'ha fatta scattare. Le risposte non bastano:
	 * una condizione dichiarata ne toglie, e chi e' entrato resta entrato.
	 */
	TArray<int32> TriggerUnitIds;
};

/**
 * Il contesto di una risoluzione di movimento che puo' SOSPENDERSI fra due micro-step (`#2679`, [D-355]).
 *
 * 🔑 **Non introduce la sospendibilita': la rende RAGGIUNGIBILE.** `FRTMovementResolutionState` (in
 * `Turn/Resolution/RTHexSim.h`) e' sospendibile e lo dichiara nel proprio docstring — *«gli input sono
 * COPIATI, non referenziati … un resolver che restituisce il controllo non puo' dipendere dalla vita di
 * variabili locali del chiamante, che fra un microstep e il successivo puo' essere uscito dal proprio scope —
 * o aver aperto una finestra di reazione durata un turno di orologio»*. Questa struct tiene quello stato
 * fuori dallo stack della risoluzione, insieme alle altre locali che il ciclo attraversa.
 *
 * 🔴 **Un campo sta qui perche' la risoluzione lo rilegge dopo essere uscita e rientrata, non per
 * comodita'.** `PlannedMoves` non e' qui, e l'assenza non e' una dimenticanza: e' consumata da
 * `BeginHexMovement` e mai riletta, e il ciclo non la tocca.
 *
 * ⚠️ **`Units` sono `TWeakObjectPtr` e non puntatori nudi.** Fra due micro-step puo' passare una finestra di
 * reazione che attende una persona (la risoluzione si sospende quando `OnReactionWindowOpened` e' legato): un
 * puntatore nudo a un'unita' distrutta nel frattempo lascerebbe un dangling che il compilatore non vede e che
 * si manifesterebbe come un crash a valle, lontano dalla causa.
 *
 * ⛔ **Non e' una USTRUCT**, per la stessa ragione di `FRTMovementResolutionState`: `TArray<TArray<>>` non e'
 * esponibile a UPROPERTY, e questo e' stato interno di un calcolo — non un dato di gioco che qualcuno debba
 * ispezionare da Blueprint.
 *
 * ⛔ **Non e' un secondo stato canonico.** E' il MEZZO con cui una risoluzione attraversa piu' frame. Lo
 * stato canonico resta quello delle unita' e dello snapshot; questo muore a `FinishMovementResolution`.
 */
struct FRTMovementResolutionContext
{
	/** Lo stato del resolver puro. Gia' sospendibile: e' il cuore che questa struct trasporta. */
	FRTMovementResolutionState State;

	/**
	 * Lo snapshot su cui il turno e' stato deciso.
	 *
	 * ⚠️ Va trasportato e non riletto dal mondo: `MakeCurrentSnapshot` a meta' risoluzione darebbe uno stato
	 * PIU' RECENTE di quello su cui i percorsi sono stati calcolati, e i due divergerebbero esattamente nei
	 * turni in cui qualcosa si e' mosso — cioe' sempre.
	 */
	FRTHexSnapshot Snapshot;

	/**
	 * Le unita' del turno, nell'ordine dello snapshot.
	 *
	 * 🔑 **Gli indici di `State` sono indici QUI.** Non e' una comodita': `FRTHexMoveResult` non porta
	 * l'identita' dell'unita', e l'unico legame fra un risultato e chi lo ha prodotto e' la posizione in
	 * questo array. Riordinarlo, filtrarlo o ricostruirlo da `GetAllActorsOfClass` — che non e' ordinato —
	 * scambierebbe gli esiti fra unita' senza che nulla fallisca.
	 */
	TArray<TWeakObjectPtr<ARTUnit>> Units;

	/** I percorsi come il turno li ha pianificati, per `BuildMoveLog`. */
	TArray<TArray<FRTCellId>> Paths;

	/**
	 * La **banda di movimento** di ogni unita', congelata quando il piano e' stato letto ([D-425]).
	 *
	 * 🔑 **Viaggia qui e non si ricalcola alla fine, ed e' la stessa ragione di `Paths`.** La banda si
	 * deriva da `ARTUnit::PlannedPath`, che fra l'inizio e la fine della risoluzione puo' essere consumato:
	 * rileggerlo in `FinishMovementResolution` darebbe `Still` a chi si e' mosso, cioe' una voce di TurnLog
	 * che contraddice il movimento che descrive.
	 *
	 * ⚠️ **`NAME_None` per chi non si muove**, e la voce del log ricade sul proprio `ActionId` generico —
	 * non e' un profilo mancante, e' l'assenza di un piano di movimento.
	 */
	TArray<FName> MovementProfiles;

	/** Chi e' stato accorciato dalla TOPOLOGIA: il resolver non puo' saperlo, questo ciclo si'. */
	TArray<bool> bStoppedByTopology;

	/**
	 * Di chi si e' fermato per topologia, chi lo e' stato davanti a terreno che la sua squadra NON aveva mai
	 * osservato (`#2794`, [D-534]). Sottoinsieme di `bStoppedByTopology`: sceglie fra `BlockedByUnseenTerrain` e
	 * `BlockedByTopology` al momento di scrivere il log.
	 */
	TArray<bool> bStoppedByUnseenTerrain;

	/** Chi ha DICHIARATO una destinazione e se l'e' vista negare perche' occupata (`#79`). */
	TArray<bool> bDeniedByOccupant;

	/** La destinazione richiesta e negata, per indice. Viaggia accanto al flag, mai dentro `Paths`. */
	TArray<FRTCellId> DeniedDestination;

	/**
	 * Quante celle ogni unita' aveva gia' percorso al micro-step precedente.
	 *
	 * 🔑 E' cio' che distingue **«ha fatto un passo»** da **«era ferma»**: l'Overwatch scatta su chi ENTRA
	 * nella cella controllata, non su chi ci sta. Vive qui e non nel ciclo perche' il ciclo puo' uscire e
	 * rientrare (`#2679`).
	 */
	TArray<int32> EnteredBefore;

	/**
	 * Il contesto esagonale, congelato all'inizio.
	 *
	 * ⚠️ `GetHexContext` legge l'attore mappa, che fra due frame puo' cambiare. Le coordinate mondo calcolate
	 * a meta' risoluzione con un'origine diversa collocherebbero i modelli altrove — presentazione, non
	 * simulazione, ma visibile e ingiustificabile.
	 */
	FVector Origin = FVector::ZeroVector;
	float HexSize = 0.f;
	float LayerHeight = 0.f;

	/** Vero fra `Begin` e `Finish`. Un contesto non attivo non ha campi da leggere. */
	bool bActive = false;

	/**
	 * Quanti micro-step questa risoluzione ha gia' consumato, e il tetto oltre il quale si dichiara non
	 * terminata (`#2856`).
	 *
	 * 🔴 **Il contatore vive nel contesto e non sullo stack dei pump.** Con una locale `Guard` in
	 * `ResolveMovement` e una in `ResumeSuspendedResolution`, una risoluzione che si sospende e riprende
	 * ripartirebbe da `0`, e l'`ensureMsgf` misurerebbe il singolo pump invece della risoluzione: un resolver
	 * che non converge ma si sospende regolarmente attraverserebbe l'asserzione indefinitamente, cioe'
	 * proprio il fallimento che la guardia esiste per prevenire.
	 *
	 * 🔑 **Vive qui perche' cio' che deve limitare e' la vita di `PendingMovement`**, e quello stato ha gia'
	 * una sede: nasce con il contesto e muore quando `FinishMovementResolution` lo rilascia, cioe' esattamente
	 * quando finisce la risoluzione che misura. Il costo e' un `int32` in una struct che ne ha gia'.
	 *
	 * 🔴 **`256` e' un cap anti-blocco, non una taratura** ([D-381], [D-428]). I micro-step emessi di un
	 * percorso valgono, alla peggio, `celle x durata x SubStepsPerTick x TickPeriod`, piu' un giro di
	 * calendario di sotto-passi inerti per ogni unita' che non raggiunge `Done`. Uno `Sneak` su terreno a
	 * durata 2 con uno `Sprint` vivo spende **otto** micro-step emessi per cella: un percorso da 20 celle ne
	 * vale 160, vicino al tetto. Chi dimensiona lavoro futuro contro questa riga non la legga come un margine.
	 *
	 * ⛔ **Non e' un budget di gioco**: e' il cap che impedisce a un difetto del resolver di appendere
	 * l'Editor invece di far fallire un test. Nessuna regola competitiva lo legge.
	 */
	int32 MicroStepsSpent = 0;
	static constexpr int32 MicroStepBudget = 256;

	/**
	 * I trigger del micro-step corrente non ancora risolti, e a che punto e' arrivato il consumo
	 * (`#2679` fetta 2).
	 *
	 * 🔴 **Costruiti UNA volta e poi consumati, mai ricostruiti a meta'.** Ricalcolarli dopo che una
	 * decisione e' stata applicata darebbe una lista diversa — `ApplyReactionDecision` spende una charge e
	 * puo' fermare un mover — e i trigger gia' risolti si presenterebbero una seconda volta, o quelli non
	 * ancora visti sparirebbero. E' la stessa ragione per cui `RecordedDecisions` e' una mappa e non un
	 * array: cio' che identifica una finestra e' la sua IDENTITA', non la sua posizione in una lista che
	 * cambia sotto.
	 *
	 * ⚠️ `NextTrigger` e' un indice in `PendingTriggers`, non un contatore di micro-step: si azzera quando
	 * la lista si svuota, cioe' a ogni boundary nuovo.
	 */
	TArray<FRTPendingReactionTrigger> PendingTriggers;
	int32 NextTrigger = 0;

	/**
	 * La finestra aperta, se ce n'e' una. Vuoto significa **nessuna attesa in corso** (`#2679` fetta 2).
	 *
	 * 🔑 **E' l'`OpportunityId` e non un indice**, per la stessa ragione per cui `RecordedDecisions` e' una
	 * mappa: una risposta che arriva da fuori nomina la finestra a cui risponde, e una risposta in ritardo
	 * — arrivata dopo che la finestra e' scaduta e un'altra si e' aperta — deve poter essere **riconosciuta
	 * come tale** invece di essere applicata a quella sbagliata. Un indice non lo consente.
	 *
	 * ⚠️ Il trigger a cui appartiene e' `PendingTriggers[NextTrigger - 1]`: il pump incrementa l'indice
	 * **prima** di decidere, quindi la finestra aperta e' sempre quella dell'elemento gia' consumato.
	 */
	FString OpenWindowOpportunityId;

	/** Da quanti secondi la finestra aperta e' in attesa. Senza finestra non significa nulla. */
	float OpenWindowElapsed = 0.f;
};
