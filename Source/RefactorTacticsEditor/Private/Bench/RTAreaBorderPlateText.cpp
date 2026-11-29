#include "Bench/RTAreaBorderPlates.h"

#include "Map/Actor/RTOverlayArea.h"
#include "Map/Actor/RTOverlayPalette.h"
#include "Map/RTHexLibrary.h"

// Il testo accanto ai PNG: che cosa contiene la tavola, per significato e per cella, e che cosa dovrebbe vedersi.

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

	FString PlateColorText(const ERTOverlayMeaning Meaning)
	{
		const FColor Color = URTOverlayPalette::ColorFor(Meaning);
		return FString::Printf(TEXT("#%02X%02X%02X"), Color.R, Color.G, Color.B);
	}

	const TCHAR* PlateKindText(const ERTPlateUnitKind Kind)
	{
		switch (Kind)
		{
		case ERTPlateUnitKind::Friend:  return TEXT("alleata (blu)");
		case ERTPlateUnitKind::Enemy:   return TEXT("nemica (rossa)");
		case ERTPlateUnitKind::Neutral: return TEXT("neutra (grigia)");
		}
		return TEXT("?");
	}

	/** Una riga di descrizione: un'area, il suo significato e dove la tabella degli slot la disegna. */
	struct FPlateLine
	{
		const TCHAR* What;
		ERTOverlayMeaning Meaning;
		const TArray<FRTCellId>* Cells;
		const TCHAR* Expect;

		/** Le tre portate in hover stanno dietro alle unita' per scelta della tabella degli slot, non della palette. */
		bool bBehindByTable = false;
	};
}

FString RTAreaBorderPlates::CellText(const FRTCellId& Cell)
{
	return PlateCellTextLocal(Cell);
}

FColor RTAreaBorderPlates::EnemyArcColor()
{
	// Il rosso dei nemici che il presenter del velo da' a ogni arco (`URTKnowledgeVeilPresenter::PresentEnemyArcs`).
	return FLinearColor(1.00f, 0.20f, 0.15f).ToFColor(/*bSRGB=*/ true);
}

