// Compila le mappe di shader di un materiale come fa il cook, senza finestra e senza RHI (#4192, Ruling 16): la prova
// che l'HLSL di un nodo `Custom` di una ricetta (`D-229`) passa davvero dal compilatore di shader, non soltanto dal
// traduttore del grafo. Editor-only. Serve a ogni materiale a ricetta, non a uno solo.

#pragma once

#include "CoreMinimal.h"

class UMaterial;
enum EShaderPlatform : uint16;

namespace RTMaterialShaderCompile
{
	/** Quanto ha compilato una chiamata a `Compile`: i numeri che il motore sa dire della mappa che ne e' uscita. */
	struct FReport
	{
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
	 * Passa dalla stessa via del cook: una risorsa `FMaterialResource` propria, `CacheShaders` col target platform di
	 * Windows, poi si svuota la coda del gestore di compilazione finche' la risorsa non ha finito. Falso, con un
	 * errore che lo dice, se la compilazione non finisce entro il tetto.
	 *
	 * ⚠️ La mappa gia' in cache (in memoria o nella cache dei dati di piattaforma) si riusa: una seconda chiamata sullo
	 * stesso materiale non ricompila. Un materiale che non ha mai compilato non e' mai in cache.
	 */
	bool Compile(UMaterial& Material, EShaderPlatform Platform, TArray<FString>& OutErrors, FReport* OutReport = nullptr);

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
