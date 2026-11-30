#include "Bench/Scenes/RTAreaBorderPlateText.h"

#include "Bench/Scenes/RTAreaBorderPlateCatalog.h"
#include "Bench/Scenes/RTAreaBorderPlateFacts.h"
#include "Map/Actor/RTOverlayArea.h"
#include "Map/Actor/RTOverlayPalette.h"
#include "Map/Overlay/RTAreaEdgeLibrary.h"
#include "Map/RTHexLibrary.h"

// Il testo accanto ai PNG: che cosa contiene la tavola, per significato e per cella, e che cosa si vede. Tutto cio' che afferma sulla board
// viene dai fatti letti dalla board (`RTAreaBorderPlateFacts.h`): le celle dai getter dell'attore, la famiglia, lo strato e i lati dalle
// istanze mostrate. Le sole cose scritte a mano sono quelle che la tavola stessa decide (la mappa, il tasto, il velo, le unita').

namespace
{
	/** La cella in forma corta: `(q,r)` sul piano 0, `(q,r,Lk)` sugli altri. */
	FString PlateCellTextLocal(const FRTCellId& Cell)
	{
		return Cell.Layer == 0 ? FString::Printf(TEXT("(%d,%d)"), Cell.X, Cell.Y)
			: FString::Printf(TEXT("(%d,%d,L%d)"), Cell.X, Cell.Y, Cell.Layer);
	}

	FString PlateCellsText(const TArray<FRTCellId>& Cells)
	{
		TArray<FRTCellId> Sorted = Cells;
		Sorted.Sort([](const FRTCellId& A, const FRTCellId& B) { return URTHexLibrary::StableLess(A, B); });
		TArray<FString> Parts;
		for (const FRTCellId& Cell : Sorted)
		{
			Parts.Add(PlateCellTextLocal(Cell));
		}
		return FString::Join(Parts, TEXT(" "));
	}

	FString PlateHexText(const FColor& Color)
	{
		return FString::Printf(TEXT("#%02X%02X%02X"), Color.R, Color.G, Color.B);
	}

	/** Da che parte guarda un muro nell'immagine, dai centri delle due celle in XY. La Y del mondo va verso il basso dell'immagine, e la camera obliqua sta li'. */
	FString PlateWallFacingText(const FRTPlateWallFact& Wall)
	{
		const FVector From = URTHexLibrary::AxialToWorld(Wall.Cell, FVector::ZeroVector, 100.f, 0.f);
		const FVector To = URTHexLibrary::AxialToWorld(Wall.Toward, FVector::ZeroVector, 100.f, 0.f);
		const FVector2D Normal = FVector2D(To.X - From.X, To.Y - From.Y).GetSafeNormal();
		if (Normal.Y > 0.4)
		{
			return TEXT("guarda verso il basso dell'immagine (dalla parte della camera obliqua: il pannello sta fra la camera e la striscia)");
		}
		if (Normal.Y < -0.4)
		{
			return TEXT("guarda verso l'alto dell'immagine (lontano dalla camera obliqua: la striscia sta fra la camera e il pannello)");
		}
		return TEXT("guarda di lato (a sinistra o a destra nell'immagine)");
	}

	/** Il perimetro di quali aree della tavola corre sul lato di un muro: l'area ha la cella e non ha quella dall'altra parte. */
	FString PlateWallAreaText(const FRTPlateWallFact& Wall, const FRTPlateBoardFacts& Facts)
	{
		TArray<FString> Names;
		for (const FRTPlateAreaFact& Area : Facts.Areas)
		{
			if (Area.Reported.Contains(Wall.Cell) && !Area.Reported.Contains(Wall.Toward))
			{
				Names.Add(Area.Label);
			}
		}
		return Names.IsEmpty() ? FString(TEXT("nessuna area della tavola")) : FString::Join(Names, TEXT(", "));
	}

	/** Dove la board disegna le istanze dell'area: dalle istanze mostrate, non da una tabella. */
	FString PlateFamilyText(const FRTPlateAreaFact& Fact)
	{
		int32 Behind = 0;
		int32 Front = 0;
		for (const FRTAreaBorderInstance& Instance : Fact.Instances)
		{
			(Instance.bFront ? Front : Behind) += 1;
		}
		if (Behind == 0 && Front == 0)
		{
			return TEXT("NESSUNA ISTANZA in nessuna famiglia");
		}
		if (Behind > 0 && Front > 0)
		{
			return FString::Printf(TEXT("in entrambe le famiglie (%d dietro, %d davanti alle unita')"), Behind, Front);
		}
		return Front > 0 ? TEXT("davanti alle unita' (disegnata attraverso di loro)") : TEXT("dietro le unita'");
	}

