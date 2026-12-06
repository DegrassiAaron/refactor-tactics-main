#include "UI/HUD/Hover/RTTargetRefusalBadge.h"
#include "Player/Overlay/RTHoverTarget.h" // FRTHoverTargetView: la vista che l'arbitro posa e il segno legge

bool RTTargetRefusalBadge::Shows(const ERTTargetRefusal Refusal)
{
	// La regola che la dock scriveva in linea per la lettura A di [D-459], com'era: `None` non e' un rifiuto, e `Nothing` e' un esito che
	// tace, perche' una cella vuota e un nemico che la squadra non conosce non si devono distinguere ([D-225]). Un valore nuovo si mostra.
	return Refusal != ERTTargetRefusal::None && Refusal != ERTTargetRefusal::Nothing;
}

bool RTTargetRefusalBadge::ShowsFor(const FRTHoverTargetView& View)
{
	return Shows(View.Refusal) && !View.bDockReadOnly && !View.bTargetDeclared && !View.bAccepted && !View.bCameraGesture
		&& !View.bClickSelectsUnit;
}

FString RTTargetRefusalBadge::Word(const ERTTargetRefusal Refusal)
{
	// Le parole del design: una per motivo, perche' ogni motivo chiede al giocatore un gesto diverso (vedi `ERTTargetRefusal`).
	switch (Refusal)
	{
	case ERTTargetRefusal::Range:      return TEXT("Fuori portata");
	case ERTTargetRefusal::Cover:      return TEXT("Tiro interrotto");
	case ERTTargetRefusal::OtherLayer: return TEXT("Altro piano");
	case ERTTargetRefusal::TooClose:   return TEXT("Troppo vicino");
	case ERTTargetRefusal::None:
	case ERTTargetRefusal::Nothing:
		break;
	}
	return FString(); // anche un valore nuovo senza parola: lo prende `TargetRefusalBadge.EveryShownRefusalHasItsWord`
}

bool RTTargetRefusalBadge::DrawsRangeLine(const ERTTargetRefusal Refusal)
{
	return Refusal == ERTTargetRefusal::Range;
}

FLinearColor RTTargetRefusalBadge::Color()
{
	// Il colore del testo che `ARTHUD::DrawHUD` scrive in basso dopo un click rifiutato (`#2741`, e il motivo della cella del ventaglio di
	// `#4155` nello stesso posto). Era un letterale in linea in quella funzione, senza nome: sta qui perche' il segno e quel testo dicano la
	// stessa cosa nello stesso colore, e l'HUD lo legge di qui. Il valore e' quello di prima.
	return FLinearColor(1.f, 0.55f, 0.35f, 1.f);
}
