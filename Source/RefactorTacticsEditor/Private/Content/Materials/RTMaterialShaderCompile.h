// Compila le mappe di shader di un materiale come fa il cook, senza finestra e senza RHI (#4192, Ruling 16): la prova
// che l'HLSL di un nodo `Custom` di una ricetta (`D-229`) passa davvero dal compilatore di shader, non soltanto dal
// traduttore del grafo. Editor-only. Serve a ogni materiale a ricetta, non a uno solo.

#pragma once

#include "CoreMinimal.h"

class UMaterial;
enum EShaderPlatform : uint16;

namespace RTMaterialShaderCompile
{
	/**
	 * Il tetto di `Compile` se il chiamante non ne passa uno: 120 secondi.
	 *
	 * Misurato (Task 4b e 4c): la compilazione piu' lenta di un materiale a ricetta, a freddo, e' durata 3,1 s; l'attesa piu'
	 * lunga su un lavoro fallito, 11,6 s; e sotto carico l'avvio dell'Editor e' arrivato a 35 volte il normale (da 3 s a 106 s).
	 * 3,1 s per 35 fa 108 s: 120 regge la prima compilazione a cache fredda sulla macchina piu' carica che si e' vista.
	 * Piu' basso, una macchina sotto carico darebbe un falso rosso; piu' alto, una suite appesa tace piu' a lungo: il tetto
	 * serve a far parlare un'attesa che altrimenti non finisce, non a darle tempo.
	 */
	constexpr double DefaultTimeoutSeconds = 120.0;

	/**
	 * La scadenza che il MOTORE mette all'attesa che il sondaggio non raggiunge: 900 secondi. **Non e' il tetto del
	 * sondaggio e non ne deriva**: il tetto (`TimeoutSeconds`) scaduto da' un rosso, questa scaduta fa cadere il PROCESSO.
	 * Un chiamante che passa un tetto piccolo (il test della rinuncia, un millisecondo) non la abbassa; uno che ne passa uno
	 * oltre i 900 s non la alza.
	 *
	 * Che cosa misura: il tempo TOTALE di una mappa di shader con un lavoro fallito, non l'attesa della riemissione. Il
	 * cronometro e' `FShaderMapCompileResults::TimeStarted`, preso alla prima sottomissione della mappa
	 * (`ShaderCompilerJobTypes.h`) e confrontato con la scadenza da `CheckIfHung`, dentro l'attesa
	 * (`BlockOnShaderMapCompletion`) che segue la riemissione del lavoro fallito per scriverne i dati di debug
	 * (`HandlePotentialRetry`). La riemissione non lo fa ripartire: quando si arriva a quell'attesa sono gia' passati i
	 * secondi della prima compilazione. Una compilazione sana, senza lavori falliti, non passa da li' e non puo' farla scattare.
	 *
	 * 🔑 Il conto del margine, sul tempo totale. Il peggiore misurato per una compilazione rotta (il controllo positivo,
	 * dalla sottomissione alla fine) e' 18,45 s; il peggior rallentamento visto sull'avvio di una macchina carica e' 35
	 * volte (da 3 s a 106 s). 18,45 s x 35 = circa 646 s: 900 sta sopra, con un terzo di margine. Un
	 * valore piu' basso rischia di uccidere il processo su una macchina occupata che non e' appesa; piu' alto, un appeso
	 * vero tace piu' a lungo. Resta molto sotto il default del motore (due ore).
	 *
	 * ⚠️ **Allo scadere il processo cade, e il runner della suite non sempre lo dice.** Nel log, nell'ordine:
	 * `LogShaderCompilers: Error: Hung shadermap detected, time spent compiling: N seconds, NumPendingJobs: M, FinishedJobs: K`,
	 * una riga `Job [...] pending for X seconds` per ogni lavoro in attesa, poi `LogWindows: Error: Fatal error: ...
	 * Crashing on a hung shadermap` e l'uscita del processo. Tutti i test che seguono risultano NOT RUN; in un Editor
	 * interattivo (i test sono `EditorContext`) cade l'Editor. `tools/suite/esegui.py` decide «finita» dai conteggi
	 * (`misura.suite_finita`: `avviati >= trovati` e `completati >= avviati - 1`), che tollerano UN test non completato:
	 * con un filtro a un solo test, o se a cadere e' l'ultimo test avviato, il referto dice «suite finita ... rossi
	 * nessuno» con uscita 0 per una suite a cui e' caduto il processo; con un filtro piu' largo dice INTERROTTA e uscita 1,
	 * ma senza nominare il crash. Chi vede una suite senza il riepilogo del test (`completati` < `avviati`) deve cercare
	 * `Hung shadermap detected` nel log.
	 */
	constexpr double EngineHangDeadlineSeconds = 900.0;

