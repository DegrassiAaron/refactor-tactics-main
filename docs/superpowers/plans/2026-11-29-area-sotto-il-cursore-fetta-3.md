# L'area sotto il cursore e il segno del bersaglio rifiutato (fetta 3 di #4191) — piano di esecuzione

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** con un'azione a bersaglio armata, passando il cursore su un bersaglio che il click accetterebbe si vedono le celle che l'azione colpirebbe, le stesse che si vedono dopo il click; su un bersaglio che il click rifiuterebbe non si vede nessuna area e accanto al cursore compare un segno di divieto con una parola per il motivo ([#3512](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3512)).

**Architecture:** ciò che il click farebbe su quello che sta sotto il cursore lo dice un modulo solo, `RTHoverTarget`: raccoglie i fatti dal controller e li giudica con una funzione pura. Il rifiuto che oggi `ARTPlayerController::RefusalUnderPointerForArmed` calcola in casa si sposta lì, e accanto nasce il predicato positivo dell'accettazione, che segue la stessa strada del click: prima l'unità che il raggio del click colpirebbe, poi la cella. Le celle colpite vengono dalla stessa derivazione dell'anteprima dopo il click (`URTHudViewModel::MakeBlastPreviewPlanForEntry` con una voce di piano ipotetica, poi `MakeBlastPreview`). L'arbitro delle aree le scrive in un'area propria della board; il segno del rifiuto sta in testa al riquadro accanto alla cella. Prima vengono tre spostamenti senza cambio di comportamento, che liberano righe nelle classi lunghe.

**Tech Stack:** Unreal Engine 5.8 (`D:\EpicGames\UE_5.8`), C++, Automation Test Framework, `tools/suite/esegui.py`, `node tools/radar/*.ts`, `python tools/architettura/mappa-cartelle.py`, il banco di resa `-run=RTAreaBorderPlates`.

**Spec:** [`docs/superpowers/specs/2026-11-27-pianificazione-aree-ed-effetto-design.md`](../specs/2026-11-27-pianificazione-aree-ed-effetto-design.md), §5.3, §2 e §3; le regole e la Definition of Done di #3512, che vengono da [`docs/roadmap/plans/aree-di-contesto-spec-panel-2026-10-06.md`](../../roadmap/plans/aree-di-contesto-spec-panel-2026-10-06.md) §5 (area E) e §9. Decisione: `D-635`. Dove le due fonti divergono vale il design, che è più recente ed è approvato dall'autore; dentro il design, il testo senza marca vale più di una frase marcata "lettura dell'assistente".

**Ramo e worktree:** `feat/3512-area-sotto-il-cursore`, base `origin/main` dopo il merge della PR dei documenti. ⚠️ Il worktree è `.claude/worktrees/4192-aree-a-bordo`: il nome è quello della fetta 1 perché è la cartella di partenza della sessione, e ha già i binari compilati.

> **Revisione.** Un revisore indipendente ha letto la prima stesura contro il codice (2026-11-29). Ne vengono: l'accettazione giudicata sull'unità che il raggio del click colpirebbe, e non sulla cella (il click su un'unità lo decide il corpo sotto il cursore: per cella il piano avrebbe mostrato l'area dove il click muove); le azioni dei test (una linea non mira a terra); le vie pubbliche al posto dei due helper privati; i banchi di prova da portare in un header; il segno che tace a barra in sola lettura; le due mutazioni che sarebbero sopravvissute per costruzione; l'oracolo scritto a mano al posto di un test tautologico; la casella della DoD che resta di #705.

## Cinque letture di questo piano, da far giudicare all'autore

Sono letture dell'assistente, non decisioni dell'autore. Vanno nella riga `D-635` e nella nota di evidenza.

1. **A bersaglio dichiarato non compaiono né l'area né il segno.** #3512, regola 4, lasciava aperto "(da confermare dall'autore)" se l'hover su un altro bersaglio dovesse mostrare l'area. Il design, §5.3, dice senza marca: "Dopo la dichiarazione del bersaglio vale il comportamento di oggi, senza cambi." Il legame "se e solo se" fra il segno e lo slot è invece una lettura dell'assistente, e qui cede: dopo la dichiarazione lo slot può essere non valido, come oggi, e il segno non compare.
2. **Con un'azione a bersaglio unità l'area compare col cursore sul corpo dell'unità, non sul pavimento del suo esagono.** È lì che il click la bersaglia oggi: sul pavimento il click non dichiara un bersaglio ([D-466](../../decisions/RT_PDR_00_Decision_Log.md) è deciso e non ancora in codice, [#705](https://github.com/DegrassiAaron/refactor-tactics-main/issues/705)). Il segno del rifiuto segue invece lo slot, che giudica per cella come oggi: sul pavimento dell'esagono di un nemico fuori portata lo slot è non valido e il segno compare, anche se lì il click non bersaglia. È una differenza che c'era già fra lo slot e il click, e si chiude con #705.
3. **L'area sotto il cursore sono le sole celle colpite e alleate.** Il marcatore dell'origine e la linea di mira restano quelli dell'anteprima dopo il click.
4. **Il segno di divieto è disegnato a linee sul Canvas** (un cerchio barrato), non è un'icona del catalogo: il catalogo non ne ha una, e importare un'icona è lavoro d'asset nel clone principale. La pelle definitiva è de "la grafica".
5. **#3512 resta aperta dopo il merge.** Due caselle della sua Definition of Done non si possono spuntare qui: la verifica in PIE (aspetta una seduta in partita) e il click su una cella vuota in `Targeting / Unit` (è di #705).

In più, un fatto da dire e non una scelta: il bersaglio unità è "un'unità nota che il click conferma", cioè qualunque unità non comandabile che la squadra conosce, alleati dei bot compresi. È ciò che fa il click (`URTPointerLibrary::ResolveOutcome`); la regola AE-1 dice "nemico".

## Struttura dei file

Regola d'autore del 2026-11-27: "struttura il codice in classi e directory, non creare classi con troppe righe". Le cartelle hanno un tetto di file (`python tools/architettura/mappa-cartelle.py --verifica`): `Map/Overlay` e `UI/HUD` sono al tetto e non ricevono file nuovi.

**Nuovi, runtime**

| File | Responsabilità |
|---|---|
| `Source/RefactorTactics/Player/Overlay/RTHoverTarget.h/.cpp` | che cosa farebbe il click su ciò che sta sotto il cursore: fatti, giudizio puro, celle colpite |
| `Source/RefactorTactics/UI/HUD/Hover/RTHoverBox.h/.cpp` | il riquadro accanto alla cella: lo sguardo, l'etichetta del click, il segno del rifiuto. È il blocco "LO SGUARDO" che oggi sta in `ARTHUD::DrawHUD` |
| `Source/RefactorTactics/UI/HUD/Hover/RTTargetRefusalBadge.h/.cpp` | puro: quando il segno si mostra, con quale parola, e quando traccia la linea |

**Nuovi, test:** `Source/RefactorTactics/Tests/Player/Overlay/RTHoverTargetTests.cpp` (giudizio puro), `RTHoverTargetBenchTests.cpp` (contro il click vero) e `RTHoverAreaWiringTests.cpp` (l'arbitro); `Source/RefactorTactics/Tests/UI/HUD/Hover/RTHoverBoxTests.cpp` e `RTTargetRefusalBadgeTests.cpp`; `Source/RefactorTactics/Tests/UI/HUD/RTSlotRefusalBenchSupport.h`, il banco che oggi sta nel namespace anonimo di `Tests/UI/HUD/ActionBar/RTActionSlotRefusalTests.cpp`. Nessun file di test supera le quattrocento righe: se cresce si divide per argomento.

**Modificati:** `Player/RTPlayerController.cpp/.h` (il corpo di `RefusalUnderPointerForArmed` esce; un override dell'host dell'arbitro e una lettura per l'HUD entrano); `Player/Overlay/RTPlanningOverlay.h/.cpp`, `RTPlanningOverlayArbiter.h/.cpp`, `RTPlanningOverlayHost.h`; `Map/Cover/RTHexCoverLibrary.h/.cpp`; `Map/Overlay/RTAreaBorderTypes.h`, `RTAreaBorderSlots.cpp`; `Map/Actor/RTHexMapActor.h/.cpp`; `UI/HUD/RTHUD.cpp`; `UI/HUD/Hover/RTHudTextBox.h/.cpp`; `UI/HUD/RTScreenHudWidgets.cpp` (una riga); il banco in `Source/RefactorTacticsEditor/Private/Bench/Scenes/`; i documenti (Task 9).

## Global Constraints

- **Nessuna regola cambia e il click non si tocca.** `OnSelect`, `DispatchUnitClick`, `HandleClickOnUnit`, `HandleClickOnCell` e `HandleTargetCell` restano come sono. Ciò che l'hover promette si prova contro il click vero, non riscrivendo il click.
- **L'area compare se e solo se il click poserebbe il bersaglio**, deciso da un predicato **positivo**. ⛔ Mai "il rifiuto è `None`": `RefusalUnderPointerForArmed` risponde `None` anche fuori da `Targeting`, sulla cella non valida e, per un'azione a bersaglio unità, su ogni cella senza un'unità nota, cioè proprio dove il click non pianifica.
- **Il click su un'unità lo decide l'unità che il raggio colpisce, non la cella.** `OnSelect` prova prima l'attore sotto il cursore (`IsCursorInsideScene()` e `GetHitResultUnderCursor(ECC_Visibility, false, Hit)`) e solo se quel ramo non consuma il click passa alla cella. L'accettazione segue la stessa strada.
- **Privacy: un'unità che la squadra non conosce è una cella vuota.** Un'unità con `IsKnownToObserver()` falso non è mai un bersaglio e non è mai "l'unità colpita dal raggio": nemico ignoto e cella vuota danno uscite identiche in ogni campo della vista, nelle celle, nel segno e nella linea.
- **Una sola derivazione delle celle colpite.** Le celle sotto il cursore vengono da `URTHudViewModel::MakeBlastPreviewPlanForEntry` e `URTHexCombatLibrary::MakeBlastPreview`, come l'anteprima dopo il click. Nessuna geometria calcolata a parte.
- **L'area sotto il cursore è un dato suo.** Non scrive `SetPreviewHitCells` né `SetPreviewAttack`, e non ne cambia i dati.
- **Le quattro classi lunghe non crescono.** Misurate su `690e7eaf2` con `wc -l`, `.cpp` più `.h`: `Map/Actor/RTHexMapActor` 7185; `Player/RTPlayerController` 6710; `UI/HUD/RTHUD` 3518; `Turn/RTTurnManager.cpp` 9340. A fine lavoro nessuna supera la base. I Task 1, 2 e 3 liberano le righe che servono agli altri. Mai togliere un commento che spiega un perché, né unire istruzioni su una riga più lunga, per fare spazio: se un task non ci sta, fermati e riporta. Nel controller non si rende pubblico niente di privato.
- **Il giudizio è puro.** Il giudizio sotto il cursore, la disposizione del riquadro e le regole del segno stanno in funzioni testabili senza mondo.
- **Niente ricalcolo a ogni frame.** L'arbitro ricalcola l'area solo quando cambia un suo ingresso; i contatori di ricalcoli che i test già leggono lo devono mostrare. Il giudizio sotto il cursore col raggio si fa una volta per tick, nell'arbitro; l'HUD legge quello.
- **Determinismo.** Nessuna uscita dipende dall'ordine di `TMap`/`TSet`.
- **Testo dell'HUD su Canvas:** `FString` in italiano senza lettere accentate né simboli fuori dall'ASCII.
- **Unity build.** Gli helper nei namespace anonimi dei test hanno nomi unici per file; gli helper comuni a due file stanno in un header di supporto, in un namespace con nome, con funzioni `inline`. Un test nuovo non ha un nome che sia prefisso di un altro.
- **Gate già rossi sulla base.** `python tools/architettura/mappa-cartelle.py --verifica` esce 1 per `Tests/Shared`: si confronta l'uscita con quella della base (`file da spostare: 0`, sopra il tetto la sola `Tests/Shared`).
- **Niente finestre di gioco e niente input simulato.** La resa si guarda col banco senza finestra. PIE resta `NOT RUN`. Le seam di test che sono chiamate di funzione (`HandleClickOnCellForTest`, `HandleClickOnUnitForTest`, `DispatchUnitClickForTest`) si usano.
- **Motore:** uno per macchina. Prima di compilare o lanciare test leggi la `CommandLine` dei processi `UnrealEditor%` (`Get-CimInstance Win32_Process -Filter "Name LIKE 'UnrealEditor%'" | Select ProcessId, Name, CommandLine`); se è in uso da un'altra sessione aspetta o dichiara `NOT RUN`.
  - Build: `D:\EpicGames\UE_5.8\Engine\Build\BatchFiles\Build.bat RefactorTacticsEditor Win64 Development -Project=D:\Repositories\refactor-tactics-main\.claude\worktrees\4192-aree-a-bordo\RefactorTactics.uproject -WaitMutex`, in PowerShell leggendo `$LASTEXITCODE`.
  - Test: `python tools/suite/esegui.py <filtro> --log <FILE nello scratchpad>`; l'esito si legge dal log. Filtri di famiglia, mai un test solo; più famiglie si uniscono con `+`.
- **Commit** `<type>(3512): <descrizione>`, percorsi espliciti in `git add`, riga finale `Co-Authored-By:` col modello che ha scritto il commit. Mai `git stash`, mai `git checkout -- <file>` su lavoro non committato.

## Review Focus

1. **Un nemico che smette di essere noto mentre il cursore gli sta sopra.** L'area sparisce senza che il cursore si muova: il giudizio sotto il cursore è un ingresso dell'arbitro (Task 6).
2. **Lo stesso esagono, due click diversi.** Con un'azione a bersaglio unità, il corpo del nemico accende l'area e il pavimento del suo esagono no; con un'azione ad area, il corpo di una propria unità comandabile non l'accende (lì il click seleziona) e il corpo di un nemico noto l'accende come bersaglio unità (Task 4).
3. **Un'azione ad area mirata al bordo della mappa.** Le celle fuori mappa non si disegnano, e l'insieme resta uguale a quello dopo il click (Task 4 e Task 5).
4. **Bersaglio già dichiarato.** Passare su un altro bersaglio valido non disegna l'area, non mostra il segno e non cambia i dati dell'anteprima (Task 4, 6 e 7).
5. **Barra in sola lettura, o partita non presidiata, in `Targeting`.** Nessuna area e nessun segno, come lo slot (Task 4 e Task 7).

---

### Task 1: Il riquadro accanto alla cella esce da `ARTHUD`

Spostamento senza cambio di comportamento. Libera righe in `RTHUD.cpp` e dà un test alla disposizione dei riquadri, che oggi non ne ha.

**Files:**
- Create: `Source/RefactorTactics/UI/HUD/Hover/RTHoverBox.h`, `RTHoverBox.cpp`
- Modify: `Source/RefactorTactics/UI/HUD/RTHUD.cpp` (il blocco sotto il commento "LO SGUARDO (#3747, F2)" in `ARTHUD::DrawHUD`)
- Test: `Source/RefactorTactics/Tests/UI/HUD/Hover/RTHoverBoxTests.cpp`

**Interfaces:**
- Consumes: `RTHudTextBox::Compose`, `SharesTheBox`, `Draw`; `RTMoveClickLabel::ForHoveredCell`; `URTGlanceLibrary::ResolveGlance`, `WrapLines`, `UnitMayBeNamed`; `ARTHUD::BuildGlanceUnitSubject`, `BuildGlanceCellSubject`, `GlanceAnchorCell` (statiche pubbliche); `AHUD::Project` (pubblica); `URTHexLibrary::AxialToWorld` (è ciò che l'helper anonimo `HexCellWorld` di `RTHUD.cpp` chiama).
- Produces:

```cpp
/** Cio' che `ARTHUD::DrawHUD` sa gia' e il riquadro legge. Valori, non riferimenti all'HUD. */
struct FRTHoverBoxContext
{
	const ARTPlayerController* PC = nullptr;
	const ARTHexMapActor* HexActor = nullptr;
	const ARTTurnManager* TurnManager = nullptr;
	const URTHexMapAsset* Map = nullptr;
	TArray<AActor*> Actors;
	int32 PlayerTeamId = INDEX_NONE;
	FVector Origin = FVector::ZeroVector;
	float HexSize = 0.f;
	float LayerHeight = 0.f;
	FIntPoint ViewportPixels = FIntPoint::ZeroValue;
	float WorldHeadOffset = 0.f;   // i tre che in ARTHUD sono protetti passano per valore
	float Scale = 1.f;
	int32 WrapChars = 0;
};

/** Un riquadro da disegnare: le sue righe, e se sta all'ancora dello sguardo o alla cella sotto il cursore. */
struct FRTHoverBoxItem
{
	TArray<FRTHudBoxLine> Lines;
	bool bAtGlanceAnchor = false;
};

namespace RTHoverBox
{
	/**
	 * Quali riquadri, e dove. Uno solo all'ancora dello sguardo, con le righe del click in testa, se lo sguardo ha righe, la
	 * sua ancora e' davanti alla camera e riguarda la cella sotto il cursore; altrimenti lo sguardo alla sua ancora (se
	 * visibile) e le righe del click in un riquadro proprio alla cella sotto il cursore (se visibile). Senza righe, niente.
	 */
	REFACTORTACTICS_API TArray<FRTHoverBoxItem> Layout(const TArray<FString>& ClickLines, const FLinearColor& ClickColor,
		const TArray<FString>& GlanceLines, bool bGlanceAnchorVisible, const FRTCellId& GlanceCell,
		bool bHoveredAnchorVisible, const FRTCellId& HoveredCell, int32 WrapChars);

	/** Calcola righe e ancore come faceva il blocco di `DrawHUD`, e disegna con `RTHudTextBox::Draw`. */
	REFACTORTACTICS_API void Draw(ARTHUD& Hud, const FRTHoverBoxContext& Context);
}
```

- [ ] **Step 1: scrivi i test che falliscono**, in `RTHoverBoxTests.cpp`, su `Layout`:

| Test | Che cosa asserisce |
|---|---|
| `RefactorTactics.HoverBox.TheClickLinesAloneSitOnTheHoveredCell` | righe del click, nessuna riga di sguardo: un riquadro, non all'ancora dello sguardo, con le righe del click |
| `RefactorTactics.HoverBox.TheGlanceOnTheSameCellSharesOneBox` | sguardo sulla cella sotto il cursore: un riquadro all'ancora dello sguardo, righe del click in testa, la prima nel colore dato |
| `RefactorTactics.HoverBox.TheGlanceOnAnotherCellGetsItsOwnBox` | sguardo su un'altra cella: due riquadri, lo sguardo con le sole sue righe e il click col suo |
| `RefactorTactics.HoverBox.AnAnchorBehindTheCameraDrawsNothingThere` | ancora dello sguardo non visibile: nessun riquadro all'ancora dello sguardo, e il click ha il suo riquadro se la sua cella è visibile; cella sotto il cursore non visibile: nessun riquadro del click |
| `RefactorTactics.HoverBox.NothingToSayDrawsNothing` | due liste vuote: nessun riquadro |

- [ ] **Step 2:** compila. Atteso: non compila.
- [ ] **Step 3: implementa.** `Draw` contiene, spostato e non riscritto, ciò che il blocco di `DrawHUD` fa oggi; le decisioni che il blocco prendeva in linea passano per `Layout`. In `DrawHUD` resta la costruzione del contesto e una chiamata.
- [ ] **Step 4:** prima di toccare `RTHUD.cpp` lancia `python tools/hud-assets/color_metrics.py` e conserva l'uscita; rilancialo dopo: deve essere identica.
- [ ] **Step 5:** lancia `RefactorTactics.HoverBox+RefactorTactics.HudTextBox+RefactorTactics.MoveClickLabel`, `RefactorTactics.UI`, `RefactorTactics.HUD`, `RefactorTactics.ScreenHud`. Atteso: verde.
- [ ] **Step 6:** `wc -l Source/RefactorTactics/UI/HUD/RTHUD.cpp Source/RefactorTactics/UI/HUD/RTHUD.h`: la somma è scesa di almeno trenta righe rispetto a 3518. Annota i due numeri. `python tools/architettura/mappa-cartelle.py --verifica`: uscita come sulla base.
- [ ] **Step 7:** commit `refactor(3512): il riquadro accanto alla cella esce da ARTHUD`.

### Task 2: Il pannello di bordo si chiede alla libreria delle coperture

Spostamento senza cambio di comportamento. Libera righe in `RTHexMapActor.cpp`, e serve anche a [#4200](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4200).

**Files:**
- Modify: `Source/RefactorTactics/Map/Cover/RTHexCoverLibrary.h/.cpp`
- Modify: `Source/RefactorTactics/Map/Actor/RTHexMapActor.cpp` (`LatoConPannello` esce dal namespace anonimo; `DrawEdgeLines` chiama la libreria)
- Test: `Source/RefactorTactics/Tests/Map/Cover/RTHexCoverTests.cpp` (famiglia `RefactorTactics.Cover`)

**Interfaces:**
- Produces: in `URTHexCoverLibrary`

```cpp
/**
 * Vero se sul lato fra `Cell` e il suo vicino in `Edge` sta un pannello di bordo, una copertura o una porta, da una parte
 * o dall'altra.
 */
static bool EdgeHasPanel(const URTHexMapAsset* Map, const FRTCellId& Cell, ERTHexDirection Edge);
```

- [ ] **Step 1: scrivi il test che fallisce**, `RefactorTactics.Cover.EdgeHasPanelSeesBothSides`: una copertura sul lato est della cella A dà vero per (A, est) e per (vicina a est di A, ovest); una porta vale come una copertura; una copertura di tipo `None` no; un lato senza niente no; mappa nulla dà falso.
- [ ] **Step 2:** compila. Atteso: non compila.
- [ ] **Step 3: sposta** la funzione col suo commento, che spiega perché chiederlo non rivela niente, e fai chiamare la libreria a `DrawEdgeLines`.
- [ ] **Step 4:** lancia `RefactorTactics.Cover`, `RefactorTactics.Visibility`, `RefactorTactics.HexMapActor`, `RefactorTactics.HexMap`. Atteso: verde, compreso `RefactorTactics.Visibility.BorderLineStandsInFrontOfAPanel`.
- [ ] **Step 5:** `wc -l` sull'attore: la somma è scesa di almeno venticinque righe rispetto a 7185. Annota i due numeri.
- [ ] **Step 6:** commit `refactor(3512): il pannello di bordo si chiede alla libreria delle coperture`.

### Task 3: Il rifiuto sotto il cursore esce dal controller

Spostamento senza cambio di comportamento. Libera righe in `RTPlayerController.cpp` e mette in un posto solo il giudizio che il Task 4 estende.

**Files:**
- Create: `Source/RefactorTactics/Player/Overlay/RTHoverTarget.h`, `RTHoverTarget.cpp`
- Modify: `Source/RefactorTactics/Player/RTPlayerController.cpp` (`RefusalUnderPointerForArmed` delega)
- Test: `Source/RefactorTactics/Tests/Player/Overlay/RTHoverTargetTests.cpp`

**Interfaces:**
- Consumes, tutte vie pubbliche: `ARTPlayerController::IsPlanningInputInert`, `GetPointerContext`, `GetPointerTargetKind`, `GetSelectedUnit`; la mappa per `ARTHexMapActor::FindInWorld` e `GetHexContext`, e `ARTTurnManager::PlayerAimMap` (al posto dell'helper `HexMapWithContext`, che sta nel namespace anonimo di `RTPlayerController.cpp`); `ARTHexMapActor::GetHoveredCell`, `IsHoveredCellValid`; `ARTUnit::AimOriginFor`; `URTCombatLibrary::RefusalForKnownTarget`, `DescribeCellTargetRefusal`, `CrossLayerAimFor`.
- Produces:

```cpp
/**
 * I fatti che servono a giudicare cio' che sta sotto il cursore per l'azione armata. Li raccoglie `Gather`; sono di questo
 * modulo, e il Task 4 ne aggiunge altri.
 */
struct FRTHoverTargetFacts
{
	bool bInputInert = false;                 // ARTPlayerController::IsPlanningInputInert()
	ERTPointerContext Context = ERTPointerContext::IdleSelection;
	ERTPointerTargetKind Kind = ERTPointerTargetKind::None;
	bool bHasUnit = false;                    // c'e' un'unita' selezionata
	bool bHasAbility = false;                 // ha un'azione armata
	bool bChargeOrFastMove = false;           // carica lineare o movimento rapido: li giudica un altro percorso
	bool bHoveredInMap = false;               // c'e' una mappa, la cella sotto il cursore e' valida e le appartiene
	FRTCellId HoveredCell;
	FRTCellId AimOrigin;                      // ARTUnit::AimOriginFor(fase dell'azione)
	int32 AbilityIndex = INDEX_NONE;
	// Per lo slot ([D-459]), per cella: la prima unita' viva e NOTA sulla cella, diversa da quella selezionata.
	bool bKnownUnitOnCell = false;
	ERTTargetRefusal KnownUnitRefusal = ERTTargetRefusal::None;   // RefusalForKnownTarget su quella unita'
	ERTTargetRefusal CellRefusal = ERTTargetRefusal::None;        // DescribeCellTargetRefusal(...).Refusal
};

/** Che cosa farebbe il click. In questo task porta il solo rifiuto; il Task 4 aggiunge il resto. */
struct FRTHoverTargetView
{
	/** Il rifiuto che lo slot mostra ([D-459]), giudicato per cella: `None` se non c'e' niente da rifiutare. */
	ERTTargetRefusal Refusal = ERTTargetRefusal::None;
};

namespace RTHoverTarget
{
	/** `TraceUnit` e' l'unita' che il raggio del click colpirebbe; in questo task non si legge. */
	REFACTORTACTICS_API FRTHoverTargetFacts Gather(const ARTPlayerController& PC, const ARTUnit* TraceUnit = nullptr);
	REFACTORTACTICS_API FRTHoverTargetView Decide(const FRTHoverTargetFacts& Facts);
}
```

**La regola del rifiuto in `Decide`** è quella di oggi, uscita per uscita: `None` se l'input è inerte, se il contesto non è `Targeting`, senza unità, senza azione, o se la cella non è in mappa; per il bersaglio unità `None` con una carica o un movimento rapido, `KnownUnitRefusal` se c'è un'unità nota sulla cella, altrimenti `None`; per il bersaglio cella `CellRefusal`; per ogni altro tipo `None`.

- [ ] **Step 1: scrivi i test che falliscono**, in `RTHoverTargetTests.cpp`, su `Decide` con fatti costruiti a mano: `RefactorTactics.HoverTarget.TheRefusalIsNoneWhereTheSlotHasNothingToRefuse` (una riga per ognuna delle uscite `None` elencate sopra, ciascuna con un fatto che altrimenti darebbe un rifiuto), `RefactorTactics.HoverTarget.AKnownUnitOnTheCellCarriesItsRefusal`, `RefactorTactics.HoverTarget.ACellCarriesItsRefusal`.
- [ ] **Step 2:** compila. Atteso: non compila.
- [ ] **Step 3: implementa** spostando il corpo di `RefusalUnderPointerForArmed` in `Gather` e `Decide`; nel controller resta `return RTHoverTarget::Decide(RTHoverTarget::Gather(*this)).Refusal;` col commento d'intestazione che c'è.
- [ ] **Step 4:** lancia `RefactorTactics.HoverTarget`, `RefactorTactics.HudViewModel`, `RefactorTactics.HexMatch`, `RefactorTactics.BlindFire+RefactorTactics.BlindActions`, `RefactorTactics.AimOrigin`, `RefactorTactics.ScreenHud`, e la famiglia dei test di `Tests/Map/RTCrossLayerAimTests.cpp`. Atteso: verde, compresi `RefactorTactics.HudViewModel.ArmedSlotTurnsInvalidOnARefusedTargetUnderThePointer` e `...ArmedAreaSlotReadsTheCellGateOfTheClick`.
- [ ] **Step 5:** `wc -l` sul controller: la somma è scesa di almeno quaranta righe rispetto a 6710. Annota i due numeri.
- [ ] **Step 6:** commit `refactor(3512): il rifiuto sotto il cursore esce dal controller`.

### Task 4: Il click accetterebbe? E quali celle colpirebbe

**Files:**
- Modify: `Source/RefactorTactics/Player/Overlay/RTHoverTarget.h/.cpp`
- Create: `Source/RefactorTactics/Tests/UI/HUD/RTSlotRefusalBenchSupport.h` (il banco `FSlotRefusalBench` e i suoi helper, spostati dal namespace anonimo di `Tests/UI/HUD/ActionBar/RTActionSlotRefusalTests.cpp` in un namespace con nome, con funzioni `inline`; quel file lo include e i suoi test non cambiano)
- Test: `Source/RefactorTactics/Tests/Player/Overlay/RTHoverTargetTests.cpp` (puri) e `RTHoverTargetBenchTests.cpp` (contro il click vero)

**Interfaces:**
- Consumes: i tipi e le funzioni del Task 3; `ARTPlayerController::IsPlanningWriteBlocked`, `IsDockReadOnly`, `IsCursorInsideScene`, `GetHitResultUnderCursor`, `HandleClickOnCellForTest`, `DispatchUnitClickForTest`; `URTPointerLibrary::ResolveOutcome`, `ResolveTarget`; per "comandabile" `URTCombatLibrary::CanPlayerControlUnitInGroup` con `ARTPlayerState::TeamIdOf` e `ControlGroupOf` (è ciò che il metodo privato `IsUnitCommandedByThisPlayer` chiama); `FRTUnitPlan::PlannedAbilityIndex`, `PlannedAttackTarget`, `bAttackTargetsCell`; `RTPlanningSnapshot::For`; `URTHudViewModel::MakeBlastPreviewPlanForEntry`, `MakeHexCombatUnits`; `URTHexCombatLibrary::MakeBlastPreview`.
- Produces, la vista completa (i fatti nuovi li sceglie chi implementa):

```cpp
struct FRTHoverTargetView
{
	ERTTargetRefusal Refusal = ERTTargetRefusal::None;   // Task 3
	/** Il click poserebbe il bersaglio. */
	bool bAccepted = false;
	/** L'azione armata ha gia' un bersaglio dichiarato. */
	bool bTargetDeclared = false;
	/** La barra e' in sola lettura: lo slot non mostra rifiuti, e nemmeno il segno. */
	bool bDockReadOnly = false;
	/** Bersaglio a terra; altrimenti l'unita' in `TargetUnit`. */
	bool bTargetsCell = false;
	/** La cella mirata: quella sotto il cursore, o quella dell'unita' colpita dal raggio. */
	FRTCellId TargetCell;
	TWeakObjectPtr<const ARTUnit> TargetUnit;
	int32 AbilityIndex = INDEX_NONE;
	/** Da dove mira l'azione armata, e la cella sotto il cursore: servono al segno e alla sua linea. */
	FRTCellId AimOrigin;
	FRTCellId HoveredCell;
	bool bHoveredInMap = false;

	/** L'area sotto il cursore si mostra: il click accetterebbe e il bersaglio non e' ancora dichiarato. */
	bool ShowsArea() const { return bAccepted && !bTargetDeclared; }
	bool operator==(const FRTHoverTargetView& Other) const;   // tutti i campi
};

namespace RTHoverTarget
{
	/** L'unita' che il raggio del click colpirebbe adesso: lo stesso raggio di `OnSelect`. */
	REFACTORTACTICS_API const ARTUnit* TraceUnitUnderCursor(const ARTPlayerController& PC);
	/** `Decide(Gather(PC, TraceUnitUnderCursor(PC)))`. Fa un raggio: si chiama una volta per tick, dall'arbitro. */
	REFACTORTACTICS_API FRTHoverTargetView Judge(const ARTPlayerController& PC);
	/** Le celle che l'azione armata colpirebbe sul bersaglio della vista; vuota se `ShowsArea()` e' falso. */
	REFACTORTACTICS_API FRTBlastPreview BlastFor(const UWorld* World, const ARTUnit& Unit, const FRTHoverTargetView& View);
}
```

**La regola dell'accettazione in `Decide`**, sulla strada del click:

1. Mai accettato se: l'input è inerte; la scrittura del piano è bloccata; il contesto non è `Targeting`; manca l'unità selezionata o l'azione armata; l'azione è una carica o un movimento rapido.
2. **Se il raggio colpisce un'unità nota** (un'unità non nota vale come nessuna unità):
   - se `ResolveOutcome` per quell'unità non è `Confirm`, o l'unità è quella selezionata: non accettato. È il caso di una propria unità comandabile, che il click seleziona;
   - se l'azione ha la mira predittiva: vale la regola della cella (punto 3) sulla cella di quell'unità, e il bersaglio è a terra;
   - altrimenti accettato se e solo se `RefusalForKnownTarget` dall'origine di mira alla cella di quell'unità è `None`; il bersaglio è l'unità, e `TargetCell` è la sua cella.
3. **Se il raggio non colpisce un'unità nota**: accettato se e solo se il tipo di bersaglio è `Cell`, la cella sotto il cursore è in mappa e `CellRefusal == None`; il bersaglio è a terra. Con un tipo di bersaglio `Unit` non è accettato: lì il click non dichiara un bersaglio.

`bTargetDeclared` è `PlannedAbilityIndex() == SelectedAbilityIndex && (PlannedAttackTarget() != nullptr || bAttackTargetsCell())` sul piano dell'unità selezionata. `BlastFor` costruisce una `FRTPlanEntry` locale (l'azione armata, il bersaglio della vista), senza toccare il piano dell'unità, e la passa a `MakeBlastPreviewPlanForEntry`, poi a `MakeBlastPreview`, con lo snapshot e le unità che usa `RTPlanningPreview::Refresh`.

- [ ] **Step 1: porta il banco in un header.** Sposta `FSlotRefusalBench` e i suoi helper in `RTSlotRefusalBenchSupport.h`; compila e lancia `RefactorTactics.HudViewModel`: gli stessi test, verdi.
- [ ] **Step 2: scrivi i test che falliscono.** Nei test sul banco il raggio si inietta: `Gather(PC, Unità)` per "il cursore è sul corpo di quell'unità", `Gather(PC, nullptr)` per "il cursore è sul pavimento"; il click corrispondente è `DispatchUnitClickForTest` nel primo caso e `HandleClickOnCellForTest` nel secondo. Dopo un click il piano si azzera prima del caso successivo. Dopo il click le celle dell'anteprima si leggono con `IsPreviewHitCell`, `IsPreviewAllyHitCell` e `NumPreviewHitCells`.

| Test | Che cosa asserisce |
|---|---|
| `RefactorTactics.HoverTarget.DecideAcceptsOnlyWhenEveryConditionHolds` | puro: dai fatti di un bersaglio a terra accettato, togliere una condizione alla volta dà sempre `bAccepted` falso; lo stesso per un bersaglio unità. E i tre casi che il predicato "rifiuto `None`" sbaglierebbe (fuori da `Targeting`; cella fuori mappa; bersaglio unità senza un'unità colpita dal raggio): `Refusal == None` e `bAccepted` falso |
| `RefactorTactics.HoverTarget.AGroundAimIsWhatTheClickDraws` | sul banco, per un'azione ad area e per `Hero.Ivrin.InterceptShot` (singola, a terra): per ogni cella entro la portata più un anello dall'origine di mira, col cursore sul pavimento, `ShowsArea()` è vero se e solo se `HandleClickOnCellForTest` posa il bersaglio su quella cella; dove è vero, `BlastFor` dà le stesse celle colpite e le stesse celle alleate che l'attore mostra dopo quel click. Devono comparire: una cella rifiutata, una cella accettata con un alleato dentro l'area, e una cella accettata la cui area esce dalla mappa; altrimenti il test fallisce |
| `RefactorTactics.HoverTarget.AUnitAimIsWhatTheClickDraws` | per un'azione a bersaglio unità singola e per una a linea (`LinearDischarge` o `PressureJet`): col cursore sul corpo di un nemico noto in portata, `ShowsArea()` è vero e le celle sono quelle che l'attore mostra dopo `DispatchUnitClickForTest`; fuori portata o dietro un muro è falso e il click non pianifica |
| `RefactorTactics.HoverTarget.TheSameHexAnswersLikeTheClickBothWays` | sullo stesso esagono, corpo e pavimento: (a) azione a bersaglio unità, nemico noto in portata: corpo accettato, pavimento no, e `HandleClickOnCellForTest` su quella cella non dichiara un bersaglio; (b) azione ad area, corpo di una propria unità comandabile: non accettato, e `DispatchUnitClickForTest` non dichiara un bersaglio; (c) azione ad area, corpo di un nemico noto: accettato come bersaglio **unità**, con le celle che l'attore mostra dopo `DispatchUnitClickForTest`; (d) azione predittiva, corpo di un nemico noto: accettato come bersaglio **a terra** sulla cella di quell'unità |
| `RefactorTactics.HoverTarget.AnUnknownEnemyIsAnEmptyCell` | mondi gemelli sulla stessa cella, per un'azione a bersaglio unità e per una ad area: nemico noto sotto il raggio, lo stesso nemico reso ignoto sotto il raggio, nessuna unità. Le viste delle ultime due sono uguali campo per campo (`operator==`) e così le celle di `BlastFor`; per l'azione a bersaglio unità la prima è diversa (controllo positivo) |
| `RefactorTactics.HoverTarget.ADeclaredTargetShowsNoArea` | dopo un click accettato, col cursore su un altro bersaglio che il click accetterebbe: `bAccepted` vero, `bTargetDeclared` vero, `ShowsArea()` falso, `BlastFor` vuota, e le celle dell'anteprima dell'attore non cambiano |
| `RefactorTactics.HoverTarget.NoAreaWhereTheClickIsRefusedUpstream` | barra in sola lettura; partita non presidiata: `bAccepted` falso su un bersaglio che altrimenti sarebbe accettato (premessa asserita), e `bDockReadOnly` vero nel primo caso |

- [ ] **Step 3:** compila e lancia `RefactorTactics.HoverTarget`. Atteso: non compila, poi rossi i nuovi.
- [ ] **Step 4: implementa.** `RefusalUnderPointerForArmed` continua a chiamare `Gather` senza raggio. Se un caso del test (d) o (c) mostra che il click fa una cosa diversa da quella scritta nella regola, vale il click: correggi la regola e riportalo.
- [ ] **Step 5:** lancia `RefactorTactics.HoverTarget`, `RefactorTactics.HudViewModel`, `RefactorTactics.PlayerInput`, `RefactorTactics.Preview`, `RefactorTactics.Pointer`, `RefactorTactics.BlindFire+RefactorTactics.BlindActions`. Atteso: verde.
- [ ] **Step 6:** `python tools/architettura/mappa-cartelle.py --verifica`: uscita come sulla base.
- [ ] **Step 7:** commit `feat(3512): il giudizio sotto il cursore dice se il click accetterebbe e quali celle colpirebbe`.

### Task 5: La board ha un'area per le celle sotto il cursore

**Files:**
- Modify: `Source/RefactorTactics/Map/Overlay/RTAreaBorderTypes.h` (enum `ERTAreaBorderSlot`), `RTAreaBorderSlots.cpp`
- Modify: `Source/RefactorTactics/Map/Actor/RTHexMapActor.h/.cpp`
- Test: `Source/RefactorTactics/Tests/Map/Overlay/RTAreaBorderSlotsTests.cpp`, `Planning/RTAreaBorderPlanningStateTests.cpp`

**Interfaces:**
- Produces:
  - `ERTAreaBorderSlot::HoverHit` e `HoverAllyHit`, subito dopo `AllyHit`. `RTAreaBorderSlots::RequestFor` li tratta come `Hit` e `AllyHit`.
  - Nell'attore:

```cpp
/** Le celle che l'azione armata colpirebbe sul bersaglio sotto il cursore (#3512). Un dato suo: non tocca l'anteprima del bersaglio dichiarato. */
void SetPreviewHoverHit(const TArray<FRTCellId>& HitCells, const TArray<FRTCellId>& AllyCells, bool bPredicted);
const FRTOverlayArea& GetPreviewHoverHitArea() const;
const FRTOverlayArea& GetPreviewHoverAllyArea() const;
```

  - Significati `Attack` e `FriendlyFire`; `Certainty` è `Predicted` se `bPredicted`, `Confirmed` altrimenti. `NumPlanningPreviewCells(Attack)` e `(FriendlyFire)` sommano anche queste celle. `ClearPlanningPreview` le azzera. Oggi `Certainty` non cambia il disegno: il compositore legge il solo significato.

- [ ] **Step 1: scrivi i test che falliscono.** In `RTAreaBorderSlotsTests.cpp`: due righe nella tabella dell'oracolo, uguali a quelle di `Hit` e `AllyHit`. In `Planning/RTAreaBorderPlanningStateTests.cpp`:
  - `RefactorTactics.AreaBorder.Planning.TheHoverAreaIsDrawnLikeTheDeclaredOne`: le stesse celle date a `SetPreviewHitCells` e, su una board gemella, a `SetPreviewHoverHit` producono le stesse istanze (cella, colore, lati, strato, famiglia);
  - `RefactorTactics.AreaBorder.Planning.TheHoverAreaIsItsOwnData`: `SetPreviewHoverHit` non cambia le celle dell'anteprima dichiarata (`IsPreviewHitCell`, `NumPreviewHitCells`), e `SetPreviewHitCells` non cambia quelle sotto il cursore; `NumPlanningPreviewCells(Attack)` è la somma dei due; `ClearPlanningPreview` azzera tutti e due; `bPredicted` arriva in `Certainty` nei due valori;
  - `RefactorTactics.AreaBorder.Planning.AHoverCellOutsideTheMapIsNotDrawn`: una cella fuori mappa nell'area sotto il cursore non produce istanza e non fa cadere niente.
- [ ] **Step 2:** compila. Atteso: non compila.
- [ ] **Step 3: implementa.**
- [ ] **Step 4:** lancia `RefactorTactics.AreaBorder`, `RefactorTactics.AreaOverlay`, `RefactorTactics.HexMapActor`, `RefactorTactics.HexMap`, `RefactorTactics.HexMatch`. Atteso: verde.
- [ ] **Step 5:** `wc -l` sull'attore: la somma non supera 7185. Annota i due numeri.
- [ ] **Step 6:** commit `feat(3512): la board ha un'area sua per le celle sotto il cursore`.

### Task 6: L'arbitro scrive l'area sotto il cursore

**Files:**
- Modify: `Source/RefactorTactics/Player/Overlay/RTPlanningOverlayHost.h`, `RTPlanningOverlay.h/.cpp`, `RTPlanningOverlayArbiter.h/.cpp`
- Modify: `Source/RefactorTactics/Player/RTPlayerController.h` (o `.cpp`): l'override dell'host e la lettura per l'HUD
- Test: `Source/RefactorTactics/Tests/Player/Overlay/RTPlanningOverlayTests.cpp`, e il file nuovo `RTHoverAreaWiringTests.cpp`

**Interfaces:**
- Consumes: `RTHoverTarget::Judge`, `BlastFor`, `FRTHoverTargetView` (Task 3 e 4); `ARTHexMapActor::SetPreviewHoverHit` (Task 5); il banco di `RTSlotRefusalBenchSupport.h` (Task 4); `ARTPlayerController::UpdatePlanningOverlay`, `GetPlanningOverlayComputations`, `GetPlanningOverlayPlanComputations`.
- Produces:
  - `virtual FRTHoverTargetView FRTPlanningOverlayHost::GetOverlayHoverTarget() const = 0;` Il solo che implementa l'host è il controller: `return RTHoverTarget::Judge(*this);`.
  - `FRTPlanningOverlayInputs::HoverTarget` (`FRTHoverTargetView`), raccolto a ogni `Gather`: entra in `operator==` e **non** in `SamePlanLevel`.
  - In `Apply`, a ogni cambio degli ingressi: se la sorgente è il piano e `HoverTarget.ShowsArea()`, `SetPreviewHoverHit` con le celle di `BlastFor`, e `bPredicted` vero se il bersaglio è un'unità o se l'origine viene da uno scatto pianificato (`FRTBlastPreview::bOriginFromPlannedDash`); in ogni altro caso `SetPreviewHoverHit` con liste vuote. Il commento che rimanda l'area sotto il cursore a un lavoro futuro si aggiorna.
  - `const FRTHoverTargetView& ARTPlayerController::GetHoverTargetView() const;`: l'ultima vista raccolta dall'arbitro. La legge l'HUD (Task 7).

- [ ] **Step 1: scrivi i test che falliscono.**
  - In `RTPlanningOverlayTests.cpp`: il campo nuovo entra in `RefactorTactics.PlanningOverlay.EveryInputFieldBreaksEqualityAndOnlyPlanFieldsBreakThePlanLevel` (rompe l'uguaglianza, non il livello del piano).
  - In `RTHoverAreaWiringTests.cpp`, sul banco dei rifiuti dello slot. Il raggio non si può iniettare attraverso il controller: questi test usano un'azione che mira a terra, salvo dove è scritto.

| Test | Che cosa asserisce |
|---|---|
| `RefactorTactics.HoverArea.TheAreaFollowsTheCursor` | con un'azione ad area armata: portando il cursore su una cella accettata e aggiornando l'arbitro la board ha le celle di `BlastFor`; su un'altra cella accettata le celle cambiano; su una cella rifiutata l'area è vuota |
| `RefactorTactics.HoverArea.MovingTheCursorRedoesOnlyTheArea` | guardia: ogni cambio di cella aumenta di uno i ricalcoli e di zero quelli del piano; due aggiornamenti sulla stessa cella non ricalcolano e l'area resta com'era |
| `RefactorTactics.HoverArea.TheClickTurnsTheHoverAreaIntoTheDeclaredOne` | dopo il click accettato sulla cella: l'area sotto il cursore è vuota, e l'anteprima dichiarata ha le stesse celle che l'area aveva un attimo prima |
| `RefactorTactics.HoverArea.EveryExitTurnsItOff` | disarmare l'azione; uscire da `Targeting`; la barra che diventa in sola lettura; la fine della pianificazione: l'area sotto il cursore è vuota dopo ciascuno (premessa: prima era accesa) |
| `RefactorTactics.HoverArea.ASkillHoverKeepsItOff` | con la portata di una skill in hover a fare da sorgente: cambiare la cella sotto il cursore, senza un cambio al livello del piano, non accende l'area |
| `RefactorTactics.HoverArea.APlannedDashMakesItPredicted` | con uno scatto pianificato e un'azione ad area armata: l'area sotto il cursore ha `Certainty` `Predicted`; senza scatto `Confirmed` |
| `RefactorTactics.HoverArea.TheViewTheHudReadsIsTheArbiterS` | dopo un aggiornamento dell'arbitro `GetHoverTargetView()` è uguale alla vista con cui l'area è stata scritta, e cambia quando cambia la cella |

- [ ] **Step 2:** compila. Atteso: non compila.
- [ ] **Step 3: implementa.**
- [ ] **Step 4:** lancia `RefactorTactics.HoverArea+RefactorTactics.HoverTarget+RefactorTactics.PlanningOverlay`, `RefactorTactics.HexMatch`, `RefactorTactics.FocusWiring+RefactorTactics.SkillHover`, `RefactorTactics.PlayerInput`, `RefactorTactics.ScreenHud`. Atteso: verde.
- [ ] **Step 5:** `wc -l` sul controller: la somma non supera 6710. Annota i due numeri.
- [ ] **Step 6:** commit `feat(3512): l'arbitro scrive l'area sotto il cursore e la spegne a ogni uscita`.

### Task 7: Il segno del bersaglio rifiutato

**Files:**
- Create: `Source/RefactorTactics/UI/HUD/Hover/RTTargetRefusalBadge.h`, `RTTargetRefusalBadge.cpp`
- Modify: `Source/RefactorTactics/UI/HUD/Hover/RTHudTextBox.h/.cpp`, `RTHoverBox.h/.cpp`
- Modify: `Source/RefactorTactics/UI/HUD/RTScreenHudWidgets.cpp` (la riga che scrive `bTargetRefused` in `URTActionDockWidget::GetActions`)
- Test: `Source/RefactorTactics/Tests/UI/HUD/Hover/RTTargetRefusalBadgeTests.cpp`, `RTHudTextBoxTests.cpp`, `RTHoverBoxTests.cpp`

**Interfaces:**
- Consumes: `FRTHoverTargetView` (Task 4); `ARTPlayerController::GetHoverTargetView` (Task 6); `RTHoverBox` (Task 1); `ARTHUD::ComposeDashSegments` (statica pubblica); `AHUD::DrawLine`, `Project`; `URTHudViewModel::ResolveSlotState`; il banco di `RTSlotRefusalBenchSupport.h`.
- Produces:

```cpp
namespace RTTargetRefusalBadge
{
	/** Vero per i rifiuti che lo slot mostra come `Invalid` ([D-459]): tutti tranne `None` e `Nothing`. Lo chiama anche la dock. */
	REFACTORTACTICS_API bool Shows(ERTTargetRefusal Refusal);
	/** Il segno accanto al cursore: un rifiuto che si mostra, a barra non in sola lettura, a bersaglio non ancora dichiarato. */
	REFACTORTACTICS_API bool ShowsFor(const FRTHoverTargetView& View);
	/** La parola del motivo; vuota se `Shows` e' falso. */
	REFACTORTACTICS_API FString Word(ERTTargetRefusal Refusal);
	/** Vero per il solo rifiuto di portata: la linea tratteggiata dall'origine di mira alla cella. */
	REFACTORTACTICS_API bool DrawsRangeLine(ERTTargetRefusal Refusal);
	/** Il colore del rifiuto: quello del testo in basso dopo un click rifiutato. */
	REFACTORTACTICS_API FLinearColor Color();
}

// FRTHudBoxLine guadagna:
bool bForbiddenMark = false;   // prima del testo si disegna il segno di divieto, nel colore della riga

// RTHudTextBox::Compose e RTHoverBox::Layout guadagnano, subito dopo il colore del click:
bool bMarkFirstClickLine   // la prima riga del click porta il segno
```

**Le parole:** `Range` "Fuori portata"; `Cover` "Tiro interrotto"; `OtherLayer` "Altro piano"; `TooClose` "Troppo vicino". Sono quelle del design.

**Che cosa si vede.** Se `ShowsFor(PC.GetHoverTargetView())`: in testa al riquadro accanto alla cella sotto il cursore una riga col segno di divieto (un cerchio barrato, disegnato con `AHUD::DrawLine`) e la parola, nel colore del rifiuto; subito, senza il ritardo dello sguardo. Per il rifiuto di portata, in più, una linea tratteggiata sul Canvas dall'origine di mira alla cella sotto il cursore (le due celle della vista, proiettate), nello stesso colore. L'etichetta del movimento e il segno del rifiuto non compaiono mai insieme: la prima vive in `Planning` e `Pathing`, il secondo in `Targeting`. Il testo in basso dopo un click rifiutato resta com'è.

- [ ] **Step 1: scrivi i test che falliscono.**

| Test | Che cosa asserisce |
|---|---|
| `RefactorTactics.TargetRefusalBadge.ShowsIsTheSlotRule` | per ogni valore di `ERTTargetRefusal`, contro una tabella scritta a mano nel test (vero per `Cover`, `Range`, `TooClose`, `OtherLayer`; falso per `None` e `Nothing`): `Shows(R)` è il valore della tabella, e `ResolveSlotState` di un'azione armata, non illegale nel piano, con `bTargetRefused` uguale al valore della tabella, è `Invalid` se e solo se quel valore è vero |
| `RefactorTactics.TargetRefusalBadge.EveryShownRefusalHasItsWord` | ogni rifiuto mostrato ha una parola non vuota, tutte diverse, solo ASCII; i non mostrati hanno la parola vuota |
| `RefactorTactics.TargetRefusalBadge.OnlyTheRangeRefusalDrawsTheLine` | `DrawsRangeLine` è vero per il solo `Range` |
| `RefactorTactics.TargetRefusalBadge.TheBadgeIsSilentWhereTheSlotIs` | puro, su viste costruite a mano con un rifiuto di portata: `ShowsFor` è vero; diventa falso con `bDockReadOnly`; diventa falso con `bTargetDeclared` |
| `RefactorTactics.TargetRefusalBadge.TheBadgeFollowsTheSlotOnTheBench` | sul banco dei rifiuti dello slot, prima di ogni dichiarazione: bersaglio accettato, nemico noto dietro un muro, lo stesso mondo col nemico ignoto, cursore non valido, azione disarmata, barra in sola lettura, partita non presidiata. In ogni caso `ShowsFor` della vista dell'arbitro coincide con lo stato `Invalid` dello slot armato letto dalla dock; nel mondo col nemico ignoto è falso come sulla cella vuota. Poi, a bersaglio dichiarato e cursore su un nemico fuori portata: lo slot è `Invalid` e `ShowsFor` è falso |
| `RefactorTactics.HudTextBox.TheForbiddenMarkStaysOnItsLine` | `Compose` con la prima riga del click marcata: la marca sta sulla prima riga e, se la riga va a capo, solo sul primo pezzo; senza il flag nessuna riga è marcata |
| `RefactorTactics.HoverBox.TheRefusalWordOpensTheBox` | `Layout` con la parola del rifiuto come riga del click e il flag: un riquadro alla cella, prima riga marcata, nel colore del rifiuto |

- [ ] **Step 2:** compila. Atteso: non compila.
- [ ] **Step 3: implementa.** La dock scrive `bTargetRefused = RTTargetRefusalBadge::Shows(Rifiuto)`, sulla stessa riga di oggi. `RTHoverBox::Draw` legge `GetHoverTargetView()` e non rifà il giudizio.
- [ ] **Step 4:** `python tools/hud-assets/color_metrics.py`: uscita come prima del task.
- [ ] **Step 5:** lancia `RefactorTactics.TargetRefusalBadge+RefactorTactics.HoverBox+RefactorTactics.HudTextBox+RefactorTactics.MoveClickLabel`, `RefactorTactics.HudViewModel`, `RefactorTactics.UI`, `RefactorTactics.HUD`, `RefactorTactics.ScreenHud`. Atteso: verde.
- [ ] **Step 6:** `wc -l` su `RTHUD`: la somma non supera 3518. `python tools/architettura/mappa-cartelle.py --verifica`: uscita come sulla base.
- [ ] **Step 7:** commit `feat(3512): accanto al cursore il segno del bersaglio rifiutato, con la parola del motivo`.

### Task 8: Il banco mostra l'area sotto il cursore

**Files:**
- Modify: `Source/RefactorTacticsEditor/Private/Bench/Scenes/RTAreaBorderPlateScene.h`, `RTAreaBorderPlateApply.cpp`, `RTAreaBorderPlateCatalogGame.cpp`, `RTAreaBorderPlateFacts.cpp`, `RTAreaBorderPlateText.cpp`

**Interfaces:**
- Consumes: `ARTHexMapActor::SetPreviewHoverHit`, `GetPreviewHoverHitArea`, `GetPreviewHoverAllyArea` (Task 5).
- Produces: due tavole.

| Tavola | Scena |
|---|---|
| `N1` | un'azione ad area armata, il cursore su una cella in portata: la portata armata, le celle colpite sotto il cursore con un alleato dentro (fuoco amico), il cursore; nessun marcatore dell'origine e nessuna linea di mira, perché il bersaglio non è dichiarato |
| `N2` | un'azione a linea col cursore su un nemico: le celle della linea dall'origine al nemico |

- [ ] **Step 1:** aggiungi alla scena le due liste e il flag; `Apply` chiama `SetPreviewHoverHit`; aggiungi le righe dei fatti per le celle sotto il cursore (celle della scena contro celle dell'attore, colore contro `ColorFor`), distinte da quelle dell'anteprima dichiarata, e il testo delle tavole. Il testo dice che il segno del rifiuto è HUD e il banco non lo mostra.
- [ ] **Step 2:** compila, poi lancia il banco intero, senza `-Scenes`, in una cartella dello scratchpad:
  `D:\EpicGames\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe <uproject> -run=RTAreaBorderPlates "-Out=<cartella assoluta>" -AllowCommandletRendering -unattended -nopause -nosplash -NoSound "-abslog=<log nello scratchpad>"`.
  Atteso: uscita 0, ogni tavola scritta, comprese `N1`, `N2` e tutte quelle delle fette 1 e 2. Una tavola che fallisce nomina l'area e l'immagine: correggi la scena o riporta il difetto, non allentare i controlli.
- [ ] **Step 3:** apri `N1` e la tavola `C1` della fetta 1 (l'anteprima dopo il click) e descrivi nel rapporto che cosa hanno di uguale e di diverso, guardando per ogni dettaglio fine un ritaglio a risoluzione nativa, senza ridimensionare. Descrivi, non giudicare.
- [ ] **Step 4:** commit `feat(3512): il banco mostra le celle colpite sotto il cursore`.

### Task 9: Documenti e registro PIE

**Files:**
- Modify: `docs/technical/test-manuali-pie.md`, `docs/decisions/RT_PDR_00_Decision_Log.md` (riga `D-635`), `docs/technical/systems/spec-pointer-interaction.md` (§5.1, le righe `Targeting`), `docs/technical/systems/progettazione-hud.md`, `docs/roadmap/plans/aree-di-contesto-spec-panel-2026-10-06.md` (lo stato dell'area E)

- [ ] **Step 1: voce nuova** `PIE-MAP-AREA-SOTTO-CURSORE` nel registro, ⏳. La domanda di #3512, alla lettera: "con l'azione ad area armata, le celle mostrate passando su una cella restano identiche dopo il click?". In più, marcata come domanda dell'assistente: "su un bersaglio rifiutato, capisci perché senza cliccare?". Preparazione: partita hex in Pianificazione dal clone principale, un'unità con un'azione ad area armata; il cursore su una cella in portata, su una fuori portata, su una dietro un muro, su una cella con un alleato dentro l'area; poi un'azione a bersaglio unità, col cursore sul corpo di un nemico in vista e sul pavimento del suo esagono; poi il click e di nuovo il cursore su un altro bersaglio. Controllo positivo: fuori portata compaiono il segno di divieto con "Fuori portata" e la linea tratteggiata, e lo slot dell'azione è nello stato non valido.
- [ ] **Step 2: le voci che descrivono l'hover in `Targeting`** come "niente, solo lo slot" si riscrivono; quelle già giudicate che hanno giudicato proprio quell'aspetto tornano ⏳ con l'esito precedente conservato. Una passata sola: `grep -n "Targeting\|sotto il cursore\|rifiut" docs/technical/test-manuali-pie.md`. ⚠️ Una voce 🟡 o ❌ non deve citare #3512 come **prima** issue. Una nota datata già scritta non si riscrive: se ne aggiunge una nuova.
- [ ] **Step 3: riga `D-635`**: la frase di stato dice che la terza fetta è in codice (#3512), che cosa porta, che la PIE non è eseguita, ed elenca le cinque letture di questo piano più quelle nate in esecuzione, marcate come letture dell'assistente.
- [ ] **Step 4: `spec-pointer-interaction.md` §5.1**: le righe `Cell` in `Targeting / Cell` e `EnemyUnit rilevata` in `Targeting / Unit` dicono che l'hover ora ha un produttore per le celle colpite; "esito atteso" resta della fetta successiva. La riga `Cell` in `Targeting / Unit` non cambia: il rifiuto del click su una cella vuota resta di #705 ([D-466](../../decisions/RT_PDR_00_Decision_Log.md)). `aree-di-contesto-spec-panel-2026-10-06.md`: lo stato dell'area E, con ciò che di AE-1 e di CX-4 è fatto e ciò che no. `progettazione-hud.md`: il riquadro accanto alla cella e il segno del rifiuto.
- [ ] **Step 5:** `node tools/radar/doc-links.ts --check`, `doc-tables.ts --check`, `doc-coherence.ts --check`, `issue-refs.ts --check`, `decision-ids.ts --check`, `generate.ts --check`. Atteso: uscita 0; se `doc-coherence` è rosso per un corpo di issue che dichiara ✅ una voce tornata ⏳, annota quale: si corregge al merge.
- [ ] **Step 6:** commit `docs(3512): registro PIE, D-635 e spec del puntatore sull'area sotto il cursore`.

### Task 10: Suite intera, mutazioni, tavole

Lo esegue chi non ha scritto né corretto il codice. Misura e riporta: non corregge.

- [ ] **Step 1:** albero pulito, build da zero del target `RefactorTacticsEditor`. Atteso: uscita 0.
- [ ] **Step 2:** `python tools/suite/esegui.py RefactorTactics --log <file>`. Atteso: rossi 0, completati uguali ai trovati, nessuna firma di processo caduto nel log. Ogni rosso si riporta con il suo messaggio.
- [ ] **Step 3:** il banco intero sulla testa da misurare, e `N1` anche con `-GameLook`.
- [ ] **Step 4: mutazioni**, una alla volta, ciascuna da sola, ripristinata a mano riscrivendo la riga, con `git status --short` e `git diff` vuoti prima della successiva. Ciascuna deve far diventare rosso almeno un test; una che non ne fa diventare rosso nessuno è un mutante sopravvissuto e si riporta:
  1. un'unità non nota colpita dal raggio vale come bersaglio;
  2. l'accettazione è "il rifiuto è `None`";
  3. l'accettazione giudica l'unità sulla cella invece di quella colpita dal raggio;
  4. `ShowsArea` ignora `bTargetDeclared`;
  5. un'unità che il click seleziona vale come bersaglio;
  6. l'accettazione ignora la scrittura bloccata e l'input inerte;
  7. l'area di un bersaglio unità, o di un'origine da scatto pianificato, non è `Predicted`;
  8. `SetPreviewHoverHit` scrive l'area dell'anteprima dichiarata;
  9. l'arbitro scrive l'area anche quando la sorgente non è il piano;
  10. `HoverTarget` non entra nell'uguaglianza degli ingressi dell'arbitro;
  11. `RTTargetRefusalBadge::Shows(Nothing)` è vero;
  12. `ShowsFor` ignora `bDockReadOnly`;
  13. `DrawsRangeLine` è vero anche per `Cover`.
- [ ] **Step 5:** dopo l'ultima mutazione: albero pulito, build, e un ultimo giro delle famiglie toccate dalle mutazioni.
- [ ] **Step 6:** le tavole `N1` e `N2`, i testi e i manifest in `docs/technical/evidence/3512/`, con una nota che dice che cosa sono e che cosa non provano (non sono la PIE; il segno del rifiuto è HUD e il banco non lo mostra), che cosa si vede (guardato su ritagli a risoluzione nativa), che cosa è stato misurato su quale commit, le letture in attesa del giudizio dell'autore, che cosa resta da guardare in partita. Gli avvisi nel log che il ramo non tocca si elencano senza attribuire loro una causa non accertata.
- [ ] **Step 7:** la frase di stato di `D-635` e la nota della voce PIE aggiornate coi risultati veri; poi i controlli dei documenti, `color_metrics.py`, `mappa-cartelle.py --verifica`, `wc -l` sulle quattro classi lunghe, e le famiglie dei test che leggono i documenti (`RefactorTactics.PieSession`, `RefactorTactics.Meta`, `RefactorTactics.UI`).
- [ ] **Step 8:** commit `test(3512): suite intera, mutazioni e tavole sulla testa definitiva`. Dopo questo commit `git diff --stat <commit misurato> HEAD -- Source` è vuoto.

## Alla chiusura

La PR cita #3512 senza chiuderla. Nel corpo della issue si spuntano le caselle fatte; la casella della verifica in PIE resta aperta, con il nome della voce del registro; la casella del click su una cella vuota in `Targeting / Unit` resta aperta, con il rinvio a #705 e a `D-466`.
