#include "Ability/Catalog/RTHeroCatalogLibrary.h"
#include "Ability/Catalog/RTActionDescriptions.h" // `#3499`: la frase d'autore di ogni azione
#include "Ability/RTActionData.h"
#include "Ability/Catalog/RTCatalogLibrary.h"
#include "Ability/RTHeroData.h"
#include "Combat/RTCombatLibrary.h"
#include "Core/RTGameplayTags.h"
#include "Map/RTHexCellData.h" // ERTHexSurface: `Hero.Muiren.MistVeil` nomina la superficie che crea

namespace
{
	/**
	 * Nome mostrabile di un'azione d'eroe, dal suo `ActionId` (issue **#892**).
	 *
	 * Perche' una tabella e non un parametro dei costruttori: le tre vie che creano un'azione
	 * (`MakeHeroAction`, `MakeHeroBasicAttack`, `MakeHeroReactionFromCoreAction`) convergono tutte sulla
	 * prima, quindi un solo punto basta a coprirle. Un parametro obbligatorio impedirebbe il difetto *alla
	 * radice* — e' la scelta piu' forte — ma tocca ogni chiamata e tre firme: si valuta a parte, con il test
	 * gia' in piedi a fare da rete.
	 *
	 * ⚠️ Un `ActionId` **non presente** qui restituisce testo vuoto, e
	 * `RefactorTactics.Heroes.EveryActionHasADisplayName` diventa rosso. E' voluto: e' il modo in cui
	 * un'azione aggiunta domani senza nome si fa notare subito invece di comparire in partita come
	 * `[RT] Piano: X usa  su Y`.
	 *
	 * Le chiavi sono `Hero.<Nome>.<Abilita>` (**#754**); i valori sono player-facing e seguono il roster
	 * canonico di **D-120**, quindi nessuno dei valori nomina un eroe. Le due meta' della riga rispondono a
	 * due domande diverse: *come si chiama l'azione nel codice* e *come si legge a schermo*.
	 *
	 * ⚠️ Le chiavi non hanno redirect: un ID che il catalogo non conosce non risolve (**D-134**, dichiarato in
	 * `RTCatalogLibrary.h`).
	 *
	 * Le azioni con variante ereditano il lessico che le varianti gia' usano — *Scarica concentrata* e
	 * *ramificata* stanno sotto *Scarica lineare*, *Marea curativa* e *d'urto* sotto *Marea circolare* —
	 * cosi' il nome base e le sue varianti si leggono come una famiglia.
	 */
	FText HeroActionDisplayName(const FName& Id)
	{
		static const TMap<FName, FString> Names = {
			// Gadget (`Hero.Gadget`)
			{ TEXT("Hero.Gadget.ArcPulse"),           TEXT("Impulso ad arco") },
			{ TEXT("Hero.Gadget.LinearDischarge"),    TEXT("Scarica lineare") },
			{ TEXT("Hero.Gadget.ConductiveNode"),     TEXT("Nodo conduttivo") },
			{ TEXT("Hero.Gadget.Overload"),           TEXT("Sovraccarico") },
			{ TEXT("Hero.Gadget.ReactiveCapacitor"),  TEXT("Condensatore reattivo") },

			// Muiren (`Hero.Muiren`)
			{ TEXT("Hero.Muiren.PressureJet"),        TEXT("Getto in pressione") },
			{ TEXT("Hero.Muiren.CircularTide"),       TEXT("Marea circolare") },
			{ TEXT("Hero.Muiren.FluidTrail"),         TEXT("Scia fluida") },
			{ TEXT("Hero.Muiren.MistVeil"),           TEXT("Velo di nebbia") },
			{ TEXT("Hero.Muiren.FlowReaction"),       TEXT("Reazione di flusso") },
			{ TEXT("Hero.Muiren.TideGuard"),          TEXT("Guardia di marea") },

			// Riktor (`Hero.Riktor`)
			{ TEXT("Hero.Riktor.ImpactShot"),      TEXT("Colpo d'impatto") },
			{ TEXT("Hero.Riktor.KineticPanel"),    TEXT("Pannello cinetico") },
			{ TEXT("Hero.Riktor.Reconfigure"),     TEXT("Riconfigurazione") },
			{ TEXT("Hero.Riktor.Ram"),             TEXT("Carica d'ariete") },
			{ TEXT("Hero.Riktor.Interposition"),   TEXT("Interposizione") },
			{ TEXT("Hero.Riktor.MortarShot"),      TEXT("Colpo di mortaio") },

			// Ivrin (`Hero.Ivrin`)
			{ TEXT("Hero.Ivrin.PulseShot"),        TEXT("Colpo a impulsi") },
			{ TEXT("Hero.Ivrin.InterceptShot"),    TEXT("Intercetto") },
			{ TEXT("Hero.Ivrin.PassingBlade"),     TEXT("Lama di passaggio") },
			{ TEXT("Hero.Ivrin.Deflection"),       TEXT("Deviazione") },
			{ TEXT("Hero.Ivrin.Feint"),            TEXT("Finta") },
			{ TEXT("Hero.Ivrin.PhaseGuard"),       TEXT("Guardia di fase") },
		};

		if (const FString* Found = Names.Find(Id))
		{
			return FText::FromString(*Found);
		}
		return FText::GetEmpty();
	}

	/**
	 * Un'azione d'eroe completa: popola SIA `Def` (modello E4) SIA i campi legacy specchiati
	 * (`RangeCells`/`Power`/`Shape`/`AreaRadius`/`CooldownTurns`) che `ARTTurnManager` legge in partita:
	 * `ARTTurnManager::CollectAttackIntents` prende `Shape` e `AreaRadius` dallo specchio, e ne copia la portata
	 * nel `Def` quando `Def.ActionId` e' vuoto o `Def.RangeCells <= 0`. Lo specchio dev'essere quindi coerente
	 * col `Def` da solo. Stessa disciplina di `URTCatalogLibrary::ShippedAction`, estesa ai campi che l'oggetto
	 * porta in piu'.
	 */
	URTActionData* MakeHeroAction(const FName& Id, ERTResolutionPhase Phase, int32 Priority, int32 Range,
		int32 Cooldown, ERTActionFallback Fallback, const TArray<FRTActionEffectSpec>& Effects,
		ERTAbilityShape Shape = ERTAbilityShape::Single, int32 AreaRadius = 0,
		ERTActionSlot Slot = ERTActionSlot::Main,
		ERTInterruptPolicy Interrupt = ERTInterruptPolicy::InterruptBeforeEffect)
	{
		URTActionData* Action = NewObject<URTActionData>();

		Action->Def.ActionId = Id;
		Action->Def.ResolutionPhase = Phase;
		Action->Def.Priority = Priority;
		Action->Def.RangeCells = Range;
		Action->Def.CooldownTurns = Cooldown;
		Action->Def.Fallback = Fallback;
		Action->Def.Effects = Effects;
		Action->Def.Slot = Slot;
		Action->Def.InterruptPolicy = Interrupt;
		// [D-594]: la colonna di costo AP, default di classe (fase e slot gia' scritti). Un kit che marchi
		// un'abilita' come Ultimate (`bIsUltimate`) ne riscrive il costo con `DefaultActionPointCost`, che da'
		// 3 in qualunque fase ([D-613] (4)); `ValidateActions` rifiuta un'Ultimate con un altro costo.
		Action->Def.ActionPointCost = URTCatalogLibrary::DefaultActionPointCost(Action->Def);

		Action->RangeCells = Range;
		Action->CooldownTurns = Cooldown;
		Action->Shape = Shape;
		Action->AreaRadius = AreaRadius;
		Action->Power = 0;
		for (const FRTActionEffectSpec& Spec : Effects)
		{
			if (Spec.Effect == ERTActionEffect::Damage) { Action->Power = Spec.Amount; break; }
		}

		Action->DisplayName = HeroActionDisplayName(Id);
		Action->Description = RTActionDescriptions::For(Id); // `#3499`: la frase, dove nasce il nome

		// [`INT-8`]: un'abilita' d'eroe che dichiara DANNO e' un'aggressione. Il campo resta comunque
		// dichiarato e sovrascrivibile dal chiamante -- serve a chi avra' l'equivalente d'eroe di
		// `Action.MarkTarget`, ostile e da zero danni, che questa riga da sola non riconoscerebbe.
		for (const FRTActionEffectSpec& Spec : Effects)
		{
			if (Spec.Effect == ERTActionEffect::Damage) { Action->Def.bCountsAsAttack = true; break; }
		}

		return Action;
	}

	/**
	 * L'attacco base di un eroe: `MakeHeroAction` piu' la dichiarazione di CHE COSA e' un profilo.
	 *
	 * Esiste per un motivo solo, ed e' che la relazione stia in UN posto: senza, ogni eroe nuovo dovrebbe
	 * ricordarsi di scrivere `BaseActionId` a mano, e chi se lo dimentica non rompe niente — l'azione
	 * funziona, e solo il TurnLog smette di poter dire che quello e' un attacco base (D-033).
	 * `RefactorTactics.Heroes.BasicAttackDeclaresItsBaseAction` lo fa valere sul roster.
	 */
	/** Aggiunge al kit solo se l'abilita' esiste: entrambe le fabbriche `...FromCore` sono fail-closed e
	 *  restituiscono `nullptr` quando l'azione core manca o non e' del tipo giusto.
	 *
	 *  ⚠️ Sta qui, e non in un `if` a ogni chiamata, perche' l'invariante e' UNO: **nel kit non entra un
	 *  `nullptr`**. Ripeterlo a ogni call site lo renderebbe una cosa da ricordarsi, e un elemento nullo in
	 *  `Actions` conta per `ValidateHeroes` mentre ogni consumatore che dereferenzia crasha.
	 */
	void AddAbility(URTHeroData* Hero, URTActionData* Action)
	{
		if (Hero && Action)
		{
			Hero->Actions.Add(Action);
		}
	}

	URTActionData* MakeHeroBasicAttack(const FName& Id, ERTResolutionPhase Phase, int32 Priority, int32 Range,
		int32 Cooldown, ERTActionFallback Fallback, const TArray<FRTActionEffectSpec>& Effects,
		ERTAbilityShape Shape = ERTAbilityShape::Single)
	{
		URTActionData* Action = MakeHeroAction(Id, Phase, Priority, Range, Cooldown, Fallback, Effects, Shape);
		Action->Def.BaseActionId = TEXT("Action.BasicAttack");
		// La linea di tiro dell'attacco base e' una policy del CORE, e ogni eroe la eredita da li': mira al buio,
		// viaggia dritto (`BlindAimDirect`, [D-415] punto 3 precisato da D-490, #3608).
		// 🔴 `MakeHeroAction` non copia `LineOfSightPolicy`: senza questa riga la policy del core resterebbe un
		// no-op in partita (#3230). Il gate e' `HeroCatalog.EveryBasicAttackTakesTheCorePolicy`.
		Action->Def.LineOfSightPolicy = URTCatalogLibrary::FindCoreAction(TEXT("Action.BasicAttack")).LineOfSightPolicy;
		return Action;
	}

}

const TArray<FName>& URTHeroCatalogLibrary::ElementIds()
{
	// L'ordine e' quello di `docs/balance/RT_ElementPairCatalog_v0.1.md` ([D-593]); non e' un ordine ciclico.
	static const TArray<FName> Ids = {
		FName(TEXT("Element.Warp")), FName(TEXT("Element.Fire")), FName(TEXT("Element.Water")),
		FName(TEXT("Element.Earth")), FName(TEXT("Element.Electric")), FName(TEXT("Element.Frost")),
		FName(TEXT("Element.Decay")), FName(TEXT("Element.Life")), FName(TEXT("Element.Arcane")),
		FName(TEXT("Element.Aegis")), FName(TEXT("Element.Air")), FName(TEXT("Element.Disintegration")),
	};
	return Ids;
}