	FString PlateLayerListText(const FRTPlateAreaFact& Fact)
	{
		TArray<FString> Layers;
		for (const ERTAreaBorderLayer Layer : { ERTAreaBorderLayer::Base, ERTAreaBorderLayer::Cells, ERTAreaBorderLayer::Cursor })
		{
			if (Fact.Instances.ContainsByPredicate([Layer](const FRTAreaBorderInstance& Instance) { return Instance.Layer == Layer; }))
			{
				Layers.Add(RTAreaBorderPlates::LayerText(Layer));
			}
		}
		return Layers.IsEmpty() ? FString(TEXT("-")) : FString::Join(Layers, TEXT("+"));
	}

	/** Che cosa si vede, dalle maschere delle istanze: quante celle hanno lati luminosi, quante lati sottili, se sono tratteggiati. */
	FString PlateShapeText(const FRTPlateAreaFact& Fact)
	{
		int32 Glow = 0;
		int32 Thin = 0;
		int32 AllSix = 0;
		bool bDashed = false;
		for (const FRTAreaBorderInstance& Instance : Fact.Instances)
		{
			Glow += Instance.GlowMask != 0 ? 1 : 0;
			Thin += Instance.ThinMask != 0 ? 1 : 0;
			AllSix += Instance.GlowMask == 63 ? 1 : 0;
			bDashed = bDashed || Instance.bDashed;
		}
		const int32 Cells = Fact.bCellsKnown ? Fact.Reported.Num() : Fact.Requested.Num();
		const TCHAR* Dashes = bDashed ? TEXT(" TRATTEGGIATO") : TEXT("");

		if (Glow == 0 && Thin == 0)
		{
			return TEXT("nessun lato acceso");
		}
		if (Glow > 0 && Thin == 0 && Cells == 1 && AllSix == 1)
		{
			return FString::Printf(TEXT("esagono a SEI lati luminosi%s"), Dashes);
		}
		if (Glow > 0 && Thin == 0)
		{
			return Glow < Cells
				? FString::Printf(TEXT("perimetro luminoso%s: lati accesi su %d/%d celle, l'interno resta vuoto"), Dashes, Glow, Cells)
				: FString::Printf(TEXT("lati luminosi%s su tutte le %d celle"), Dashes, Cells);
		}
		if (Glow > 0)
		{
			return FString::Printf(TEXT("perimetro luminoso%s (lati accesi su %d/%d celle) e bordo sottile su %d/%d celle"), Dashes, Glow, Cells, Thin, Cells);
		}
		return FString::Printf(TEXT("bordo sottile di cella, su %d/%d celle"), Thin, Cells);
	}

	/** Quanti lati fra una cella di `From` e una di `To` le istanze di `From` accendono luminosi. */
	int32 PlateSeamSidesLitBy(const FRTPlateAreaFact& From, const FRTPlateAreaFact& To)
	{
		int32 Lit = 0;
		for (const FRTAreaBorderInstance& Instance : From.Instances)
		{
			for (const ERTHexDirection Direction : { ERTHexDirection::E, ERTHexDirection::NE, ERTHexDirection::NW, ERTHexDirection::W,
				ERTHexDirection::SW, ERTHexDirection::SE })
			{
				const bool bLit = (Instance.GlowMask & URTAreaEdgeLibrary::EdgeBit(Direction)) != 0;
				Lit += bLit && To.Reported.Contains(URTHexLibrary::Neighbor(Instance.Cell, Direction)) ? 1 : 0;
			}
		}
		return Lit;
	}

	/** Quanti lati separano le celle di `A` da quelle di `B`. */
	int32 PlateSeamSides(const FRTPlateAreaFact& A, const FRTPlateAreaFact& B)
	{
		int32 Sides = 0;
		for (const FRTCellId& Cell : A.Reported)
		{
			for (const FRTCellId& Neighbor : URTHexLibrary::Neighbors(Cell))
			{
				Sides += B.Reported.Contains(Neighbor) ? 1 : 0;
			}
		}
		return Sides;
	}

