#include "UI/HUD/Hover/RTHoverBox.h"
#include "UI/HUD/RTHUD.h"                  // le statiche dello sguardo: GlanceAnchorCell, BuildGlanceUnitSubject, BuildGlanceCellSubject
#include "UI/HUD/RTHudViewModel.h"         // BuildObserverKnowledgeView: la stessa vista del velo
#include "UI/HUD/Hover/RTMoveClickLabel.h"
#include "UI/HUD/Hover/RTTargetRefusalBadge.h" // #3512: il segno del bersaglio rifiutato, e la sua linea
#include "UI/Inspect/RTGlance.h"
#include "Player/Overlay/RTHoverTarget.h"      // FRTHoverTargetView: la vista da cui la board e' stata disegnata
#include "Map/Overlay/RTAreaBorderSlots.h" // MeaningForBand: il colore della fascia nella prima riga dell'etichetta
#include "Map/Actor/RTOverlayPalette.h"
#include "Map/Actor/RTHexMapActor.h"
#include "Map/RTHexLibrary.h"
#include "Player/RTPlayerController.h"
#include "Turn/RTTurnManager.h"
#include "Unit/RTUnit.h"

namespace
{
	// La linea tratteggiata del rifiuto di portata (#3512): trattini lunghi, che si leggono come una linea anche quando e' corta.
	constexpr float HoverRangeLineDutyCycle = 0.6f; // la frazione accesa di ogni periodo
	constexpr float HoverRangeLinePeriodPx = 18.f;  // il periodo, in pixel di schermo: `ComposeDashSegments` lo vuole cosi'
	constexpr float HoverRangeLineThickness = 2.f;

	/** Dall'origine di mira alla cella sotto il cursore, gia' proiettate; niente se una delle due e' dietro la camera (`Z = 0`). */
	void DrawHoverRangeLine(ARTHUD& Hud, const FVector& From, const FVector& To)
	{
		if (From.Z <= 0.f || To.Z <= 0.f)
		{
			return;
		}
		for (const TPair<FVector2D, FVector2D>& Seg : ARTHUD::ComposeDashSegments(FVector2D(From.X, From.Y), FVector2D(To.X, To.Y),
			HoverRangeLineDutyCycle, HoverRangeLinePeriodPx))
		{
			Hud.DrawLine(Seg.Key.X, Seg.Key.Y, Seg.Value.X, Seg.Value.Y, RTTargetRefusalBadge::Color(), HoverRangeLineThickness);
		}
	}
}

TArray<FRTHoverBoxItem> RTHoverBox::Layout(const TArray<FString>& ClickLines, const FLinearColor& ClickColor,
	const bool bMarkFirstClickLine, const TArray<FString>& GlanceLines, const bool bGlanceAnchorVisible, const FRTCellId& GlanceCell,
	const bool bHoveredAnchorVisible, const FRTCellId& HoveredCell, const int32 WrapChars)
{
	TArray<FRTHoverBoxItem> Items;
	// Un riquadro solo se lo sguardo ha righe da dire: uno sguardo vuoto, o dietro la camera, non si prende il click, che resta sulla cella.
	const bool bOneBox = GlanceLines.Num() > 0 && RTHudTextBox::SharesTheBox(bGlanceAnchorVisible, GlanceCell, HoveredCell);
	if (GlanceLines.Num() > 0 && bGlanceAnchorVisible)
	{
		Items.Add(FRTHoverBoxItem{ RTHudTextBox::Compose(bOneBox ? ClickLines : TArray<FString>(), ClickColor, bMarkFirstClickLine,
			GlanceLines, WrapChars), true });
	}
	if (!bOneBox && bHoveredAnchorVisible && ClickLines.Num() > 0) // senza lo sguardo, o con quello di un'altra cella: una scatola sua, sulla cella
	{
		Items.Add(FRTHoverBoxItem{ RTHudTextBox::Compose(ClickLines, ClickColor, bMarkFirstClickLine, {}, WrapChars), false });
	}
	return Items; // lo sguardo prima del click: e' l'ordine in cui `DrawHUD` li disegnava, e decide chi copre chi
}

