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
		 * La mappa ha gli shader del vertex factory che disegna le mesh istanziate su QUESTA piattaforma:
		 * `FLocalVertexFactory` con la GPU Scene piena (PC, SM5 e SM6), `FInstancedStaticMeshVertexFactory` dove manca
		 * (`DoesPlatformUseInstancedStaticMeshVertexFactory`).
		 */
		bool bHasInstancedMeshShaders = false;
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
	 * La piattaforma di shader di Windows per cui il progetto cuoce: la prima fra i formati di shader che il target
	 * platform "Windows" dichiara (`D3D12TargetedShaderFormats`, poi `D3D11...`). Letta dal target, non scritta a mano.
	 * `SP_NumPlatforms` se il target o i formati non ci sono.
	 */
	EShaderPlatform ProjectWindowsShaderPlatform();
}
