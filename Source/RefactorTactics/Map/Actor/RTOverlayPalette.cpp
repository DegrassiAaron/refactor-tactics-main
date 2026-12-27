#include "Map/Actor/RTOverlayPalette.h"

// ⛔ I valori vivono solo qui: `ARTHexMapActor::DrawPlanningPreview` li chiede a `ColorFor`. La palette di base e'
// quella di [D-368], la spec v0.2 ritoccata dove non passa il proprio gate; [D-368] lascia invariati `PathTrace` e
// `AttackOriginAim`, e il valore di `Hover` oggi lo decide [D-635] (il cursore neutro, #4192). I significati venuti
// dopo portano accanto la decisione da cui vengono; per `MovementSilent` e `MovementRun` [D-635] (3) decide la
// famiglia di colore e il valore lo fissa il gate. Vedi il commento della classe.

FColor URTOverlayPalette::ColorFor(const ERTOverlayMeaning Meaning)
{
	switch (Meaning)
	{
	case ERTOverlayMeaning::Movement:        return FColor(53, 199, 89);   // #35C759 [D-368]
	case ERTOverlayMeaning::PathTrace:       return FColor(40, 220, 220);
	case ERTOverlayMeaning::AttackOriginAim: return FColor(220, 220, 255);
	case ERTOverlayMeaning::Attack:          return FColor(255, 69, 58);   // #FF453A [D-368]
	case ERTOverlayMeaning::FriendlyFire:    return FColor(250, 155, 10);  // #FA9B0A [D-368]
	// Il cursore e' un bordo neutro (#4192): il `#FFD60A` di [D-368] e' ora la fascia del silenzioso (`MovementSilent`, #4199). Il suo
	// bianco dista 70 dal piu' vicino che il gate controlla (`AttackOriginAim`), contro una soglia di 60 in `PaletteIsDistinguishable`. Le due si
	// distinguono anche per FORMA, non per la sola tinta (Ruling 17): il cursore ha sei lati sottili, l'origine sei lati luminosi.
	case ERTOverlayMeaning::Hover:           return FColor(255, 255, 255);
	case ERTOverlayMeaning::Vision:          return FColor(50, 173, 230);  // #32ADE6 [D-368]
	case ERTOverlayMeaning::AbilityRange:    return FColor(175, 82, 222);  // #AF52DE [D-364], #3507
	// [D-561]. Il rosa NON e' il `#FF2D55` della tavola dell'autore: dista 51 dall'`Attack`, sotto la soglia 60 di
	// `PaletteIsDistinguishable`. `#FF145B` dista 82 dal piu' vicino (misurato contro tutti i significati, le superfici e il
	// marcatore di blocco) ed e' lo stesso rosa per chi guarda.
	case ERTOverlayMeaning::AbilityRangeBlocked:     return FColor(255, 20, 91);   // #FF145B [D-561]
	case ERTOverlayMeaning::AbilityRangeUnverdicted: return FColor(201, 138, 43);  // #C98A2B [D-561]; 65 dalla superficie Fire
	// [D-627]: scelto dall'autore fra tre candidati che passano `PaletteIsDistinguishable`; dista 74 dal piu' vicino (`Rough`).
	case ERTOverlayMeaning::MovementOverBudget:      return FColor(139, 30, 63);   // #8B1E3F [D-627]
	// [D-635] (3), #4199: le famiglie di colore sono dell'autore, i valori li fissa il gate. Il giallo dista 64 dal piu' vicino
	// (`FriendlyFire`); il blu 85 dalla superficie `ShallowWater` e 128 dall'azzurro della vista, che la spec chiede di tenere lontano.
	case ERTOverlayMeaning::MovementSilent:          return FColor(255, 214, 10);  // #FFD60A [D-635] (3)
	case ERTOverlayMeaning::MovementRun:             return FColor(20, 100, 255);  // #1464FF
	}
	// Nessun default nello switch: cosi' un significato nuovo rompe la COMPILAZIONE invece di cadere in
	// silenzio su un colore di ripiego che a schermo sembra una scelta.
	checkNoEntry();
	return FColor::Black;
}

uint8 URTOverlayPalette::AlphaFor(const ERTOverlayCertainty Certainty)
{
	switch (Certainty)
	{
	case ERTOverlayCertainty::Confirmed: return 255;
	case ERTOverlayCertainty::Predicted: return 160;
	case ERTOverlayCertainty::Uncertain: return 90;
	}
	checkNoEntry();
	return 255;
}

FColor URTOverlayPalette::ColorForArea(const ERTOverlayMeaning Meaning, const ERTOverlayCertainty Certainty)
{
	FColor Color = ColorFor(Meaning);
	Color.A = AlphaFor(Certainty);
	return Color;
}