bool URTHeroCatalogLibrary::IsKnownElementId(const FName& ElementId)
{
	return ElementIds().Contains(ElementId);
}

TArray<FString> URTHeroCatalogLibrary::ValidateHeroes(const TArray<const URTHeroData*>& Heroes)
{
	TArray<FString> Errors;
	TSet<FName> Seen;

	// Numero di azioni: 1 attacco base + 4 abilita' fondamentali (catalogo v0.1 §"Struttura di un eroe"),
	// piu' al massimo UNA generica del catalogo core portata nel kit.
	//
	// ⚠️ **Un intervallo con un costo dichiarato**: il validatore dice *«e' nell'intervallo»*, non *«questo
	// eroe e' completo»*. Un eroe a cui mancasse una fondamentale e che ne portasse una generica passerebbe.
	// Si accetta perche' l'alternativa — alzare il minimo a 6 — renderebbe **invalido** Gadget, che di azioni
	// ne ha cinque: sposterebbe il rosso invece di toglierlo.
	//
	// ⛔ **Il tetto e' 6 e non "quante ne vuoi"**: oltre, il kit supera le posizioni che l'input raggiunge.
	// Con dieci tasti numerici e le generiche su tasti propri, sei azioni d'eroe sono il massimo premibile —
	// `PlayerInput.EveryKitEntryIsReachable` e' il gate che lo misura, e questo numero senza quel gate
	// tornerebbe a essere un'opinione.
	constexpr int32 MinActionCount = 5;
	constexpr int32 MaxActionCount = 6;

	for (int32 i = 0; i < Heroes.Num(); ++i)
	{
		const URTHeroData* Hero = Heroes[i];
		if (Hero == nullptr)
		{
			Errors.Add(FString::Printf(TEXT("eroe #%d: riferimento nullo"), i));
			continue;
		}

		const FString Where = Hero->HeroId.IsNone()
			? FString::Printf(TEXT("eroe #%d"), i)
			: Hero->HeroId.ToString();

		if (Hero->HeroId.IsNone())
		{
			Errors.Add(FString::Printf(TEXT("%s: HeroId mancante (l'ID e' la chiave stabile dell'asset)"), *Where));
		}
		else if (Seen.Contains(Hero->HeroId))
		{
			Errors.Add(FString::Printf(TEXT("%s: HeroId duplicato"), *Where));
		}
		else
		{
			Seen.Add(Hero->HeroId);
		}

		if (Hero->MaxHealth <= 0)
		{
			Errors.Add(FString::Printf(TEXT("%s: salute non positiva (%d)"), *Where, Hero->MaxHealth));
		}
		if (Hero->MovePoints <= 0)
		{
			Errors.Add(FString::Printf(TEXT("%s: movimento non positivo (%d)"), *Where, Hero->MovePoints));
		}
		if (Hero->VisionRange < 0)
		{
			Errors.Add(FString::Printf(TEXT("%s: range visivo negativo (%d)"), *Where, Hero->VisionRange));
		}
		// ⚠️ **Un valore negativo renderebbe `Action.Guard` un no-op SILENZIOSO**, non un errore:
		// `RTTurnManager` fa `-FMath::Max(0, GuardReduction)`, quindi il delta diventa 0 e
		// `ApplyEligibleHitDelta` salta il colpo. Nessuna riga nel log, nessun test rosso, la guardia
		// semplicemente non protegge. E' lo stesso motivo per cui `PushResistance` e' convalidato qui
		// sotto.
		if (Hero->GuardReduction < 0)
		{
			Errors.Add(FString::Printf(TEXT("%s: riduzione guardia negativa (%d)"), *Where, Hero->GuardReduction));
		}
		if (Hero->PushResistance < 0)
		{
			Errors.Add(FString::Printf(TEXT("%s: resistenza push negativa (%d)"), *Where, Hero->PushResistance));
		}
		// DEF, RES e bonus alle spalle (E53, [D-595] (3), [D-599]). Un valore negativo non e' «amplificazione»:
		// D-595 ammette solo valori non negativi, e `MitigateDirectDamage` li tratta come zero in silenzio — qui
		// invece e' un errore con il nome dell'eroe, come per la Guardia.
		if (Hero->Defense < 0)
		{
			Errors.Add(FString::Printf(TEXT("%s: difesa negativa (%d)"), *Where, Hero->Defense));
		}
		if (Hero->ResistanceDefault < 0)
		{
			Errors.Add(FString::Printf(TEXT("%s: resistenza di default negativa (%d)"), *Where, Hero->ResistanceDefault));
		}
		if (Hero->RearBonus < 0)
		{
			Errors.Add(FString::Printf(TEXT("%s: bonus alle spalle negativo (%d)"), *Where, Hero->RearBonus));
		}
		// Le chiavi della RES per elemento sono i dodici identificatori di [D-593]: una chiave fuori lista e'
		// un refuso o un elemento che non esiste, e un validator che la lasciasse passare renderebbe il
		// vocabolario una preferenza.
		for (const TPair<FName, int32>& Pair : Hero->ElementResistance)
		{
			if (!IsKnownElementId(Pair.Key))
			{
				Errors.Add(FString::Printf(TEXT("%s: resistenza per un elemento sconosciuto (%s)"), *Where,
					*Pair.Key.ToString()));
			}
			if (Pair.Value < 0)
			{
				Errors.Add(FString::Printf(TEXT("%s: resistenza negativa per %s (%d)"), *Where,
					*Pair.Key.ToString(), Pair.Value));
			}
		}
		// Soglia d'udito sulla scala 0-10 di D-041, la stessa dell'intensita' del rumore. Fuori scala non e'
		// «un valore estremo»: sotto 0 l'eroe sentirebbe il silenzio, sopra 10 non sentirebbe un'esplosione —
		// due modi di scollegare la statistica dal canale che la consuma.
		if (Hero->HearingThreshold < 0 || Hero->HearingThreshold > 10)
		{
			Errors.Add(FString::Printf(TEXT("%s: soglia d'udito fuori scala 0-10 (%d)"), *Where, Hero->HearingThreshold));
		}
		// Budget di pivot sulla scala 0-3 di ADR-0008 §1: 0 = nessuna rotazione finale, 3 = qualsiasi facing
		// esagonale. Fuori scala non e' «un valore estremo»: sotto 0 l'insieme legale si svuoterebbe e
		// l'unita' resterebbe senza NESSUNA rotazione dichiarabile, sopra 3 si ripeterebbe il giro delle sei.
		// `PivotStepsForStyle` clampa comunque a runtime — questa e' la segnalazione che dice CHI l'ha scritto.
		if (Hero->MoveEndPivotMaxSteps < 0 || Hero->MoveEndPivotMaxSteps > 3)
		{
			Errors.Add(FString::Printf(TEXT("%s: budget di pivot Move fuori scala 0-3 (%d)"),
				*Where, Hero->MoveEndPivotMaxSteps));
		}
		if (Hero->DashEndPivotMaxSteps < 0 || Hero->DashEndPivotMaxSteps > 3)
		{
			Errors.Add(FString::Printf(TEXT("%s: budget di pivot Dash fuori scala 0-3 (%d)"),
				*Where, Hero->DashEndPivotMaxSteps));
		}
		if (Hero->Affinity.IsNone())
		{
			Errors.Add(FString::Printf(TEXT("%s: affinita' non dichiarata"), *Where));
		}
		// La debolezza non si inventa (catalogo v0.1 §5): un eroe senza debolezza dichiarata resta
		// strutturalmente incompleto, e il validator lo dice prima che arrivi in partita.
		if (Hero->Weakness.IsNone())
		{
			Errors.Add(FString::Printf(TEXT("%s: debolezza non dichiarata"), *Where));
		}

		if (Hero->Actions.Num() < MinActionCount || Hero->Actions.Num() > MaxActionCount)
		{
			Errors.Add(FString::Printf(
				TEXT("%s: attese da %d a %d azioni (attacco base + quattro fondamentali, piu' al piu' una "
				     "generica), trovate %d"),
				*Where, MinActionCount, MaxActionCount, Hero->Actions.Num()));
			continue; // struttura gia' rotta: contare le varianti su un array della forma sbagliata non aiuta
		}

		// Indice 0 = attacco base, escluso dal conteggio delle varianti: la variante e' di un'abilita'
		// FONDAMENTALE (catalogo v0.1 §6), mai dell'attacco base (quello lo modificano le varianti d'arma,
		// equipaggiamento E7).
		int32 VariantCount = 0;
		for (int32 a = 1; a < Hero->Actions.Num(); ++a)
		{
			if (Hero->Actions[a] && Hero->Actions[a]->Variants.Num() > 0)
			{
				++VariantCount;
			}
		}
		if (VariantCount != 1)
		{
			Errors.Add(FString::Printf(
				TEXT("%s: %d abilita' fondamentali con variante (attesa esattamente 1)"), *Where, VariantCount));
		}
	}

	return Errors;
}

