#include "Bench/Scenes/RTAreaBorderPlateFacts.h"

#include "Bench/Scenes/RTAreaBorderPlateText.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Map/Actor/RTHexMapActor.h"
#include "Map/Actor/RTOverlayPalette.h"
#include "Map/Overlay/RTAreaBorderComponent.h"
#include "Map/Overlay/RTAreaBorderSlots.h"
#include "Map/RTHexLibrary.h"
#include "Map/RTHexMapAsset.h"
#include "Perception/RTEnemyArcLibrary.h"

namespace
{
	/** Le stesse celle, in qualunque ordine. */
	bool FactsSameCells(TArray<FRTCellId> A, TArray<FRTCellId> B)
	{
		const auto Less = [](const FRTCellId& L, const FRTCellId& R) { return URTHexLibrary::StableLess(L, R); };
		A.Sort(Less);
		B.Sort(Less);
		return A == B;
	}

	FString FactsCellsText(const TArray<FRTCellId>& Cells)
	{
		TArray<FString> Parts;
		for (const FRTCellId& Cell : Cells)
		{
			Parts.Add(RTAreaBorderPlates::CellText(Cell));
		}
		return FString::Join(Parts, TEXT(" "));
	}

	TArray<FRTCellId> FactsOneCell(const bool bPresent, const FRTCellId& Cell)
	{
		TArray<FRTCellId> Out;
		if (bPresent)
		{
			Out.Add(Cell);
		}
		return Out;
	}
}

FColor RTAreaBorderPlates::InstanceColor(const FRTAreaBorderInstance& Instance)
{
	return Instance.Color.ToFColorSRGB();
}

const TCHAR* RTAreaBorderPlates::LayerText(const ERTAreaBorderLayer Layer)
{
	switch (Layer)
	{
	case ERTAreaBorderLayer::Base:   return TEXT("Base");
	case ERTAreaBorderLayer::Cells:  return TEXT("Cells");
	case ERTAreaBorderLayer::Cursor: return TEXT("Cursor");
	}
	return TEXT("?");
}

namespace
{
	/**
	 * I pannelli di bordo che l'asset della mappa dichiara, e che l'attore ha posato. Si legge l'asset (non la scena) e le istanze della
	 * famiglia `EdgeFeatures`; se i muri chiesti dalla tavola non sono quelli dell'asset, o le istanze non sono tante quante, e' un
	 * disaccordo fra cio' che la tavola dice e cio' che la board ha.
	 */
	void FactsReadWalls(const ARTHexMapActor& Board, const FRTPlateScene& Scene, FRTPlateBoardFacts& Facts)
	{
		if (Board.MapAsset != nullptr)
		{
			for (const FRTHexCellData& Cell : Board.MapAsset->Cells)
			{
				const TArray<FRTCellId> Ring = URTHexLibrary::Neighbors(Cell.Id);
				for (const FRTHexCover& Cover : Cell.Covers)
				{
					if (Cover.Type == ERTHexCoverType::None)
					{
						continue;
					}
					FRTPlateWallFact Wall;
					Wall.Cell = Cell.Id;
					Wall.Edge = Cover.Edge;
					Wall.Toward = Ring.IsValidIndex(static_cast<int32>(Cover.Edge)) ? Ring[static_cast<int32>(Cover.Edge)] : Cell.Id;
					Wall.Type = Cover.Type;
					Facts.Walls.Add(Wall);
				}
			}
		}
		Facts.Walls.Sort([](const FRTPlateWallFact& A, const FRTPlateWallFact& B)
		{
			return A.Cell == B.Cell ? static_cast<uint8>(A.Edge) < static_cast<uint8>(B.Edge) : URTHexLibrary::StableLess(A.Cell, B.Cell);
		});

		TArray<UInstancedStaticMeshComponent*> Isms;
		Board.GetComponents(Isms);
		const UInstancedStaticMeshComponent* const* Panels = Isms.FindByPredicate(
			[](const UInstancedStaticMeshComponent* Ism) { return Ism && Ism->GetName() == TEXT("EdgeFeatures"); });
		Facts.PanelInstances = Panels ? (*Panels)->GetInstanceCount() : 0;

		const bool bSameWalls = Scene.Walls.Num() == Facts.Walls.Num() && !Scene.Walls.ContainsByPredicate([&Facts](const FRTPlateWall& Asked)
		{
			return !Facts.Walls.ContainsByPredicate([&Asked](const FRTPlateWallFact& Has)
			{
				return Has.Cell == Asked.Cell && Has.Toward == Asked.Toward && Has.Type == Asked.Type;
			});
		});
		if (!bSameWalls)
		{
			Facts.Mismatches.Add(FString::Printf(TEXT("muri: la tavola ne ha chiesti %d, l'asset della mappa ne dichiara %d, e non sono gli stessi"), Scene.Walls.Num(), Facts.Walls.Num()));
		}
		if (Facts.PanelInstances != Facts.Walls.Num())
		{
			Facts.Mismatches.Add(FString::Printf(TEXT("muri: l'asset dichiara %d coperture e l'attore ha posato %d istanze di pannello (EdgeFeatures)"),
				Facts.Walls.Num(), Facts.PanelInstances));
		}
	}
}