	/**
	 * I confini fra le fasce del ventaglio (#4199): per ogni coppia di fasce che si toccano, quanti lati le separano e quanti ne accendono
	 * le istanze mostrate di ciascuna. Il compositore da' un lato in comune a una sola delle due: qui si legge a quale, dalle istanze, e non
	 * lo si ricalcola. Vuoto se il ventaglio ha meno di due fasce che si toccano.
	 */
	FString PlateBandSeamsText(const FRTPlateBoardFacts& Facts)
	{
		TArray<const FRTPlateAreaFact*> Bands;
		for (const FRTPlateAreaFact& Area : Facts.Areas)
		{
			if (Area.Band.IsSet())
			{
				Bands.Add(&Area);
			}
		}
		FString Out;
		for (int32 I = 0; I < Bands.Num(); ++I)
		{
			for (int32 J = I + 1; J < Bands.Num(); ++J)
			{
				const int32 Shared = PlateSeamSides(*Bands[I], *Bands[J]);
				if (Shared == 0)
				{
					continue;
				}
				Out += FString::Printf(TEXT("  - fra %s e %s: %d lati in comune; ne accendono %d le celle di %s e %d quelle di %s\n"),
					*Bands[I]->Label, *Bands[J]->Label, Shared, PlateSeamSidesLitBy(*Bands[I], *Bands[J]), *Bands[I]->Label,
					PlateSeamSidesLitBy(*Bands[J], *Bands[I]), *Bands[J]->Label);
			}
		}
		return Out;
	}

	/**
	 * L'area sotto il cursore (#3512): che cosa la board ne tiene oltre alle celle (la certezza), di chi sono l'origine e la mira se ci sono,
	 * e il segno del rifiuto, che e' dell'HUD. Vuoto se la tavola non ha un'area sotto il cursore.
	 */
	FString PlateHoverAreaText(const FRTPlateScene& Scene, const FRTPlateBoardFacts& Facts)
	{
		if (Scene.HoverHit.IsEmpty() && Facts.Hover.Hit.IsEmpty())
		{
			return FString();
		}
		const bool bOrigin = Facts.Areas.ContainsByPredicate(
			[](const FRTPlateAreaFact& Area) { return Area.Meaning == ERTOverlayMeaning::AttackOriginAim; });
		FString Out = TEXT("\nArea sotto il cursore (#3512): un dato suo della board (`SetPreviewHoverHit`), con le sue righe nelle aree qui sopra.\n");
		Out += FString::Printf(TEXT("  - certezza %s: la board la tiene, ma la composizione delle aree a bordo oggi non la legge, e l'immagine non cambia.\n"),
			*UEnum::GetValueAsString(Facts.Hover.Certainty));
		Out += bOrigin
			? TEXT("  - l'origine e la mira sulla board sono dell'azione dichiarata: l'area sotto il cursore non ne ha, il suo bersaglio non e' dichiarato.\n")
			: TEXT("  - nessun marcatore dell'origine e nessuna linea di mira: il bersaglio sotto il cursore non e' dichiarato, e la board non ne porta.\n");
		Out += TEXT("  - il segno del bersaglio rifiutato (il cerchio barrato con la parola del motivo, accanto al cursore) e' dell'HUD: il banco non disegna\n");
		Out += TEXT("    l'HUD e non lo mostra. In questa tavola il click accetterebbe il bersaglio, e nel gioco il segno tacerebbe (`RTTargetRefusalBadge::ShowsFor`).\n");
		return Out;
	}