int32 URTOverlayPalette::PriorityFor(const ERTOverlayMeaning Meaning)
{
	// «Dal meno al piu' urgente»: 1) dove POSSO andare 2) dove VADO 3) da dove sparo 4) chi COLPISCO
	// 5) cosa sto indicando. E' l'ordine che il commento di `DrawPlanningPreview` descriveva a parole.
	switch (Meaning)
	{
	case ERTOverlayMeaning::Movement:        return 10;
	case ERTOverlayMeaning::PathTrace:       return 20;
	case ERTOverlayMeaning::AttackOriginAim: return 30;
	case ERTOverlayMeaning::Attack:          return 40;
	case ERTOverlayMeaning::FriendlyFire:    return 45;
	case ERTOverlayMeaning::Hover:           return 50;
case ERTOverlayMeaning::Vision:       return 20;
	case ERTOverlayMeaning::AbilityRange:    return 15;
	// Le tre classi della portata in hover non condividono mai una cella: stesso livello.
	case ERTOverlayMeaning::AbilityRangeBlocked:     return 15;
	case ERTOverlayMeaning::AbilityRangeUnverdicted: return 15;
	// Prende il posto del ventaglio, e il ventaglio e' uno: stesso livello di `Movement`.
	case ERTOverlayMeaning::MovementOverBudget:      return 10;
	// Le fasce dello stesso ventaglio (#4199): stesso livello, e il lato fra due fasce lo decide l'ordine degli slot.
	case ERTOverlayMeaning::MovementSilent:          return 10;
	case ERTOverlayMeaning::MovementRun:             return 10;
	}
	checkNoEntry();
	return 0;
}

float URTOverlayPalette::ScaleFor(const ERTOverlayMeaning Meaning)
{
	switch (Meaning)
	{
	case ERTOverlayMeaning::Movement:        return 0.52f;
	case ERTOverlayMeaning::PathTrace:       return 0.72f;
	case ERTOverlayMeaning::AttackOriginAim: return 0.58f;
	case ERTOverlayMeaning::Attack:          return 0.68f;
	case ERTOverlayMeaning::FriendlyFire:    return 0.80f;
	case ERTOverlayMeaning::Hover:           return 0.88f;
case ERTOverlayMeaning::Vision:       return 0.72f;
	case ERTOverlayMeaning::AbilityRange:    return 0.60f;
	// [D-561]: STESSA scala dei tre stati. La differenza fra libero e bloccato la porta il colore, non la dimensione.
	case ERTOverlayMeaning::AbilityRangeBlocked:     return 0.60f;
	case ERTOverlayMeaning::AbilityRangeUnverdicted: return 0.60f;
	// La scala del ventaglio: la differenza la porta il colore, come per i tre stati della portata ([D-561]).
	case ERTOverlayMeaning::MovementOverBudget:      return 0.52f;
	case ERTOverlayMeaning::MovementSilent:          return 0.52f;
	case ERTOverlayMeaning::MovementRun:             return 0.52f;
	}
	checkNoEntry();
	return 1.f;
}

bool URTOverlayPalette::DrawsThroughUnits(const ERTOverlayMeaning Meaning)
{
	switch (Meaning)
	{
	case ERTOverlayMeaning::Movement:        return false;
	case ERTOverlayMeaning::PathTrace:       return false;
	case ERTOverlayMeaning::AttackOriginAim: return true;
	case ERTOverlayMeaning::Attack:          return true;
	case ERTOverlayMeaning::FriendlyFire:    return true;
	case ERTOverlayMeaning::Hover:           return true;
case ERTOverlayMeaning::Vision:       return false;
	case ERTOverlayMeaning::AbilityRange:    return true;
	case ERTOverlayMeaning::AbilityRangeBlocked:     return true;
	case ERTOverlayMeaning::AbilityRangeUnverdicted: return true;
	case ERTOverlayMeaning::MovementOverBudget:      return false;
	case ERTOverlayMeaning::MovementSilent:          return false;
	case ERTOverlayMeaning::MovementRun:             return false;
	}
	checkNoEntry();
	return false;
}

TArray<ERTOverlayMeaning> URTOverlayPalette::AllMeanings()
{
	// Elenco esplicito, come gia' fa `SurfaceColorsAreDistinguishable`: l'enum non dichiara `TEnumRange`, e
	// aggiungerlo per comodita' di test cambierebbe un tipo di dominio. Che l'elenco resti allineato all'enum
	// lo verifica `PaletteCoversEveryMeaning`, che legge `StaticEnum`.
	return {
		ERTOverlayMeaning::Movement,
		ERTOverlayMeaning::PathTrace,
		ERTOverlayMeaning::AttackOriginAim,
		ERTOverlayMeaning::Attack,
		ERTOverlayMeaning::FriendlyFire,
		ERTOverlayMeaning::Hover,
		ERTOverlayMeaning::Vision,
		ERTOverlayMeaning::AbilityRange,
		ERTOverlayMeaning::AbilityRangeBlocked,
		ERTOverlayMeaning::AbilityRangeUnverdicted,
		ERTOverlayMeaning::MovementOverBudget,
		ERTOverlayMeaning::MovementSilent,
		ERTOverlayMeaning::MovementRun
	};
}

TArray<ERTOverlayCertainty> URTOverlayPalette::AllCertainties()
{
	return {
		ERTOverlayCertainty::Confirmed,
		ERTOverlayCertainty::Predicted,
		ERTOverlayCertainty::Uncertain
	};
}
