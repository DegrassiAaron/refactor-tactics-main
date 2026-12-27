#include "Map/Vision/RTHexLosConsole.h"

#include "HAL/IConsoleManager.h"
#include "Map/RTCellId.h"
#include "Map/Actor/RTHexMapActor.h"
#include "Map/RTHexMapAsset.h"
#include "Map/Vision/RTHexVisionLibrary.h"

/**
 * `rt.Debug.Los <fromQ> <fromR> <toQ> <toR> [layer]` — **perche'** una linea di tiro e' bloccata.
 *
 * Perche' esiste: la LOS decide nel bot, nel combattimento, nei criteri d'arena e nella percezione, e senza
 * questo comando l'unico modo di sapere *perche'* un tiro non passa sarebbe leggere il codice. `#1712`.
 *
 * ─────────────────────────────────────────────────────────────────────────────────────────────────────
 * 🔴 **STAMPA, e non disegna.** Il comando dice *perche'* una linea qualunque non passa. In pianificazione,
 * quando il tiro verso il bersaglio e' interrotto, `ARTHexMapActor::DrawPlanningPreview` disegna dove la linea
 * si ferma, nel colore `ERTOverlayMeaning::Vision` (`#2742`). La scelta, col costo dell'alternativa scartata,
 * sta in `#1712`.
 *
 * Si stampa come fanno `DrawPaths`, `DrawCover` e `DrawResolution` — e come dichiara, col suo debito, il
 * paragrafo «Conseguenza dichiarata» in testa ai comandi d'ispezione di `RTDebugConsole.cpp`: il debito
 * appartiene a **#80** e resta suo. Il nome dice `Los` e non `DrawVision` apposta: **non promette un disegno
 * che non c'e'**, che e' la meta' del difetto registrato in quell'avviso.
 *
 * ─────────────────────────────────────────────────────────────────────────────────────────────────────
 * 🏠 **Vive in `Map/` e non in `Debug/`**, accanto al proprio produttore. E' il precedente che l'intestazione di
 * `RTDebugConsole.cpp` dichiara: `rt.Debug.DrawCells` sta in `Map/Actor/RTHexOverlayConsole.cpp`,
 * `rt.Debug.Pacing` in `Turn/Pacing/RTPacingConsole.cpp`. Il namespace e' comune, il dominio decide il file.
 *
 * ⛔ **Sola lettura**: nessuna scrittura di stato, nessun targeting, nessun `Tick`. La regola sta nel paragrafo
 * «Sola lettura» in testa a `RTDebugConsole.cpp` — *«Uno strumento d'ispezione che muove cio' che ispeziona
 * produce sessioni di debug che non si possono confrontare fra loro»*.
 */