URTHeroData* URTHeroCatalogLibrary::MakeGadget()
{
	URTHeroData* Gadget = NewObject<URTHeroData>();
	Gadget->HeroId = TEXT("Hero.Gadget");
	// ✅ **`Hero.Gadget` e' l'id vigente** ([D-585] (3), #4011; `Hero.Aevik` e' ritirato), in regime SECCO —
	// nessun redirect, nessun resolver (D-134). Variabile, Stable ID e nome player-facing dicono la stessa
	// cosa.
	// ⛔ `ERTEquipmentSlot::Gadget` e i token `Gadget.<Oggetto>` sono un'altra cosa: quella parola li' e' lo
	// **slot d'equipaggiamento**, non l'eroe.
	// Da qui il nome raggiunge l'unita' (`ConfigureFromHeroData`) e poi la HUD; il gate del confine e'
	// `RefactorTactics.Unit.HeroDataCrossesTheBoundary`.
	Gadget->DisplayName = FText::FromString(TEXT("Gadget"));
	Gadget->MaxHealth = 900;
	Gadget->MovePoints = 5;
	// Vista 7 (#131, [D-073]): a parita' di salute e di vista, Ivrin (900 HP, D-069) dominerebbe **Gadget**
	// di un punto movimento.
	//
	// La leva e' la VISTA e non il movimento, per due ragioni. Dare 6 MP a Gadget (o toglierne uno a Ivrin)
	// renderebbe i due profili IDENTICI sulle quattro statistiche base, e `RosterIsBalanced` verifica che
	// nessuna coppia li condivida: si romperebbe un test per ripararne un altro. E una resistenza alla spinta
	// NEGATIVA per Ivrin sarebbe un numero senza effetto — `PushResistance` e' una SOGLIA, e le spinte del
	// catalogo valgono almeno 1, quindi -1 e 0 si comportano allo stesso modo.
	//
	// Con 7, Gadget e' l'unico che vede oltre l'esagono di raggio 6: identita' vera, non compensazione.
	Gadget->VisionRange = 7;
	Gadget->HearingThreshold = 5;  // D-041: vede piu' lontano di tutti (7), quindi sente meno. L'udito COMPENSA la vista.
	Gadget->PushResistance = 0;
	// E53 CP 53.3c ([D-595] (3), [D-599]): DEF, RES di default e bonus alle spalle dello slot del GDD
	// **Gadget**: DEF 15 / RES 35, fascia «standard» alle spalle 60. La RES vale per i dodici elementi di D-593
	// finche' una voce non ne differenzia uno (`ElementResistance` resta vuota). DEF e RES sono dati del
	// catalogo, non del nome (D-595 (5)).
	// ⛔ Sono la PRIMA riga del catalogo, non quella definitiva: la taratura la possiede `balance/` ([D-282]).
	Gadget->Defense = 15;
	Gadget->ResistanceDefault = 35;
	Gadget->RearBonus = 60;
	// ADR-0008 §1 — «standard/tecnico» in entrambe le mobilita': 120 gradi a fine Move e a fine Dash.
	// ⚠️ Ipotesi iniziale, non bilanciamento approvato: la fonte (handoff §23.1) la da' come «da
	// scenario/playtest», e la taratura degli otto numeri e' lavoro separato (#1605 §Out of scope).
	Gadget->MoveEndPivotMaxSteps = 2;
	Gadget->DashEndPivotMaxSteps = 2;
	Gadget->Affinity = TEXT("Affinity.Electricity");
	// Debolezza acqua: stesso identificatore che Muiren (CP 6.3) usa come sua affinita', cosi' la combo
	// "Gadget su bersaglio Wet" e "l'affinita' di Muiren e' l'acqua" restano lo stesso concetto, non due nomi.
	Gadget->Weakness = TEXT("Affinity.Water");
	// E14.7 [D-047]: il profilo che il `Brace` arma. Il token NON porta il prefisso d'eroe — `Profile.Grounding`
	// e non `Gadget.Grounding` — cosi' il profilo si riassegna quando il roster cresce, senza rename.
	Gadget->ReactionProfileId = TEXT("Profile.Grounding");

	// Indice 0 — ArcPulse, attacco base. 220 danni / range 4 e' ESATTAMENTE la fascia "medio raggio" del
	// catalogo azioni v0.1 §1: non e' una coincidenza da verificare a mano, e' la stessa tabella.
	const FRTActionDef ArcPulseDef = URTCatalogLibrary::MakeBasicAttack(4);
	Gadget->Actions.Add(MakeHeroBasicAttack(TEXT("Hero.Gadget.ArcPulse"), ArcPulseDef.ResolutionPhase, ArcPulseDef.Priority,
		ArcPulseDef.RangeCells, ArcPulseDef.CooldownTurns, ArcPulseDef.Fallback, ArcPulseDef.Effects));

	// Indice 1 — LinearDischarge. 240 danni in linea, range 5 (stessa portata di `Action.LineAttack`: nessuna
	// azione lineare del catalogo ne dichiara una diversa). Il bonus "+80 su bersaglio Wet" NON e' nella lista
	// Effects: e' condizionale al bersaglio, non un danno fisso: `URTCombatLibrary::GadgetWetDischargeBonus` entra nel
	// Base del colpo, prima della difesa (`URTHexCombatLibrary::AddBonusToHitBase`, [D-634] (35), #4189; vedi
	// `Heroes.Gadget.WetBonus` e `Damage.BaseBonus.WetEntersTheBaseInATurn`) — un chiamante che applica
	// SOLO Effects vede 240, corretto finche' non controlla anche lo status del bersaglio.
	Gadget->Actions.Add(MakeHeroAction(TEXT("Hero.Gadget.LinearDischarge"), ERTResolutionPhase::Attack, /*Priority*/ 55,
		/*Range*/ 5, /*Cooldown*/ 2, ERTActionFallback::AttackCell,
		{ FRTActionEffectSpec(ERTActionEffect::Damage, 240) }, ERTAbilityShape::Line));

	// Indice 2 — ConductiveNode. Cablata su `Action.Electrify` da D-046 (issue #282): numeri dal CORE, non
	// nuovi — portata 4, propagazione 3, fase Environment. Il cooldown resta quello dell'eroe (2), come per
	// `Riktor.Ram`.
	//
	// Il terreno dinamico esiste (E8): `ARTTurnManager::ApplyDynamicSurface` cambia la superficie di una cella
	// per N turni, ed `ERTHexSurface::Conductive` e' dichiarata `bConductsElectricity` nel catalogo terreni. La
	// portata arriva dal core insieme all'effetto.
	//
	// D-064: il PDF che descrive l'azione come «rende conduttiva una cella per 2 turni» e' OBSOLETO. Le due
	// letture non sono una completa e una parziale — sono due azioni diverse, e l'autore ha scelto questa: la
	// scarica LEGGE il grafo conduttivo, non lo crea.
	//
	// Il corollario: nessun campo di durata per-azione entra nel catalogo per rappresentare l'altra lettura,
	// e `Range 0` non e' un segnaposto da sostituire.
	const FRTActionDef ElectrifyDef = URTCatalogLibrary::FindCoreAction(TEXT("Action.Electrify"));
	URTActionData* ConductiveNode = MakeHeroActionFromCore(TEXT("Hero.Gadget.ConductiveNode"),
		TEXT("Action.Electrify"), /*Cooldown*/ 2);
	// Il `nullptr` va guardato, altrimenti il fail-closed dell'helper diventa un crash sul percorso del
	// roster: `GetHeroRoster()` gira all'avvio e in decine di test. Un eroe con un'abilita' in meno lo
	// prendono `ValidateHeroes` e i test di struttura; un dereferenziamento nullo no.
	if (ConductiveNode)
	{
		// La propagazione e' IL comportamento, non un dettaglio: senza questa riga l'azione elettrificherebbe
		// una cella sola e CP 8.3 resterebbe non innescabile pur avendo un owner.
		ConductiveNode->Def.PropagationLimit = ElectrifyDef.PropagationLimit;
		Gadget->Actions.Add(ConductiveNode);
	}

	// Indice 3 — Overload. AoE 180 danni, raggio 1 (riuso il raggio di `Action.CircularAoE`, non un numero
	// nuovo), portata 3. "Interrupt sui dispositivi" non e' rappresentabile: manca un modello di **dispositivo
	// interrompibile**, cioe' un bersaglio con uno stato che un `Interrupt` possa spegnere. Solo il danno e'
	// un effetto dichiarato.
	//
	// ⚠️ Il limite e' del BERSAGLIO, non dei gadget: quelli esistono (E7, `Gadget.Sprinkler` e
	// `Gadget.Insulator` sono equipaggiamento del catalogo).
	Gadget->Actions.Add(MakeHeroAction(TEXT("Hero.Gadget.Overload"), ERTResolutionPhase::Attack, /*Priority*/ 65,
		/*Range*/ 3, /*Cooldown*/ 3, ERTActionFallback::AttackCell,
		{ FRTActionEffectSpec(ERTActionEffect::Damage, 180) }, ERTAbilityShape::Area, /*AreaRadius*/ 1));
	// La variante (vincolo v0.1: una sola abilita' fondamentale per eroe) sta su LinearDischarge, non qui:
	// vedi sotto.

	// Indice 4 — ReactiveCapacitor (CP 6.7). REAZIONE cablata sulla semantica di `Action.Counter`: stesso
	// trigger («sono stato colpito da un attacco diretto») e stesso modo di raggiungere chi ha colpito. Gli
	// EFFETTI sono di Gadget e sono DUE — scudo 150 a se' **e** 100 danni all'attaccante: e' la reazione per cui
	// il motore e' componibile (CP 5.5), e con un effetto solo ne arriverebbe meta'.
	// Cooldown 3, dal catalogo eroi: piu' lungo dei 2 di `Action.Counter`, perche' fa anche da scudo.
	AddAbility(Gadget, MakeHeroReactionFromCoreAction(TEXT("Hero.Gadget.ReactiveCapacitor"), TEXT("Action.Counter"),
		/*Cooldown*/ 3,
		{ FRTActionEffectSpec(ERTActionEffect::Shield, 150),
		  FRTActionEffectSpec(ERTActionEffect::Damage, 100) }));

	// Variante di LinearDischarge (catalogo v0.1 §6, vincolo: una sola abilita' fondamentale con variante).
	// Concentrata: +60 danni (300 totali), un solo bersaglio — "non si propaga" e' vero per costruzione, dato
	// che LinearDischarge base **non dichiara** propagazione: `PropagationLimit` resta al default, a
	// differenza di `ConductiveNode` che lo prende dal core.
	//
	// ⚠️ Il sistema di propagazione esiste (E8: `ERTHexSurface::Conductive` dichiara `bConductsElectricity`,
	// e CP 8.3 e' esercitata da `RTElectricPropagationTests.cpp`): cio' che regge non e' la sua assenza — e'
	// che questa abilita' non vi si aggancia.
	//
	// 🔑 Ed e' il verso corretto della combo firma: `Status.Wet` e le superfici conduttive sono il **setup
	// sistemico**, la scarica e' il **payoff**. Il `+80` di LinearDischarge dipende dallo STATO del bersaglio,
	// non da chi l'ha bagnato (D-029, ADR-0006) — resta un'abilita' elettrica, non una skill d'acqua.
	FRTAbilityVariant Concentrated;
	Concentrated.VariantId = TEXT("Hero.Gadget.LinearDischarge.Concentrated");
	Concentrated.DisplayName = FText::FromString(TEXT("Scarica concentrata"));
	Concentrated.Tradeoff = FText::FromString(TEXT("+6 danni (30 totali), ma non si propaga a un secondo bersaglio"));
	Concentrated.Effects.Add(FRTActionEffectSpec(ERTActionEffect::Damage, 300));

	// Ramificata: -60 danni per bersaglio (180 ciascuno) MA un bersaglio aggiuntivo. Due eventi di danno
	// separati rappresentano i due colpi: QUALE secondo nemico venga colpito e' targeting non ancora cablato
	// (`ProduceEvents` legge oggi un solo `TargetUnitId` per istanza) — il numero c'e', il "come" arriva
	// quando la geometria multi-bersaglio delle azioni lineari lo richiedera' davvero.
	FRTAbilityVariant Branched;
	Branched.VariantId = TEXT("Hero.Gadget.LinearDischarge.Branched");
	Branched.DisplayName = FText::FromString(TEXT("Scarica ramificata"));
	Branched.Tradeoff = FText::FromString(TEXT("un bersaglio aggiuntivo, ma -6 danni per bersaglio (18 ciascuno)"));
	Branched.Effects.Add(FRTActionEffectSpec(ERTActionEffect::Damage, 180));
	Branched.Effects.Add(FRTActionEffectSpec(ERTActionEffect::Damage, 180));

	Gadget->Actions[1]->Variants.Add(Concentrated);
	Gadget->Actions[1]->Variants.Add(Branched);

	return Gadget;
}