FString RTAreaBorderPlates::Describe(const FRTPlateScene& Scene)
{
	FString Out;
	Out += FString::Printf(TEXT("Tavola %s: %s\n"), *Scene.Id, *Scene.Title);
	Out += TEXT("Banco di resa senza finestra (RTAreaBorderPlates). NON e' la PIE: niente HUD, niente camera di gioco, luci di prova,\n");
	Out += TEXT("unita' finte (cilindri), nessuna linea del velo. Le celle sono (q,r) sul piano 0 e (q,r,Lk) sul piano k.\n");
	Out += FString::Printf(TEXT("Mappa: %s.\n"), Scene.bTwoLayers
		? TEXT("esagono pieno di raggio 5 sul piano 0 e un mezzanino di raggio 2 attorno a (1,-1) sul piano 1")
		: TEXT("esagono pieno di raggio 5, un solo piano"));
	Out += FString::Printf(TEXT("Tasto \"mostra ogni bordo\" (Maiusc sinistro): %s.\n"), Scene.bAllBorders ? TEXT("TENUTO") : TEXT("rilasciato"));
	if (Scene.bVeil)
	{
		Out += TEXT("Velo: la squadra vede le celle a sinistra (2q+r <= 0), e ricorda tutta la mappa. Attesa: griglia spenta sulle celle in\n");
		Out += TEXT("vista e accesa sulle ricordate, senza il tasto; ovunque col tasto.\n");
	}
	else
	{
		Out += TEXT("Velo: nessuno (board senza velo). Attesa: griglia accesa ovunque.\n");
	}

	Out += TEXT("\nAree impostate (significato, colore della palette, famiglia attesa, che cosa deve vedersi):\n");
	const FPlateLine Lines[] = {
		{ TEXT("raggiungibili"), ERTOverlayMeaning::Movement, &Scene.Reachable, TEXT("bordo luminoso sul perimetro, interno vuoto") },
		{ TEXT("oltre il residuo"), ERTOverlayMeaning::MovementOverBudget, &Scene.OverBudget, TEXT("bordo luminoso sul perimetro, interno vuoto") },
		{ TEXT("portata armata"), ERTOverlayMeaning::AbilityRange, &Scene.Range, TEXT("bordo luminoso sul perimetro, interno vuoto") },
		{ TEXT("fuoco, movimento normale"), ERTOverlayMeaning::Movement, &Scene.FocusNormal, TEXT("bordo luminoso TRATTEGGIATO sul perimetro") },
		{ TEXT("fuoco, solo correndo"), ERTOverlayMeaning::Movement, &Scene.FocusRunOnly, TEXT("bordo luminoso TRATTEGGIATO sul perimetro") },
		{ TEXT("portata libera"), ERTOverlayMeaning::AbilityRange, &Scene.SkillFree, TEXT("bordo luminoso sul perimetro"), true },
		{ TEXT("portata bloccata"), ERTOverlayMeaning::AbilityRangeBlocked, &Scene.SkillBlocked, TEXT("bordo luminoso sul perimetro"), true },
		{ TEXT("portata senza verdetto"), ERTOverlayMeaning::AbilityRangeUnverdicted, &Scene.SkillUnverdicted, TEXT("bordo luminoso TRATTEGGIATO sul perimetro"), true },
		{ TEXT("colpite"), ERTOverlayMeaning::Attack, &Scene.Hit, TEXT("perimetro luminoso E bordo sottile di ogni cella") },
		{ TEXT("alleate nell'area colpita"), ERTOverlayMeaning::FriendlyFire, &Scene.HitAllies, TEXT("perimetro luminoso E bordo sottile") },
		{ TEXT("percorso (celle)"), ERTOverlayMeaning::PathTrace, &Scene.Path, TEXT("bordo sottile di cella; la polilinea e' una linea") },
	};
	for (const FPlateLine& Line : Lines)
	{
		if (Line.Cells->Num() == 0)
		{
			continue;
		}
		const bool bFront = URTOverlayPalette::DrawsThroughUnits(Line.Meaning) && !Line.bBehindByTable;
		Out += FString::Printf(TEXT("  - %s [%s, %s, %s]: %s\n      %s\n"), Line.What, *UEnum::GetValueAsString(Line.Meaning),
			*PlateColorText(Line.Meaning), bFront ? TEXT("davanti alle unita'") : TEXT("dietro le unita'"), Line.Expect,
			*PlateCellsText(*Line.Cells));
	}
	if (Scene.bAttack)
	{
		Out += FString::Printf(TEXT("  - origine dell'attacco [AttackOriginAim, %s, davanti alle unita']: esagono a SEI lati luminosi\n      %s, mira verso %s (linea)\n"),
			*PlateColorText(ERTOverlayMeaning::AttackOriginAim), *RTAreaBorderPlates::CellText(Scene.AttackOrigin), *RTAreaBorderPlates::CellText(Scene.AttackAim));
	}
	if (Scene.bSightBlock)
	{
		Out += FString::Printf(TEXT("  - cella che blocca il tiro [Vision, %s, davanti alle unita']: bordo sottile di cella, e la linea si ferma li'\n      da %s a %s\n"),
			*PlateColorText(ERTOverlayMeaning::Vision), *RTAreaBorderPlates::CellText(Scene.SightFrom), *RTAreaBorderPlates::CellText(Scene.SightBlockedAt));
	}
	if (Scene.bHover)
	{
		Out += FString::Printf(TEXT("  - cursore [Hover, %s, davanti alle unita']: bordo sottile di cella, BIANCO\n      %s\n"),
			*PlateColorText(ERTOverlayMeaning::Hover), *RTAreaBorderPlates::CellText(Scene.Hover));
	}
	if (Scene.bEnemyArc)
	{
		const FColor ArcColor = RTAreaBorderPlates::EnemyArcColor();
		Out += FString::Printf(TEXT("  - arco di vista del nemico [rosso dei nemici #%02X%02X%02X, davanti alle unita']: bordo luminoso, e la cella del nemico a sei lati\n      nemico su %s, rivolto a %s, vede fino a %d celle\n"),
			ArcColor.R, ArcColor.G, ArcColor.B, *RTAreaBorderPlates::CellText(Scene.EnemyCell), *UEnum::GetValueAsString(Scene.EnemyFacing),
			Scene.EnemyVisionRange);
	}

	if (Scene.bProbeFamilies)
	{
		Out += TEXT("  - istanze a mano (senza presentatore ne' composizione): (-2,0) rosso, sei lati luminosi, dietro le unita'; (0,0) verde, sei lati\n");
		Out += TEXT("    sottili, dietro; (2,0) blu, luminosi e sottili, davanti, sotto un'unita'.\n");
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
		Out += FString::Printf(TEXT("  - %s su %s\n"), PlateKindText(Unit.Kind), *RTAreaBorderPlates::CellText(Unit.Cell));
	}
	return Out;
}
