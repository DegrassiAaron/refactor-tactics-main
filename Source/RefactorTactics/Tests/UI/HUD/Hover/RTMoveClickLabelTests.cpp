// #4199, fetta 2 di #4191 -- **l'etichetta del click**, il giudizio puro (`RTMoveClickLabel::Build`): dagli ingressi alle righe. Il profilo
// che il piano produrrebbe, gli AP dell'intero movimento, che cosa il profilo comporta, e nella fascia silenziosa il tasto che dichiara
// `Sneak`.
//
// Qui niente mondo: gli ingressi si costruiscono a mano. Nomi di stato, durate e reazione si leggono dall'azione del catalogo e dal
// glossario: un test che li scrivesse passerebbe anche col catalogo cambiato. Sul banco di Gadget, i test che confrontano l'etichetta col
// piano dopo il click vero stanno in `RTMoveClickLabelBenchTests.cpp`, le guardie e il nemico nascosto in `RTMoveClickLabelGuardTests.cpp`.

#include "Misc/AutomationTest.h"
#include "Ability/RTMovementProfileLibrary.h"
#include "Core/RTGameplayTags.h"
#include "GameplayTagsManager.h"
#include "Map/Overlay/RTMovementFan.h"
#include "UI/HUD/Hover/RTMoveClickLabel.h"
#include "UI/Inspect/RTGlossary.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	using RTMoveClickLabel::FRTMoveClickLabelInputs;
	using RTMoveClickLabel::FRTMoveClickLabelView;

	/**
	 * Gli ingressi di un'etichetta senza mondo: l'azione del profilo dal catalogo, un tratto da 2 AP e il tasto `M`. Il costo del tratto
	 * e il tasto sono ingressi come gli altri: la vista non li legge da nessuna parte.
	 */
	FRTMoveClickLabelInputs ClickLabelInputs(const ERTMoveBand Band, const FName ProfileId, const int32 Legs = 1)
	{
		FRTMoveClickLabelInputs In;
		In.Band = Band;
		In.ProfileId = ProfileId;
		In.ProfileAction = URTMovementProfileLibrary::FindActionForProfile(ProfileId);
		In.Legs = Legs;
		In.ActionPointsPerLeg = 2;
		In.SneakKey = TEXT("M");
		return In;
	}

	/** Le righe in una stringa sola, per i messaggi dei test. */
	FString ClickLabelText(const FRTMoveClickLabelView& View)
	{
		return View.Lines.Num() > 0 ? FString::Join(View.Lines, TEXT(" | ")) : FString(TEXT("(nessuna riga)"));
	}

	bool ClickLabelHasLineStartingWith(const FRTMoveClickLabelView& View, const TCHAR* Prefix)
	{
		return View.Lines.ContainsByPredicate([Prefix](const FString& Line) { return Line.StartsWith(Prefix); });
	}

	/** Il nome di uno stato nel glossario, vuoto se non ha una voce. */
	FString ClickLabelGlossaryName(const FGameplayTag& Tag)
	{
		return RTGlossary::NameFor(RTGlossary::KeyForStatus(Tag)).ToString();
	}

	/**
	 * Un tag registrato che il glossario non nomina: il primo, in ordine di nome, fra quelli con piu' di un segmento; se non ce n'e', il
	 * primo senza segmenti. Non vuoto se il gioco ne registra almeno uno.
	 */
	FGameplayTag ClickLabelTagMissingFromTheGlossary()
	{
		FGameplayTagContainer All;
		UGameplayTagsManager::Get().RequestAllGameplayTags(All, /*OnlyIncludeDictionaryTags=*/ false);
		TArray<FGameplayTag> Tags;
		All.GetGameplayTagArray(Tags);
		Tags.Sort([](const FGameplayTag& A, const FGameplayTag& B) { return A.GetTagName().LexicalLess(B.GetTagName()); });
		const FGameplayTag* Dotted = Tags.FindByPredicate([](const FGameplayTag& Tag)
		{
			return Tag.GetTagName().ToString().Contains(TEXT(".")) && ClickLabelGlossaryName(Tag).IsEmpty();
		});
		const FGameplayTag* Plain = Tags.FindByPredicate([](const FGameplayTag& Tag) { return ClickLabelGlossaryName(Tag).IsEmpty(); });
		return Dotted ? *Dotted : (Plain ? *Plain : FGameplayTag());
	}
}