URTHeroData* URTHeroCatalogLibrary::MakeMuiren()
{
	URTHeroData* Muiren = NewObject<URTHeroData>();
	Muiren->HeroId = TEXT("Hero.Muiren");
	// ✅ **`Hero.Muiren` e' l'id vigente** (#2491; `Hero.Phase` e' ritirato), in regime SECCO (D-134).
	//
	// ⛔ `Phase` resta ovunque significhi la **fase del turno**: `ERTMatchPhase`, `ERTResolutionPhase`,
	// il parametro `Phase` di `MakeHeroAction` qui sopra, e `Hero.Ivrin.PhaseGuard` — «Guardia di fase».
	// 🔴 Una sostituzione di testo `Phase` -> `Muiren` li renderebbe falsi senza toccarne la forma, e nessun
	// gate lo vedrebbe perche' il file compila.
	Muiren->DisplayName = FText::FromString(TEXT("Muiren"));
	Muiren->MaxHealth = 950;
	Muiren->MovePoints = 5;
	Muiren->VisionRange = 5;
	Muiren->HearingThreshold = 3;  // D-041: orecchio fine (soglia bassa) a compensare una vista corta.
	Muiren->PushResistance = 0;
	// E53 CP 53.3c ([D-595] (3), [D-599]): DEF, RES di default e bonus alle spalle dello slot del GDD che Muiren
	// diventera' con #4011 — **Muriel**: DEF 25 / RES 40, fascia «standard» alle spalle 60. La RES vale per i dodici
	// elementi di D-593 finche' una voce non ne differenzia uno (`ElementResistance` resta vuota). I quattro a
	// runtime prendono i valori dello slot PRIMA del rename (D-595 (5)): DEF e RES sono dati del catalogo, il nome no.
	// ⛔ Sono la PRIMA riga del catalogo, non quella definitiva: la taratura la possiede `balance/` ([D-282]).
	Muiren->Defense = 25;
	Muiren->ResistanceDefault = 40;
	Muiren->RearBonus = 60;
	// ADR-0008 §1 — Move «fluido» (120 gradi), Dash «molto manovrabile»: 3 step, cioe' qualsiasi facing.
	// E' la coppia che dimostra da sola perche' i budget sono DUE e non uno.
	Muiren->MoveEndPivotMaxSteps = 2;
	Muiren->DashEndPivotMaxSteps = 3;
	Muiren->Affinity = TEXT("Affinity.Water");
	// Simmetrica a Gadget (Affinity.Water e' gia' la sua debolezza): la rivalita' fra i due eroi legati dalla
	// combo Wet e' un solo identificatore condiviso in entrambe le direzioni, non due nomi da sincronizzare.
	Muiren->Weakness = TEXT("Affinity.Electricity");
	Muiren->ReactionProfileId = TEXT("Profile.Sidestep"); // E14.7 [D-047]

	// Indice 0 — PressureJet, attacco base. 160 danni non corrisponde a NESSUNA fascia di
	// `BasicAttackDamageForRange` (280/250/220/200): a differenza di `Gadget.ArcPulse`, l'attacco base di Muiren e'
	// TEMATICO (linea, Wet, spinta), non generico per portata. Non si forza `MakeBasicAttack` su un numero
	// che non gli appartiene. Range 5: stessa portata di `Gadget.LinearDischarge` (stessa forma, stesso riuso).
	Muiren->Actions.Add(MakeHeroBasicAttack(TEXT("Hero.Muiren.PressureJet"), ERTResolutionPhase::Attack, /*Priority*/ 50,
		/*Range*/ 5, /*Cooldown*/ 0, ERTActionFallback::AttackCell,
		{
			FRTActionEffectSpec(ERTActionEffect::Damage, 160),
			FRTActionEffectSpec(ERTActionEffect::Status, TAG_Status_Wet, /*Turni*/ 1),
			FRTActionEffectSpec(ERTActionEffect::Push, 1),
		}, ERTAbilityShape::Line));

	// Indice 1 — CircularTide. Cura 18 ad area, e **solo quello** (#1006).
	//
	// 🔵 Nessun `Wet` ai nemici: per #995 Muiren e' **abilitata** a Water, non padrona — grado `Access`,
	// cioe' UNA sola capability elementale — ed e' `PressureJet`. Copertura:
	// `RefactorTactics.Heroes.Phase.TideHealsWithoutWetting`: un test che dicesse `WetsEnemies` senza
	// verificare nessun `Wet` resterebbe verde e racconterebbe un kit che non c'e'.
	//
	// ⚠️ Costo accettato con l'opzione C di #1006: un `Wet` ad area preparerebbe la combo con Gadget
	// (`LinearDischarge` fa +80 su bersaglio `Wet`). La combo passa solo per la linea di `PressureJet`, che
	// copre meno bersagli.
	//
	// Resta un limite dichiarato: la spinta di `Impact` ai nemici nella stessa area, senza resolver (R3). Sul
	// percorso delle cure (#3593) `bFriendlyFire` non si legge: la cura raggiunge le compagne del raggio e mai
	// un nemico. Raggio 1 come `Hero.Gadget.Overload`; la portata e' 4, contro i suoi 3.
	//
	// #3593: deriva da `Action.Heal` perche' le cure passano da `CollectHealActions`, che raccoglie SOLO le
	// derivate (`IsCoreAction`): costruita da zero finirebbe fra gli attacchi, dove un'area non cura nessuno.
	// I numeri restano dell'eroe (spec SP5 §2.1, R1): si riscrivono dopo la derivazione, elenco chiuso.
	// `Power` resta 0 — e' il danno letto dal bot. Il fallback NO: vedi sotto.
	URTActionData* CircularTide = MakeHeroActionFromCore(TEXT("Hero.Muiren.CircularTide"), TEXT("Action.Heal"),
		/*Cooldown*/ 2, ERTAbilityShape::Area, /*AreaRadius*/ 1);
	if (!CircularTide)
	{
		checkf(false, TEXT("Action.Heal manca dal catalogo core: CircularTide non si costruisce"));
		return Muiren; // in Shipping `checkf` sparisce: niente dereferenza di un nullptr
	}
	CircularTide->Def.RangeCells = 4;
	CircularTide->RangeCells = 4; // specchio legacy, come `MakeHeroAction` lo scrive (`Def.RangeCells` -> `RangeCells`)
	CircularTide->Def.Priority = 60;
	CircularTide->Def.Effects = { FRTActionEffectSpec(ERTActionEffect::Heal, 180) };
	// D-493 (#3609): l'AREA non aggancia. Il core `Action.Heal` dichiara l'aggancio (`AttackTarget`) perche' una cura
	// singola si da' a qualcuno e lo segue; un'area agisce sulle celle attorno alla mira congelata al lock-in, come
	// ogni altra azione ([D-419]), e l'alleato scattato via ne esce. `MakeHeroActionFromCore` ha copiato il valore
	// del core: si ridichiara `Cancel`, che come ripiego fa la stessa cosa. Pinnato da
	// `Heroes.EverySingleHealDeclaresTracking`.
	CircularTide->Def.Fallback = ERTActionFallback::Cancel;
	Muiren->Actions.Add(CircularTide); // indice 1: le varianti qui sotto e i test lo indirizzano cosi'

	// Indice 2 — FluidTrail. `Dash 3` e **basta**, senza scia d'acqua (#1006). Nessun Effects dichiarato, e
	// non e' un limite in attesa di un sistema — e' la forma dell'abilita'.
	//
	// 🔵 **E' uno scatto (#1006), e D-046 e' superata su questo punto.**
	//
	// D-046 la cabla su `Action.CreateWater` per dare all'acqua un owner nel roster, e il suo argomento e'
	// la vetrina: *«senza un produttore la combo acqua+elettricita' di Conflux, vetrina dichiarata della
	// v0.1, era giocabile solo su mappe che l'acqua ce l'avevano gia'»*. L'argomento e' **pagato**: l'owner
	// dell'acqua e' l'EQUIPAGGIAMENTO, perche' `Gadget.Sprinkler` porta `Action.CreateWater` («acqua raggio
	// 1, che e' esattamente cio' che `Action.CreateWater` gia' fa», `RTCatalogLibrary.cpp`). Chi vuole la
	// combo la equipaggia.
	//
	// La ragione viene da #995: Muiren e' **abilitata** a Water, non padrona — grado `Access`, una sola
	// capability elementale, e creare acqua sarebbe la terza, l'unica che *genera* la superficie. Per la
	// grammatica di #995 un Generic Equipment e' `External Access` e non fa proficiency, quindi montare lo
	// Sprinkler non riporta Muiren sopra `Access`.
	//
	// ⚠️ **Costo accettato, scritto qui perche' e' dove qualcuno lo cerchera'**: il roster non ha un
	// produttore INNATO di superficie acqua, quindi `Gadget.ConductiveNode` — che propaga sul grafo
	// conduttivo — dipende dalla mappa o dallo Sprinkler.
	//
	// ✅ E D-028 ha un soggetto: questa e' mobilita' senza danno, mentre `Hero.Ivrin.PassingBlade` fa danno.
	//
	// 🔴 `PassingBlade` non e' **«una carica»** per via del danno. Dopo [D-191] la distinzione non ha
	// conseguenze sullo slot — carica e lama sono mobilita' entrambe e occupano il movimento — ma resta vera
	// come descrizione: una carica si FERMA addosso al bersaglio (`LinearCharge`), la lama lo ATTRAVERSA
	// (`LinearPass`).
	//
	// Numeri dal CORE: portata 3, fase FastMovement, stile lineare. Il cooldown resta 2 — e' dell'eroe, non
	// del core (`Action.Dodge` ha 1).
	// ⚠️ Lo SLOT va dichiarato: `MakeHeroAction` mette `Main` di default, e per una mobilita' sarebbe
	// quello sbagliato (D-028). Chi scatta si e' mosso, ma puo' ancora agire.
	//
	// 🔴 **Il criterio non e' «non fa danno»**: con quella clausola `Hero.Ivrin.PassingBlade` — che fa danno
	// — resterebbe col `Main` di default, e con esso due azioni principali in un turno. [D-191] fissa il
	// criterio: conta se la mobilita' si FERMA sul bersaglio (`LinearCharge` -> attacco, slot principale) o
	// lo ATTRAVERSA (`LinearPass` -> mobilita', slot movimento), non se fa danno.
	const FRTActionDef DodgeDef = URTCatalogLibrary::FindCoreAction(TEXT("Action.Dodge"));
	URTActionData* FluidTrail = MakeHeroActionFromCore(TEXT("Hero.Muiren.FluidTrail"),
		TEXT("Action.Dodge"), /*Cooldown*/ 2);
	if (FluidTrail)
	{
		// Lo SLOT non si eredita dall'helper (vedi il suo docstring): qui e' `Movement` perche' la mobilita'
		// ATTRAVERSA il bersaglio invece di fermarcisi ([D-191]), ed e' una scelta d'eroe, non del core.
		FluidTrail->Def.Slot = ERTActionSlot::Movement;
		// Lo STILE va copiato a mano, come la superficie di `MistVeil`: `MakeHeroAction` prende identita',
		// fase, portata, ricarica, fallback ed effetti — non i campi di comportamento. Senza questa riga
		// l'azione risolve e non muove nessuno, cioe' fallisce nel modo piu' silenzioso possibile.
		FluidTrail->Def.MovementStyle = DodgeDef.MovementStyle;
		Muiren->Actions.Add(FluidTrail);
	}

	// Indice 3 — MistVeil. Crea fumo raggio 1 (#353): il meccanismo delle superfici e' quello delle azioni
	// ambientali, e va collegato a mano, come `MovementStyle` su `Riktor.Ram`.
	//
	// **Sta in `Environment`**, e non e' un dettaglio di implementazione: `ARTTurnManager::ResolveEnvironment`,
	// che crea le superfici delle azioni, processa solo quelle la cui fase mappa su `Cleanup`, e in
	// `Preparation` MistVeil non ci arriverebbe mai. Conseguenza di GIOCO dichiarata: il fumo si alza nel
	// Cleanup, quindi copre il turno SEGUENTE. Si prepara un attraversamento, non si rompe una linea
	// nell'istante.
	//
	// I numeri vengono dal CORE, non sono inventati qui: portata 4 e priorita' 60 sono quelle di entrambe le
	// azioni ambientali (`Ignite`, `CreateWater`). La priorita' e' un ordinamento INTERNO alla fase — si
	// confronta solo fra azioni della stessa — quindi un numero scelto per un'altra fase qui non avrebbe
	// significato. Il cooldown 3 e' del catalogo eroi.
	URTActionData* MistVeil = MakeHeroActionFromCore(TEXT("Hero.Muiren.MistVeil"),
		TEXT("Action.Ignite"), /*Cooldown*/ 3, ERTAbilityShape::Area, /*AreaRadius*/ 1);
	if (MistVeil)
	{
		// ⚠️ **Non serve azzerare effetti o fallback**: `Action.Ignite` e' dichiarata
		// `ShippedAction(..., Cancel, {})` — nessun effetto, e il fallback e' gia' `Cancel`, quindi MistVeil
		// non eredita nessun danno da fuoco.
		// Chi domani desse a `Ignite` un effetto di danno deve invece guardare `URTActionData::Power`, che
		// `MakeHeroAction` calcola dagli effetti: svuotare `Def.Effects` dopo non lo aggiorna.
		//
		// La superficie va copiata a mano, come `FluidTrail` copia `Slot` e `MovementStyle`: l'helper prende
		// identita', fase, portata, ricarica, fallback ed effetti — non i campi di comportamento.
		MistVeil->Def.bCreatesSurface = true;
		MistVeil->Def.SurfaceCreated = ERTHexSurface::Smoke;
		MistVeil->Def.SurfaceRadius = 1; // «crea fumo raggio 1», catalogo eroi

		// ➕ **UN'AZIONE A `NotRequired`** (`#2870`, [D-378]): non chiede la linea di tiro ne' per mirare ne'
		// per viaggiare. L'altra del roster e' `Hero.Riktor.MortarShot` ([D-380]), che pero' e' un'aggressione e
		// la paga con potenza e ricarica. Gli attacchi base mirano al buio (`BlindAimDirect`) ma viaggiano dritti.
		//
		// 🔑 **Perche' questa e non un attacco ad area.** `MistVeil` non e' un'aggressione: `bCountsAsAttack`
		// resta falso e non dichiara `Damage`, quindi la licenza **non riprezza niente** — nessun numero di
		// bilanciamento cambia, e non nasce l'AoE che colpisce da dietro un muro senza che nessuno l'abbia
		// deciso. `Hero.Gadget.Overload` e `Hero.Muiren.CircularTide` restano `Required`, che e' il default.
		// Il Blast ricontrolla la linea di tiro anche sul percorso delle cure, e quindi per `CircularTide`
		// ([D-504], #3598).
		//
		// ⚠️ **E il concept regge nel verso giusto**: un velo si lancia *per non far vedere*, e pretendere di
		// vedere il punto in cui lo si posa e' la richiesta piu' strana delle due. Il fumo si alza nel
		// Cleanup e copre il turno seguente (vedi sopra), quindi cio' che si guadagna e' un attraversamento
		// preparato al buio — non un colpo.
		//
		// ⛔ **Non e' un rilevatore**: la cella si sceglie sulla topologia, che [D-373] ha dichiarato
		// pubblica, e nessun ramo del targeting guarda chi ci sta sopra.
		MistVeil->Def.LineOfSightPolicy = ERTLineOfSightPolicy::NotRequired;
		Muiren->Actions.Add(MistVeil);
	}

	// Indice 4 — FlowReaction. `Reposition 1` dopo un attacco subito: e' una reazione che produce MOVIMENTO
	// dentro un boundary di risoluzione, quindi il suo aggancio e' **E14** (ADR-0004, finestre di reazione),
	// non E5 — il motore di E5 valuta i trigger sullo snapshot dei colpi e non sposta nessuno.
	// Il rinvio e' dichiarato come DATO: slot `None` e nessun trigger. Darle lo slot `Reaction` la farebbe
	// raccogliere dal pass delle reazioni, che la registrerebbe come attivata senza che accada nulla — un
	// esito falso nel TurnLog e' peggio di un'abilita' dichiaratamente incompleta.
	Muiren->Actions.Add(MakeHeroAction(TEXT("Hero.Muiren.FlowReaction"), ERTResolutionPhase::Preparation, /*Priority*/ 36,
		/*Range*/ 0, /*Cooldown*/ 3, ERTActionFallback::Cancel, {}, ERTAbilityShape::Single, /*AreaRadius*/ 0,
		ERTActionSlot::None, ERTInterruptPolicy::None));

	// `Hero.Muiren.TideGuard` — lo scudo PROATTIVO, derivato da `Action.Shield`: Preparation, 25 punti di
	// scudo temporaneo, cooldown 2. E' l'unico scudo del gioco che si sceglie PRIMA di sapere se sarai
	// colpito: `Gadget.ReactiveCapacitor` e `Reaction.ReactiveShield` rispondono a un colpo gia' partito.
	//
	// Uno per squadra — il gemello e' `Hero.Ivrin.PhaseGuard` — perche' le formazioni sono fisse
	// (`ARTGameMode::Team0Heroes`/`Team1Heroes`). Non va a Gadget, che porta gia' `ReactiveCapacitor`:
	// sarebbe la terza fonte di scudo sullo stesso eroe, il difetto che [D-218] ha corretto altrove.
	//
	// ⚠️ **E' la SESTA azione di Muiren**, premibile perche' le generiche non occupano la fila dei numeri: se
	// la occupassero, l'ultima voce del kit resterebbe senza tasto.
	// Stessa ragione del gemello `Hero.Ivrin.PhaseGuard`: un `nullptr` non entra nel kit.
	AddAbility(Muiren, MakeHeroActionFromCore(TEXT("Hero.Muiren.TideGuard"), TEXT("Action.Shield"),
		/*Cooldown*/ 2));

	// Variante di CircularTide (vincolo v0.1: una sola abilita' fondamentale con variante per eroe).
	// Curativa: cura 240 (invece di 180). ⚠️ Il `Tradeoff` qui sotto e' nella scala vecchia (24/18), e non e' il
	// solo del file; in piu' dichiara un costo che non c'e': nemmeno la base applica `Wet` ai nemici (#1006).
	FRTAbilityVariant Healing;
	Healing.VariantId = TEXT("Hero.Muiren.CircularTide.Healing");
	Healing.DisplayName = FText::FromString(TEXT("Marea curativa"));
	Healing.Tradeoff = FText::FromString(TEXT("cura 24 invece di 18, ma non applica Wet ai nemici"));
	Healing.Effects.Add(FRTActionEffectSpec(ERTActionEffect::Heal, 240));

	// Urto: cura 100 (meno della base) MA applica Push 1 ai nemici — meno supporto, piu' controllo.
	FRTAbilityVariant Impact;
	Impact.VariantId = TEXT("Hero.Muiren.CircularTide.Impact");
	Impact.DisplayName = FText::FromString(TEXT("Marea d'urto"));
	Impact.Tradeoff = FText::FromString(TEXT("cura solo 10, ma applica Push 1 ai nemici"));
	Impact.Effects.Add(FRTActionEffectSpec(ERTActionEffect::Heal, 100));
	Impact.Effects.Add(FRTActionEffectSpec(ERTActionEffect::Push, 1));

	Muiren->Actions[1]->Variants.Add(Healing);
	Muiren->Actions[1]->Variants.Add(Impact);

	return Muiren;
}

