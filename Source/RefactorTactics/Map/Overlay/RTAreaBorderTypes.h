#pragma once

#include "CoreMinimal.h"
#include "Map/Actor/RTOverlayArea.h"
#include "Map/RTCellId.h"
#include "Misc/Optional.h"
#include "Perception/Veil/RTVisibilityBorder.h"
#include "Templates/Function.h"

/**
 * Una cella di un'area e i suoi lati ACCESI, come maschera di bit.
 *
 * Il bit `i` della maschera e' il lato `URTHexLibrary::EdgeIndexForDirection(D)`: la numerazione GEOMETRICA dei
 * bordi (il lato `k` ha il punto medio a `60k` gradi), non il valore dell'enum `ERTHexDirection`. Le due
 * numerazioni coincidono solo su `E` e `W` (#712): chi costruisce o legge una maschera passa dal ponte, mai da un
 * `static_cast`.
 *
 * Tipo semplice e senza `USTRUCT`: lo scambiano solo funzioni C++ pure, come gli altri tipi di questo file.
 */
struct FRTAreaEdgeCell
{
	FRTCellId Cell;

	/** Lati accesi: bit `EdgeIndexForDirection(D)`. Sei bit significativi, `63` e' la cella con tutti i lati. */
	uint8 Mask = 0;
};

/**
 * Come una richiesta disegna le sue celle.
 *
 * Il modo non dice DOVE (lo dice lo strato) ne' QUANTO e' importante (lo dice la palette): dice solo quali lati di
 * ogni cella si accendono.
 */
enum class ERTAreaBorderMode : uint8
{
	/** Solo il perimetro dell'area. I lati sottili di ogni cella compaiono solo col tasto "mostra ogni cella". */
	Perimeter,
	/** Ogni cella coi suoi sei lati sottili, senza lati luminosi: il cursore, le celle del percorso e la cella che blocca il tiro. */
	EveryCell,
	/** Il perimetro luminoso e, in piu', i lati sottili di ogni cella. */
	PerimeterAndCells
};

/**
 * Lo STRATO in cui una richiesta si disegna, a quota crescente. Due richieste in strati diversi non si cancellano
 * a vicenda: il cursore sta sopra la cella colpita e non la fa sparire.
 *
 * `Cursor` e' lo strato dei segni di UNA cella che un'area non deve cancellare: il cursore e l'origine dell'attacco, che sta
 * dentro l'area colpita e deve restare leggibile come origine. Il nome e' quello del primo che ci e' arrivato.
 *
 * Il valore e' l'ordine d'uscita della composizione (`Base` per primo) e l'indice dello strato nelle tabelle
 * interne: `Cursor` e' l'ultimo.
 */
enum class ERTAreaBorderLayer : uint8
{
	Base,
	Cells,
	Cursor
};

/**
 * Una richiesta di disegno: un'area e come farla vedere, oppure (con `Edges`) un tracciato di linee. Il modello
 * (`FRTOverlayArea`) non cambia: la richiesta lo avvolge e vi aggiunge solo cio' che riguarda la resa.
 */
struct FRTAreaBorderRequest
{
	FRTOverlayArea Area;
	ERTAreaBorderMode Mode = ERTAreaBorderMode::Perimeter;
	ERTAreaBorderLayer Layer = ERTAreaBorderLayer::Base;

	/** Lati luminosi tratteggiati. */
	bool bDashed = false;

	/**
	 * Se non vuoto, la richiesta e' un TRACCIATO DI LINEE (l'arco di vista) e non un'area: disegna questi lati e
	 * basta, una istanza per cella che ne ha almeno uno.
	 *  - Non contende le celle: non vince e non perde niente, e le sue istanze escono IN PIU' rispetto al
	 *    vincitore dello strato. Sulla stessa cella e nello stesso strato possono esserci l'istanza di un'area e
	 *    quella di un tracciato.
	 *  - `Area.Cells`, `Mode` e il tasto "mostra ogni cella" non contano: niente lati sottili. Resta `Area.Meaning`,
	 *    per il colore e la profondita'; `Layer`, `bDashed` e gli override valgono come per un'area.
	 *  - Non e' un'"altra area" per la regola del lato condiviso: non spegne il lato di nessun perimetro vicino.
	 */
	TArray<FRTExposedEdge> Edges;

	/** Se assente, il colore della palette per `Area.Meaning`. */
	TOptional<FColor> ColorOverride;

	/** Se assente, `URTOverlayPalette::DrawsThroughUnits(Area.Meaning)`. */
	TOptional<bool> FrontOverride;

	/**
	 * Uguali in OGNI campo, anche in quelli che oggi la composizione non legge (`Area.Source`, `Area.Certainty`): una
	 * richiesta che li cambia ricompone per niente, una che li ignorasse resterebbe ferma il giorno in cui contano.
	 * Chi aggiunge un campo lo aggiunge qui e al test per campo (`RTAreaBorderEqualityTests.cpp`).
	 *
	 * Severo sull'ORDINE: le stesse celle (o gli stessi lati) in un altro ordine sono una richiesta diversa. Costa al
	 * piu' una ricomposizione in piu', e la famiglia, se la lista d'uscita e' la stessa, non si riscrive; un confronto
	 * piu' largo potrebbe invece saltare una ricomposizione dovuta.
	 */
	bool operator==(const FRTAreaBorderRequest& Other) const
	{
		return Area.Cells == Other.Area.Cells && Area.Meaning == Other.Area.Meaning && Area.Source == Other.Area.Source
			&& Area.Certainty == Other.Area.Certainty && Mode == Other.Mode && Layer == Other.Layer
			&& bDashed == Other.bDashed && Edges == Other.Edges && ColorOverride == Other.ColorOverride
			&& FrontOverride == Other.FrontOverride;
	}
};

