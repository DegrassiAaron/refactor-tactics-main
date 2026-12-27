#include "Perception/RTKnowledgeView.h"

FRTKnowledgeView URTKnowledgeViewLibrary::ViewForTeam(const FRTTeamKnowledge& Knowledge,
	const TArray<FRTKnowledgeSubject>& Subjects, int32 ObserverTeamId)
{
	FRTKnowledgeView View;
	View.ObserverTeamId = ObserverTeamId;

	for (const FRTKnowledgeSubject& S : Subjects)
	{
		// «Un morto non e' un soggetto di conoscenza»: la regola vive in [D-431] (`#1498`), non qui.
		//
		// 🔑 **Cosa [D-431] decide.** La regola governa i canali calcolati **in lettura** — velo, modello,
		// sagoma del contatto — dove chiedere *«conosco quel morto?»* e' la domanda giusta. Il **combat
		// log** non passa di qui: [D-223] congela il verdetto alla **scrittura**, quando il soggetto e'
		// ancora vivo, e `ClassifyTarget` non guarda lo stato vitale. Le due cause di `#1498` sono
		// **disgiunte**.
		//
		// 🔴 **Sul velo questa guardia non ha effetto osservabile** ([D-431] (3)): `ViewForTeam` ha un solo
		// chiamante di produzione, `URTHudViewModel::BuildObserverKnowledgeView`, e togliere questa riga non
		// farebbe comparire nessun morto nel velo di `ARTHUD::UpdateObserverVeil`. Non per il salto del ciclo
		// che consuma la vista (`if (!Unit || !Unit->IsAlive()) { continue; }`): un cadavere lascia lo schermo
		// per un atto **imperativo** — `ARTUnit::HideForDefeat()`, chiamato da
		// `FRTPlaybackDirector::FinishPlayback` — e fino a li' resta a schermo APPOSTA, perche' il colpo
		// mortale sia osservabile (`RefactorTactics.Playback.DefeatAnnouncedWhileStillVisible` lo pinna).
		// Le guardie **dichiarative** — questa, quella del ciclo, e il termine `bAlive` di
		// `ARTUnit::ShouldBeRendered` — non scattano alla morte (`#3253`, il conto sta in [D-431]).
		// ⚠️ **Gli altri consumatori di `BuildObserverKnowledgeView` [D-431] non li misura**: la scheda
		// d'ispezione (`ARTHUD::BuildInspectCard`), l'hover (`RTHoverBox::Draw`), l'arbitro dell'anteprima
		// (`FRTPlanningOverlayArbiter::GatherSkillHover`, `::GatherFocus`) e il dock in sola lettura
		// (`URTScreenHudWidgetBase::FindLiveReadOnlyDockSubject`). Li' la guardia potrebbe portare un carico.
		// [D-431] la tiene come **difesa in profondita'**: toglierla farebbe dipendere il contratto di
		// `ViewForTeam` dal fatto che ogni consumatore si ricordi di filtrare, e i consumatori qui sopra ne
		// sono il caso non misurato. Filtrare anche nei soggetti sarebbe la **terza** copia, non la seconda.
		if (!S.bAlive)
		{
			continue;
		}

		FRTKnowledgeEntry E;
		E.StableUnitId = S.StableUnitId;
		E.HeroId = S.HeroId;
		E.HeroDisplayName = S.HeroDisplayName;
		// ➕ **La squadra, scritta QUI e non in ciascun ramo** (`#3039`). Tre rami la aggiungono uguale, e
		// la quarta uscita e' *nessuna voce*: metterla sopra la biforcazione toglie il difetto in cui un
		// ramo aggiunto domani la dimentica. ⚠️ Non e' un dato nuovo — `ClassifyTarget` lo consuma gia'
		// due righe piu' sotto per decidere se la voce esiste.
		E.TeamId = S.TeamId;

		if (S.TeamId == ObserverTeamId)
		{
			// La propria squadra si conosce sempre: non passa da `ClassifyTarget`, che risponde alla domanda
			// «posso bersagliarlo?» e per un alleato non e' la domanda giusta.
			E.Visibility = ERTKnowledgeVisibility::Live;
			E.Cell = S.Cell;
			View.Entries.Add(E);
			continue;
		}

		switch (URTTeamKnowledgeLibrary::ClassifyTarget(Knowledge, S.StableUnitId, S.TeamId, S.Cell))
		{
		case ERTTargetKnowledge::Allowed:
			E.Visibility = ERTKnowledgeVisibility::Live;
			E.Cell = S.Cell;
			View.Entries.Add(E);
			break;

		case ERTTargetKnowledge::CellOnly:
		{
			// 🔴 La cella del RICORDO, mai `S.Cell`. Se il ricordo non si legge, non si inventa: nessuna voce.
			// `FindContact` porta anche il `TurnNumber`, che la sola cella non conterrebbe: e' lo stesso
			// contatto che `LastKnownCell` cercherebbe, non una seconda ricerca.
			if (const FRTLastKnownContact* Contact = URTTeamKnowledgeLibrary::FindContact(Knowledge, S.StableUnitId))
			{
				E.Visibility = ERTKnowledgeVisibility::Remembered;
				E.Cell = Contact->Cell;
				E.ContactTurn = Contact->TurnNumber;
				View.Entries.Add(E);
			}
			break;
		}

		default:
			break; // Rejected: NESSUNA voce. E' il cuore della porta.
		}
	}

	// Ordine canonico per `StableUnitId`: mai quello di scoperta, che dipenderebbe dall'ordine dei soggetti.
	View.Entries.Sort([](const FRTKnowledgeEntry& A, const FRTKnowledgeEntry& B)
		{ return A.StableUnitId < B.StableUnitId; });
	return View;
}

const FRTKnowledgeEntry* URTKnowledgeViewLibrary::FindEntry(const FRTKnowledgeView& View, int32 StableUnitId)
{
	for (const FRTKnowledgeEntry& E : View.Entries)
	{
		if (E.StableUnitId == StableUnitId)
		{
			return &E;
		}
	}
	return nullptr;
}