URTHeroData* URTHeroCatalogLibrary::MakeRiktor()
{
	URTHeroData* Riktor = NewObject<URTHeroData>();
	Riktor->HeroId = TEXT("Hero.Riktor");
	Riktor->DisplayName = FText::FromString(TEXT("Riktor")); // D-120: nome canonico; `Hero.Riktor` resta lo Stable ID
	Riktor->MaxHealth = 1200;
	Riktor->MovePoints = 4;
	Riktor->VisionRange = 5;
	Riktor->HearingThreshold = 3;  // D-041: come Muiren — il piu' lento del roster sente arrivare.
	// `0` per D-075 (#402): siccome ogni spinta del gioco vale 1 e `PushResistance` e' una SOGLIA (D-038), un
	// valore `1` non comprerebbe "stabilita'" ma **immunita' totale a ogni spostamento, sempre, senza
	// spendere un'azione** — una conseguenza del catalogo, non una scelta. Per Riktor svuoterebbe meta' di
	// `Guard` e `Brace` (l'asse dello spostamento sarebbe gia' coperto dalla statistica) proprio sull'eroe su
	// cui la scelta difensiva dovrebbe pesare di piu'.
	// Riktor compra HP con movimento e vista: 1200, il piu' alto, al prezzo di 4 MP — e non dipende da
	// questo campo.
	// ATTENZIONE: con questo `0` il roster v0.1 e' interamente a `0`, quindi `PushResistance` e' una
	// meccanica DORMIENTE — modello e resolver (`RTTurnManager.cpp`, ramo `ERTActionEffect::Push`) la
	// implementano, nessun contenuto la esercita. E' dichiarato, non dimenticato: si risveglia da sola il
	// giorno in cui una v0.2 introduce una spinta >= 2 (rinviata con l'uscita (B) di #400, D-074).
	Riktor->PushResistance = 0;
	// E53 CP 53.3c ([D-595] (3), [D-599]): DEF, RES di default e bonus alle spalle dello slot del GDD
	// **Riktor**: DEF 45 / RES 35, fascia «tank» alle spalle 30. La RES vale per i dodici elementi di D-593
	// finche' una voce non ne differenzia uno (`ElementResistance` resta vuota). DEF e RES sono dati del
	// catalogo, non del nome (D-595 (5)).
	// ⛔ Sono la PRIMA riga del catalogo, non quella definitiva: la taratura la possiede `balance/` ([D-282]).
	Riktor->Defense = 45;
	Riktor->ResistanceDefault = 35;
	Riktor->RearBonus = 30;
	// ADR-0008 §1 — «pesante, forte stabilita'»: 60 gradi a fine Move, e **zero** in Dash.
	//
	// 🔑 Lo `0` non viene dalla fonte, che dava «0-60 gradi» — un intervallo, non un valore — ed e' una
	// delle due scelte che l'ADR dichiara di aver preso da se'. E' l'estremo che CONSERVA il comportamento
	// di ADR-0005 per i `Linear*`: una sola direzione, quella del movimento. Alzarlo a 1 e' un cambio di
	// dato, non di modello.
	Riktor->MoveEndPivotMaxSteps = 1;
	Riktor->DashEndPivotMaxSteps = 0;
	Riktor->Affinity = TEXT("Affinity.Structures");
	// Simmetrica a Ivrin (CP 6.5), come Gadget/Muiren fra loro: il roster chiude in due coppie. Il piu' lento
	// del roster e' vulnerabile a chi il movimento lo fa di mestiere.
	Riktor->Weakness = TEXT("Affinity.Movement");
	// ⛔ **Riktor NON ha un profilo, e il campo resta `None` di proposito** ([D-047], §2.5). La proposta gli
	// assegnava `ANCHOR` — «annulla lo spostamento» — ma `Hold Ground` lo fa gia' e con la stessa ampiezza:
	// il ramo `Braced` del resolver non controlla `KnockDist`, a differenza di `Guarded`. Una seconda
	// risposta identica alla prima lascerebbe la cardinalita' a 1 senza aprire nulla, e sarebbe la terza
	// scrittura della stessa regola dopo `Reaction.Anchor` e `Gadget.Anchor`.
	// ∴ il roster tiene **un eroe senza finestra sul `Brace`**, ed e' la baseline con cui CP 14.6 confronta
	// gli altri tre quando misura il pacing. La riga non si aggiunge: l'assenza e' il contenuto.

	// Indice 0 — ImpactShot, attacco base. **80 danni / range 3** (ADR-0007). Come `Muiren.PressureJet`, non
	// e' una fascia di `BasicAttackDamageForRange`: l'attacco base e' dell'eroe, non della tabella generica.
	//
	// Il numero e' basso perche' il ruolo dichiarato di Riktor e' Utility/Emergency: la fascia corto raggio
	// renderebbe `ImpactShot` l'attacco base PIU' FORTE del roster. 80 e' ancorato a `Muiren.PressureJet`
	// (160), che sta un gradino sopra: ne e' la meta' esatta. Basso, ma non finto: deve restare corretto
	// premerlo per finire un bersaglio a pochi HP.
	//
	// Lo `Slow` e' la utility della famiglia, e fra le candidate e' l'unica sia esprimibile sia
	// coerente: `ERTStructureOp` non sa danneggiare una copertura, e uno `Status` si applica al BERSAGLIO,
	// quindi «genera Guard su di se'» non e' rappresentabile. Durata 1 basta perche' il modificatore e'
	// letto FRESCO a ogni snapshot (CP 4.7): applicato nel Blast si riflette gia' sulla fase Move dello
	// STESSO turno, poi scade nel Cleanup. E' la risposta di Riktor a chi si muove di mestiere — cioe' alla
	// sua stessa debolezza dichiarata, `Affinity.Movement`.
	Riktor->Actions.Add(MakeHeroBasicAttack(TEXT("Hero.Riktor.ImpactShot"), ERTResolutionPhase::Attack, /*Priority*/ 50,
		/*Range*/ 3, /*Cooldown*/ 0, ERTActionFallback::Cancel,
		{
			FRTActionEffectSpec(ERTActionEffect::Damage, 80),
			FRTActionEffectSpec(ERTActionEffect::Status, TAG_Status_Slow, /*Turni*/ 1),
		}));

	// Indice 1 — KineticPanel (CP 9.5). E' `Action.CreateCover` con un nome d'eroe: stesso riuso che `Ram` fa
	// di `Action.Charge` e `Interposition` di `Action.Intercept`. Fase, priorita', portata, fallback e
	// soprattutto `StructureOp` vengono dal CORE — cablarli a mano qui significherebbe due cataloghi da tenere
	// allineati, e il primo a cambiare romperebbe il secondo in silenzio.
	//
	// La fase e' `Preparation`, come nel core (D-a): si costruisce prima che i colpi partano, altrimenti la
	// copertura arriverebbe dopo aver incassato.
	//
	// **Portata 3**: il numero e' quello che il catalogo azioni dichiara per `CreateCover`. Il prezzo e' un
	// dato in piu' nel piano — a portata 1 il bordo si dedurrebbe dalla coppia di celle, a 3 no — ed e'
	// `PlannedCoverEdge`.
	{
		const FRTActionDef CoverDef = URTCatalogLibrary::FindCoreAction(TEXT("Action.CreateCover"));
		URTActionData* Panel = MakeHeroActionFromCore(TEXT("Hero.Riktor.KineticPanel"),
			TEXT("Action.CreateCover"), /*Cooldown*/ 2);
		if (Panel)
		{
			Panel->Def.StructureOp = CoverDef.StructureOp; // erige: e' il dato che il resolver legge
			Riktor->Actions.Add(Panel);
		}
	}

	// Indice 2 — Reconfigure (CP 9.5). Sposta o ruota una copertura ESISTENTE. A differenza del pannello NON
	// eredita da un'azione core, e la ragione e' che oggi non ce n'e' una: spostare una copertura e' semantica
	// di questa sola identita' in tutta la v0.1. Il dato (`StructureOp`) e' comunque quello condiviso, quindi
	// il giorno in cui un gadget o uno scenario vorranno spostare, l'azione core si aggiunge senza toccare il
	// resolver.
	//
	// **Portata 3** come il pannello: ruotare solo cio' che si ha addosso renderebbe l'abilita' un ripiego, e
	// il catalogo non dichiara una portata diversa fra le due. Fase Preparation per lo stesso motivo del
	// pannello: il campo si sistema PRIMA che i colpi partano.
	{
		URTActionData* Reconfigure = MakeHeroAction(TEXT("Hero.Riktor.Reconfigure"), ERTResolutionPhase::Preparation,
			/*Priority*/ 76, /*Range*/ 3, /*Cooldown*/ 2, ERTActionFallback::Cancel, {});
		Reconfigure->Def.StructureOp = ERTStructureOp::MoveCover;
		Riktor->Actions.Add(Reconfigure);
	}

	// Indice 3 — Ram. E' una CARICA: 200 danni + Push 1, gli stessi numeri di `Action.Charge` del catalogo
	// azioni v0.1 §2 — non una coincidenza, e' la stessa azione con un nome d'eroe. Riuso identico di fase,
	// stile di movimento e portata: l'impatto risolve nel Blast (codice 20/30), come per ogni carica.
	const FRTActionDef ChargeDef = URTCatalogLibrary::FindCoreAction(TEXT("Action.Charge"));
	// Lo SLOT si eredita dal core come tutto il resto ([D-191]): `Ram` **e'** `Action.Charge` con un nome
	// d'eroe, e scriverne uno a mano qui creerebbe la seconda verita' che il commento sopra nega. Senza
	// questa riga prenderebbe il `Main` di default di `MakeHeroAction`, e il difetto non si vedrebbe finche'
	// il core dichiarasse lo stesso slot: coinciderebbero per caso, non per costruzione.
	URTActionData* Ram = MakeHeroActionFromCore(TEXT("Hero.Riktor.Ram"), TEXT("Action.Charge"),
		/*Cooldown*/ 2);
	if (Ram)
	{
		Ram->Def.Slot = ChargeDef.Slot; // lo slot si eredita dal core come tutto il resto ([D-191])
		Ram->Def.MovementStyle = ChargeDef.MovementStyle; // LinearCharge: si ferma ADDOSSO al primo nemico
		Riktor->Actions.Add(Ram);
	}

	// Indice 4 — Interposition (CP 6.7). REAZIONE cablata sulla semantica di `Action.Intercept`: Riktor
	// DIVENTA il bersaglio di un colpo diretto a un alleato entro 2 celle. Nessun effetto proprio, ed e'
	// corretto: interporsi non aggiunge danno ne' stati, cambia CHI subisce un colpo altrui — cosa che
	// `FRTActionEffectSpec` non sa esprimere e che il pass delle reazioni fa gia' per l'azione core.
	// La portata (2) e la priorita' (la piu' bassa fra le reazioni, cosi' la redirezione precede le altre)
	// vengono dal core; il cooldown 3 dal catalogo eroi. L'eroe piu' resistente del roster e' quello che si
	// mette in mezzo: e' la sua identita', non un numero in piu'.
	AddAbility(Riktor, MakeHeroReactionFromCoreAction(TEXT("Hero.Riktor.Interposition"), TEXT("Action.Intercept"),
		/*Cooldown*/ 3));

	// Indice 5 — MortarShot. ➕ **L'AZIONE DEL ROSTER CHE COLPISCE OLTRE GLI OSTACOLI** (`#2890`, [D-380]).
	//
	// 🔑 **E' la sesta, ed e' esattamente il posto che il validatore tiene libero.** `ValidateHeroes`
	// ammette *«1 attacco base + 4 abilita' fondamentali, piu' al massimo UNA generica del catalogo core
	// portata nel kit»*: questa e' quella generica. Il tetto di 6 non si sfonda, e
	// `PlayerInput.EveryKitEntryIsReachable` resta il gate che misura se il tasto esiste.
	//
	// 🔑 **Perche' Riktor e non gli altri tre.** E' l'unico del roster senza un'AoE offensiva —
	// `Gadget.Overload` e `Muiren.CircularTide` ce l'hanno gia', e darla a loro sarebbe la seconda area sullo
	// stesso eroe. E il concept regge nel verso giusto: Riktor e' l'eroe CINETICO, quello che spinge e
	// sfonda (`Ram`, `ImpactShot`, `KineticPanel`); un colpo ad arco che cade oltre l'ostacolo e' la sua
	// grammatica, non un innesto.
	//
	// ⚠️ **La policy NON si scrive qui**, a differenza di `MistVeil`: viene da `Action.Mortar` attraverso
	// `MakeHeroActionFromCore`, che la copia come copia `bSelfTarget`. Riscriverla su questa riga
	// sarebbe la seconda sede della stessa decisione — e la prima e' il catalogo.
	if (URTActionData* Mortar = MakeHeroActionFromCore(TEXT("Hero.Riktor.MortarShot"), TEXT("Action.Mortar"),
		/*Cooldown*/ 3, ERTAbilityShape::Area, /*AreaRadius*/ 1))
	{
		// 🔴 **PORTATA 3, non la 4 del catalogo, e la ragione e' MISURATA — non un aggiustamento a occhio.**
		//
		// `Action.Mortar` dichiara 4 come il suo gemello a vista `Action.CircularAoE`, e li' resta: il
		// prezzo del tiro indiretto si paga su danno e ricarica, non sull'avvicinamento. Ma Riktor e'
		// l'unico del roster che ingaggia a **3** (`ImpactShot`; Gadget 4, Ivrin 4, Muiren 5), e un'arma
		// piu' lunga della sua non gli aggiunge un'opzione: gli cambia il **comportamento**.
		//
		// Con portata 4 il bot smette di chiudere e resta a distanza a ricaricare, e cadono i gate
		// anti-stallo `Bot.StallDefinitionsOnTheGeneratedTestArena`,
		// `Match.Autobattle.EngagesOnTheGeneratedTestArena` e `Match.Autobattle.NobodyParksOnTheAuthoredMap`,
		// verdi con la portata 3. ∴ la causa e' la portata, non l'azione.
		//
		// ⚠️ **E' una taratura d'EROE, come la ricarica**, che `MakeHeroActionFromCore` prende gia' per
		// parametro: il catalogo dice cosa l'azione E', il kit dice come quell'eroe la porta. Chi domani
		// desse il mortaio a un eroe che ingaggia a 4 o piu' non ha bisogno di questa riga.
		//
		// ⛔ **Lo specchio si scrive in ENTRAMBI i posti**: `ARTTurnManager` legge la portata dal `Def`, il
		// bot da `URTActionData::RangeCells`. Scriverne uno solo lascerebbe le due meta' in disaccordo — lo
		// stesso difetto che `MakeAbility` documenta per il cooldown.
		Mortar->Def.RangeCells = 3;
		Mortar->RangeCells = 3;
		AddAbility(Riktor, Mortar);
	}

	// Variante di KineticPanel (vincolo v0.1: una sola abilita' fondamentale con variante per eroe).
	// I due compromessi sono fatti di INTEGRITA' e DURATA, non di effetti, e vivono in `Parameters`.
	// **Qualcuno li legge** (CP 9.5): `ResolveCoverStructures` prende integrita' e durata dalla variante
	// attiva dell'unita' (`ARTUnit::ActiveVariantId`) invece che dai valori base.
	FRTAbilityVariant Reinforced;
	Reinforced.VariantId = TEXT("Hero.Riktor.KineticPanel.Reinforced");
	Reinforced.DisplayName = FText::FromString(TEXT("Pannello rinforzato"));
	Reinforced.Tradeoff = FText::FromString(TEXT("integrita' 45 invece di 30, ma dura un solo turno"));
	Reinforced.Parameters.Add(TEXT("Integrity"), 45);
	Reinforced.Parameters.Add(TEXT("DurationTurns"), 1);
	Reinforced.Parameters.Add(TEXT("FreeRotations"), 0);

	FRTAbilityVariant Adaptive;
	Adaptive.VariantId = TEXT("Hero.Riktor.KineticPanel.Adaptive");
	Adaptive.DisplayName = FText::FromString(TEXT("Pannello adattivo"));
	Adaptive.Tradeoff = FText::FromString(TEXT("integrita' 25 invece di 30, ma una rotazione gratuita"));
	Adaptive.Parameters.Add(TEXT("Integrity"), 25);
	// Durata 0 = "non scade da sola" (il pannello base del catalogo terreni non dichiara una durata): il
	// rinforzato la compra con la fragilita' del tempo, l'adattivo con quella dell'integrita'.
	Adaptive.Parameters.Add(TEXT("DurationTurns"), 0);
	Adaptive.Parameters.Add(TEXT("FreeRotations"), 1);

	// ⚠️ Per **ActionId**, non per indice. `KineticPanel` puo' non entrare — l'helper e' fail-closed e
	// restituisce `nullptr` su un'azione core assente — e allora l'indice 1 sarebbe `Reconfigure`, e le due
	// varianti si attaccherebbero all'abilita' sbagliata senza che niente lo dica: `ValidateHeroes` conta le
	// azioni, non guarda a chi appartengono le varianti.
	if (TObjectPtr<URTActionData>* Panel = Riktor->Actions.FindByPredicate(
			[](const TObjectPtr<URTActionData>& A)
			{ return A && A->Def.ActionId == FName(TEXT("Hero.Riktor.KineticPanel")); }))
	{
		(*Panel)->Variants.Add(Reinforced);
		(*Panel)->Variants.Add(Adaptive);
	}

	return Riktor;
}