	/** Quanto ha compilato una chiamata a `Compile`: i numeri che il motore sa dire della mappa che ne e' uscita. */
	struct FReport
	{
		/** `Compile` ha rinunciato perche' il tetto e' scaduto: ha annullato e rilasciato, e ha risposto falso. */
		bool bTimedOut = false;
		/** Gli shader della mappa, nodi del materiale e mesh materiali insieme. Zero se la mappa non c'e'. */
		uint32 NumShaders = 0;
		/** Il materiale compilato ha acceso l'uso con le mesh istanziate: il compilatore ha letto i dati per istanza. */
		bool bUsedWithInstancedMeshes = false;
		/**
		 * La mappa ha gli shader del vertex factory che il motore usa per le mesh istanziate su QUESTA piattaforma:
		 * `FLocalVertexFactory` con la GPU Scene piena (PC, SM5 e SM6), `FInstancedStaticMeshVertexFactory` dove manca
		 * (`DoesPlatformUseInstancedStaticMeshVertexFactory`).
		 *
		 * ⚠️ NON prova che il materiale sia usato con le istanze: `FLocalVertexFactory` ha gli shader di ogni materiale
		 * con l'uso "mesh statica", marcato per le istanze o no. Che il compilatore abbia letto i dati per istanza lo dice
		 * `bUsedWithInstancedMeshes`; questo dice solo che la mappa non e' vuota per quel vertex factory.
		 */
		bool bHasShadersForInstancedMeshVertexFactory = false;
		/** Dalla richiesta alla fine, in secondi: con la cache dei dati di piattaforma calda scende di molto. */
		double Seconds = 0.0;
	};

	/**
	 * Compila la mappa di shader di Material per la piattaforma data e aspetta che finisca. Vero se completa e senza
	 * errori; OutErrors porta gli errori alla lettera, quelli della traduzione del grafo e quelli del compilatore.
	 *
	 * Passa dalla stessa via del cook: una risorsa `FMaterialResource` propria, `BeginCacheShaders` col target platform di
	 * Windows, poi si svuota la coda del gestore di compilazione finche' la risorsa non ha finito.
	 *
	 * 🔑 **Ha sempre una scadenza.** TimeoutSeconds e' un tetto di orologio, controllato a ogni sondaggio (10 ms). Scaduto,
	 * `Compile` annulla la compilazione, rilascia la risorsa, imposta `FReport::bTimedOut` e risponde falso con UN errore
	 * che dice «non ha finito entro N secondi» e che cosa stava aspettando: un rosso leggibile, non un verde e non
	 * un'attesa. La stessa chiamata puo' essere ripetuta subito dopo, sullo stesso materiale. Un tetto <= 0 rinuncia al
	 * primo sondaggio che non trova la compilazione finita. Il tetto e' un `double` che non viene mai convertito in intero:
	 * nessun limite pratico.
	 *
	 * ⚠️ **Che cosa il tetto NON controlla.** Il sondaggio controlla il tempo FRA una chiamata e l'altra al motore, non
	 * DENTRO una chiamata. Per quella che e' misurata lunga, `ProcessAsyncResults` su un lavoro fallito (il motore riemette
	 * il lavoro per scrivere le informazioni di debug e aspetta, senza tetto, dentro la stessa chiamata), `Compile` accende
	 * per la sua durata la scadenza del motore, `EngineHangDeadlineSeconds` (900 s, indipendente dal tetto): se quell'attesa
	 * la supera il motore scrive `Hung shadermap detected`, elenca i lavori in attesa e fa cadere il PROCESSO (vedi la
	 * costante: il runner della suite non sempre lo segnala). Resta non controllato il lavoro della CPU (traduzione
	 * del grafo) e cio' che il motore fa che non conosciamo: si riconosce dal log che si ferma dopo la riga «avvio, tetto»
	 * di `LogRTMaterialShaderCompile` senza quella di riepilogo.
	 *
	 * ⚠️ La mappa gia' in cache (in memoria o nella cache dei dati di piattaforma) si riusa: una seconda chiamata sullo
	 * stesso materiale non ricompila. Un materiale che non ha mai compilato non e' mai in cache. Anche i singoli lavori di
	 * shader sono in cache (`r.ShaderCompiler.JobCacheDDC`): un materiale con codice mai visto e' l'unico che compila davvero.
	 */
	bool Compile(UMaterial& Material, EShaderPlatform Platform, TArray<FString>& OutErrors, FReport* OutReport = nullptr,
		double TimeoutSeconds = DefaultTimeoutSeconds);

	/**
	 * Le piattaforme di shader su cui provare un materiale, senza doppioni, nell'ordine in cui compaiono:
	 *
	 * 1. **Tutti i formati che il target platform "Windows" dichiara** (`ITargetPlatform::GetAllTargetedShaderFormats`:
	 *    `D3D12TargetedShaderFormats`, `D3D11...`, `TargetedRHIs`). Sono quelli per cui un pacchetto Windows cuoce, e
	 *    oggi il default del motore ne da' uno solo (`PCD3D_SM5`, `BaseEngine.ini`). Letti dal target, non scritti a mano.
	 * 2. **La piattaforma di shader del processo che gira** (`GMaxRHIShaderPlatform`): quella su cui un'Editor aperto
	 *    compila i materiali, e dove uno sviluppatore vedrebbe il "Default Material" in PIE. ⚠️ Sotto `-nullrhi` non la
	 *    legge dalla scheda video: `FNullDynamicRHI` la prende da `FPlatformMisc::GetNullRHIShaderFormat()`, che sul
	 *    motore 5.8 risponde `PCD3D_SM6` salvo `-sm5` sulla riga di comando. E' la risposta del processo, non un valore
	 *    scritto qui: con un RHI vero sarebbe la piattaforma vera.
	 *
	 * Una piattaforma invalida (`SP_NumPlatforms`) non entra nell'insieme: chi lo usa asserisce quante ne ha ottenute.
	 */
	TArray<EShaderPlatform> PlatformsToProve();
}