	/**
	 * Le celle che l'area dichiarata e quella sotto il cursore hanno in comune (#3512, `N3`): che cosa si guarda, in una frase, e cella per
	 * cella che cosa la regola della contesa attende e che cosa la board mostra. Vuoto se le due aree non hanno celle in comune.
	 */
	FString PlateSharedCellsText(const FRTPlateBoardFacts& Facts)
	{
		if (Facts.Hover.Shared.IsEmpty())
		{
			return FString();
		}
		TArray<FRTCellId> SharedCells;
		for (const FRTPlateSharedCellFact& Shared : Facts.Hover.Shared)
		{
			SharedCells.Add(Shared.Cell);
		}
		FString Out = FString::Printf(TEXT("\nChe cosa si guarda: l'area dell'azione dichiarata, sulle celle %s, e quella dell'azione armata sotto il cursore, sulle\n")
			TEXT("celle %s, stanno insieme sulla board e hanno in comune le celle %s.\n"),
			*PlateCellsText(Facts.Hover.DeclaredHit), *PlateCellsText(Facts.Hover.Hit), *PlateCellsText(SharedCells));
		Out += TEXT("Celle in comune, dalle istanze mostrate negli strati delle due aree. La regola della contesa ne vuole una per cella: la vince la priorita'\n");
		Out += TEXT("della palette piu' alta (il fuoco amico batte l'attacco) e, a pari priorita', lo slot che viene prima, cioe' la dichiarata:\n");
		for (const FRTPlateSharedCellFact& Shared : Facts.Hover.Shared)
		{
			TArray<FString> Shown;
			for (const FRTAreaBorderInstance& Instance : Shared.Shown)
			{
				Shown.Add(PlateHexText(RTAreaBorderPlates::InstanceColor(Instance)));
			}
			const auto Role = [](const ERTOverlayMeaning Meaning) { return Meaning == ERTOverlayMeaning::FriendlyFire ? TEXT("alleata") : TEXT("colpita"); };
			Out += FString::Printf(TEXT("  - %s: %s per la dichiarata, %s per quella sotto il cursore; la regola la da' %s (%s, %s); la board vi mostra %s%s\n"),
				*PlateCellTextLocal(Shared.Cell), Role(Shared.Declared), Role(Shared.Hover),
				Shared.bDeclaredWins ? TEXT("alla dichiarata") : TEXT("all'area sotto il cursore"),
				*UEnum::GetValueAsString(Shared.bDeclaredWins ? Shared.Declared : Shared.Hover), *PlateHexText(Shared.Expected),
				Shown.IsEmpty() ? TEXT("NESSUNA ISTANZA") : *FString::Join(Shown, TEXT(" ")),
				Shared.Declared == Shared.Hover ? TEXT(": il colore e' lo stesso nelle due aree, e l'istanza non dice di quale delle due sia la cella") : TEXT(""));
		}
		return Out;
	}
}

FString RTAreaBorderPlates::CellText(const FRTCellId& Cell)
{
	return PlateCellTextLocal(Cell);
}