URTHeroData* URTHeroCatalogLibrary::MakeIvrin()
{
	URTHeroData* Ivrin = NewObject<URTHeroData>();
	Ivrin->HeroId = TEXT("Hero.Ivrin");
	Ivrin->DisplayName = FText::FromString(TEXT("Ivrin")); // D-120: nome canonico; `Hero.Ivrin` resta lo Stable ID
	// 900 HP ([D-069], #131). A 1000 Ivrin DOMINEREBBE Muiren (950/5/5/0) sulle quattro statistiche base:
	// migliore o pari ovunque, strettamente migliore in salute e movimento. «Ivrin compra mobilita' con
	// l'assenza di difese» (catalogo §5) sarebbe falso sui numeri — non pagherebbe nulla.
	//
	// ⚠️ La salute toglie la dominanza su **Muiren** (-50 HP), NON quella su Gadget: a parita' di HP Ivrin
	// resta +1 MP, e su Gadget la dominanza la toglie la sua vista 7 ([D-073]).
	Ivrin->MaxHealth = 900;
	Ivrin->MovePoints = 6; // il piu' mobile del roster: e' cio' che compra con l'assenza di difese
	Ivrin->VisionRange = 6;
	Ivrin->HearingThreshold = 5;  // D-041: mobilita' e vista si pagano sull'udito.
	Ivrin->PushResistance = 0;
	// E53 CP 53.3c ([D-595] (3), [D-599]): DEF, RES di default e bonus alle spalle dello slot del GDD che Ivrin
	// diventera' con #4011 — **Kallari**: DEF 15 / RES 20, fascia «flanker» alle spalle 90. La RES vale per i dodici
	// elementi di D-593 finche' una voce non ne differenzia uno (`ElementResistance` resta vuota). I quattro a
	// runtime prendono i valori dello slot PRIMA del rename (D-595 (5)): DEF e RES sono dati del catalogo, il nome no.
	// ⛔ Sono la PRIMA riga del catalogo, non quella definitiva: la taratura la possiede `balance/` ([D-282]).
	Ivrin->Defense = 15;
	Ivrin->ResistanceDefault = 20;
	Ivrin->RearBonus = 90;
	// ADR-0008 §1 — «agile/predittivo» e «reposition rapido»: 3 e 3, l'unico del roster libero di finire
	// qualunque movimento guardando dove vuole. E' l'estremo opposto di Riktor, e la scala esiste per
	// questo: se il pivot alto risultasse sempre preferibile, la via di rientro dichiarata dall'ADR e'
	// **comprimere la scala** (tutti a 1-2), non rimuovere il modello.
	Ivrin->MoveEndPivotMaxSteps = 3;
	Ivrin->DashEndPivotMaxSteps = 3;
	Ivrin->Affinity = TEXT("Affinity.Movement");
	// Simmetrica a Riktor: chi si muove di mestiere e' neutralizzato da chi gli chiude le traiettorie.
	// Il roster chiude in due coppie — Gadget↔Muiren sull'acqua, Riktor↔Ivrin sullo spazio.
	Ivrin->Weakness = TEXT("Affinity.Structures");
	// E14.7 [D-047]: `Profile.Glance` porta DUE risposte extra, quindi cardinalita' 3 — l'unico del roster.
	Ivrin->ReactionProfileId = TEXT("Profile.Glance");

	// Indice 0 — PulseShot, attacco base. 210 danni / range 4: come per Muiren e Riktor, non e' la fascia
	// generica (a range 4 darebbe 220). Dieci punti in meno del medio raggio, pagati in mobilita'.
	Ivrin->Actions.Add(MakeHeroBasicAttack(TEXT("Hero.Ivrin.PulseShot"), ERTResolutionPhase::Attack, /*Priority*/ 50,
		/*Range*/ 4, /*Cooldown*/ 0, ERTActionFallback::Cancel,
		{ FRTActionEffectSpec(ERTActionEffect::Damage, 210) }));

	// Indice 1 — InterceptShot. 160 danni + stop del movimento a chi ENTRA nella cella controllata.
	//
	// E' la thin slice della **Predictive Action** (E18, D-016). Il suo trigger e' d'ingresso su movimento, e
	// cablarla sul motore delle reazioni di E5 duplicherebbe `FRTSuppressiveZone` (CP 4.6) — ma **non le
	// serve una finestra**: la cella si dichiara in Planning e si verifica a un boundary deterministico,
	// quindi non c'e' niente da chiedere a nessuno durante la Resolution — che e' esattamente cio' che una
	// Fast Reaction fa e questa no.
	//
	// Lo slot e' `Main`: e' un'azione dichiarata in pianificazione come le altre, non una reazione tenuta
	// pronta. Portata 1 e' la cella ADIACENTE controllata; chi scommette paga il cooldown 2 anche quando
	// sbaglia, ed e' la meta' del costo che rende il whiff una scelta.
	URTActionData* InterceptShot = MakeHeroAction(TEXT("Hero.Ivrin.InterceptShot"), ERTResolutionPhase::Preparation,
		/*Priority*/ 30, /*Range*/ 1, /*Cooldown*/ 2, ERTActionFallback::Cancel,
		{ FRTActionEffectSpec(ERTActionEffect::Damage, 160) }, ERTAbilityShape::Single, /*AreaRadius*/ 0,
		ERTActionSlot::Main, ERTInterruptPolicy::None);
	// I due campi che la rendono predittiva stanno nei DATI e non in un ramo del resolver: `LockCell` dice che
	// la cella non si rivaluta, `MovementEntry` quando si guarda chi ci e' passato.
	InterceptShot->Def.PredictiveTargeting = ERTPredictiveTargeting::LockCell;
	InterceptShot->Def.PredictionBoundary = ERTPredictionBoundary::MovementEntry;
	// [D-610] (2): la cella e' ADIACENTE, non la propria (`#4092`). Bloccare la propria mancherebbe sempre chi
	// resta fermo e colpirebbe da distanza 0 chi si sposta; col minimo a 1 il click, la portata a schermo e lo
	// slot la rifiutano `TooClose`.
	InterceptShot->Def.MinRangeCells = 1;
	Ivrin->Actions.Add(InterceptShot);

	// Indice 2 — PassingBlade. `Dash 3` che colpisce per 200 le unita' ATTRAVERSATE: l'unica abilita'
	// non-base di Ivrin interamente rappresentabile. Stile `LinearPass` e non `LinearCharge`: la carica si
	// FERMA sul primo nemico, questa gli passa attraverso — e' la differenza che `ERTMovementStyle` esiste
	// per rendere un dato invece che un `if` sull'ActionId (CP 4.5). [D-191] fonda su quella distinzione il
	// criterio dello slot.
	// 🔴 Lo SLOT e' `Movement` e va DICHIARATO ([D-191]): una mobilita' rapida occupa il movimento, e il
	// danno non cambia che cosa ha speso. Vale per le mobilita' del roster — questa, `Muiren.FluidTrail` e
	// `Riktor.Ram`, carica compresa.
	//
	// ⚠️ Senza la dichiarazione prenderebbe il `Main` di default di `MakeHeroAction`: il bot pianificherebbe
	// lama + attacco base e il resolver eseguirebbe ENTRAMBE — due azioni principali in un turno. Lo vede chi
	// compone il piano e chiede a `URTPlanValidationLibrary::ValidatePlan` se e' legale.
	Ivrin->Actions.Add(MakeHeroAction(TEXT("Hero.Ivrin.PassingBlade"), ERTResolutionPhase::FastMovement,
		/*Priority*/ 30, /*Range*/ 3, /*Cooldown*/ 2, ERTActionFallback::Stop,
		{ FRTActionEffectSpec(ERTActionEffect::Damage, 200) },
		ERTAbilityShape::Single, /*AreaRadius*/ 0, ERTActionSlot::Movement));
	// `LinearPass` e non `LinearDash`: uno scatto qualsiasi si fermerebbe sul primo nemico, e i 200 danni
	// dichiarati sopra non avrebbero un momento in cui applicarsi. Lo stile e' un DATO proprio per questo
	// (CP 4.5): la differenza fra fermarsi, fermarsi addosso, scavalcare e attraversare non e' un `if`
	// sull'ActionId.
	Ivrin->Actions[2]->Def.MovementStyle = ERTMovementStyle::LinearPass;

	// Indice 3 — Deflection (CP 6.7). REAZIONE cablata sulla semantica di `Action.Deflect`: un POOL di
	// `URTCombatLibrary::DeflectDamageReduction` danni assorbibili sui colpi diretti del boundary che l'ha
	// innescata. La riduzione arriva dagli effetti del core (`ERTActionEffect::DamageReduction`, CP 5.5).
	// Stessa famiglia di `Action.Guard` ma con un trigger invece di una stance, e con una FORMA diversa:
	// [D-408] fa della Guardia una riduzione per colpo (`ApplyEligibleHitDelta`) e lascia il `Deflect` un
	// pool che consuma un budget (`ApplyAbsorptionPool`), di proposito (`Combat.DeflectStaysAPool`). Diversi
	// sono anche il gate — la Guardia e' uno stato di Prep eleggibile sui soli colpi frontali ([D-206]), il
	// Deflect e' una reazione senza clausola d'arco — e l'ORDINE: `Deflect` assorbe per primo ([D-312]).
	// Cooldown 2, uguale al core: il catalogo eroi non ne dichiara uno diverso.
	AddAbility(Ivrin, MakeHeroReactionFromCoreAction(TEXT("Hero.Ivrin.Deflection"), TEXT("Action.Deflect"),
		/*Cooldown*/ 2));

	// Indice 4 — Feint. Marca una CELLA e concede un `Reposition`: nessuna delle due meta' e' dichiarabile.
	// `Status` si applica alle UNITA', non alle celle; il movimento passa da `ERTMovementStyle`, non da
	// Effects. Fase Control (codice 30 del catalogo, macro-fase Blast): la finta precede il danno per
	// priorita', com'e' giusto per un'azione che sposta e disorienta.
	//
	// La durata della marcatura e' **1 turno**, decisa esplicitamente perche' il PDF non la dava. Non sta nei
	// `Parameters` perche' quelli sono della VARIANTE (dove il catalogo differenzia due configurazioni), e
	// qui non c'e' niente da differenziare: e' un numero dell'azione base, e finche' non esiste un effetto
	// che lo porti resta dichiarato nel catalogo eroi, non simulato in un campo che nessuno leggerebbe.
	Ivrin->Actions.Add(MakeHeroAction(TEXT("Hero.Ivrin.Feint"), ERTResolutionPhase::Control, /*Priority*/ 40,
		/*Range*/ 3, /*Cooldown*/ 2, ERTActionFallback::Cancel, {}));

	// `Hero.Ivrin.PhaseGuard` — gemello di `Hero.Muiren.TideGuard`, uno per squadra. Su Ivrin costa una
	// scelta vera: la Preparation spesa qui e' quella che non arma `InterceptShot`.
	// 🔴 `AddAbility` e non `Actions.Add`: `MakeHeroActionFromCore` e' fail-closed e torna `nullptr` se
	// `Action.Shield` sparisce o cambia nome. Con `Add` quel `nullptr` ENTRA nel kit — `Num()` conta 6,
	// quindi ogni guardia che si fida del conteggio passa, e chi dereferenzia va giu'. E' l'invariante che
	// `AddAbility` esiste per tenere.
	AddAbility(Ivrin, MakeHeroActionFromCore(TEXT("Hero.Ivrin.PhaseGuard"), TEXT("Action.Shield"),
		/*Cooldown*/ 2));

	// Variante di InterceptShot (vincolo v0.1: una sola abilita' fondamentale con variante per eroe).
	// Preciso: 200 danni ma controlla UNA cella. Esteso: 140 danni ma una LINEA di 3 celle. Il danno e' un
	// effetto; il numero di celle controllate non lo e' (non esiste il concetto di "zona di controllo" fuori
	// da `FRTSuppressiveZone`, che nessuno collega ancora a un eroe): sta nei `Parameters`, come l'integrita'
	// del pannello di Riktor.
	FRTAbilityVariant Precise;
	Precise.VariantId = TEXT("Hero.Ivrin.InterceptShot.Precise");
	Precise.DisplayName = FText::FromString(TEXT("Intercetto preciso"));
	Precise.Tradeoff = FText::FromString(TEXT("20 danni invece di 16, ma controlla una sola cella"));
	Precise.Effects.Add(FRTActionEffectSpec(ERTActionEffect::Damage, 200));
	Precise.Parameters.Add(TEXT("ControlledCells"), 1);

	FRTAbilityVariant Extended;
	Extended.VariantId = TEXT("Hero.Ivrin.InterceptShot.Extended");
	Extended.DisplayName = FText::FromString(TEXT("Intercetto esteso"));
	Extended.Tradeoff = FText::FromString(TEXT("controlla una linea di 3 celle, ma solo 14 danni"));
	Extended.Effects.Add(FRTActionEffectSpec(ERTActionEffect::Damage, 140));
	Extended.Parameters.Add(TEXT("ControlledCells"), 3);

	Ivrin->Actions[1]->Variants.Add(Precise);
	Ivrin->Actions[1]->Variants.Add(Extended);

	return Ivrin;
}