void RTHoverBox::Draw(ARTHUD& Hud, const FRTHoverBoxContext& Context)
{
	// LO SGUARDO (#3747, F2): il riquadro di cio' che e' sotto il cursore, dopo il ritardo. Il bersaglio e' grezzo
	// (viene dal controller); il cancello di conoscenza, sulla stessa vista e sulla stessa conoscenza delle unita'
	// (`PlaybackKnowledgeForTeam`, P11), decide se si dice l'unita', la cella o niente. Canvas, non DrawDebug*.
	const ARTPlayerController* const GlancePC = Context.PC;
	if (!GlancePC)
	{
		return;
	}
	// I nomi che il blocco aveva in `ARTHUD::DrawHUD` (#3512): il codice sotto e' quello, spostato.
	const ARTHexMapActor* const HexActor = Context.HexActor;
	const ARTTurnManager* const TurnManager = Context.TurnManager;
	const int32 PlayerTeamId = Context.PlayerTeamId;
	// Come `HexCellWorld` di `RTHUD.cpp`: la stessa conversione di risoluzione e playback, con la quota del layer.
	const auto CellWorld = [&Context](const FRTCellId& Cell)
	{
		return URTHexLibrary::AxialToWorld(Cell, Context.Origin, Context.HexSize, Context.LayerHeight);
	};

	// #3512: IL SEGNO DEL BERSAGLIO RIFIUTATO, dalla vista da cui la board e' stata disegnata (l'arbitro la posa nel tick, prima di questo
	// disegno). Qui non si rifa' il giudizio, non si fa un raggio e non si guardano unita': ⛔ la vista di un nemico ignoto e' quella di
	// una cella vuota ([D-225]). Subito, senza il ritardo dello sguardo; senza mappa, come l'etichetta, niente.
	const FRTHoverTargetView& Target = GlancePC->GetHoverTargetView();
	const bool bRefused = HexActor && RTTargetRefusalBadge::ShowsFor(Target);
	// #4199: l'etichetta del click, subito e una volta per fotogramma (compone il piano); dove sta lo dice `Layout`.
	// 🔑 **Le righe del click sono O la parola del rifiuto O l'etichetta del movimento, mai le due.** L'etichetta vive in `Planning` e
	// `Pathing` (`IsMoveCellUnderCursor`), il rifiuto solo in `Targeting` (`RTHoverTarget::Decide`), e la vista e' di questo fotogramma:
	// insieme non hanno righe. Se un giorno le avessero vincerebbe il rifiuto, che viene dalla vista da cui la board e' disegnata.
	const RTMoveClickLabel::FRTMoveClickLabelView Click =
		(HexActor && !bRefused) ? RTMoveClickLabel::ForHoveredCell(*GlancePC, *HexActor) : RTMoveClickLabel::FRTMoveClickLabelView();
	// Il colore della fascia, convertito come il rosso di [D-516] in `ARTHUD::DrawHUD`; per il rifiuto, il suo.
	const FLinearColor ClickColor = bRefused ? RTTargetRefusalBadge::Color() : FLinearColor(URTOverlayPalette::ColorFor(
		RTAreaBorderSlots::MeaningForBand(Click.Band, !HexActor || HexActor->GetPreviewMovementFan().bChainedIsRun)));
	// Senza mappa non c'e' una cella sotto il cursore, e il click non ha righe: lo dice questa condizione, non il fatto che `Click` e il
	// segno siano gia' vuoti senza mappa due istruzioni sopra. E' il `HexActor &&` che il blocco di `DrawHUD` scriveva nella decisione del
	// riquadro diviso: senza righe del click `Layout` non ha niente da mettere in testa al riquadro dello sguardo.
	const TArray<FString> ClickLines = !HexActor ? TArray<FString>()
		: bRefused ? TArray<FString>{ RTTargetRefusalBadge::Word(Target.Refusal) } : Click.Lines;
	TArray<FString> GlanceText;                 // vuoto: lo sguardo non dice niente, e `Layout` non gli da' un riquadro
	FVector AnchorScreen = FVector::ZeroVector; // Z = 0: come una proiezione dietro la camera
	const FRTGlanceTarget& GlanceRaw = GlancePC->GetGlanceTarget();
	if (GlanceRaw.IsValid() && TurnManager != nullptr && Context.Map != nullptr)
	{
		TArray<ARTUnit*> GlanceUnits;
		for (AActor* A : Context.Actors)
		{
			if (ARTUnit* U = Cast<ARTUnit>(A)) { GlanceUnits.Add(U); }
		}
		const FRTKnowledgeView GlanceView = URTHudViewModel::BuildObserverKnowledgeView(TurnManager, GlanceUnits, PlayerTeamId);
		const FRTTeamKnowledge GlanceKnowledge = TurnManager->PlaybackKnowledgeForTeam(PlayerTeamId);

		const ARTUnit* GlanceUnit = nullptr;
		if (GlanceRaw.Kind == ERTGlanceKind::Unit)
		{
			for (const ARTUnit* U : GlanceUnits)
			{
				if (U->StableUnitId == GlanceRaw.StableUnitId) { GlanceUnit = U; break; }
			}
		}
		const FRTGlanceUnitSubject UnitSubject = ARTHUD::BuildGlanceUnitSubject(GlanceUnit, !TurnManager->IsResolving());
		const FRTGlanceCellSubject CellSubject = ARTHUD::BuildGlanceCellSubject(Context.Map, GlanceRaw.Cell);
		FRTGlanceView GlanceLines =
			URTGlanceLibrary::ResolveGlance(GlanceView, GlanceKnowledge, GlanceRaw, UnitSubject, CellSubject);
		GlanceLines.Lines = URTGlanceLibrary::WrapLines(GlanceLines.Lines, Context.WrapChars);

		if (GlanceLines.Lines.Num() > 0)
		{
			const bool bForUnit = GlanceUnit != nullptr && URTGlanceLibrary::UnitMayBeNamed(GlanceView, GlanceRaw);
			// La cella ANIMATA se c'e' (come `URTHudViewModel::BuildObserverKnowledgeView`): in playback `Cell` e' gia' la destinazione.
			FRTCellId Animated;
			const bool bHasAnimated = bForUnit && TurnManager->AnimatedCellFor(GlanceUnit, Animated);
			const FRTCellId AnchorCell = ARTHUD::GlanceAnchorCell(bForUnit, bHasAnimated, Animated,
				bForUnit ? GlanceUnit->Cell : GlanceRaw.Cell, GlanceRaw.Cell);
			AnchorScreen = Hud.Project(CellWorld(AnchorCell)
				+ FVector(0.f, 0.f, bForUnit ? Context.WorldHeadOffset : 0.f));
			GlanceText = MoveTemp(GlanceLines.Lines);
		}
	}
	// La cella sotto il cursore, e dove cade a schermo se il click ha righe: senza, `Layout` non la guarda. Senza mappa il click e' vuoto.
	// Per il segno e' la cella della vista: il segno non legge altro.
	const FRTCellId HoveredCell = bRefused ? Target.HoveredCell : (HexActor ? HexActor->GetHoveredCell() : FRTCellId());
	const FVector At = (HexActor && ClickLines.Num() > 0) ? Hud.Project(CellWorld(HoveredCell)) : FVector::ZeroVector;
	// Il rifiuto di portata: dall'origine di mira alla cella sotto il cursore, due celle della vista, cioe' del giocatore (niente verso
	// un'unita'). Prima dei riquadri, che la coprono dove la toccano.
	if (bRefused && RTTargetRefusalBadge::DrawsRangeLine(Target.Refusal))
	{
		DrawHoverRangeLine(Hud, Hud.Project(CellWorld(Target.AimOrigin)), At);
	}
	// La cella dello sguardo e' quella sotto il cursore anche per un'unita' (`FRTGlanceTarget::Cell`): li' l'etichetta sta in testa.
	for (const FRTHoverBoxItem& Item : Layout(ClickLines, ClickColor, bRefused, GlanceText, AnchorScreen.Z > 0.f, GlanceRaw.Cell,
		At.Z > 0.f, HoveredCell, Context.WrapChars))
	{
		const FVector& Where = Item.bAtGlanceAnchor ? AnchorScreen : At;
		RTHudTextBox::Draw(Hud, Context.ViewportPixels, Item.Lines, FVector2D(Where.X, Where.Y), Context.Scale);
	}
}
