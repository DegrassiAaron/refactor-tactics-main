#include "UI/HUD/Hover/RTMoveClickLabel.h"
#include "Ability/RTMovementProfileLibrary.h"
#include "Ability/Catalog/RTCatalogLibrary.h"
#include "Map/Actor/RTHexMapActor.h"
#include "Player/Input/RTInputKeys.h"
#include "Player/Overlay/RTMovementBands.h"  // InputsFor: gli ingredienti del profilo, letti come li legge `ARTUnit::MoveLegsForCost`
#include "Player/RTPlayerController.h"
#include "UI/Inspect/RTGlossary.h"
#include "Unit/RTUnit.h"

namespace
{
	/**
	 * Il nome di un profilo nell'etichetta, vuoto per un profilo che non si nomina (`Still`). Sono le parole del design ("silenzioso,
	 * movimento, corsa"); `ARTHUD::DescribeMovementProfile` ne usa altre per le righe degli slot: oggi i due vocabolari sono separati.
	 */
	FString ClickLabelProfileName(const FName ProfileId)
	{
		using Lib = URTMovementProfileLibrary;
		if (ProfileId == Lib::ProfileMove)     { return TEXT("Movimento"); }
		if (ProfileId == Lib::ProfileSprint)   { return TEXT("Corsa"); }
		if (ProfileId == Lib::ProfileSneak)    { return TEXT("Silenzioso"); }
		if (ProfileId == Lib::ProfileWithdraw) { return TEXT("Ripiegamento"); }
		return FString();
	}

	/**
	 * Il nome di uno stato dal glossario; senza una voce, l'ultimo segmento del tag (`Status.Exposed` -> `Exposed`). Il tag e' valido:
	 * quello non valido lo scarta chi chiama, perche' qui diventerebbe "None".
	 */
	FString ClickLabelStatusName(const FGameplayTag& Tag)
	{
		const FString Name = RTGlossary::NameFor(RTGlossary::KeyForStatus(Tag)).ToString();
		if (!Name.IsEmpty())
		{
			return Name;
		}
		const FString Path = Tag.GetTagName().ToString();
		int32 LastDot = INDEX_NONE;
		return Path.FindLastChar(TEXT('.'), LastDot) ? Path.RightChop(LastDot + 1) : Path;
	}

	/** Cio' che il profilo comporta, dalla sua azione: gli stati con la loro durata, poi la reazione negata. Vuota se non c'e' niente. */
	FString ClickLabelConsequences(const FRTActionDef& Action)
	{
		TArray<FString> Parts;
		for (const FRTActionEffectSpec& Effect : Action.Effects)
		{
			// Un effetto di stato senza uno stato valido non ha niente da nominare: "None per 2 turni" non direbbe niente a chi guarda.
			if (Effect.Effect != ERTActionEffect::Status || !Effect.StatusTag.IsValid())
			{
				continue;
			}
			const FString Name = ClickLabelStatusName(Effect.StatusTag);
			// Senza una durata positiva "per 0 turni" sarebbe falso: si dice lo stato, da solo.
			Parts.Add(Effect.StatusDuration > 0
				? FString::Printf(TEXT("%s per %d %s"), *Name, Effect.StatusDuration, Effect.StatusDuration == 1 ? TEXT("turno") : TEXT("turni"))
				: Name);
		}
		if (!Action.bAllowsReaction)
		{
			Parts.Add(TEXT("nessuna reazione"));
		}
		return FString::Join(Parts, TEXT(", "));
	}

	/** Gli AP di un tratto: la voce `Action.Move`, la stessa che `MakePlanFor` compone per ognuno (come `CostoDiUnTratto` in `RTUnit.cpp`). */
	int32 ClickLabelActionPointsPerLeg()
	{
		// `static const`: `FindCoreAction` costruisce il catalogo a ogni chiamata, e l'etichetta si chiede a ogni fotogramma.
		static const int32 Cost = FMath::Max(0, URTCatalogLibrary::FindCoreAction(TEXT("Action.Move")).ActionPointCost);
		return Cost;
	}

	/**
	 * L'azione di un profilo come la compone il piano: la sua (`FindActionForProfile`), o `Action.Move` per un profilo che non ne ha una
	 * (`Sneak`, [D-425]), lo stesso ripiego di `URTPlanValidationLibrary::MakePlanFor`. Sono effetti e reazione della voce che il piano terra'.
	 */
	FRTActionDef ClickLabelActionForProfile(const FName ProfileId)
	{
		FRTActionDef Action = URTMovementProfileLibrary::FindActionForProfile(ProfileId);
		if (Action.ActionId.IsNone())
		{
			// `static const` per la stessa ragione di `ClickLabelActionPointsPerLeg`.
			static const FRTActionDef CoreMove = URTCatalogLibrary::FindCoreAction(TEXT("Action.Move"));
			Action = CoreMove;
		}
		return Action;
	}
}