/**
 * Una cella pronta da posare: la sua uscita dalla composizione. Un'istanza con le due maschere a zero non esiste.
 */
struct FRTAreaBorderInstance
{
	FRTCellId Cell;

	/** Lineare: convertito dal colore sRGB della palette (o dal colore dato). */
	FLinearColor Color = FLinearColor::White;

	/** Lati luminosi: bit `EdgeIndexForDirection(D)`. */
	uint8 GlowMask = 0;

	/** Lati sottili: bit `EdgeIndexForDirection(D)`. */
	uint8 ThinMask = 0;

	/** I lati luminosi sono tratteggiati. */
	bool bDashed = false;

	ERTAreaBorderLayer Layer = ERTAreaBorderLayer::Base;

	/** Famiglia senza test di profondita': si vede attraverso le unita'. */
	bool bFront = false;

	/**
	 * Uguali in ogni campo, il colore ESATTO: due composizioni delle stesse richieste lo calcolano con le stesse chiamate
	 * alla palette, quindi una tolleranza nasconderebbe solo un colore cambiato davvero. Chi aggiunge un campo lo
	 * aggiunge qui e al test per campo (`RTAreaBorderEqualityTests.cpp`).
	 */
	bool operator==(const FRTAreaBorderInstance& Other) const
	{
		return Cell == Other.Cell && Color == Other.Color && GlowMask == Other.GlowMask && ThinMask == Other.ThinMask
			&& bDashed == Other.bDashed && Layer == Other.Layer && bFront == Other.bFront;
	}
};

/**
 * Le richieste che l'attore tiene, una per SLOT: ogni slot e' un significato di pianificazione che il disegno a bordo
 * mostra. Come si disegna ciascuno lo dice `RTAreaBorderSlots::RequestFor`.
 *
 * L'ordine dei valori e' l'ordine dell'array che `URTAreaBorderComposer::Compose` riceve, quindi lo spareggio della
 * contesa a parita' di priorita': chi aggiunge uno slot sceglie anche quale delle aree pari vince. `Count` chiude
 * l'enum e non e' uno slot.
 *
 * I primi sei sono le fasce del ventaglio (#4199), una per `ERTMoveBand` e nel suo ordine, dalla piu' interna alla piu' esterna:
 * a pari priorita' il lato che due fasce si dividono va alla piu' interna (`RTAreaBorderSlots::SlotForBand`).
 *
 * `HoverHit` e `HoverAllyHit` (#3512) sono le celle che l'azione armata colpirebbe sul bersaglio sotto il cursore: le righe di
 * `Hit` e `AllyHit`, subito dopo di loro. A pari significato vince quindi la cella del bersaglio dichiarato; il fuoco amico
 * vince comunque l'attacco, per priorita'.
 */
enum class ERTAreaBorderSlot : uint8
{
	ReachableSilent, Reachable, ReachableRun, ReachableChained, ReachableChainedAlt, OverBudget,
	FocusNormal, FocusRun, SkillFree, SkillBlocked, SkillUnverdicted, Range,
	PathCells, AttackOrigin, SightBlock, Hit, AllyHit, HoverHit, HoverAllyHit, EnemyArc, Hover, Count
};

/**
 * Trasformata di una cella alla quota dello strato; `false` se la mappa non ha quella cella. La da' chi conosce la
 * mappa (l'attore), e la famiglia la usa senza sapere niente della mappa.
 */
using FRTAreaBorderPoseFn = TFunction<bool(const FRTCellId&, ERTAreaBorderLayer, FTransform&)>;

/**
 * Cio' che il materiale dei lati e la componente che lo posa devono dire allo stesso modo: dove stanno i due
 * materiali e come sono disposti i dati per istanza. Solo header, perche' lo legge anche la ricetta del modulo
 * Editor (`RTHexAreaBorderMaterial`), che i materiali li costruisce.
 */
namespace RTAreaBorder
{
	inline constexpr TCHAR MaterialPath[]      = TEXT("/Game/RT/Core/Grid/M_HexAreaBorder.M_HexAreaBorder");
	inline constexpr TCHAR FrontMaterialPath[] = TEXT("/Game/RT/Core/Grid/M_HexAreaBorderFront.M_HexAreaBorderFront");
	inline constexpr int32 NumCustomDataFloats = 5;

	/** Il colore lineare: tre canali da questo. */
	inline constexpr int32 ColorChannel = 0;

	/** La maschera dei lati luminosi (`0..63`), piu' `DashedFlag` se sono tratteggiati. */
	inline constexpr int32 GlowMaskChannel = 3;

	/** La maschera dei lati sottili (`0..63`). */
	inline constexpr int32 ThinMaskChannel = 4;

	/** Sommato al canale dei lati luminosi: sono tratteggiati. E' il primo valore sopra i sei bit della maschera. */
	inline constexpr int32 DashedFlag = 64;

	// Il materiale usa `DashedFlag - 1` come maschera dei sei bit: il giorno che il valore cambia, la maschera si sposta con lui.
	static_assert(DashedFlag == (1 << 6), "DashedFlag e' il primo valore sopra i sei bit dei lati: il materiale lo legge come 1 << 6.");

	static_assert(ColorChannel + 3 == GlowMaskChannel && GlowMaskChannel + 1 == ThinMaskChannel
		&& ThinMaskChannel + 1 == NumCustomDataFloats, "cinque canali contigui: colore, lati luminosi, lati sottili");
}