FString RTAreaBorderPlates::Describe(const FRTPlateScene& Scene, const FRTPlateBoardFacts& Facts, const bool bGameLook)
{
	FString Out;
	Out += FString::Printf(TEXT("Tavola %s: %s\n"), *Scene.Id, *Scene.Title);
	Out += TEXT("Banco di resa senza finestra (RTAreaBorderPlates). NON e' la PIE: niente HUD, niente camera di gioco, luci di prova,\n");
	Out += TEXT("unita' finte (cilindri), nessuna linea del velo. Le celle sono (q,r) sul piano 0 e (q,r,Lk) sul piano k.\n");
	if (Scene.IsControl())
	{
		Out += TEXT("CONTROLLO DEL BANCO, NON UNA TAVOLA DEL GIOCO: istanze posate a mano nelle due famiglie, senza il presentatore ne' la\n");
		Out += TEXT("composizione. Un'immagine perfetta qui non dice come disegna il gioco: dice solo che le famiglie disegnano.\n");
	}
	Out += FString::Printf(TEXT("Mappa: %s.\n"), Scene.bTwoLayers
		? *FString::Printf(TEXT("esagono pieno di raggio %d sul piano 0 e un mezzanino di raggio %d attorno a %s sul piano 1"),
			Scene.MapRadius, RTAreaBorderPlates::MezzanineRadius, *PlateCellTextLocal(RTAreaBorderPlates::MezzanineCenter))
		: *FString::Printf(TEXT("esagono pieno di raggio %d, un solo piano"), Scene.MapRadius));
	if (!Facts.Walls.IsEmpty())
	{
		Out += FString::Printf(TEXT("Pannelli di bordo (muri e coperture), letti dall'asset della mappa; l'attore ne ha posato %d (famiglia EdgeFeatures):\n"), Facts.PanelInstances);
		for (const FRTPlateWallFact& Wall : Facts.Walls)
		{
			Out += FString::Printf(TEXT("  - cella %s, lato %s, verso %s: copertura %s; perimetro di: %s; %s\n"), *PlateCellTextLocal(Wall.Cell),
				*UEnum::GetValueAsString(Wall.Edge), *PlateCellTextLocal(Wall.Toward), Wall.Type == ERTHexCoverType::High ? TEXT("ALTA") : TEXT("BASSA"),
				*PlateWallAreaText(Wall, Facts), *PlateWallFacingText(Wall));
		}
		Out += TEXT("  Il pannello sta centrato sul lato della cella, lo stesso su cui corre la riga luminosa del perimetro dell'area. Il banco non lo sposta e non\n");
		Out += TEXT("  corregge la resa: la fa vedere. I lati del perimetro che non sono elencati qui non hanno pannello.\n");
	}
	Out += FString::Printf(TEXT("Tasto \"mostra ogni bordo\" (Maiusc sinistro): %s.\n"), Scene.bAllBorders ? TEXT("TENUTO") : TEXT("rilasciato"));
	if (Scene.bVeil)
	{
		Out += FString::Printf(TEXT("Velo: la squadra vede le celle a sinistra (%s), e ricorda tutta la mappa. Attesa: griglia spenta sulle celle in\n"),
			*RTAreaBorderPlates::VeilRuleText());
		Out += TEXT("vista e accesa sulle ricordate, senza il tasto; ovunque col tasto.\n");
	}
	else
	{
		Out += TEXT("Velo: nessuno (board senza velo). Attesa: griglia accesa ovunque.\n");
	}

	if (!Scene.GameState.IsEmpty())
	{
		Out += TEXT("\n");
		Out += Scene.GameState;
		Out += TEXT("\n");
	}

	if (!Facts.Mismatches.IsEmpty())
	{
		Out += TEXT("\nATTENZIONE: cio' che la tavola ha richiesto e cio' che la board riporta NON coincidono:\n");
		for (const FString& Mismatch : Facts.Mismatches)
		{
			Out += FString::Printf(TEXT("  - %s\n"), *Mismatch);
		}
	}

	Out += TEXT("\nAree sulla board (celle riportate dall'attore; famiglia, strato e lati dalle istanze che le due famiglie mostrano):\n");
	for (const FRTPlateAreaFact& Fact : Facts.Areas)
	{
		// Un'istanza a mano non ha un significato di pianificazione: il colore e' quello scritto a mano, e il significato non va nominato.
		const FString MeaningText = Scene.IsControl() ? FString(TEXT("colore scelto a mano")) : UEnum::GetValueAsString(Fact.Meaning);
		Out += FString::Printf(TEXT("  - %s [%s, %s]: %s; strato %s; %s\n"), *Fact.Label, *MeaningText,
			*PlateHexText(Fact.Color), *PlateFamilyText(Fact), *PlateLayerListText(Fact), *PlateShapeText(Fact));

		if (Fact.Meaning == ERTOverlayMeaning::Vision && Scene.bEnemyArc && Fact.Label.StartsWith(TEXT("arco")))
		{
			// Le celle dell'arco le calcola la libreria del gioco: qui si dice da dove, non si elencano.
			Out += FString::Printf(TEXT("      colore dato dal presenter del velo; nemico su %s, rivolto a %s, vede fino a %d celle; l'arco tocca %d celle\n"),
				*PlateCellTextLocal(Scene.EnemyCell), *UEnum::GetValueAsString(Scene.EnemyFacing), Scene.EnemyVisionRange, Fact.Reported.Num());
		}
		else if (Fact.bCellsKnown)
		{
			Out += FString::Printf(TEXT("      %s\n"), *PlateCellsText(Fact.Reported));
		}
		else
		{
			Out += FString::Printf(TEXT("      %s (la board dice solo quante: %d)\n"), *PlateCellsText(Fact.Requested), Fact.Reported.Num());
		}

		if (Fact.Meaning == ERTOverlayMeaning::AttackOriginAim && Fact.Instances.ContainsByPredicate(
				[](const FRTAreaBorderInstance& Instance) { return Instance.bFront; }))
		{
			// Il segno e' nella famiglia che non ha il test di profondita': dove un'unita' sta sulla sua cella l'alone interno si vede sopra
			// la base del cilindro. E' il disegno del gioco; senza questa riga un lettore lo scambierebbe per un difetto del banco.
			const FRTPlateUnit* Standing = Scene.Units.FindByPredicate(
				[&Fact](const FRTPlateUnit& Unit) { return Fact.Reported.Contains(Unit.Cell); });
			Out += FString::Printf(TEXT("      disegnata attraverso le unita': l'alone interno dell'esagono si vede sopra la base dell'unita' che sta sulla sua cella (%s);\n"),
				Standing ? RTAreaBorderPlates::UnitKindText(Standing->Kind) : TEXT("qui nessuna"));
			Out += TEXT("      e' cosi' che il gioco disegna questo segno, non un artefatto del banco.\n");
		}
	}

	const FString Seams = PlateBandSeamsText(Facts);
	if (!Seams.IsEmpty())
	{
		Out += TEXT("\nConfini fra le fasce del ventaglio, dai lati luminosi delle istanze mostrate (quale delle due fasce accende i lati che le dividono):\n");
		Out += Seams;
	}

	Out += PlateHoverAreaText(Scene, Facts);
	Out += PlateSharedCellsText(Facts);

	if (!Facts.Unclaimed.IsEmpty())
	{
		TArray<FRTCellId> Cells;
		for (const FRTAreaBorderInstance& Instance : Facts.Unclaimed)
		{
			Cells.AddUnique(Instance.Cell);
		}
		Out += FString::Printf(TEXT("\nATTENZIONE: istanze mostrate che nessuna area della tavola spiega: %d, sulle celle %s\n"),
			Facts.Unclaimed.Num(), *PlateCellsText(Cells));
	}

	// Le linee non sono istanze di bordo: le emette il Tick dell'attore nel line batcher del mondo, e il colore della scena prima del
	// post-processo non le contiene. Il testo dice quali sono impostate e se questa immagine le mostra.
	TArray<FString> Lines;
	if (!Scene.Path.IsEmpty())
	{
		Lines.Add(FString::Printf(TEXT("la polilinea del percorso, per i centri delle %d celle del percorso"), Scene.Path.Num()));
	}
	if (Scene.bAttack)
	{
		Lines.Add(FString::Printf(TEXT("la linea di mira, da %s a %s"), *PlateCellTextLocal(Scene.AttackOrigin), *PlateCellTextLocal(Scene.AttackAim)));
	}
	if (Scene.bSightBlock)
	{
		Lines.Add(FString::Printf(TEXT("la linea del tiro, da %s fino a %s, dove si ferma"), *PlateCellTextLocal(Scene.SightFrom),
			*PlateCellTextLocal(Scene.SightBlockedAt)));
	}
	if (!Lines.IsEmpty())
	{
		Out += TEXT("\nLinee impostate sulla board (le emette il Tick dell'attore, non sono istanze di bordo):\n");
		for (const FString& Line : Lines)
		{
			Out += FString::Printf(TEXT("  - %s\n"), *Line);
		}
		Out += bGameLook
			? TEXT("  In questo aspetto (-GameLook) le linee compaiono nell'immagine; il banco non le verifica a pixel.\n")
			: TEXT("  In questo aspetto (neutro) le linee NON compaiono nell'immagine: i line batcher non entrano nella cattura del colore della\n  scena. Non vuol dire che il gioco non le disegni. Per vederle rilancia il banco con -GameLook.\n");
	}

	if (Scene.bVeil)
	{
		Out += TEXT("\nCelle in vista:\n  ");
		Out += PlateCellsText(Scene.Visible);
		Out += TEXT("\nCelle ricordate: tutta la mappa, quelle in vista comprese; quelle a destra si leggono solo come ricordo.\n");
	}

	Out += TEXT("\nUnita' finte (cilindri):\n");
	for (const FRTPlateUnit& Unit : Scene.Units)
	{
		if (Unit.bOnSide)
		{
			Out += FString::Printf(TEXT("  - %s a cavallo del lato fra %s e %s (posa del banco, non del gioco: il corpo attraversa la riga del perimetro che corre li')\n"),
				RTAreaBorderPlates::UnitKindText(Unit.Kind), *PlateCellTextLocal(Unit.Cell), *PlateCellTextLocal(Unit.SideToward));
			continue;
		}
		Out += FString::Printf(TEXT("  - %s su %s\n"), RTAreaBorderPlates::UnitKindText(Unit.Kind), *PlateCellTextLocal(Unit.Cell));
	}
	return Out;
}