TArray<URTHeroData*> URTHeroCatalogLibrary::GetHeroRoster()
{
	return { MakeGadget(), MakeMuiren(), MakeRiktor(), MakeIvrin() };
}

TArray<FName> URTHeroCatalogLibrary::GetHeroIds()
{
	// Stesso ordine di `GetHeroRoster()`: `Heroes.HeroIdsMatchRoster` confronta le due liste posizione per
	// posizione, quindi riordinare qui senza riordinare la' e' un rosso, non una svista che passa.
	return { TEXT("Hero.Gadget"), TEXT("Hero.Muiren"), TEXT("Hero.Riktor"), TEXT("Hero.Ivrin") };
}

URTActionData* URTHeroCatalogLibrary::MakeHeroActionFromCore(const FName& HeroActionId,
	const FName& CoreActionId, int32 Cooldown, ERTAbilityShape Shape, int32 AreaRadius)
{
	return MakeHeroActionFromCatalog(HeroActionId, URTCatalogLibrary::GetCoreActionCatalog(), CoreActionId, Cooldown,
		Shape, AreaRadius);
}

URTActionData* URTHeroCatalogLibrary::MakeHeroActionFromCatalog(const FName& HeroActionId,
	const TArray<FRTActionDef>& Catalog, const FName& CoreActionId, int32 Cooldown, ERTAbilityShape Shape,
	int32 AreaRadius)
{
	// La stessa lettura di `URTCatalogLibrary::FindCoreAction` (la prima riga con quell'ID), sul catalogo dato.
	FRTActionDef Core;
	for (const FRTActionDef& Def : Catalog)
	{
		if (Def.ActionId == CoreActionId) { Core = Def; break; }
	}
	// ⚠️ `IsNone()` PRIMA del confronto, e non e' ridondanza: con `CoreActionId` vuoto il confronto
	// `Core.ActionId != CoreActionId` mette a paragone `NAME_None` con `NAME_None`, e' falso, e la guardia
	// lascia passare esattamente l'abilita' coi default che il docstring promette di impedire. E' la forma
	// di `URTCatalogLibrary::MakeEquipmentAction`.
	if (Core.ActionId.IsNone() || Core.ActionId != CoreActionId)
	{
		return nullptr;
	}

	URTActionData* Action = MakeHeroAction(HeroActionId, Core.ResolutionPhase, Core.Priority,
		Core.RangeCells, Cooldown, Core.Fallback, Core.Effects, Shape, AreaRadius);

	Action->Def.DerivedFromActionId = CoreActionId;
	// 🔑 `bSelfTarget` NON e' fra i campi che `MakeHeroAction` riceve, e va copiato qui: e' una
	// **proprieta' dell'azione**, non una deduzione dalla fase o dalla portata (lo dice il suo docstring
	// in `RTActionDef.h`). Senza, `Hero.Muiren.TideGuard` eredita scudo e fase di `Action.Shield` ma non il
	// fatto di applicarsi a chi la usa — e i tre consumatori del flag (puntatore del giocatore,
	// valutazione del bot, harness degli scenari) chiedono un bersaglio per un'azione che non ne ha (#2283).
	Action->Def.bSelfTarget = Core.bSelfTarget;
	// ⚠️ E lo SPECCHIO su `URTActionData`, che anche il catalogo core allinea:
	// `Actions.HeroKitsMatchTheirCatalogDef` confronta i due campi.
	Action->bSelfTarget = Core.bSelfTarget;

	// ➕ **E la licenza della linea di tiro, per la STESSA ragione di `bSelfTarget`** (`#2890`, [D-380]).
	//
	// 🔑 E' una proprieta' dell'AZIONE, non un numero di bilanciamento dell'eroe: la sede della decisione
	// e' il catalogo core, e un kit che la derivasse a mano sarebbe la seconda riga da tenere allineata.
	// `Hero.Muiren.MistVeil` la scrive da se' — deriva da `Action.Ignite`, che la linea la CHIEDE — perche'
	// li' la policy e' una scelta dell'EROE, non un'eredita' del core.
	//
	// ⚠️ **Per quasi tutte e' un'identita'**: `Required` e' lo zero dell'enum ed e' il valore di ogni core
	// tranne `Action.Mortar` e `Action.BasicAttack` (`BlindAimDirect`), e l'attacco base arriva agli eroi da
	// `MakeHeroBasicAttack`, non da qui.
	Action->Def.LineOfSightPolicy = Core.LineOfSightPolicy;
	// ➕ **E il minimo di distanza, per la stessa ragione** (`#3093`): `MakeHeroAction` non copia i campi che non
	// conosce, e senza questa riga il mortaio di Riktor nascerebbe senza minimo e `TooClose` resterebbe un
	// valore che il catalogo core dichiara e nessun eroe porta in partita. `0` e' il default di ogni core
	// tranne `Action.Mortar`, quindi per le altre azioni copiarlo e' un'identita'.
	Action->Def.MinRangeCells = Core.MinRangeCells;
	// ➕ **E l'elemento** (#4189, [D-634] (4)): una riga core elementale darebbe senza questa riga un'azione d'eroe
	// `Direct`. Oggi nessun core ne dichiara uno, quindi per tutte copiarlo e' un'identita'; un kit che vuole un altro
	// elemento lo scrive dopo la derivazione, come `MistVeil` fa con la linea di tiro.
	Action->Def.ElementId = Core.ElementId;
	// ➕ **E il perforante** (#4189, [D-634] (47)), per la stessa ragione dell'elemento: una riga core perforante darebbe
	// senza questa riga un'azione d'eroe che paga DEF e copertura. Oggi nessun core lo dichiara, quindi copiarlo e' un'identita'.
	Action->Def.bPiercing = Core.bPiercing;
	return Action;
}