/**
 * **La corsa dice che cosa costa, dai dati**: la seconda riga dell'etichetta di `Sprint` nomina lo stato del primo effetto col nome del
 * glossario, la sua durata e la reazione negata. Una copia dell'azione con un altro stato, un'altra durata e la reazione permessa cambia
 * la riga: la vista legge l'azione, non la ricorda.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTMoveClickLabelTheRunSaysWhatItCostsFromTheDataTest,
	"RefactorTactics.MoveClickLabel.TheRunSaysWhatItCostsFromTheData",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTMoveClickLabelTheRunSaysWhatItCostsFromTheDataTest::RunTest(const FString&)
{
	FRTMoveClickLabelInputs In = ClickLabelInputs(ERTMoveBand::Run, URTMovementProfileLibrary::ProfileSprint);
	if (!TestTrue(TEXT("premessa: l'azione dello Sprint ha effetti"), In.ProfileAction.Effects.Num() > 0)
		|| !TestEqual(TEXT("premessa: il primo e' uno stato"), static_cast<int32>(In.ProfileAction.Effects[0].Effect),
			static_cast<int32>(ERTActionEffect::Status))
		|| !TestTrue(TEXT("premessa: con una durata oltre un turno"), In.ProfileAction.Effects[0].StatusDuration > 1)
		|| !TestFalse(TEXT("premessa: e lo Sprint nega la reazione"), In.ProfileAction.bAllowsReaction))
	{
		return false;
	}
	const FRTActionEffectSpec& Effetto = In.ProfileAction.Effects[0];
	const FString Nome = ClickLabelGlossaryName(Effetto.StatusTag);
	if (!TestFalse(TEXT("premessa: lo stato ha un nome nel glossario"), Nome.IsEmpty()))
	{
		return false;
	}

	const FRTMoveClickLabelView Vista = RTMoveClickLabel::Build(In);
	if (TestTrue(*FString::Printf(TEXT("ci sono due righe: %s"), *ClickLabelText(Vista)), Vista.Lines.Num() >= 2))
	{
		const FString& Riga = Vista.Lines[1];
		TestTrue(*FString::Printf(TEXT("la seconda riga nomina lo stato col glossario: %s"), *Riga), Riga.Contains(Nome));
		TestTrue(*FString::Printf(TEXT("e la sua durata: %s"), *Riga),
			Riga.Contains(FString::Printf(TEXT("per %d turni"), Effetto.StatusDuration)));
		TestTrue(*FString::Printf(TEXT("e la reazione negata: %s"), *Riga), Riga.Contains(TEXT("nessuna reazione")));
	}

	// La copia: un altro stato che il glossario nomina, durata 5, reazione permessa. Un nome scritto nel codice dell'etichetta direbbe
	// ancora quello di prima.
	const FGameplayTag Altro = TAG_Status_Unbalanced;
	const FString AltroNome = ClickLabelGlossaryName(Altro);
	if (!TestFalse(TEXT("premessa: l'altro stato ha un nome nel glossario"), AltroNome.IsEmpty())
		|| !TestFalse(TEXT("premessa: ed e' un altro nome"), AltroNome.Equals(Nome, ESearchCase::CaseSensitive)))
	{
		return false;
	}
	In.ProfileAction.Effects[0].StatusTag = Altro;
	In.ProfileAction.Effects[0].StatusDuration = 5;
	In.ProfileAction.bAllowsReaction = true;
	const FRTMoveClickLabelView Copia = RTMoveClickLabel::Build(In);
	if (TestTrue(*FString::Printf(TEXT("copia: ci sono due righe: %s"), *ClickLabelText(Copia)), Copia.Lines.Num() >= 2))
	{
		const FString& Riga = Copia.Lines[1];
		TestTrue(*FString::Printf(TEXT("copia: la riga nomina l'altro stato: %s"), *Riga), Riga.StartsWith(AltroNome));
		TestFalse(*FString::Printf(TEXT("copia: e non quello di prima: %s"), *Riga), Riga.Contains(Nome));
		TestTrue(*FString::Printf(TEXT("copia: la riga dice 5 turni: %s"), *Riga), Riga.Contains(TEXT("per 5 turni")));
		TestFalse(*FString::Printf(TEXT("copia: e non dice la reazione negata: %s"), *Riga), Riga.Contains(TEXT("nessuna reazione")));
	}

	// Un turno solo si dice al singolare.
	In.ProfileAction.Effects[0].StatusDuration = 1;
	const FRTMoveClickLabelView UnTurno = RTMoveClickLabel::Build(In);
	if (TestTrue(*FString::Printf(TEXT("un turno: ci sono due righe: %s"), *ClickLabelText(UnTurno)), UnTurno.Lines.Num() >= 2))
	{
		TestTrue(*FString::Printf(TEXT("un turno: %s"), *UnTurno.Lines[1]), UnTurno.Lines[1].EndsWith(TEXT("per 1 turno")));
	}
	return true;
}

/**
 * **Un effetto senza uno stato valido non si dice, e uno stato che il glossario non conosce si dice col suo tag**: un effetto di stato
 * col tag non valido non entra nella riga (direbbe "None per N turni"); uno con un tag valido senza voce nel glossario si dice con
 * l'ultimo segmento del tag. Il controllo e' l'effetto dello Sprint, che il glossario nomina, accanto a quello senza tag.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTMoveClickLabelAStatusIsNamedByTheGlossaryOrItsTagTest,
	"RefactorTactics.MoveClickLabel.AStatusIsNamedByTheGlossaryOrItsTag",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTMoveClickLabelAStatusIsNamedByTheGlossaryOrItsTagTest::RunTest(const FString&)
{
	FRTMoveClickLabelInputs In = ClickLabelInputs(ERTMoveBand::Run, URTMovementProfileLibrary::ProfileSprint);
	if (!TestTrue(TEXT("premessa: l'azione dello Sprint ha effetti"), In.ProfileAction.Effects.Num() > 0)
		|| !TestEqual(TEXT("premessa: il primo e' uno stato"), static_cast<int32>(In.ProfileAction.Effects[0].Effect),
			static_cast<int32>(ERTActionEffect::Status))
		|| !TestTrue(TEXT("premessa: con una durata oltre un turno"), In.ProfileAction.Effects[0].StatusDuration > 1))
	{
		return false;
	}
	const FRTActionEffectSpec Noto = In.ProfileAction.Effects[0];
	const FString NomeNoto = ClickLabelGlossaryName(Noto.StatusTag);
	const FGameplayTag Ignoto = ClickLabelTagMissingFromTheGlossary();
	if (!TestFalse(TEXT("premessa: lo stato dello Sprint ha un nome nel glossario"), NomeNoto.IsEmpty())
		|| !TestTrue(TEXT("premessa: un tag registrato non ha una voce nel glossario"), Ignoto.IsValid()))
	{
		return false;
	}
	AddInfo(FString::Printf(TEXT("il tag senza voce: %s"), *Ignoto.GetTagName().ToString()));

	FRTActionEffectSpec SenzaTag = Noto;
	SenzaTag.StatusTag = FGameplayTag();
	FRTActionEffectSpec SenzaVoce = Noto;
	SenzaVoce.StatusTag = Ignoto;
	// La reazione permessa: la riga delle conseguenze dice solo gli stati, e senza stati non c'e'.
	In.ProfileAction.bAllowsReaction = true;

	In.ProfileAction.Effects = { SenzaTag };
	const FRTMoveClickLabelView SoloSenzaTag = RTMoveClickLabel::Build(In);
	TestEqual(*FString::Printf(TEXT("un effetto senza tag non da' una riga: %s"), *ClickLabelText(SoloSenzaTag)), SoloSenzaTag.Lines.Num(), 1);
	TestFalse(*FString::Printf(TEXT("e nessuna riga dice None: %s"), *ClickLabelText(SoloSenzaTag)),
		ClickLabelText(SoloSenzaTag).Contains(TEXT("None"), ESearchCase::CaseSensitive));

	In.ProfileAction.Effects = { SenzaTag, Noto };
	const FRTMoveClickLabelView ConIlNoto = RTMoveClickLabel::Build(In);
	if (TestEqual(*FString::Printf(TEXT("controllo: con lo stato noto la riga c'e': %s"), *ClickLabelText(ConIlNoto)), ConIlNoto.Lines.Num(), 2))
	{
		TestEqual(TEXT("e dice solo lo stato noto"), ConIlNoto.Lines[1],
			FString::Printf(TEXT("%s per %d turni"), *NomeNoto, Noto.StatusDuration));
	}

	// Il ripiego e' l'ultimo segmento del tag: dopo l'ultimo punto, o il nome intero se non ne ha.
	const FString Percorso = Ignoto.GetTagName().ToString();
	int32 UltimoPunto = INDEX_NONE;
	const FString Segmento = Percorso.FindLastChar(TEXT('.'), UltimoPunto) ? Percorso.RightChop(UltimoPunto + 1) : Percorso;
	In.ProfileAction.Effects = { SenzaVoce };
	const FRTMoveClickLabelView ConIlTag = RTMoveClickLabel::Build(In);
	if (TestEqual(*FString::Printf(TEXT("uno stato senza voce da' la riga: %s"), *ClickLabelText(ConIlTag)), ConIlTag.Lines.Num(), 2))
	{
		TestTrue(*FString::Printf(TEXT("e lo dice con l'ultimo segmento del tag (%s): %s"), *Segmento, *ConIlTag.Lines[1]),
			ConIlTag.Lines[1].Equals(FString::Printf(TEXT("%s per %d turni"), *Segmento, SenzaVoce.StatusDuration), ESearchCase::CaseSensitive));
	}
	return true;
}

/**
 * **Uno stato senza una durata positiva si dice col nome solo**: "per 0 turni" sarebbe falso. Durata 0 e durata negativa danno il nome
 * dello stato e basta; il controllo e' la stessa azione con durata 2.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTMoveClickLabelANonPositiveDurationNamesTheStatusAloneTest,
	"RefactorTactics.MoveClickLabel.ANonPositiveDurationNamesTheStatusAlone",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTMoveClickLabelANonPositiveDurationNamesTheStatusAloneTest::RunTest(const FString&)
{
	FRTMoveClickLabelInputs In = ClickLabelInputs(ERTMoveBand::Run, URTMovementProfileLibrary::ProfileSprint);
	if (!TestTrue(TEXT("premessa: l'azione dello Sprint ha effetti"), In.ProfileAction.Effects.Num() > 0)
		|| !TestEqual(TEXT("premessa: il primo e' uno stato"), static_cast<int32>(In.ProfileAction.Effects[0].Effect),
			static_cast<int32>(ERTActionEffect::Status)))
	{
		return false;
	}
	const FString Nome = ClickLabelGlossaryName(In.ProfileAction.Effects[0].StatusTag);
	if (!TestFalse(TEXT("premessa: lo stato ha un nome nel glossario"), Nome.IsEmpty()))
	{
		return false;
	}
	In.ProfileAction.Effects.SetNum(1);
	In.ProfileAction.bAllowsReaction = true; // la riga dice il solo stato

	for (const int32 Durata : { 0, -1 })
	{
		In.ProfileAction.Effects[0].StatusDuration = Durata;
		const FRTMoveClickLabelView Vista = RTMoveClickLabel::Build(In);
		if (TestEqual(*FString::Printf(TEXT("durata %d: ci sono due righe: %s"), Durata, *ClickLabelText(Vista)), Vista.Lines.Num(), 2))
		{
			TestTrue(*FString::Printf(TEXT("durata %d: la riga e' il nome dello stato, da solo: %s"), Durata, *Vista.Lines[1]),
				Vista.Lines[1].Equals(Nome, ESearchCase::CaseSensitive));
		}
	}

	In.ProfileAction.Effects[0].StatusDuration = 2;
	const FRTMoveClickLabelView Controllo = RTMoveClickLabel::Build(In);
	if (TestEqual(*FString::Printf(TEXT("controllo, durata 2: ci sono due righe: %s"), *ClickLabelText(Controllo)), Controllo.Lines.Num(), 2))
	{
		TestTrue(*FString::Printf(TEXT("controllo, durata 2: la riga dice la durata: %s"), *Controllo.Lines[1]),
			Controllo.Lines[1].Equals(FString::Printf(TEXT("%s per 2 turni"), *Nome), ESearchCase::CaseSensitive));
	}
	return true;
}

/**
 * **Nella fascia silenziosa l'etichetta ricorda il tasto**: col movimento ordinario l'ultima riga dice come andare in silenzio. Con
 * `Sneak` gia' dichiarato il profilo e' quello, e il promemoria non serve.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTMoveClickLabelTheSilentBandRemindsTheKeyTest,
	"RefactorTactics.MoveClickLabel.TheSilentBandRemindsTheKey",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTMoveClickLabelTheSilentBandRemindsTheKeyTest::RunTest(const FString&)
{
	const FRTMoveClickLabelView Mossa = RTMoveClickLabel::Build(ClickLabelInputs(ERTMoveBand::Silent, URTMovementProfileLibrary::ProfileMove));
	if (TestTrue(*FString::Printf(TEXT("Move: ci sono righe: %s"), *ClickLabelText(Mossa)), Mossa.Lines.Num() >= 2))
	{
		TestTrue(*FString::Printf(TEXT("Move: la prima riga e' il movimento: %s"), *Mossa.Lines[0]), Mossa.Lines[0].StartsWith(TEXT("Movimento: ")));
		TestEqual(TEXT("Move: l'ultima riga ricorda il tasto"), Mossa.Lines.Last(), FString(TEXT("In silenzio con M")));
	}

	const FRTMoveClickLabelView Sneak = RTMoveClickLabel::Build(ClickLabelInputs(ERTMoveBand::Silent, URTMovementProfileLibrary::ProfileSneak));
	if (TestTrue(*FString::Printf(TEXT("Sneak: ci sono righe: %s"), *ClickLabelText(Sneak)), Sneak.Lines.Num() >= 1))
	{
		TestTrue(*FString::Printf(TEXT("Sneak: la prima riga e' il silenzio: %s"), *Sneak.Lines[0]), Sneak.Lines[0].StartsWith(TEXT("Silenzioso: ")));
		TestFalse(*FString::Printf(TEXT("Sneak: nessun promemoria: %s"), *ClickLabelText(Sneak)),
			ClickLabelHasLineStartingWith(Sneak, TEXT("In silenzio")));
	}
	return true;
}

/** **I tratti in piu' si contano**: due tratti da 2 AP costano 4, e la riga lo dice. Il controllo e' un tratto solo, che non li nomina. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTMoveClickLabelExtraLegsAreCountedTest,
	"RefactorTactics.MoveClickLabel.ExtraLegsAreCounted",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTMoveClickLabelExtraLegsAreCountedTest::RunTest(const FString&)
{
	const FRTMoveClickLabelView Due = RTMoveClickLabel::Build(ClickLabelInputs(ERTMoveBand::Chained, URTMovementProfileLibrary::ProfileSprint, 2));
	if (TestTrue(*FString::Printf(TEXT("due tratti: ci sono righe: %s"), *ClickLabelText(Due)), Due.Lines.Num() >= 1))
	{
		TestTrue(*FString::Printf(TEXT("due tratti: 4 AP: %s"), *Due.Lines[0]), Due.Lines[0].Contains(TEXT("4 AP")));
		TestTrue(*FString::Printf(TEXT("due tratti: li nomina: %s"), *Due.Lines[0]), Due.Lines[0].Contains(TEXT("(2 tratti)")));
	}
	TestEqual(TEXT("due tratti: la vista porta gli AP"), Due.ActionPoints, 4);

	const FRTMoveClickLabelView Uno = RTMoveClickLabel::Build(ClickLabelInputs(ERTMoveBand::Run, URTMovementProfileLibrary::ProfileSprint, 1));
	if (TestTrue(*FString::Printf(TEXT("controllo, un tratto: ci sono righe: %s"), *ClickLabelText(Uno)), Uno.Lines.Num() >= 1))
	{
		TestEqual(TEXT("controllo, un tratto: 2 AP e nessun conto dei tratti"), Uno.Lines[0], FString(TEXT("Corsa: 2 AP")));
	}
	return true;
}

/**
 * **Dove il residuo non paga, e sulla cella da cui si parte, nessuna etichetta**: in `Unpaid` parla gia' il motivo in basso ([D-631]),
 * e `Still` non e' un movimento. Il controllo e' la stessa cella pagata col movimento ordinario, che l'etichetta ce l'ha.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTMoveClickLabelAnUnpaidCellHasNoLabelTest,
	"RefactorTactics.MoveClickLabel.AnUnpaidCellHasNoLabel",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRTMoveClickLabelAnUnpaidCellHasNoLabelTest::RunTest(const FString&)
{
	using Lib = URTMovementProfileLibrary;
	TestTrue(TEXT("controllo: una cella pagata col movimento ha l'etichetta"),
		RTMoveClickLabel::Build(ClickLabelInputs(ERTMoveBand::Move, Lib::ProfileMove)).Lines.Num() > 0);

	const FRTMoveClickLabelView NonPagata = RTMoveClickLabel::Build(ClickLabelInputs(ERTMoveBand::Unpaid, Lib::ProfileMove));
	TestEqual(*FString::Printf(TEXT("Unpaid: nessuna riga: %s"), *ClickLabelText(NonPagata)), NonPagata.Lines.Num(), 0);

	const FRTMoveClickLabelView Ferma = RTMoveClickLabel::Build(ClickLabelInputs(ERTMoveBand::Move, Lib::ProfileStill));
	TestEqual(*FString::Printf(TEXT("Still: nessuna riga: %s"), *ClickLabelText(Ferma)), Ferma.Lines.Num(), 0);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