RTMoveClickLabel::FRTMoveClickLabelView RTMoveClickLabel::Build(const FRTMoveClickLabelInputs& In)
{
	FRTMoveClickLabelView View;
	View.Band = In.Band;
	View.ProfileId = In.ProfileId;

	const FString Name = ClickLabelProfileName(In.ProfileId);
	if (In.Band == ERTMoveBand::Unpaid || Name.IsEmpty())
	{
		return View; // in `Unpaid` parla il motivo `OverBudget` ([D-631]); `Still` non e' un movimento
	}

	View.ActionPoints = In.Legs * In.ActionPointsPerLeg;
	View.Lines.Add(In.Legs > 1
		? FString::Printf(TEXT("%s: %d AP (%d tratti)"), *Name, View.ActionPoints, In.Legs)
		: FString::Printf(TEXT("%s: %d AP"), *Name, View.ActionPoints));

	const FString Consequences = ClickLabelConsequences(In.ProfileAction);
	if (!Consequences.IsEmpty())
	{
		View.Lines.Add(Consequences);
	}

	// Il promemoria solo dove il movimento ordinario cade nel tetto di `Sneak`: con `Sneak` dichiarato il profilo e' gia' quello.
	if (In.Band == ERTMoveBand::Silent && In.ProfileId == URTMovementProfileLibrary::ProfileMove)
	{
		View.Lines.Add(FString::Printf(TEXT("In silenzio con %s"), *In.SneakKey));
	}
	return View;
}

RTMoveClickLabel::FRTMoveClickLabelInputs RTMoveClickLabel::InputsFor(const ARTUnit& Unit, const ERTMoveBand Band, const int32 PathCost)
{
	// Gli ingredienti del profilo come li legge il ventaglio; il budget pagato qui non serve, la fascia arriva gia' decisa.
	const RTMovementBands::FRTMoveBandInputs Ingredients = RTMovementBands::InputsFor(Unit, INDEX_NONE);

	FRTMoveClickLabelInputs In;
	In.Band = Band;
	// Il profilo che il piano produrra' dopo il click: la stessa funzione di `MakePlanFor`, sul costo che il piano portera' ([D-629]).
	In.ProfileId = URTMovementProfileLibrary::ProfileForPlannedSteps(PathCost, Ingredients.UnitMoveRange, Ingredients.DeclaredProfileId,
		Ingredients.ReservedProfileId, Ingredients.bRunDenied).Id;
	In.ProfileAction = ClickLabelActionForProfile(In.ProfileId);
	In.Legs = Unit.MoveLegsForCost(PathCost);
	In.ActionPointsPerLeg = ClickLabelActionPointsPerLeg();
	In.SneakKey = RTInputKeys::SneakHotkey().GetDisplayName(/*bLongDisplayName=*/ false).ToString();
	return In;
}

RTMoveClickLabel::FRTMoveClickLabelView RTMoveClickLabel::ForHoveredCell(const ARTPlayerController& PC, const ARTHexMapActor& HexMap)
{
	// Le guardie di `ARTPlayerController::HoveredMoveRefusal`: l'unita' comandata, a barra scrivibile, e un click che posa un waypoint.
	const ARTUnit* Unit = PC.GetSelectedUnit();
	if (!Unit || PC.IsDockReadOnly() || PC.IsPlanningInputInert() || !PC.IsMoveCellUnderCursor(Unit) || !HexMap.IsHoveredCellValid())
	{
		return FRTMoveClickLabelView();
	}
	const FRTCellId Cell = HexMap.GetHoveredCell();
	const FRTMovementFan& Fan = HexMap.GetPreviewMovementFan();
	const TOptional<ERTMoveBand> Band = Fan.BandOf(Cell);
	const int32 Cost = Fan.CostOf(Cell);
	// Senza un costo il ventaglio non sa che cosa il click comporrebbe, e l'etichetta non lo indovina.
	if (!Band.IsSet() || Band.GetValue() == ERTMoveBand::Unpaid || Cost == INDEX_NONE)
	{
		return FRTMoveClickLabelView();
	}
	return Build(InputsFor(*Unit, Band.GetValue(), Cost));
}