TArray<FString> URTHexLosConsoleLibrary::DescribeVerdict(const FRTLineOfSightResult& Result,
	const FRTCellId& From, const FRTCellId& To)
{
	TArray<FString> Lines;

	// ⚠️ **Il layer, per primo e sempre.** `HasLineOfSight` non lo guarda: la linea resta su quello del
	// tiratore. Dirlo in coda, o solo quando i due differiscono, lascerebbe la lettura ambigua proprio nel
	// caso in cui e' piu' facile sbagliarsi — una mappa multilivello.
	Lines.Add(FString::Printf(
		TEXT("[RT] LOS (q=%d,r=%d) -> (q=%d,r=%d) — ragionata sul layer %d, quello del TIRATORE."),
		From.X, From.Y, To.X, To.Y, From.Layer));

	if (To.Layer != From.Layer)
	{
		Lines.Add(FString::Printf(
			TEXT("     ⚠️ il bersaglio sta sul layer %d: la linea NON ci sale, ed e' la regola d'elevazione."),
			To.Layer));
	}

	if (Result.IsClear())
	{
		Lines.Add(TEXT("     libera: nessun blocco lungo la linea."));
		return Lines;
	}

	// 🔴 Le QUATTRO cause si nominano tutte, `InteriorGeometry` compresa (`#1830`). Un `default:` che
	// tacesse sulla causa nuova e' il difetto che `RTHexLos::Describe` ha gia' dovuto correggere una volta,
	// scrivendo `unavailable` proprio dove serviva un nome.
	switch (Result.Block)
	{
	case ERTLineOfSightBlock::EdgeBlocker:
		// Il bordo ATTRAVERSATO, quindi due celle: la copertura alta e' una proprieta' *fra* di esse, e
		// conta anche sul primo e sull'ultimo passo — un muro addossato al bersaglio lo copre.
		Lines.Add(FString::Printf(
			TEXT("     BLOCCATA da una copertura sul BORDO fra (q=%d,r=%d,L%d) e (q=%d,r=%d,L%d), passo %d."),
			Result.BlockedFrom.X, Result.BlockedFrom.Y, Result.BlockedFrom.Layer,
			Result.BlockedAt.X, Result.BlockedAt.Y, Result.BlockedAt.Layer, Result.StepIndex));
		break;

	case ERTLineOfSightBlock::CellBlocker:
		// La CELLA, quindi una sola: `bBlocksLineOfSight`, con gli estremi esclusi — tiratore e bersaglio
		// non si oscurano da soli.
		Lines.Add(FString::Printf(
			TEXT("     BLOCCATA dalla CELLA (q=%d,r=%d,L%d), passo %d — `bBlocksLineOfSight`."),
			Result.BlockedAt.X, Result.BlockedAt.Y, Result.BlockedAt.Layer, Result.StepIndex));
		break;

	case ERTLineOfSightBlock::InteriorGeometry:
		// ⚠️ Nomina UNA cella e non due: il segmento sta *dentro*, non *fra*. E non nomina il muro — chi
		// vuole sapere quale segmento e' stato lo chiede a `URTHexOcclusionLibrary`, che ne e' l'autorita'.
		// E' la stessa disciplina con cui `EdgeBlocker` non distingue la copertura alta dalla porta chiusa.
		Lines.Add(FString::Printf(
			TEXT("     BLOCCATA dalla GEOMETRIA INTERNA di (q=%d,r=%d,L%d), passo %d — quale muro lo dice `rt.Debug.DumpCellPlacement`."),
			Result.BlockedAt.X, Result.BlockedAt.Y, Result.BlockedAt.Layer, Result.StepIndex));
		break;

	default:
		// Irraggiungibile finche' l'enum non cresce, e serve a dirlo quando crescera': meglio un nome
		// mancante dichiarato che una causa nuova resa come «bloccata» e basta.
		Lines.Add(FString::Printf(
			TEXT("     BLOCCATA da una causa senza nome in questo comando (valore %d): aggiungila qui."),
			static_cast<int32>(Result.Block)));
		break;
	}

	return Lines;
}

namespace
{
	void RTDebugLosCommand(const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
	{
		if (!World)
		{
			Ar.Log(TEXT("[RT] Nessun mondo attivo."));
			return;
		}
		if (Args.Num() < 4)
		{
			Ar.Log(TEXT("[RT] Uso: rt.Debug.Los <fromQ> <fromR> <toQ> <toR> [layer]"));
			return;
		}

		ARTHexMapActor* HexMap = ARTHexMapActor::FindInWorld(World);
		const URTHexMapAsset* Map = HexMap ? HexMap->MapAsset : nullptr;
		if (!Map)
		{
			Ar.Log(TEXT("[RT] Nessuna mappa esagonale nel livello."));
			return;
		}

		// Il layer e' opzionale e vale per ENTRAMBE le celle: chiedere una linea fra due layer diversi
		// significherebbe chiedere una cosa che `HasLineOfSight` non calcola, e il comando non deve
		// suggerire che sia possibile. Chi vuole quel caso lo scrive nei due argomenti e legge l'avviso.
		const int32 Layer = (Args.Num() >= 5) ? FCString::Atoi(*Args[4]) : 0;
		const FRTCellId From(FCString::Atoi(*Args[0]), FCString::Atoi(*Args[1]), Layer);
		const FRTCellId To(FCString::Atoi(*Args[2]), FCString::Atoi(*Args[3]), Layer);

		// ⛔ Si CONSUMA la primitiva canonica: nessuna seconda LOS, nessuna riesecuzione della query. E' il
		// primo criterio del DoD di `#1712`, e la ragione per cui questo comando non puo' divergere da cio'
		// che il gioco crede — `HasLineOfSight` delega a `DescribeLineOfSight`, quindi la fonte e' una sola.
		const FRTLineOfSightResult Result = URTHexVisionLibrary::DescribeLineOfSight(Map, From, To);

		for (const FString& Line : URTHexLosConsoleLibrary::DescribeVerdict(Result, From, To))
		{
			Ar.Log(*Line);
		}
	}
}

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GRTDebugLos(
	TEXT("rt.Debug.Los"),
	TEXT("rt.Debug.Los <fromQ> <fromR> <toQ> <toR> [layer] — perche' una linea di tiro e' bloccata. Stampa, non disegna."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(&RTDebugLosCommand));