URTActionData* URTHeroCatalogLibrary::MakeHeroReactionFromCoreAction(const FName& HeroActionId,
	const FName& CoreActionId, int32 CooldownTurns, const TArray<FRTActionEffectSpec>& Effects,
	int32 RangeCells)
{
	const FRTActionDef Core = URTCatalogLibrary::FindCoreAction(CoreActionId);
	// `IsNone()` per prima, come nel fratello: con `CoreActionId` vuoto il confronto paragona `NAME_None`
	// con se stesso ed e' falso. Senza, la guardia reggerebbe **per caso** — il default di
	// `FRTActionDef::Slot` e' `Main`, quindi la terza clausola salverebbe la prima — e un caso che regge per
	// caso smette di reggere il giorno in cui qualcuno cambia quel default.
	if (Core.ActionId.IsNone() || Core.ActionId != CoreActionId || Core.Slot != ERTActionSlot::Reaction)
	{
		// Fail-closed: un'azione core assente, o che reazione non e', darebbe un'abilita' che il pass delle
		// reazioni non guarda — inerte in partita e silenziosa nel TurnLog.
		return nullptr;
	}

	URTActionData* Action = MakeHeroAction(HeroActionId, Core.ResolutionPhase, Core.Priority,
		RangeCells >= 0 ? RangeCells : Core.RangeCells, CooldownTurns, Core.Fallback,
		Effects.Num() > 0 ? Effects : Core.Effects, ERTAbilityShape::Single, /*AreaRadius*/ 0,
		Core.Slot, Core.InterruptPolicy);

	// Il trigger viene dalla semantica core: e' la domanda a cui la reazione risponde («sono stato colpito?»,
	// «un alleato e' stato colpito?»), non un numero di bilanciamento dell'eroe.
	Action->Def.ReactionTrigger = Core.ReactionTrigger;

	// La relazione «questa reazione d'eroe e' `Action.Counter` con un nome proprio» resta nel `Def`, dove
	// il gate della raggiungibilita' la legge: senza questa riga vivrebbe nel solo sorgente.
	Action->Def.DerivedFromActionId = CoreActionId;
	// Stessa ragione della gemella sopra: il flag e' una proprieta' dell'azione (#2283).
	Action->Def.bSelfTarget = Core.bSelfTarget;
	// ⚠️ E lo SPECCHIO su `URTActionData`, che anche il catalogo core allinea:
	// `Actions.HeroKitsMatchTheirCatalogDef` confronta i due campi.
	Action->bSelfTarget = Core.bSelfTarget;
	return Action;
}
