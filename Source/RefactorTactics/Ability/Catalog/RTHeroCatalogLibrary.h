#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Ability/RTActionDef.h" // FRTActionEffectSpec: gli effetti di una reazione d'eroe sono un parametro
// `ERTAbilityShape`: serve il tipo COMPLETO, non una forward declaration. Uno scoped enum con underlying
// type fisso si puo' dichiarare in avanti, ma il default `= ERTAbilityShape::Single` nomina un
// **enumeratore**, e per quello il tipo dev'essere definito — provato, `error C2027`.
//
// ✅ E il costo e' piccolo: chi apre questo header include di norma gia' `RTActionData.h` o `RTHeroData.h`.
#include "Ability/RTActionData.h"
#include "RTHeroCatalogLibrary.generated.h"

class URTHeroData;
class URTActionData;

/**
 * Lettura e validazione del catalogo eroi: pura, deterministica, senza Actor.
 *
 * Stessa disciplina di `URTCatalogLibrary` per le azioni: il validator e' una funzione pura per costruzione,
 * cosi' un roster incompleto (debolezza mancante, struttura sbagliata) si scopre in CI, non in partita.
 */
UCLASS()
class REFACTORTACTICS_API URTHeroCatalogLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Errori strutturali di un roster di eroi (vuoto = roster valido). Rifiuta:
	 * HeroId assente o duplicato · statistiche non positive (salute, movimento) o negative (vista, resistenza
	 * push) · numero di azioni **fuori dall'intervallo 5-6** (attacco base + quattro fondamentali, catalogo
	 * v0.1 §"Struttura di un eroe", piu' al massimo UNA generica del catalogo core portata nel kit) ·
	 * affinita' o debolezza non dichiarate · zero o piu' di UNA azione fondamentale con varianti dichiarate
	 * (vincolo v0.1: una sola abilita' configurabile per eroe).
	 *
	 * ⚠️ **Un intervallo e non `== 5`, e il corpo della funzione ne dichiara il costo**: il validator dice
	 * «e' nell'intervallo», non «questo eroe e' completo». Il tetto e' 6 e non «quante ne vuoi» perche' oltre
	 * il kit supera le posizioni che l'input raggiunge — `PlayerInput.EveryKitEntryIsReachable` e' il gate
	 * che lo misura. Sul roster v0.1 ne hanno sei **Muiren** (`TideGuard`), **Ivrin** (`PhaseGuard`) e
	 * **Riktor** (`MortarShot`); Gadget sta a cinque.
	 *
	 * Ogni messaggio nomina l'eroe colpevole: un errore che non dice QUALE eroe e' rotto costringe a
	 * ricontrollare tutto il roster a mano.
	 *
	 * Non e' `UFUNCTION`: UHT non riflette `TArray<const T*>` (stesso limite dichiarato da
	 * `URTCatalogLibrary::ValidateEquipment`), quindi resta una funzione C++ pura, non chiamabile da Blueprint.
	 */
	static TArray<FString> ValidateHeroes(const TArray<const URTHeroData*>& Heroes);

	/**
	 * I dodici identificatori degli elementi ([D-588], [D-593]): `Element.Warp`, `Fire`, `Water`, `Earth`,
	 * `Electric`, `Frost`, `Decay`, `Life`, `Arcane`, `Aegis`, `Air`, `Disintegration`. Nessun ordine ciclico
	 * (D-588 (3)): l'ordine dell'array e' quello del catalogo delle coppie, una convenzione di scrittura.
	 * E' vocabolario di design: nessun effetto di gioco nasce da qui, e oggi lo leggono soltanto i validator: quello
	 * delle chiavi di `URTHeroData::ElementResistance` (E53 CP 53.2b) e quello di `FRTActionDef::ElementId` in
	 * `URTCatalogLibrary::ValidateActions` (#4189).
	 */
	static const TArray<FName>& ElementIds();

	/** Vero se `ElementId` e' uno dei dodici di `ElementIds()`. */
	static bool IsKnownElementId(const FName& ElementId);

	/**
	 * Costruisce **Gadget**, tecnico della conduzione (catalogo eroi v0.1 §1): 900 HP, 5 MP, **vista 7** (D-073
	 * / #131: l'unico del roster che vede oltre il raggio 6), resistenza push 0, affinita' elettricita',
	 * debolezza acqua (combo dichiarata con Muiren, CP 6.3). Nuova istanza a ogni chiamata — stesso idioma di
	 * `URTCatalogLibrary::GetCoreActionCatalog`: il catalogo eroi non e' un singleton, e un chiamante che ne
	 * vuole due (es. specchio nello stesso 2v2) non condivide lo stato.
	 *
	 * `ReactiveCapacitor` e' **cablata** (CP 6.7): reazione sulla semantica di `Action.Counter` con due
	 * effetti propri — scudo 150 a se' e 100 danni all'attaccante.
	 *
	 * `ConductiveNode` **e'** `Action.Electrify`: cablata da D-046 (#282) e confermata definitiva da D-064
	 * (#207), che dichiara obsoleto il PDF in cui «rende conduttiva una cella per 2 turni». L'azione LEGGE il
	 * grafo conduttivo — acqua e superfici `Conductive` — e non lo crea. Portata e propagazione vengono dal
	 * core, quindi `Range 0` non e' un segnaposto in attesa di un numero.
	 *
	 * 🔑 **La combo `Wet` e' una sinergia SISTEMICA, e `LinearDischarge` resta un'abilita' elettrica.** Il `+80`
	 * dipende da `Status.Wet` **sul bersaglio**, non da chi ha bagnato: acqua e superfici conduttive sono il
	 * *setup*, la scarica e' il *payoff*. L'ownership e' decisa da D-029 e ADR-0006 — qualunque sorgente di
	 * `Wet` autorizzata dalle regole (`Gadget.Sprinkler`, acqua bassa del terreno) abilita lo stesso payoff, e
	 * Muiren non e' un requisito. Il bonus non vive negli `Effects`: `URTCombatLibrary::GadgetWetDischargeBonus` entra
	 * nel Base del colpo, prima della difesa ([D-634] (35), #4189), ed e' misurato da `Heroes.Gadget.WetBonus` e da
	 * `Damage.BaseBonus.WetEntersTheBaseInATurn`.
	 *
	 * Limite dichiarato: `Overload` non ha un modello di "dispositivo interrompibile", quindi l'`Interrupt`
	 * sui dispositivi non e' rappresentabile. L'azione esiste comunque come DATO, con la sua identita',
	 * portata e cooldown dal catalogo — solo l'effetto aggiuntivo resta un numero non ancora consumato.
	 *
	 * ⚠️ **Cio' che manca e' il BERSAGLIO, non l'equipaggiamento**: i gadget esistono (E7: `Gadget.Sprinkler`
	 * e `Gadget.Insulator` sono nel catalogo), e manca un dispositivo con uno stato che un `Interrupt` possa
	 * spegnere.
	 */
	static URTHeroData* MakeGadget();

	/**
	 * Costruisce **Muiren**, manipolatrice dell'acqua (catalogo eroi v0.1 §2): 950 HP, 5 MP, vista 5, resistenza
	 * push 0, affinita' acqua, debolezza elettricita' — simmetrica a Gadget (stesso `Affinity.Electricity`),
	 * cosi' la rivalita' fra i due e' un solo identificatore condiviso, non due nomi.
	 *
	 * ⚠️ **Muiren porta SEI azioni**: le cinque del catalogo piu' `TideGuard`, lo scudo proattivo derivato da
	 * `Action.Shield`. Non e' una fondamentale — e' la generica core che l'intervallo 5-6 di `ValidateHeroes`
	 * ammette — e il suo gemello e' `Hero.Ivrin.PhaseGuard`, uno per squadra.
	 *
	 * Limiti dichiarati: `CircularTide` **cura e basta** (`{ Heal 180 }`, #1006): Muiren sta al grado `Access`
	 * di #995 — una sola capability elementale, ed e' `PressureJet`. Il percorso delle cure (#3593) cura gli
	 * alleati nel raggio e lascia i nemici; una spinta ai nemici nella stessa area (variante `Impact`) resta
	 * senza resolver (spec SP5, R3). `FluidTrail` e' uno scatto puro, senza acqua (#1006): l'owner della
	 * superficie e' l'equipaggiamento (`Gadget.Sprinkler`). `FlowReaction` e' **rinviata a E14** (ADR-0004):
	 * produce movimento dentro un boundary di risoluzione, che il motore delle reazioni di E5 non fa — il
	 * rinvio e' dichiarato come dato (slot `None`, nessun trigger), non lasciato a un commento.
	 *
	 * 🔵 **`MistVeil` non e' un limite**: dichiara `bCreatesSurface` e crea `ERTHexSurface::Smoke` raggio 1,
	 * nel Cleanup (#353). Ognuna delle tre ha la propria ragione — una decisione di design, un rinvio, un
	 * meccanismo collegato — e una frase sola le farebbe sembrare bloccate dalla stessa cosa.
	 */
	static URTHeroData* MakeMuiren();

	/**
	 * Costruisce **Riktor**, architetto del campo (catalogo eroi v0.1 §3): 1200 HP, 4 MP, vista 5,
	 * **resistenza push 0**, affinita' strutture, debolezza movimento — simmetrica a
	 * Ivrin (CP 6.5), come Gadget/Muiren lo sono fra loro.
	 *
	 * ⚠️ **Anche Riktor porta SEI azioni**: le cinque del catalogo piu' `MortarShot`, la generica core derivata
	 * da `Action.Mortar` che l'intervallo 5-6 di `ValidateHeroes` ammette.
	 *
	 * ⚠️ **`0` come tutto il roster** (D-075, #402): siccome ogni spinta del gioco vale 1 e `PushResistance`
	 * e' una SOGLIA (D-038), un valore `1` non comprerebbe stabilita' ma **immunita' totale a ogni
	 * spostamento**. Cio' che Riktor compra col movimento e la vista sono i 1200 HP, che non dipendono da
	 * questo campo. La meccanica e' **dormiente**, non dimenticata — vedi il commento accanto al literal nel
	 * `.cpp`.
	 *
	 * 🔵 **`KineticPanel` e `Reconfigure` hanno un sistema che le consuma** (CP 9.5):
	 * `ARTTurnManager::ResolveCoverStructures` legge integrita' e durata dalla variante attiva dell'unita'
	 * (`ARTUnit::ActiveVariantId`) invece che dai valori base. `Interposition` e' **cablata** (CP 6.7) sulla
	 * semantica di `Action.Intercept`.
	 */
	static URTHeroData* MakeRiktor();

	/**
	 * Costruisce **Ivrin**, duellante predittivo (catalogo eroi v0.1 §4): **900 HP** (D-069 / #131: «compra
	 * mobilita' con l'assenza di difese» dev'essere vero anche sui numeri), **6 MP** (il piu' mobile),
	 * vista 6, resistenza push 0, affinita' movimento, debolezza strutture — simmetrica a Riktor, che chiude
	 * il roster in due coppie (Gadget↔Muiren, Riktor↔Ivrin).
	 *
	 * ⚠️ **Anche Ivrin porta SEI azioni**: le cinque del catalogo piu' `PhaseGuard`, gemello di
	 * `Hero.Muiren.TideGuard` e derivato dallo stesso `Action.Shield`. Non e' una fondamentale, e' la generica
	 * core che l'intervallo 5-6 di `ValidateHeroes` ammette. ⛔ Il `Phase` del nome e' la **fase** — DisplayName
	 * «Guardia di fase» — non l'eroe ritirato, e il rename delle identita' non lo tocca: l'id e'
	 * `Hero.Ivrin.PhaseGuard` (#2491).
	 *
	 * `Deflection` e' cablata (CP 6.7, semantica di `Action.Deflect`). `InterceptShot` e' una **Predictive
	 * Action** (E18 CP 18.2, D-016), non una reazione: cella dichiarata in Planning, verificata al boundary del
	 * Move, nessun input durante la Resolution — quindi non le serve una finestra interattiva, e non aspetta
	 * E14.
	 *
	 * Limiti dichiarati: `Feint` marca una CELLA e concede un `Reposition`, e nessuna delle due meta' e' un
	 * `ERTActionEffect` (gli stati si applicano alle unita', il movimento passa da `ERTMovementStyle`).
	 */
	static URTHeroData* MakeIvrin();

	/**
	 * Il roster completo della v0.1, nell'ordine del catalogo eroi: Gadget, Muiren, Riktor, Ivrin.
	 * Nuove istanze a ogni chiamata (stesso idioma di `URTCatalogLibrary::GetCoreActionCatalog`).
	 */
	static TArray<URTHeroData*> GetHeroRoster();

	/**
	 * Solo gli `HeroId` del roster (`Hero.Gadget`, `Hero.Muiren`, `Hero.Riktor`, `Hero.Ivrin`), senza costruire
	 * gli eroi.
	 *
	 * Esiste perche' `GetHeroRoster()` istanzia quattro `URTHeroData` **con tutte le loro abilita'** a ogni
	 * chiamata, e chi ha bisogno dei soli identificatori — il catalogo icone di CP 20.2, che deriva
	 * `UI.Icon.Identity.*` dal roster — pagherebbe quel prezzo per leggere quattro nomi.
	 *
	 * ⚠️ **E' una seconda copia dell'elenco, e per questo non e' silenziosa**: `Heroes.HeroIdsMatchRoster`
	 * confronta questa lista con gli `HeroId` di `GetHeroRoster()` e cade se divergono. Un eroe nuovo aggiunto
	 * al roster e dimenticato qui fa rosso il test, non un'icona mancante scoperta a schermo.
	 */
	static TArray<FName> GetHeroIds();

	/**
	 * Una reazione D'EROE costruita sopra la semantica di un'azione core (CP 5.5): dal core arrivano fase,
	 * priorita', slot, trigger, fallback e interrompibilita' — cioe' *come* la reazione si comporta nel turno;
	 * dall'eroe l'identita' (`HeroActionId`), il cooldown e gli effetti — cioe' *cosa* fa e quanto.
	 *
	 * Esiste perche' l'alternativa e' peggiore: senza, `Riktor.Interposition` dovrebbe riscrivere la
	 * semantica di `Action.Intercept` (o il resolver riconoscerla per ActionId), e ogni eroe con una reazione
	 * aggiungerebbe un ramo al motore. Con questo helper la semantica si dichiara UNA volta nel catalogo core.
	 *
	 * `Effects` vuoto significa «gli stessi del core», non «nessun effetto»: e' il caso di una reazione d'eroe
	 * che cambia solo identita' e cooldown. Per toglierli davvero, il posto e' l'azione core.
	 * `RangeCells` negativo (default) eredita la portata del core; un valore >= 0 la sovrascrive.
	 *
	 * Specchia i campi legacy (`RangeCells`/`CooldownTurns`/`Power`/`Shape`) come `MakeHeroAction`: sono quelli
	 * che `ARTUnit::ConsumeAbility` e `ARTTurnManager` leggono ancora oggi in partita.
	 *
	 * Restituisce `nullptr` se `CoreActionId` non e' nel catalogo o non e' una reazione (slot diverso da
	 * `Reaction`): costruire una "reazione" sopra un'azione principale produrrebbe qualcosa che il pass delle
	 * reazioni non guarderebbe mai, cioe' un'abilita' silenziosamente inerte.
	 */
	static URTActionData* MakeHeroReactionFromCoreAction(const FName& HeroActionId, const FName& CoreActionId,
		int32 CooldownTurns, const TArray<FRTActionEffectSpec>& Effects = TArray<FRTActionEffectSpec>(),
		int32 RangeCells = INDEX_NONE);

	/**
	 * Un'azione d'eroe che EREDITA i suoi valori da un'azione core, e lo dichiara in `DerivedFromActionId`.
	 *
	 * Prende l'**ID** e non il `Def` di proposito: cosi' la derivazione non e' una cosa da annotare dopo
	 * aver letto il catalogo, e' il modo stesso di leggerlo.
	 *
	 * ⚠️ **Sta qui accanto al fratello, e non nel namespace anonimo del `.cpp`, per una ragione precisa**:
	 * privato, il suo test dovrebbe passare da `MakeHeroReactionFromCoreAction`, che non ha la stessa guardia
	 * — ha una clausola in piu' sullo slot — e la differenza nasconderebbe un fail-OPEN su `NAME_None`. Un
	 * helper che nessun test puo' chiamare e' un helper che nessun test verifica.
	 *
	 * ⛔ Restituisce `nullptr` se `CoreActionId` e' vuoto o non e' nel catalogo. Chi lo chiama **deve**
	 * guardare il risultato: `GetHeroRoster()` gira all'avvio, e un dereferenziamento nullo li' non e' un
	 * fail-closed, e' un crash.
	 *
	 * ⚠️ Eredita **identita', fase, priorita', portata, fallback ed effetti**, e dei campi di comportamento solo
	 * quelli che una riga ciascuno copia dopo la costruzione: `bSelfTarget` (con lo specchio, #2283),
	 * `LineOfSightPolicy` (#2890), `MinRangeCells` (#3093), `ElementId` e `bPiercing` (#4189). Restano fuori lo `Slot` e gli
	 * altri: `MovementStyle`, `StructureOp`, `PropagationLimit`, `bCreatesSurface`/`SurfaceCreated`/`SurfaceRadius`,
	 * `InterruptPolicy`, `bAllowsReaction`, `bTargetsCell`, `ReactionTrigger` e i campi predittivi. L'elenco e'
	 * lungo apposta: un'abilita' derivata da `Action.Ignite` che non copia `bCreatesSurface` risolve e non crea
	 * niente.
	 */
	static URTActionData* MakeHeroActionFromCore(const FName& HeroActionId, const FName& CoreActionId,
		int32 Cooldown, ERTAbilityShape Shape = ERTAbilityShape::Single, int32 AreaRadius = 0);

	/**
	 * `MakeHeroActionFromCore` su un catalogo DATO invece che sul catalogo core: la derivazione resta una lettura
	 * per **ID**, cambia solo da dove si legge. `MakeHeroActionFromCore` e' questa funzione su
	 * `URTCatalogLibrary::GetCoreActionCatalog()`.
	 *
	 * Esiste per i test (#4189): nessuna riga core dichiara oggi un elemento, quindi senza un catalogo iniettato la
	 * copia di `ElementId` non si puo' far fallire. ⛔ I kit passano da `MakeHeroActionFromCore`: un kit che
	 * derivasse da un catalogo suo avrebbe una seconda sede dei numeri core.
	 *
	 * Restituisce `nullptr` se `CoreActionId` e' vuoto o non e' in `Catalog`, come la gemella.
	 */
	static URTActionData* MakeHeroActionFromCatalog(const FName& HeroActionId, const TArray<FRTActionDef>& Catalog,
		const FName& CoreActionId, int32 Cooldown, ERTAbilityShape Shape = ERTAbilityShape::Single,
		int32 AreaRadius = 0);
};