FRTPlateBoardFacts RTAreaBorderPlates::ReadBoard(const ARTHexMapActor& Board, const FRTPlateScene& Scene)
{
	FRTPlateBoardFacts Facts;
	if (const URTAreaBorderComponent* Behind = Board.GetAreaBorderFamily(/*bFront=*/ false))
	{
		Facts.Behind = Behind->GetShown();
	}
	if (const URTAreaBorderComponent* Front = Board.GetAreaBorderFamily(/*bFront=*/ true))
	{
		Facts.Front = Front->GetShown();
	}

	FactsReadWalls(Board, Scene, Facts);

	// Un controllo scrive le istanze a mano: non c'e' una richiesta da confrontare con i getter, e ogni istanza e' la sua area.
	if (Scene.IsControl())
	{
		for (const TArray<FRTAreaBorderInstance>* Family : { &Facts.Behind, &Facts.Front })
		{
			for (const FRTAreaBorderInstance& Instance : *Family)
			{
				FRTPlateAreaFact Fact;
				Fact.Label = TEXT("istanza a mano");
				Fact.Color = InstanceColor(Instance);
				Fact.Requested.Add(Instance.Cell);
				Fact.Reported.Add(Instance.Cell);
				Fact.Instances.Add(Instance);
				Facts.Areas.Add(Fact);
			}
		}
		return Facts;
	}

	// Una riga per area: cio' che la tavola ha richiesto, cio' che la board riporta, e il significato che dice il colore. Se le due liste
	// non coincidono la tavola direbbe una cosa e la board un'altra: lo si registra, e la tavola fallisce.
	const auto AddRow = [&Facts](const TCHAR* Label, const ERTOverlayMeaning Meaning, const TArray<FRTCellId>& Requested,
		const TArray<FRTCellId>& Reported, const bool bCellsKnown = true, const int32 ReportedCount = INDEX_NONE,
		const TOptional<ERTMoveBand> Band = TOptional<ERTMoveBand>())
	{
		const int32 Count = ReportedCount == INDEX_NONE ? Reported.Num() : ReportedCount;
		if (Requested.IsEmpty() && Count == 0)
		{
			return;
		}
		FRTPlateAreaFact Fact;
		Fact.Label = Label;
		Fact.Meaning = Meaning;
		Fact.Color = URTOverlayPalette::ColorFor(Meaning);
		Fact.Requested = Requested;
		Fact.Reported = Reported;
		Fact.bCellsKnown = bCellsKnown;
		Fact.Band = Band;
		if (!FactsSameCells(Requested, Reported) || Count != Requested.Num())
		{
			Facts.Mismatches.Add(FString::Printf(TEXT("%s: la tavola ha dato %d celle (%s), la board ne riporta %d (%s)"), Label,
				Requested.Num(), *FactsCellsText(Requested), Count, *FactsCellsText(Reported)));
		}
		Facts.Areas.Add(Fact);
	};

	// Il ventaglio di movimento, una riga per fascia (#4199): le celle che la tavola da' alla fascia contro quelle che il ventaglio della
	// board vi ha messo. Non `GetPreviewReachableCells`, che risponde con tutte le pagate: la riga verde confronterebbe una fascia con
	// tutte le altre pagate. Il significato, e quindi il colore che reclama le istanze, e' quello che la tabella degli slot da' alla fascia
	// (`MeaningForBand`): cosi' le istanze blu della corsa e dei tratti in piu' hanno ciascuna la sua riga, e una riga sola per la corsa e
	// i tratti in piu' direbbe "tratteggiato" anche della corsa, che non lo e'. Che cosa siano i tratti in piu' (corsa o movimento) lo dice
	// la scena, non la board: la riga attende il valore che la tavola ha dato, e una board che ne riporta un altro e' un disaccordo.
	const FRTMovementFan& Fan = Board.GetPreviewMovementFan();
	if (Fan.bChainedIsRun != Scene.bChainedIsRun)
	{
		Facts.Mismatches.Add(FString::Printf(TEXT("ventaglio: la tavola dice i tratti in piu' %s, la board li riporta %s"),
			Scene.bChainedIsRun ? TEXT("di corsa") : TEXT("di movimento"), Fan.bChainedIsRun ? TEXT("di corsa") : TEXT("di movimento")));
	}
	for (int32 Index = 0; Index < static_cast<int32>(ERTMoveBand::Count); ++Index)
	{
		const ERTMoveBand Band = static_cast<ERTMoveBand>(Index);
		AddRow(BandText(Band), RTAreaBorderSlots::MeaningForBand(Band, Scene.bChainedIsRun), Scene.CellsOfBand(Band), Fan.CellsOf(Band),
			/*bCellsKnown=*/ true, INDEX_NONE, Band);
	}
	AddRow(TEXT("portata armata"), ERTOverlayMeaning::AbilityRange, Scene.Range, Board.GetPreviewRangeCells());
	AddRow(TEXT("fuoco, movimento normale"), ERTOverlayMeaning::Movement, Scene.FocusNormal, Board.GetPreviewFocusNormalCells());
	AddRow(TEXT("fuoco, solo correndo"), ERTOverlayMeaning::Movement, Scene.FocusRunOnly, Board.GetPreviewFocusRunOnlyCells());
	AddRow(TEXT("portata libera"), ERTOverlayMeaning::AbilityRange, Scene.SkillFree, Board.GetPreviewSkillFreeCells());
	AddRow(TEXT("portata bloccata"), ERTOverlayMeaning::AbilityRangeBlocked, Scene.SkillBlocked, Board.GetPreviewSkillBlockedCells());
	AddRow(TEXT("portata senza verdetto"), ERTOverlayMeaning::AbilityRangeUnverdicted, Scene.SkillUnverdicted,
		Board.GetPreviewSkillUnverdictedCells());

	// Le colpite e le alleate: la board non da' la lista ma risponde cella per cella e dice quante ne ha.
	AddRow(TEXT("colpite"), ERTOverlayMeaning::Attack, Scene.Hit,
		Scene.Hit.FilterByPredicate([&Board](const FRTCellId& Cell) { return Board.IsPreviewHitCell(Cell); }),
		/*bCellsKnown=*/ true, Board.NumPreviewHitCells());
	AddRow(TEXT("alleate nell'area colpita"), ERTOverlayMeaning::FriendlyFire, Scene.HitAllies,
		Scene.HitAllies.FilterByPredicate([&Board](const FRTCellId& Cell) { return Board.IsPreviewAllyHitCell(Cell); }),
		/*bCellsKnown=*/ true, Board.NumPreviewAllyHitCells());

	// Il percorso: la board dice solo quante celle ha. Se il conto torna le celle sono quelle date, altrimenti la riga non ne riporta.
	AddRow(TEXT("percorso (celle)"), ERTOverlayMeaning::PathTrace, Scene.Path,
		Board.NumPreviewPathCells() == Scene.Path.Num() ? Scene.Path : TArray<FRTCellId>(),
		/*bCellsKnown=*/ false, Board.NumPreviewPathCells());

	AddRow(TEXT("origine dell'attacco"), ERTOverlayMeaning::AttackOriginAim, FactsOneCell(Scene.bAttack, Scene.AttackOrigin),
		FactsOneCell(Board.IsPreviewAttackValid(), Board.GetPreviewAttackOrigin()));
	AddRow(TEXT("cella che blocca il tiro"), ERTOverlayMeaning::Vision, FactsOneCell(Scene.bSightBlock, Scene.SightBlockedAt),
		FactsOneCell(Board.HasPreviewSightBlock(), Board.GetPreviewSightBlockedAt()));
	if (Scene.bSightBlock && Board.HasPreviewSightBlock() && !(Board.GetPreviewSightFrom() == Scene.SightFrom))
	{
		Facts.Mismatches.Add(FString::Printf(TEXT("tiro interrotto: la tavola lo fa partire da %s, la board da %s"),
			*CellText(Scene.SightFrom), *CellText(Board.GetPreviewSightFrom())));
	}
	AddRow(TEXT("cursore"), ERTOverlayMeaning::Hover, FactsOneCell(Scene.bHover, Scene.Hover),
		FactsOneCell(Board.IsHoveredCellValid(), Board.GetHoveredCell()));

	// L'arco di vista: la board non ha celle, ha lati, e il colore glielo da' il presenter del velo. Le celle dell'arco sono quelle dei suoi
	// lati piu' la cella del nemico, che il presentatore contorna a sei lati e che l'arco non porta: si legge dalle istanze mostrate
	// che hanno il colore dell'arco.
	{
		const TArray<FRTEnemyArcView> Arcs = Board.GetShownEnemyArcs();
		TArray<FRTCellId> ArcCells;
		for (const FRTEnemyArcView& Arc : Arcs)
		{
			for (const FRTExposedEdge& Edge : Arc.Edges)
			{
				ArcCells.AddUnique(Edge.Cell);
			}
		}
		if (!Arcs.IsEmpty())
		{
			const FLinearColor ArcLinear = FLinearColor::FromSRGBColor(Arcs[0].Color);
			for (const TArray<FRTAreaBorderInstance>* Family : { &Facts.Behind, &Facts.Front })
			{
				for (const FRTAreaBorderInstance& Instance : *Family)
				{
					if (Instance.Color.Equals(ArcLinear, 1.e-4f))
					{
						ArcCells.AddUnique(Instance.Cell);
					}
				}
			}
		}
		if (Scene.bEnemyArc || !Arcs.IsEmpty())
		{
			FRTPlateAreaFact Fact;
			Fact.Label = TEXT("arco di vista del nemico");
			Fact.Meaning = ERTOverlayMeaning::Vision;
			Fact.Color = Arcs.IsEmpty() ? FColor::Red : Arcs[0].Color;
			Fact.Requested = FactsOneCell(Scene.bEnemyArc, Scene.EnemyCell);
			Fact.Reported = ArcCells;
			if (Scene.bEnemyArc != !Arcs.IsEmpty() || (Scene.bEnemyArc && !ArcCells.Contains(Scene.EnemyCell)))
			{
				Facts.Mismatches.Add(FString::Printf(TEXT("arco di vista: la tavola ne chiede %d (nemico su %s, che deve restare contornata), la board ne mostra %d"),
					Scene.bEnemyArc ? 1 : 0, *CellText(Scene.EnemyCell), Arcs.Num()));
			}
			Facts.Areas.Add(Fact);
		}
	}

	// Le istanze mostrate che appartengono a un'area: stesso colore e una cella dell'area. Le altre non le spiega nessuna area.
	TArray<bool> BehindClaimed;
	TArray<bool> FrontClaimed;
	BehindClaimed.SetNumZeroed(Facts.Behind.Num());
	FrontClaimed.SetNumZeroed(Facts.Front.Num());
	for (FRTPlateAreaFact& Fact : Facts.Areas)
	{
		const FLinearColor Linear = FLinearColor::FromSRGBColor(Fact.Color);
		for (int32 I = 0; I < Facts.Behind.Num(); ++I)
		{
			if (Facts.Behind[I].Color.Equals(Linear, 1.e-4f) && Fact.Reported.Contains(Facts.Behind[I].Cell))
			{
				Fact.Instances.Add(Facts.Behind[I]);
				BehindClaimed[I] = true;
			}
		}
		for (int32 I = 0; I < Facts.Front.Num(); ++I)
		{
			if (Facts.Front[I].Color.Equals(Linear, 1.e-4f) && Fact.Reported.Contains(Facts.Front[I].Cell))
			{
				Fact.Instances.Add(Facts.Front[I]);
				FrontClaimed[I] = true;
			}
		}
	}
	for (int32 I = 0; I < Facts.Behind.Num(); ++I)
	{
		if (!BehindClaimed[I])
		{
			Facts.Unclaimed.Add(Facts.Behind[I]);
		}
	}
	for (int32 I = 0; I < Facts.Front.Num(); ++I)
	{
		if (!FrontClaimed[I])
		{
			Facts.Unclaimed.Add(Facts.Front[I]);
		}
	}
	return Facts;
}
