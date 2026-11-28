# Scenario Map — cosa si verifica da solo, cosa richiede una persona

> `CURRENT` · **Creato**: 2026-08-09 · **Owner** di **una sola domanda**: per ogni cosa da verificare,
> *chi la verifica* — una macchina, un occhio umano, o nessuno dei due perché non esiste ancora.
>
> Non duplica nessuno dei tre documenti che già esistono, e il confine è netto:
>
> | Documento | Risponde a |
> |---|---|
> | [`scenario-index-e-tag.md`](scenario-index-e-tag.md) | **Come si identifica e si trova** uno scenario |
> | [`scenari-validazione-visiva.md`](../runbooks/scenari-validazione-visiva.md) | **Cosa si guarda** nel corpus `Visual.*`, e cosa oggi non è guardabile |
> | [`test-manuali-pie.md`](../test-manuali-pie.md) | Il **registro** delle verifiche interattive: esito atteso e stato |
> | **questo file** | **Chi esegue cosa** — la ripartizione fra automatico e umano, e il subset che gate la release |
>
> Come si scrive ed esegue uno scenario: [`test-e-diagnosi.md`](../runbooks/test-e-diagnosi.md).

## 1. Perché esiste

Il gate **G9** della [Definition of Done](../../roadmap/v0.1-definition-of-done.md) chiede che «il subset
`RELEASE-V01` delle verifiche manuali sia eseguito», e dichiara che la marcatura vive nel registro PIE.
**Quel marcatore non esisteva nel registro** — misurato con `git grep -c RELEASE-V01 HEAD -- docs/` il
2026-08-09: **sei righe in tre file**, quattro nei sorgenti archiviati e due nella DoD stessa. **Zero in
`test-manuali-pie.md`**, che è l'unico posto in cui il gate le cerca. Un gate che nomina un insieme vuoto non è
verificabile, ed è la seconda volta che succede a G9: la formulazione precedente citava «le 12 verifiche
`PIE-V01-*`» quando il registro ne contava 74.

La causa non è la distrazione: è che **la ripartizione fra automatico e umano non stava scritta da nessuna
parte**. Vive implicita in quattro posti diversi — il corpus `Scenarios/`, le 135 voci del registro PIE, il
gate `scenario` del Feature Registry, e le fasce di `scenari-validazione-visiva.md` — e ricomporla a memoria
produce ogni volta un numero diverso. Questo file la scrive una volta, con i comandi per rimisurarla.

## 2. Le quattro classi

```
A  automatico            la macchina esegue e giudica         nessun umano
B  automatico + occhio   la macchina esegue, l'umano giudica  l'oracolo è una persona
C  solo umano            nessuno scenario può sostituirlo     mouse, editor, giudizio, cronometro
D  dichiarato            esiste come specifica eseguibile     esce BLOCKED, o non esiste ancora
```

La distinzione fra **A** e **B** non è il tipo di file — sono tutti scenari `.json` che passano dallo stesso
runner — ma **dove sta l'oracolo**. In A l'oracolo è l'assertion: se il gioco devia, lo scenario è rosso e
nessuno deve guardare. In B l'assertion esiste comunque, e non è un residuo: garantisce che *ciò che stai
guardando sia lo stato giusto*, perché uno scenario visivo senza assertion può mostrarti una bellissima
animazione di un colpo che ha mancato.

La distinzione fra **B** e **C** è la sola che decide il carico di lavoro dell'autore: una voce B si esegue
scegliendo lo scenario e premendo Play, una voce C richiede di allestire, cliccare, o cronometrare.

**Conteggio misurato il 2026-08-09** (comandi in §7):

| Classe | Quanti | Dove |
|---|---:|---|
| **A** — automatico | **78** scenari | `Scenarios/Combat/` · `Scenarios/Movement/` · `Scenarios/Spec/Facing/` · `Spec.Cover.TemporaryCoverExpires` · `Spec.Predictive.WhiffOnEmptyCell` · i tre `EnvironmentalActionOwner` · `RT_Showcase_Relay_v01` |
| **B** — automatico + occhio | **32** scenari ↔ **24** voci `PIE-VIS-*` **+1** fuori prefisso | `Scenarios/Visual/` |
| **C** — solo umano | **169** voci PIE | tutte le sezioni di `test-manuali-pie.md` tranne l'ultima, **meno** le `PIE-MUT-*` **e meno le `PIE-STATE-*`** *(⏱️ **da `179` a `169` il 2026-09-05**: le dieci `PIE-STATE-*` di E34 sono passate alla classe **D** — §6.4 — perché verificano un sistema che non esiste. La somma di §5 è stata aggiornata nello stesso passaggio, ed è la sede del totale)* *(⏱️ **rimisurate il 2026-08-25**, ed erano **112**: lo scarto è di **29** e si scompone tutto — **tre sezioni intere mancavano** dalla ripartizione di §5 (E47 `2` · E46 `6` · tool Geometry `4` = **12**), **tre erano indietro** (Checklist `43→48` · M6 `16→21` · Durata `5→6` = **11**), e **sei** sono le voci del contratto graybox che questo giro aggiunge ([#1096](https://github.com/DegrassiAaron/refactor-tactics-main/issues/1096)). `12 + 11 + 6 = 29`, e il totale torna col conteggio diretto `164 − 21 PIE-VIS − 2 PIE-MUT`: **due metodi indipendenti che concordano**, come questo documento chiede da sé)* |
| **D** — dichiarato | **8** scenari `Spec.*` ancora `BLOCKED` · **66** dichiarati `planned` nel registry e senza file · **10** voci `PIE-STATE-*` *(⏱️ **le dieci sono entrate il 2026-09-05**, dalla classe C — §6.4. 🔑 **La classe D conta da oggi due popolazioni diverse**: scenari e voci di registro. Non si sommano, e chi le somma ottiene un numero che non significa niente)* *(⏱️ **rimisurati il 2026-08-17**, ed erano `12 · 56`: la riga era già stantia prima di questo giro e questo giro l'ha resa più stantia, aggiungendo tre `planned` al registry. Riletti da `scenariomap.shortlist.md`, che è **generato** — «78 scenari versionati · 67 eseguibili · 11 `BLOCKED` · 66 dichiarati `planned`» — e la scomposizione A/B/D è stata rifatta **classificando ogni file** con la regola dichiarata, non incrementata: `A 46 + B 21 + D 11 = 78`, che è il totale del generato. **Due metodi indipendenti che concordano**, come la volta precedente chiedeva. ⚠️ E la lezione è ancora quella: `feature-registry.yaml` è una **terza sorgente** di questa vista accanto a `Scenarios/` e `RTScenarioSession.cpp` — chi tocca solo il registry sposta questo numero senza toccare un solo file di scenario, ed è il motivo per cui `parallel-batch.yaml` l'ha aggiunta al `derives_from` nello stesso commit)* *(letti dal generato il 2026-08-13; questa riga diceva «**50** pianificati · **4** mai scritti», due sottoinsiemi che il generato **non distingue** — somma 54 contro 56, quindi la ripartizione era già inconciliabile con la sua fonte e si è tenuto il numero generato)* *(i pianificati rimisurati il 2026-08-12 **sull'albero mergiato**, su `scenariomap.shortlist.md`, che è generato; questa riga diceva **38** e §6.2 diceva **47** — due numeri vecchi in modi diversi nello stesso documento. ⚠️ Rimisurati **tre volte** il 2026-08-12, e ogni volta il numero era gia' cambiato sotto: **52** con `Spec.Map.ConstrainedCellCostsMore` ancora `planned`, **51** quando quel piano è diventato un file, **50** sull'albero unito perché `#659` ne ha acceso un altro nel frattempo. È il meccanismo del corpus che funziona — un `planned` che si accende esce da qui — ma dice anche che questo numero non si incrementa a mano: si rilegge da `scenariomap.shortlist.md` **dopo** il merge. ✅ **Le righe A/B e il totale sono state rimisurate il 2026-08-13, voce per voce come questa nota chiedeva.** Dicevano `A 27 + B 21 + D 12 = 60` e non si riconciliavano col generato: la scomposizione era ferma al **2026-08-09** e sbagliava di **13** scenari, tutti in classe **A**. Rifatta classificando **ogni file** con la regola dichiarata — `BLOCKED` se un `requires` chiede una capability fuori dall'allowlist di `RTScenarioSession.cpp`, altrimenti **B** se sta in `Scenarios/Visual/`, altrimenti **A** — il conto è `A 40 + B 21 + D 12 = 73`. ⚠️ **Misurato con due metodi indipendenti che concordano**: la classificazione voce per voce e il generato di `scenariomap.shortlist.md`, che conta **73** versionati e **61** non bloccati (= `A 40 + B 21`). La regola resta quella scritta qui — questo numero **non si incrementa a mano** quando nasce uno scenario: si rilegge dal generato dopo il merge)* | `Scenarios/Spec/` · `feature-registry.yaml` · fascia D di `scenari-validazione-visiva.md` |

> ⛔ **SUPERATO dalla rimisura del 2026-09-03** (vedi il totale sotto la tabella): resta come registro di
> come i quattro `AutoBattle.*` si distribuirono fra le classi, non come conteggio corrente.
>
> ⏱️ **Rimisurato il 2026-08-21 con CP 47.4** ([#957](https://github.com/DegrassiAaron/refactor-tactics-main/issues/957)):
> il corpus passava a **82** scenari — `A 49 + B 21 + D-bloccati 12`. I quattro nuovi sono gli `AutoBattle.*`:
> tre in **A** (`OpenField`, `Obstacles`, `Hazard` — girano nel corpus e si decidono in 10, 14 e 12 turni) e
> `Objective` in **D**, `BLOCKED` sulla capability `Objective`.
>
> ⚠️ **Il metodo che questa riga prescrive — «si rilegge dal generato dopo il merge» — non è più
> eseguibile**: `scenariomap.shortlist.md` e il registry che lo produceva sono usciti con
> [D-181](../../decisions/RT_PDR_00_Decision_Log.md) il 2026-08-21. La misura qui sopra viene da due comandi,
> non da un generato, e la colonna «`planned` nel registry» **non ha più una fonte**:
>
> ```bash
> git ls-files Scenarios | grep '\.json$' | grep -vc '/_[^/]*$'   # 82 versionati
> # i BLOCKED si contano dal log della suite: RefactorTactics.Scenario.EveryShippedScenarioRuns li elenca
> ```

Totale corpus versionato: **117** scenari (`A 78 + B 31 + D-bloccati 8`). Totale registro PIE: **203** voci
(`B 22 + C 179 + 2 fuori classe`).

> 🔴 **Rimisurati il 2026-09-03, e lo scarto era di 36 scenari e 62 voci.** La riga diceva `78` scenari
> (`A 46 + B 21 + D 11`) e `135` voci PIE (`B 21 + C 112 + 2`): la prima misura è del 2026-08-17, la
> seconda del 2026-08-13, e nel frattempo il corpus e il registro sono cresciuti senza che nessuna delle due
> venisse rifatta. ⚠️ **Il riquadro del 2026-08-21 diceva già `82`** poche righe più sopra, quindi questo
> documento portava **due** totali diversi del corpus a tre righe di distanza — la firma esatta del difetto
> che la nota della riga `D` registra per sé.
>
> La ripartizione **non** è incrementata a mano: `B` è il conteggio di `Scenarios/Visual/`, `D` viene dal
> comando di §6.1 — *e concorda con la riga che la suite stampa da sé*, `corpus eseguito: 104 PASS, 8
> BLOCKED, 1 dichiarati expected-fail` — e `A` è la sottrazione, cioè la definizione di §2 resa aritmetica.
> `C` è `199 − 22 − 2`, con lo stesso metodo del 2026-08-13. ⚠️ *Questa riga diceva `197 − 22 − 2` — cioè `173` contro il `175` dichiarato due volte sopra — perché il minuendo era rimasto al totale **pre-merge**: la formula era giusta e il numero da cui parte no. Trovato da una code review, ed è la firma esatta del difetto che questo blocco esiste per prevenire, reintrodotto dalla nota che lo diagnostica* **Due metodi indipendenti che concordano**
> sulla riga `D`, come questo documento chiede da sé.
>
> ```bash
> find Scenarios -name '*.json' ! -name '_*' | wc -l      # 117  corpus
> find Scenarios/Visual -name '*.json' | wc -l            #  32  classe B
> grep -c '^| \*\*PIE-'     docs/technical/test-manuali-pie.md   # 203  totale registro
> grep -c '^| \*\*PIE-VIS-' docs/technical/test-manuali-pie.md   #  24  classe B
> grep -c '^| \*\*PIE-MUT-' docs/technical/test-manuali-pie.md   #   2  fuori classe
> ```

> 🔴 **Rimisurato il 2026-08-13: il totale PIE diceva 117 e ne erano 135.** Il numero fu scritto il
> 2026-08-09 (`362b717a`) e da allora **non è più stato toccato**, mentre il registro cresceva di diciotto
> voci. Lo stesso documento lo diceva in due modi diversi: la §1 parlava di **116** voci e questa riga di
> **117** — due numeri vecchi in modi diversi nello stesso file, che è la firma esatta del difetto già
> registrato per i `planned` nella riga `D`.
>
> ⚠️ **Non era un difetto di merge**: `135` era già il valore su `origin/main` (`6e109776`) prima che questa
> sessione iniziasse. Nessun gate confronta questi totali col registro, ed è il motivo per cui sono
> sopravvissuti quattro giorni a ogni `validate` verde.
>
> I tre comandi, che sono quelli della §7 e vanno rieseguiti invece che ricordati:
>
> ```bash
> grep -c '^| \*\*PIE-'     docs/technical/test-manuali-pie.md   # 135  totale
> grep -c '^| \*\*PIE-VIS-' docs/technical/test-manuali-pie.md   #  21  classe B
> grep -c '^| \*\*PIE-MUT-' docs/technical/test-manuali-pie.md   #   2  fuori classe
> ```
>
> `C` **non** è stata contata a mano: è `135 − 21 − 2 = 112`, cioè la definizione della sua riga resa
> aritmetica. La partizione ora è esaustiva e la somma si verifica da sé — prima non lo era, perché
> `21 + 95 + 1` faceva `117` e nessuna delle tre parti veniva dal registro.
>
> ⚠️ **Restano NON rimisurate le righe `A` e `D` e il totale del corpus**: hanno per soggetto gli scenari di
> `Scenarios/`, non il registro PIE, e la loro scomposizione per classe è **umana** — l'avvertenza del
> riquadro del 2026-08-10 vale ancora e non è stata aggirata da questa passata.

> ⚠️ **Rimisurato il 2026-08-10, e il conteggio era rotto in due punti diversi.** La riga `A` diceva già
> **27** mentre il totale sotto continuava a sommare `A 26`; la riga `D` diceva **9** bloccati e **21**
> pianificati quando erano **12** e **29**. Le tre misure sopra — corpus, `Visual`, `Spec` — vengono dai
> comandi della §7; il numero dei `planned` e la ripartizione eseguibili/bloccati vengono da
> ⛔ li calcolava `feature_registry.py shortlist`, uscito con **D-181** il 2026-08-21: oggi non c'è un generatore che li ricavi dalla sorgente, e i numeri in prosa tornano copie.
> **Gli elenchi di dettaglio delle §3, §4 e §6.1 non sono stati rimisurati in questa sessione**: le tre PR
> mergiate il 2026-08-10 hanno aggiunto scenari di movimento e predittivi che vanno ancora attribuiti alla
> loro classe voce per voce. Il totale è vero, la sua scomposizione per file no.

> **Una voce non sta in nessuna delle quattro classi**, ed è meglio dirlo che forzarla dentro.
> `PIE-MUT-BASTION-SLOW` (2026-08-09) è una **verifica di mutazione**: rompere il codice di proposito e
> controllare che cada *esattamente* il test atteso. Non è C — non chiede mouse, editor né giudizio umano, e
> una macchina la eseguirebbe da sola. Non è A — perché la macchina, da sola, **non può garantirsi la
> precondizione**: che nessun altro processo UE tenga `UnrealEditor-RefactorTactics.dll`. Con la DLL bloccata
> il link fallisce (`LNK1104`) e il test gira contro il binario vecchio, cioè **passa per il motivo
> sbagliato**. Serve una persona che scelga il momento, non che guardi lo schermo.
>
> Il modello a quattro classi divide per *dove sta l'oracolo*. Questa voce dice che esiste un secondo asse —
> **chi controlla le precondizioni** — e che finora coincideva col primo. Se ne arriva una seconda, vale la
> pena farne una classe.
>
> 🔴 **La seconda è arrivata, e nessuno se n'era accorto — 2026-08-13.** `PIE-MUT-ACTIONS-ZERO` è nel
> registro accanto a `PIE-MUT-BASTION-SLOW`: le voci di mutazione sono **due**, non una, e la riga qui sopra
> aveva dichiarato in anticipo cosa fare in quel caso.
>
> È il caso più insidioso di numero stantio, perché **non è un numero**: è una **condizione d'innesco**
> scritta correttamente, verificabile con un `grep`, e scattata in silenzio. Un totale sbagliato prima o poi
> stona; una condizione già soddisfatta non stona mai — resta lì a sembrare futura. Nessun gate la controlla,
> per la stessa ragione per cui nessuno controlla i totali di questa tabella.
>
> ➡️ **Aperta, non decisa qui**: se `PIE-MUT-*` diventi una classe **E** — *oracolo automatico, precondizione
> umana* — è una scelta sul modello, e questa passata è documentale. Il conteggio nel frattempo le tiene
> **fuori da `C`**, che è ciò che la riga originale prescriveva; la classe le darebbe un nome, non un numero
> diverso.

> ⚠️ **Corretto il 2026-08-09, e non a occhio.** Questa tabella diceva `A 21` · `D-bloccati 12` ·
> `13 pianificati`. Due numeri erano sbagliati e uno era invecchiato nello stesso giorno in cui è stato
> scritto:
>
> - i **tre** scenari che chiedevano `EnvironmentalActionOwner` non sono più bloccati — la capability è
>   atterrata con `#282` (`75b8264`), poche ore dopo questa pagina. Sono passati in classe **A** da soli,
>   che è il meccanismo del corpus che funziona (§6.1);
> - i **pianificati erano ventuno**, non tredici: §6.2 ne elencava ventuno sotto un totale di tredici.
>   Nessuno li aveva contati, perché contarli a mano è esattamente ciò che nessuno fa due volte.
>
> Nel frattempo `#346` ne ha aggiunti **due** in `Scenarios/Combat/` (`RiktorImpactShotSlows` e il suo
> gemello di controllo `MoveIsFullWithoutSlow`): la classe A arriva a **26** e il corpus a **56**. Le due
> correzioni sono state calcolate su rami diversi nello stesso pomeriggio e riconciliate al merge — che è
> il motivo per cui il totale ora si misura invece di sommarlo.
>
> ⛔ **Non più.** Da qui in avanti i tre numeri **non si misurano con un generatore**: lo scriveva
> in `../../roadmap/scenariomap.shortlist.md` §1 leggendo `Scenarios/`
> e le capability dichiarate in `RTScenarioSession.cpp`, e `shortlist --check` falliva se divergevano. ⛔ Entrambi usciti con **D-181**.
> **La ripartizione A/B/C resta umana** — dipende da dove sta l'oracolo, non dai file — ed è il motivo per
> cui questa pagina continua a esistere.

> ⚠️ **La cartella non è la classe.** **Nove** scenari di `Scenarios/Spec/` sono di **classe A**: i sei
> `Spec.Facing.*`, `Spec.Cover.TemporaryCoverExpires` e i **due** che chiedono `EnvironmentalActionOwner`
> (`Spec.Environment.ElectricPropagation`, `Spec.Environment.WaterQuenchesFire`).
> ⌫ **Erano dieci fino al 2026-09-08, e il decimo era `Spec.Map.BridgeBreaksThePath`**: chiedeva
> `EnvironmentalActionOwner` — disponibile — e risultava acceso, mentre girava a vuoto con `intents: []`.
> Da [#2549](https://github.com/DegrassiAaron/refactor-tactics-main/issues/2549) chiede `ArcModification`,
> che è indisponibile per decisione (`D-046`), quindi è **BLOCKED e non di classe A**. I primi hanno
> `requires` vuoto perché **E16 è chiusa**; il settimo dichiara ancora `CreateCover`, ma quella capability è
> **disponibile** da E9.5, quindi il runner non lo blocca più; gli ultimi tre si sono accesi con `#282`.
> È il meccanismo del corpus che funziona come
> previsto — «si accendono da soli quando la capability atterra» — osservato **tre** volte il 2026-08-09.
> ⚠️ «Non più bloccato» **non vuol dire «verde»**: che le assertion tengano lo dice la suite, non questa
> tabella. Un file si classifica leggendo il suo `requires` e la disponibilità della capability, mai il
> percorso: le cartelle sono storage e non promettono nulla ([`scenario-index-e-tag.md`](scenario-index-e-tag.md) §2).

> 🔁 **Il corpus si rimisura quando cambia un numero di bilanciamento — 2026-08-10, `#131`.**
> Wraith è sceso da 100 a 90 HP ([D-069](../../decisions/RT_PDR_00_Decision_Log.md)) e **11 scenari** sono
> diventati rossi in blocco, tutti con lo **stesso** delta di −10 su un'unità Wraith: `Combat.LineHitsThrough`,
> `Combat.SplashHitsAlliesNotSelf`, `Spec.Environment.{ElectricPropagation, WaterQuenchesFire}`,
> `Visual.Combat.{PushResistance, WaterElectric, WaterElectricCoordinated}`,
> `Visual.Environment.{FireOnEnter, WetExtinguishesFire}`, `Visual.Reaction.{Deflection, Interposition}`.
>
> **Non è un difetto e non è una classe nuova**: è il corpus che fa il suo mestiere. Vale però registrare
> due cose per la prossima volta.
>
> 1. **La forma del rosso è la diagnosi.** Undici fallimenti con delta identico su un'unica unità dicono
>    «una statistica è cambiata», non «undici regole si sono rotte». Un delta *disomogeneo* avrebbe voluto
>    dire l'opposto, e sarebbe stato il momento di fermarsi.
> 2. **La prosa scade insieme ai numeri.** Sei di quegli undici file spiegano l'aritmetica a parole
>    (*«100 − 10 − 8 = 82»*, *«`Wraith` resta a 100 pieni»*). Correggere solo le `expect` avrebbe lasciato una
>    spiegazione che contraddice l'assertion accanto — e la spiegazione è **metà** del valore di uno scenario
>    `Visual.*`, che esiste per dire a una persona cosa deve vedere. Sono state corrette entrambe.

> ⚠️ **Non tutto ciò che sta sotto test è uno scenario, e non basta scriverlo in `Scenarios/` perché lo
> diventi.** Le quattro classi ripartiscono le **verifiche**; una *fixture* è un **ingresso**, e il suo posto
> lo decide ciò che il formato sa esprimere. `FRTScenarioCell` — l'unico modo che uno scenario ha di parlare
> della mappa — porta `Cell`, `bBlocksMovement`, `bBlocksLineOfSight` e `MoveCost`: niente segmenti, niente
> bordi disegnati, niente footprint. Uno scenario è una **partita**, con `scenarioId`, `fixture`, unità,
> intent e turni.
>
> Il caso concreto è [`#619`](https://github.com/DegrassiAaron/refactor-tactics-main/issues/619): chiedeva
> quattro fixture di geometria («segmento solido, angolo, footprint solido, footprint void») in
> `Scenarios/Spec/Map/`. Non sono partite: sono input di una funzione pura, e vanno con i dati di test del
> modulo runtime. Ciò che merita davvero uno scenario è **uno** — la cella stretta che fa fermare
> `ReachableCells` una casella prima — ed è di **classe A**, perché l'oracolo è l'assertion. È
> `Spec.Map.ConstrainedCellCostsMore`, e sta in classe **D** finché non è un file: dichiarato `planned` sotto
> `RT-FEAT-TOOL-MAP-GEOMETRY`, così il warning di `validate` lo tiene visibile come vuole §6.2.
>
> ➕ **Dal 2026-08-13 quella regola ha un owner che la enuncia**:
> [`spec-hex-geometry-authoring.md`](../systems/spec-hex-geometry-authoring.md) §14 dice quali verifiche di quest'area
> vanno in automation e quali in seduta PIE, e ripete che le fixture geometriche vivono in
> `RTOccupancyFixtures.h`. La stessa revisione ha respinto sette scenari `Spec.Environment.*` proposti da un
> handoff: descrivono capability che non esistono, e uno scenario scritto prima della capability verifica il
> nulla — è la classe **D** usata come promessa invece che come inventario.
>
> Regola generale, che questo caso rende esplicita: *se il formato dello scenario non può esprimere
> l'ingresso, il file non appartiene a `Scenarios/`*. Metterlo lì prometterebbe copertura automatica e
> consegnerebbe file che nessun runner esegue — la stessa forma di errore dell'ultima riga di §5, dove dieci
> voci sono **classe D travestita da C**: la collocazione dichiara una promessa che il contenuto non mantiene.

---

## 3. Classe A — automatico, nessun umano

Eseguiti in blocco da `RefactorTactics.Scenario.EveryShippedScenarioRuns`, che **scopre il corpus
dall'indice**: aggiungere un file basta perché venga eseguito, non c'è un secondo passo da ricordare.
Il verdetto è l'assertion. Nessuna di queste righe compare nel registro PIE, ed è corretto che non ci compaia.

| ScenarioId | Arena | Ass. | Cosa fissa |
|---|---|---:|---|
| `Combat.BasicAttack` | r4 | 4 | il colpo diretto arriva e toglie il danno del catalogo |
| `Combat.BlockedByWall` | r4 | 3 | il muro ferma la **vista**, non il passaggio |
| `Combat.CounterStrikesBack` | r4 | 4 | lo scudo assorbe **e** restituisce danno |
| `Combat.FriendlyFire` | r3 | 5 | l'AoE colpisce anche l'alleato — e porta `previewUnit` per il banco dell'anteprima |
| `Combat.LineHitsThrough` | r4 | 4 | la linea prende chi sta sulla traiettoria prima del bersaglio |
| `Combat.NoCounterWhenUnarmed` | r4 | 3 | il contrattacco richiede un'arma: niente reazione implicita |
| `Combat.RiktorImpactShotSlows` | r4 | 4 | lo `Slow` applicato nel **Blast** agisce sul **Move** dello stesso turno: il bersaglio si ferma due celle prima |
| `Combat.MoveIsFullWithoutSlow` | r4 | 3 | il gemello di controllo: senza il colpo, le stesse quattro celle si percorrono tutte |
| `Combat.SplashHitsAlliesNotSelf` | r4 | 5 | l'area prende gli alleati ma **non** chi la lancia |
| `Movement.Basic` | r3 | 2 | il passo singolo arriva sulla cella pianificata |
| `Movement.BasicFailsOnPurpose` | r3 | 1 | **`expected-fail`**: è l'unica prova che l'harness sappia dire «rosso» |
| `Movement.Blocked` | r3 | 3 | una destinazione bloccata non produce un percorso |
| `Movement.Collision` | r3 | 3 | chi cede la cella contesa, e con quale reason |
| `Movement.CollisionChoke` | r3 | 4 | **diagnostico di `CM-02`** ([#2277](https://github.com/DegrassiAaron/refactor-tactics-main/issues/2277)): quando la cella contesa e' l'UNICO varco, lo stallo si ripete e chi entra per primo nega il passaggio **standoci fermo**. Conta gli esiti invece di guardare le sole posizioni: 4 `BlockedContested` + 1 `Moved` su 6 intenti, e **zero** `BlockedByUnit` — il denial non lascia traccia nel TurnLog, perche' il percorso e' rifiutato in pianificazione ([#79](https://github.com/DegrassiAaron/refactor-tactics-main/issues/79)). ⛔ Misura il costo della policy corrente, **non** la cambia: la domanda resta `MOV-4` |
| `Movement.CostlyCorridor` | r4 | 4 | **il banco a corridoio di [#2914](https://github.com/DegrassiAaron/refactor-tactics-main/issues/2914)**: l'unico scenario golden-adiacente che esercita **terreno costoso**. Prima di lui un solo file in tutto `Scenarios/` dichiarava `moveCost` (`AutoBattle/Obstacles.json`), e non era fra i golden: ogni traccia di riferimento girava su pavimento a costo `1`, dove ogni arco dura un micro-step e il resolver si comporta come prima di [`D-381`](../../decisions/RT_PDR_00_Decision_Log.md). 🔑 **Discrimina attraverso l'ESITO, non il tempo**: un `expect` non puo' asserire un micro-step, quindi `X` e `Y` convergono sulla stessa cella con costi d'ingresso diversi — con le durate `X` arriva prima e la prende, senza le durate la contesa e' simultanea e si fermano entrambe. ⛔ **Non ha un inseguitore, e non e' una dimenticanza**: `FindPathAvoiding` esclude le celle occupate, quindi un seguito non e' autorabile in uno scenario — vive nei test C++ che bypassano la pianificazione |
| `Movement.LongWalk` | r5 | 3 | due unità attraversano l'arena su due turni |
| `Movement.SwapRejectedByPlanning` | r3 | 3 | lo scambio diretto A↔B è rifiutato **in pianificazione**, non dal resolver |
| `Spec.Movement.BlastOriginIsPostDashCell` | r4 | 1 | **diagnostico di `CM-04`** ([#2277](https://github.com/DegrassiAaron/refactor-tactics-main/issues/2277)): l'attacco parte dalla cella **post-Dash**, provato in partita e non dedotto. Una barriera di **sola vista** rende il colpo possibile solo dopo lo scatto — se il Blast leggesse la posizione pre-Dash il bersaglio resterebbe a 90 HP, che è ciò che `Combat.BlockedByWall` misura sulla stessa arena. ⛔ La terza posizione della review non esiste: `D-028` dà un solo movimento per turno |
| `Spec.Facing.CoverChoiceCostsTenPoints` | r5 | 2 | **diagnostico di `CM-03`** ([#2277](https://github.com/DegrassiAaron/refactor-tactics-main/issues/2277)): quanto **vale** la postura, in punti. Due scene identiche nello stesso file, stesso pannello e stesso colpo: chi guarda il tiratore chiude a **114**, chi gli dà le spalle a **104**. La differenza — **10** — è l'intera copertura che si accende o si spegne col facing. ⚠️ `FrontHitOnCoverIsSilent`/`RearHitOnCoverIsTraced` asseriscono il **log**; questo asserisce gli **HP** |
| `Spec.Overwatch.ThreeArmedWatchersOnOneEntry` | r4 | 1 | **diagnostico di `CM-05`** ([#2277](https://github.com/DegrassiAaron/refactor-tactics-main/issues/2277)): il **moltiplicatore** del pacing che la DoD di [#166](https://github.com/DegrassiAaron/refactor-tactics-main/issues/166) chiede. Tre linee di Overwatch convergono su una cella, un solo ingresso: si aprono **3** boundary, uno per watcher. Il costo **scala** con le unità armate — a `3,0 s` ciascuno, un passo vale **9 s** dei 20 di `ADR-0004`. ⛔ Non misura secondi: quelli restano `CP 14.6` con decisori veri |
| `Spec.Overwatch.PushSilencesTheWatcher` | r5 | 4 | **registro eseguibile di un comportamento indeciso** ([#2367](https://github.com/DegrassiAaron/refactor-tactics-main/issues/2367)): un guardiano armato e poi **spinto** non fa scattare la reazione su chi attraversa la sua linea — e la cella e' **dentro** la zona, non fuori portata. ⚠️ Vale solo se **nessun compagno** copre il corridoio: `Observers` sono tutta la squadra, e un solo compagno che vede riapre la finestra. 🔴 `UnitHpEquals M1 90` **non asserisce che sia giusto**: asserisce che non cambi per sbaglio — tre delle quattro uscite di #2367 lo rovesciano, e chi ne sceglie una aggiorna la riga nello stesso commit. ➕ Seconda sentinella: **nessuna `decision` dichiarata**, quindi una finestra che tornasse ad aprirsi uscirebbe `ERROR` |
| `Spec.Objective.HeldAgainstAnAdjacentEnemy` | RelayBasin | 3 | **diagnostico di `CM-09`** ([#2277](https://github.com/DegrassiAaron/refactor-tactics-main/issues/2277)): il deadlock temuto dalla review **non è raggiungibile** in v0.1 — con un obiettivo su una cella `ResolveObjectiveControl` non può dare `Contested`. Misura il rischio opposto: chi occupa il Relay segna a ogni Cleanup **senza fare niente**, e chi gli sta a un passo non toglie nulla. Il counterplay posizionale non esiste. ⏳ La contesa arriva con `CP 31.1` ([#1583](https://github.com/DegrassiAaron/refactor-tactics-main/issues/1583)) |
| `Spec.Facing.DerivesFromMove` | — | — | il `Move` fissa `FacingFinalAfterMove`, che **persiste** nel round dopo |
| `Spec.Facing.TurningPathUsesLastCompletedStep` | r4 | 2 | un percorso che **svolta**: il facing è quello dell'**ultimo passo compiuto** (ADR-0008 §2), non del primo né della direzione del viaggio. ⚠️ Scritto il 2026-08-13 perché `DerivesFromMove` è **rettilineo**, e su una linea dritta le tre letture coincidono — non distingueva la regola dalla sua approssimazione |
| `Spec.Facing.DashReorients` | — | — | il Dash riscrive l'orientamento **prima** del Blast |
| `Spec.Facing.TargetingReorients` | — | — | un'azione con bersaglio orienta l'unità *prima* di risolvere (D-020) |
| `Spec.Facing.FrontAttackKeepsGuard` | — | — | `Guard` riduce dentro l'arco frontale |
| `Spec.Facing.BackAttackIgnoresGuard` | — | — | e **non** riduce da dietro: l'emisfero posteriore è scoperto (CP 16.2) |
| `Spec.Facing.BraceHoldsFromBehind` | — | — | `Brace` invece tiene da ogni lato — è ciò che lo distingue da `Guard` |
| `Spec.Facing.SixRelativeSides` | r4 | 1 | la relazione a **sei lati** di `D-126` arriva nel `TurnLog` di un colpo risolto: il lato è `RearLeft`, cioè uno dei quattro che il vocabolario `Front Arc / Flank / Rear` collassava. ⚠️ **Un solo colpo per costruzione**: `LogEventAmount` legge la prima occorrenza e non nomina l'unità, quindi con due colpi asserirebbe sul colpo sbagliato senza diventare rosso |
| `Spec.Facing.OverwatchHitCameFromSide` | r5 | 1 | la stessa relazione a sei lati per un colpo che **non passa da `Plan.Hits`**: il fuoco di Overwatch (`#2128`). Il lato è `Rear`, e il facing di fine turno è `E` — **diversi apposta**: il colpo misura l'orientamento d'**ingresso** nella fase Move, perché `DerivedFromMove` si scrive dopo il ciclo dei micro-step. ⚠️ **Un solo colpo per costruzione**, stessa cautela di `SixRelativeSides`; e il discriminante del fuoco è la **troncatura**, non `ReactionDecision/Chosen`, che non distingue FIRE da HOLD (`#1118`) |
| `Spec.Cover.TemporaryCoverExpires` | r4 | 3 | una copertura temporanea **scade** — il terzo momento, quello che si dimentica. Acceso da E9.5 |
| `Spec.Environment.ElectricPropagation` | — | — | la scarica corre sul grafo dell'acqua **perché un eroe la innesca** — acceso da `#282` |
| `Spec.Environment.WaterQuenchesFire` | — | — | l'acqua spegne le fiamme, e la fonte è un'azione di un eroe — idem `#282` |
| `Spec.Map.BridgeBreaksThePath` | — | — | rompere un arco **annulla** il percorso invece di allungarlo — idem `#282` |
| `Spec.Status.ExpiredIsNotRevoked` | RelayLite | 19 | la **vita di uno status** nel TurnLog: nascita, fine e **perché** è finita ([#3035](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3035)). `Burning` nasce dal terreno con durata 2 e **scade** nel Cleanup di T2 (il tempo); `Wet` nasce legato alla cella e viene **revocato** quando Gadget esce (una mossa). Primo scenario del corpus che asserisce una voce `Status`: `grep -rlE '"category": *"Status"' Scenarios` non trovava nessun file prima di lui. 🔑 **La causa è agganciata al suo momento con `afterEvent`, non solo contata**: il log di uno scenario accumula i turni e i conteggi non hanno una chiave per turno, quindi la prima stesura del file (commit `886d36a81`) lasciava verde una revoca scritta a fine T1, con Gadget ancora nell'acqua: il mutante «revoca a ogni Cleanup» sopravviveva. Con `afterEvent` (commit `fe6d16049`) cade su `UnitAtCell(F1) @ afterEvent(Revoked/Wet)`. 🔑 **La durata non la misura il totale dei PV** (due turni valgono 64 per ogni durata da 2 in su): la distinguono la scadenza e l'`Amount` della nascita. ⚠️ Non prova i valori di bilancio (10, 8 e 2 vengono dal catalogo dei terreni, i 90 PV iniziali da quello degli eroi) né le cause di fine che non sono scadenza o revoca, per esempio `Extinguished`, che ha il proprio test C++ `Environment.Status.ExtinguishedAppearsInTurnLog`. 🔑 **Mutazione eseguita il 2026-11-03 sul resolver, a `fe6d16049`**: cadono scadenza e revoca scambiate, durata del fuoco, esito di nascita, `Amount` sentinella del `Wet`, voci di fine non scritte, fase della voce di nascita e di fine, unità a cui è attribuita la voce di **fine**, revoca a ogni Cleanup. ⚠️ L'unità a cui è attribuita la voce di **nascita**, e le celle `SrcCell`/`TgtCell` di tutte le voci, non sono asserite: un'attribuzione sbagliata lì resterebbe verde. È anche il primo uso di `afterEvent` con `unit` nel corpus |
| `RT_Showcase_Relay_v01` | RelayBasin | 8 | gli 8 turni della showcase, **tutti giocati** dal 2026-09-03 (`#170`): esito `PASS`, 22 assertion, e il corpus golden multi-turno che pinna la partita intera. ⏱️ La riga diceva «5 · **BLOCKED** su 5 capability»: le cinque si sono chiuse una alla volta, e l'ultima — `Objective` — non aspettava una feature ma una **cella** (nessun costruttore di arena posava un obiettivo) |
| `Spec.Objective.PointSurvivesKO` | RelayBasin | 8 | ⏱️ **Da `BLOCKED` a `PASS` con `#170`**, insieme allo showcase e per la stessa riga di fixture. Dimostra che il punto si assegna **dopo** il KO ambientale, dentro lo stesso Cleanup. ⏱️ *La colonna diceva `2` ed è stata rimisurata il 2026-09-03 sul log della suite: `PASS (8/8 assertion, 2 turni)` — il numero era quello dei **turni**, non delle assertion* |
| `Spec.Combat.GuardSpansMultipleHits` | r5 | 7 | ⏱️ **Da [D-408] (2026-09-20) la Guardia non è più un pool ma una riduzione di 15 su OGNI colpo frontale, e questo file asserisce `120`**: tre colpi da 8 si azzerano uno per uno. *Fino ad allora misurava [D-292] — un **pool** da 15, non uno sconto sul primo colpo — e lasciava `116`, dove la regola precedente ancora lasciava `109`. Il file regge tutti e tre i modelli perché misura il caso a più colpi, che è l'unico dove la forma si vede; si chiamava `Spec.Combat.GuardPoolSpansMultipleHits`, nome che nominava il pool, ed è stato rinominato il 2026-10-27 ([#3223](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3223)).* ⚠️ **Scritto perché nessuno esercitava il caso che le distingue** (`#1919`): sopra i 15 del pool le due regole coincidono per costruzione, e il corpus era fatto di colpi da 16 in su. 🔑 **La distinzione è misurata, non dedotta** — mutando `ApplyAbsorptionPool` perché perda l'avanzo, questo scenario cade con `atteso 116, ottenuto 109`. ⚠️ *Al momento della misura era l'**unico** del corpus a cadere, e la riga lo diceva; oggi non è più vero e la correzione è dovuta a una code review: `Visual.Combat.GuardVsBraceUnderSmallHits` (oggi `…DefenseVsNoneUnderSmallHits`) — aggiunto dalla stessa PR, poche ore dopo — mette lo stesso caso e cade identico. Il gemello visivo non toglie valore a questa riga: quello si guarda, questo giudica* |
| `Spec.Reaction.DeflectionPoolSpansMultipleHits` | r4 | 5 | il gemello di `Deflect` della riga qui sopra, e la stessa lacuna trovata due volte: [D-309](../../decisions/RT_PDR_00_Decision_Log.md) ha reso `Deflect` un **pool**, e il corpus non lo misurava perché era fatto di colpi grossi — sopra i 20 del budget pool e delta-sul-primo-colpo coincidono per costruzione. Quattro colpi da 8 contro un budget da 20 lasciano `83`, dove `ApplyFirstHitDelta` lascerebbe `71`. 🔑 **La distinzione è misurata, non dedotta**: mutando `Deflect` su `ApplyFirstHitDelta` questo scenario cade con `atteso 83, ottenuto 71`, ed è l'**unico** dei 117 a cadere — il `comm` fra i due bracci ha una sola riga. ⚠️ **Quattro colpi e non tre**, ma non perché tre non distinguerebbero (darebbero `79`, e senza reazione `71`): con tre l'attesa sarebbe `90`, cioè la vita piena, indistinguibile da un allestimento che non ha prodotto nessun colpo. 🔑 **Non sostituisce `Spec.Reaction.DeflectionReducesByTwenty`**, che misura il *numero* su una partita vera e dichiara di non misurare la *forma*: questo misura la forma. Aperto da `#2190` |
| `Spec.Harness.RepeatedRunsAgree` | r4 | 28 | il **determinismo del runner**: `repeatCount: 5` esegue lo stesso allestimento cinque volte e confronta le tracce byte per byte. Le assertion sono **28** e non 20: `RunRepeated` accumula le 4 di ogni giro e vi aggiunge, per ciascuno dei quattro confronti, un `SameTurnLogAcrossRuns` e un `SameStateHashAcrossRuns`. ⚠️ *La colonna diceva `4 ×5`, cioè il conto senza i confronti — lo stesso tipo di errore corretto nella riga qui sopra, commesso una riga più sotto e trovato da una code review*. ⚠️ **È il primo consumatore della chiave**, che fino al 2026-09-03 era implementata in tutto il percorso — loader, runner, writer, quattro test — e usata da **zero** dei 112 scenari versionati. Non è il corpus di E47.5 e non prova a esserlo: quel checkpoint ha sei casi con i loro nomi |

> ⚠️ `Movement.BasicFailsOnPurpose` è escluso da `EveryShippedScenarioRuns` e verificato **al contrario** da
> `Scenario.ExpectedFailScenariosReallyFail`: deve fallire davvero, e con `FAIL`, non `ERROR`. Se il gioco
> cambiasse in modo da farlo passare, l'unica prova che l'harness sa dire «rosso» smetterebbe di provarlo
> **senza che nulla diventi rosso**. È il caso in cui il verde è il difetto.

---

## 4. Classe B — automatico + occhio

Corpus `Visual.*`: la macchina esegue e verifica lo stato, **la persona giudica se si vede**. Una voce di
questa classe non chiede «lo scenario passa» — quella parte la dicono le assertion, headless, senza aprire
l'editor. Chiede se l'effetto è **leggibile**, **distinguibile da quelli vicini**, e se non suggerisce una
regola diversa da quella che il resolver ha applicato.

**Come si eseguono**: `BP_GameMode` → `Scenario Filter A = animation`, `Scenario To Run = <id>`, Play.
Oppure `rt.Test.Scenario <Id>`. Nessun'altra preparazione: gli scenari portano arena, unità e piani.

| ScenarioId | Fixture | Voce PIE | Cosa deve vedersi |
|---|---|---|---|
| `Visual.Combat.BraceReducesEveryHit` | r4 | `PIE-VIS-BRACE` | `Brace` toglie 10 a **ogni** colpo e non finisce mai |
| `Visual.Combat.Defeat` | r4 | `PIE-VIS-KO` | barra che scende due volte, poi la rimozione — mai prima del colpo. 🔴 **NON e' un banco di animazione, e lo e' stato scritto per errore il 2026-09-06**: lo scenario harness spawna `ARTUnit::StaticClass()` (`RTScenarioSession.cpp:807`), cioe' il **cilindro**, scavalcando `HeroUnitClasses`. Senza Skeletal Mesh `ApplyUnitAnimClass()` esce senza fare nulla: nessun `AnimInstance`, nessuna animazione, **nemmeno in PIE**. `PIE-AS4b` e `PIE-AS4c` erano stati associati qui e sono stati tolti |
| `Visual.Combat.DefeatDuringMove` | r4 | — | Il gemello di `Visual.Combat.Defeat`: identico tranne che all'ultimo turno Phase **muove**, quindi la fase `Move` segue il `Blast`. ⚠️ **Nato come banco per `PIE-AS4c` e non puo' esserlo** (stessa ragione della riga sopra: cilindri). ✅ **Resta valido come regressione LOGICA** della composizione delle fasi — `UnitAtCell` prova che il `Move` avviene davvero, ed e' la premessa su cui la coda di `DefeatBeatSeconds` ha senso |
| `Visual.Combat.FallbackTargetMoved` | r5 | `PIE-VIS-FALLBACK` | il piano rivalidato, non un colpo a caso |
| `Visual.Combat.GuardReducesEveryFrontalHit` | r4 | `PIE-VIS-GUARD` | `Guard` toglie 15 a **ogni** colpo dell'arco frontale, e qui i colpi sono due: 120 → **112** ⏱️ *era «toglie 15 al primo colpo e finisce lì» — la regola pre-[D-292], rimasta qui anche dopo che quella l'aveva superata; riscritta da [D-408] il 2026-09-20* |
| `Visual.Combat.GuardVsBraceFromBehind` | r5 | `PIE-ACC-GUARDBRACE` | gli stessi tre difensori del banco denso (`Visual.Combat.DefenseVsNoneUnderSmallHits`), ma i colpi arrivano dalle **spalle**: il `Brace` resta illeso (120), la Guardia no (101, come chi non ha difesa). Da [D-408] sotto colpi piccoli e frontali le due difese chiudono allo stesso numero, e ciò che le distingue è la direzione ([D-206]). In aggiunta al banco denso, mai al suo posto ([#3888](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3888)) |
| `Visual.Combat.PushResistance` | r4 | `PIE-VIS-PUSH` | Riktor incassa e **non arretra**, Wraith arretra |
| `Visual.Combat.SmokeCapsTargeting` | RelayLite | `PIE-VIS-SMOKE` | il bersaglio **si vede** e non si può colpire |
| `Visual.Combat.WaterElectric` | RelayLite | `PIE-VIS-COMBO` | il bonus viene dal **terreno**, non da chi bagna |
| `Visual.Combat.WaterElectricCoordinated` | r5 | `PIE-VIS-COORD` | la **coordinazione fra due eroi** dentro lo stesso Blast |
| `Visual.Core.PhaseOrder` | r4 | `PIE-VIS-PHASES` | `Dash → Blast → Move` in tre momenti separati |
| `Visual.Environment.FireOnEnter` | RelayLite | `PIE-VIS-FIRE` | **due** momenti distinti: ingresso e Cleanup |
| `Visual.Environment.IceSlide` | RelayLite | `PIE-VIS-ICE` | il terzo passo è **subìto**, non voluto |
| `Visual.Environment.WetExtinguishesFire` | RelayLite | `PIE-VIS-WETFIRE` | un'**assenza**: i danni del Cleanup che non arrivano |
| `Visual.Input.ChargeClick` | TestArena | `PIE-V01-CHARGECLICK` ([#3736](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3736)) ⚠️ *senza prefisso `PIE-VIS-`, come `PIE-PC-GYM`* | allestisce e non gioca: con la carica armata, che cosa fa il click sulla mesh, sulla cella oltre e sul pavimento dell'esagono |
| `Visual.Input.ChargeBeyondRange` | TestArena | `PIE-V01-CHARGECLICK` ([#3736](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3736)) | allestisce e non gioca: la carica oltre la portata, col tratto rosso oltre il punto di arresto |
| `Visual.Input.ChargeBehindCover` | CoverYard | `PIE-V01-DASHCOVER` ([#3793](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3793)) ⚠️ *senza prefisso `PIE-VIS-`, come `PIE-V01-CHARGECLICK`* | allestisce e non gioca: con la carica armata, che cosa fa il click davanti alla barriera alta, oltre la barriera e accanto a essa |
| `Visual.Input.ChargeEnemyInTheWay` | TestArena | `PIE-V01-CHARGEHOVER` ([#3769](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3769)) ⚠️ *senza prefisso `PIE-VIS-`, come `PIE-V01-CHARGECLICK`* | allestisce e non gioca: con la carica armata, l'hover su un nemico dietro un altro nemico noto, il click e il secondo click |
| `Visual.Input.InterceptShotClick` | TestArena | `PIE-V01-PREDICTIVECLICK` ([#4088](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4088)) e `PIE-V01-PREDICTIVEDASH` ([#4091](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4091)) ⚠️ *senza prefisso `PIE-VIS-`, come `PIE-V01-CHARGECLICK`* | allestisce e non gioca: con `InterceptShot` armata, che cosa fa il click sulla cella vuota, sulla mesh di un nemico e sul pavimento del suo esagono; e la predittiva con lo scatto nello stesso turno |
| `Visual.Map.ClosedDoor` | RelayBasin | `PIE-VIS-DOOR` | il giro deve raccontare da sé perché è lungo |
| `Visual.Map.HighCoverBlocks` | **CoverYard** | `PIE-VIS-HIGHCOVER` | la barriera alta **nega**, la bassa una riga sotto **riduce** |
| `Visual.Map.HighGroundNoBonus` | RelayBasin | `PIE-VIS-HIGH` | due colpi **identici**: nessun vantaggio numerico (D-024) |
| `Visual.Map.LowCoverEdge` | RelayBasin | `PIE-VIS-COVER` | la copertura è di un **bordo**, e si vede quale |
| `Visual.Map.MultiLevel` | TestArena | `PIE-VIS-LEVEL` | la salita attraverso l'**unica** transizione |
| `Visual.Map.BlockVolumes` | **BlockYard** | `PIE-HEX-VIZ-BLOCCHI` ⚠️ *senza prefisso `PIE-VIS-`, come `PIE-PC-GYM`* | i **tre** casi in fila — solo-movimento, entrambi, solo-vista — con `entrambi` in mezzo perché il confronto si fa col vicino |
| `Visual.Map.SightWallIsWalkable` | mapRadius | `PIE-VIS-SIGHTWALL` | la cella che nega il tiro **e si attraversa**: porta la lastra **senza** la colonna, ed è l'unico banco in cui la lastra si giudica da sola |
| `Visual.Map.TwoLayersSameColumn` | TestArena | `PIE-VIS-TWOLAYERS` | due unità **alleate** sulla **stessa colonna**, piani diversi: si vedono **entrambe**, e a quote diverse. ➕ Alleate da #3741: da nemiche, con [D-510](../../decisions/RT_PDR_00_Decision_Log.md), non si vedrebbero |
| `Visual.Map.StackedColumn` | TestArena | `PIE-VIS-COLONNA` ([#3741](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3741), [#3743](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3743)) | **da sotto** una piattaforma: due **nemici** sopra, uno sulla testa di chi guarda e uno una cella più in là, e un terzo a terra. Dalla squadra del giocatore si vede **solo quello a terra** ([D-511](../../decisions/RT_PDR_00_Decision_Log.md)). ➕ Ridisegnato da #3743: fino ad allora il controllo era il nemico una cella più in là, che la regola di prima lasciava vedere |
| `Visual.Map.PlatformEdge` | TestArena | `PIE-VIS-COLONNA` ([#3743](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3743)) | **da fuori**: gli stessi due nemici sulla piattaforma, guardati da terra allo scoperto. Si vede quello sul **bordo** e **non** quello una cella più indietro ([D-511](../../decisions/RT_PDR_00_Decision_Log.md)) |
| `Visual.Map.OverTheWall` | TestArena | `PIE-VIS-COLONNA` ([#3743](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3743)) | **da dietro il muro**: chi guarda sta a terra, tre celle dietro il muro di vista. Si vede il nemico in alto, sul bordo della piattaforma, e **non** quello a terra dietro il muro: il muro ferma solo il tratto basso della linea ([D-511](../../decisions/RT_PDR_00_Decision_Log.md)) |
| `Visual.Perception.RememberedCover` | **CoverYard** | `PIE-FOG-PIANTA` ([#3760](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3760)) | le due coperture alle spalle di Gadget, che non le vede piu' ma le ricorda: **contorni a linee della pianta**, non pannelli solidi ([D-520](../../decisions/RT_PDR_00_Decision_Log.md)) |
| `Visual.Map.LayerStack` | **LayerStack** | `PIE-CAM-STRATEGIC-PIANI` ([#3678](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3678)), poi la voce di [#3679](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3679) | tre piani **sovrapposti**, con un'unità propria **sotto** ogni piano più alto: la separazione in strategica, e quale piano è attivo |
| `Visual.Map.LayerVolumes` | **LayerYard** | `PIE-CAM-TINTA-VOLUMI` ([#3706](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3706)) | i tre piani di `LayerStack` con **volumi su ogni piano**: blocchi, coperture alte e basse, porte, fumo e corpi. Si legge a che piano sta un volume dalla sua tinta |
| `Visual.Movement.Charge` | r4 | `PIE-VIS-CHARGE` | la carica si legge diversa dal passo |
| `Visual.Movement.RoughRefusesCharge` | RelayLite | `PIE-VIS-ROUGH` | un rifiuto è **muto**: non deve accadere niente |
| `Visual.Reaction.Deflection` | r4 | `PIE-VIS-DEFLECT` | 22 diventano 2 — una difesa, non un attacco debole |
| `Visual.Reaction.Interposition` | r4 | `PIE-VIS-INTERPOSE` | il colpo **cambia destinatario** a mezz'aria |

<!-- rename-exempt: racconta il 2026-08-09, quando il file si chiamava cosi' -->
> ✅ **La corrispondenza è 1:1 dal 2026-08-09.** Non lo era: `GuardReducesFirstHit` (oggi `GuardReducesEveryFrontalHit`), `BraceReducesEveryHit` e
> `WaterElectricCoordinated` erano nel corpus **senza una voce PIE**, e sarebbero rimasti eseguiti-e-mai-guardati.
> Il difetto viene dal modo in cui il corpus è cresciuto: le tre grammatiche difensive e il secondo scenario
> della combo sono arrivati **dopo** il blocco di 18 voci del 2026-08-08, e la convenzione «ogni scenario
> visivo porta una voce PIE» (§9 di `scenari-validazione-visiva.md`) non ha un controllo che la faccia
> rispettare. Il comando di §7 lo verifica ora, e va eseguito quando si aggiunge uno scenario `Visual.*`.

> 🔴 **Rimisurata il 2026-08-31, e la corrispondenza 1:1 non regge più — ma il rosso è metà di quello che il
> comando segnalava.** Il corpus ha **25** scenari `Visual.*` contro **21** voci `PIE-VIS-*`. Dei quattro di
> scarto, due sono coperti e due no: `Visual.Input.PcGym` ha `PIE-PC-GYM` (una voce vera, con un prefisso
> proprio), `Visual.Map.GrayKitYard` è una **fixture** e non uno scenario-verifica; restano scoperti
> `Visual.Map.SightWallIsWalkable` e `Visual.Map.TwoLayersSameColumn`, entrambi **PASS e mai guardati**.
>
> ⚠️ **La convenzione da far rispettare non è quella che il comando misurava.** «1:1 fra `Scenarios/Visual/`
> e `PIE-VIS-*`» lega la copertura al **prefisso dell'ID**; ciò che serve è che ogni scenario visivo abbia
> **una qualche** voce che lo guardi. `PIE-PC-GYM` lo dimostra: copre il suo scenario senza chiamarsi
> `PIE-VIS-`. Il comando corretto è in §7 e incrocia gli `ScenarioId` con **tutte** le righe `PIE-`.

### 4.1 Scenari compositi di acceptance — dove vivono, e perché lì

Un composito prepara **una** scena da cui si giudicano più criteri: è `1↔N` per costruzione, quindi non
potrebbe soddisfare un invariante `1:1` sul prefisso. Deciso il 2026-08-31, misurando:

**Stanno in `Scenarios/Visual/`, come ogni altro scenario di classe B.** Non è una comodità: §2 dichiara che
la classe si legge dal percorso — *«**B** se sta in `Scenarios/Visual/`, altrimenti **A**»* — e la **A** è
*«la macchina esegue e giudica, nessun umano»*. Collocare fuori un composito di acceptance lo dichiarerebbe
auto-giudicante, cioè l'esatto contrario di ciò che è. Il percorso qui **non è organizzazione: è tipizzazione**.

**Il nome determina la cartella.** Misurato sul corpus: `scenarioId` ↔ percorso coincidono **96 volte su 96**,
senza una sola eccezione — eredità del disegno in cui *l'ID era il percorso*, come ricorda
[`RTScenarioIndex.cpp`](../../../Source/RefactorTactics/ScenarioHarness/Authoring/RTScenarioIndex.cpp) là dove introduce
il presidio sui duplicati (*«finché l'ID era il percorso il filesystem la rendeva impossibile»*). Il secondo
segmento è **sempre un dominio** — `Combat`, `Map`, `Environment`, `Movement`, `Reaction`, `Core`, `Input` —
mai una milestone. Quindi:

| Composito | File | Gemello già esistente |
|---|---|---|
| `Visual.Perception.Acceptance` | `Scenarios/Visual/Perception/Acceptance.json` | `Scenarios/Spec/Perception/` — 5 file |
| `Visual.Hud.FirstPlayable` | `Scenarios/Visual/Hud/FirstPlayable.json` | `Scenarios/Spec/Hud/` — 2 file |

⚠️ **I nomi proposti dal piano operativo erano `Visual.V01.PerceptionAcceptance` e `Visual.UI.FirstPlayableHUD`,
e violano entrambi il vocabolario vivo**: `V01` sarebbe il primo segmento-milestone del corpus — e invecchierebbe
con la v0.1 — mentre `UI` non compare in nessuno dei 96 ID, dove il dominio si chiama `Hud`. Cinque domini
esistono già su entrambi i lati (`Combat`, `Environment`, `Map`, `Movement`, `Reaction`): `Spec/<Dominio>` è
l'oracolo automatico, `Visual/<Dominio>` lo stesso dominio guardato da una persona. `Perception` e `Hud` hanno
finora **solo** il lato `Spec/`, e i due compositi sono esattamente il lato mancante.

**Ciascuno porta la propria voce PIE con prefisso proprio**, come `PIE-PC-GYM`: `PIE-ACC-PERCEPTION` e
`PIE-ACC-HUD`. Non voci `PIE-VIS-*` ombrello — un composito che prepara dieci verifiche non si giudica con un
sì/no unico, e le voci reali restano quelle già registrate. La voce del composito dichiara che **la scena è
leggibile e allestita**; i criteri restano dove sono.

➕ **Scritti il 2026-08-31**, nello stesso giorno di questa sezione: i due file sono nel corpus e le due voci
— `PIE-ACC-PERCEPTION` e `PIE-ACC-HUD` — sono nel registro. ⚠️ **Ma nessuno dei due e' mai stato eseguito**,
ne' headless ne' in PIE: nascono `NOT RUN`, e il loro stato lo dice. La convenzione `scenarioId` ↔ percorso
regge con loro dentro — **98 su 98** — e il comando di §7 non li segnala piu' come scoperti.

---

## 5. Classe C — solo input umano

Le voci del registro PIE che **nessuno scenario può sostituire**. La ripartizione qui sotto è per sezione del
registro — che è verificabile — con la ragione per cui serve una persona.

> 🔑 **Il totale non si scrive qui.** Vive **sotto la tabella**, alla riga «Somma», ed è l'unico posto in cui
> va aggiornato. ⚠️ Questa frase ne portava uno — *«141 voci del registro PIE»* — ed era **la somma parziale
> delle prime dieci righe**: il totale progressivo della tabella tocca `141` dopo la decima riga e `175` dopo
> la diciassettesima, cioè i due stati che la nota di rimisura qui sotto documenta. Non era una misura
> rivale, era un **fossile**, sopravvissuto perché la rimisura del 2026-09-03 aggiornò la tabella e non
> l'intestazione. Rimosso il 2026-09-05: un numero derivato mantenuto in **due** sedi è andato alla deriva
> quattro volte in tre settimane, e questa era la sede senza gate. Il dettaglio di ogni voce (esito
atteso, stato, copertura headless già esistente) resta in [`test-manuali-pie.md`](../test-manuali-pie.md), che
ne è l'owner: qui non se ne ricopia nessuno, perché è esattamente la duplicazione che questo repository ha già
pagato quattro volte.

| Sezione del registro | Voci | Perché serve una persona |
|---|---:|---|
| Checklist principale (materiali, editor mode, bot) | 56 | **Gesto e asset**: drag, gizmo, Undo, materiali da creare in editor. Un test può dire che `HandleClickOnCell` ha scelto la cella giusta, non che il mouse ci arrivi |
| Partita su griglia esagonale (M6) | 22 | **Ciò che solo l'occhio vede**: unità centrate sui centri-cella, fluidità del playback, nessun residuo di griglia quadrata. ⚠️ *«La logica è coperta headless per 5 voci su 15»* era la misura del 2026-08-09 e il denominatore è cambiato due volte da allora: la copertura headless **non è stata rimisurata**, quindi resta citata alla sua data invece di essere adattata al nuovo totale |
| Contenuto della v0.1 | 28 | **Leggibilità e asset**: che il giocatore *capisca* dal log, che l'arancione del fuoco amico si **noti**, che l'asset mappa si editi a mano |
| Strumenti di leggibilità | 3 | **Giudizio a schermo puro**: `PIE-PREVIEW-AREA` ha già trovato due difetti che nessun test poteva vedere — un contorno disegnato sotto il cilindro, e un linguaggio che parlava di celle mentre la domanda era sulle unità |
| Mini v0.1 Autobattle (E47) | 5 | **Ciò che si guarda mentre gira da solo**: la board che si legge da due canali, e la partita non presidiata *registrata* invece che dichiarata. ➕ **La quarta è `PIE-V01-PREPWINDOW` (2026-09-06, [#2386](https://github.com/DegrassiAaron/refactor-tactics-main/issues/2386)), e nessuno scenario può sostituirla — non per una capability mancante, ma **per costruzione**: la finestra di preparazione si arma in `OnPlanningTimeout`, e `RTScenarioSession` chiama `LockInAndResolve()` **diretto** (`:1477`) dopo `SetPlanningSeconds(0.f)` (`:946`). L'harness non attraversa quel ramo, ed è la proprietà per cui la finestra non mette tre secondi d'attesa in ogni run headless. ⛔ Uno scenario scritto per questa voce sarebbe **verde senza aver provato niente** ➕ **La quinta è `PIE-V01-SPECTATOR-ROSTER`** (2026-09-09, [#2744](https://github.com/DegrassiAaron/refactor-tactics-main/issues/2744)), e la ragione è diversa dalla quarta: non è un ramo che l'harness non attraversa, è un **widget che l'harness non monta**. `RTScenarioSession` non costruisce lo Screen HUD, quindi «due liste a schermo» non ha nemmeno un soggetto in headless — e i test che esistono provano il **dato** che le due query restituiscono, non che una persona le distingua guardando |
| Frontend shell e ciclo di partita (E46) | 6 | **Il layout dentro il binario**: la navigazione è un `USTRUCT` puro e si prova headless — che una schermata si legga, che il focus si veda, che il modale copra, no |
| **Kit graybox degli oggetti di mappa** (`D-152`) | 6 | **L'oracolo di «è leggibile» non esiste nell'harness**, e §10 del contratto lo dichiara invece di sottintenderlo: silhouette in scala di grigi, a tre distanze di camera |
| Il gesto dell'autore — tool Geometry (#712) | 9 | **Ciò che vive solo nell'occhio di chi disegna**: ghost, snap, Undo e residui. La parte verificabile — legalità e cottura — sta nel runtime, con i suoi test |
| Scenario Test Harness | 7 | **Ciò che l'utente non deve dover fare**: «premo Play e parte da solo», e un esito che si legga **senza aprire l'Output Log** |
| Verifiche di mutazione — **solo `PIE-V01-ARENA`** | 1 | La sezione ne contiene **tre**, ma le due `PIE-MUT-*` sono *fuori classe* e vanno contate a parte. `PIE-V01-ARENA` resta C a pieno titolo: chiede l'editor |
| Durata, ritmo e scala | 7 | **Cronometro**: producono numeri di playtest, non superano gate. Si misura il **2v2** e lo si registra come tale |
| Bot — leggibilità delle decisioni | 5 | **Il perché, non il cosa**: un test può dire che lo score era il più alto, non che la scelta sembrasse sensata a chi guarda |
| Formato e icone | 2 | **Riconoscibilità alla dimensione reale** dell'HUD, e il caso di **errore** del formato |
| ~~Stati del personaggio (E34)~~ | ~~10~~ | ⛔ **Uscite dalla classe C il 2026-09-05** — erano *«classe D travestita da C»* per ammissione di questa riga, e sono state spostate dove il loro nome dice: **§6.4**. La sezione del registro le dichiara *«tutte dipendenti da un sistema che non esiste… non perché siano eseguibili oggi»*, quindi la riclassificazione non è un giudizio nuovo ma la conseguenza di uno già scritto in due sedi |
| La sonda di movimento — tool Probe (#711) | 3 | **Il colore e il perché**: la sonda dice *`Reachable`* o *`NoRoute`* nel log, ma che il designer distingua i quattro motivi guardando la griglia è un'altra domanda |
| La sonda: le coordinate sul pavimento (#1920) | 2 | **Leggibilità a schermo**: che `(q,r,L)` si legga alla distanza di lavoro, e che il costo non copra la coordinata |
| Velo e obiettivo in partita (`E13.8`, `D-241`) | 2 | **Ciò che il giocatore deve poter dedurre**: che l'obiettivo si veda contendere, e che il velo non lo nasconda a chi lo tiene |
| Scenari compositi di acceptance | 5 | **Che la scena sia allestita e leggibile** — le voci ombrello di `Visual.Perception.Acceptance` e `Visual.Hud.FirstPlayable`. I criteri restano dove sono |
| PC Gym — la palestra del PlayerController (#1859) | 1 | **Il gesto**: la palestra esiste per provare l'input, e l'input non si prova senza mouse |
| Gate visivo end-to-end della slice | 1 | **La catena intera vista da una persona**, che nessuna assertion attraversa da capo a fondo |

**Somma: 171** — e la somma è il punto.
`56 + 22 + 28 + 3 + 3 + 6 + 6 + 9 + 7 + 1 + 7 + 5 + 2 + 3 + 2 + 5 + 2 + 1 + 1` va confrontata con la
riga `C` della §2 **prima** di toccare l'una o l'altra.

> ⏱️ **Rimisurata il 2026-09-05: da `179` a `169`, e lo scarto è di `10` — tutto da una riga sola.** Le
> `PIE-STATE-01`…`-10` (E34) sono uscite dalla classe C verso **§6.4**: nessuna voce è nata o morta, e
> nessuna delle altre diciannove righe si è mossa. `179 − 10 = 169`, e la riga `C` della §2 è stata
> aggiornata nello stesso passaggio.
>
> ⚠️ **E il secondo metodo di §7 non torna, e va detto invece che sistemato in silenzio.** Il conteggio
> diretto `totale − PIE-VIS − PIE-MUT` dà oggi `223 − 28 − 2 = 193`, contro le `169` di questa tabella:
> **24** di scarto. Non è un errore di somma — è che i due metodi hanno smesso di misurare la stessa
> popolazione: il diretto assume che *ogni* voce non-`VIS` non-`MUT` sia di classe C, e da oggi non è più
> vero, perché **10** sono di classe D. Restano **14** non spiegati, che sono le voci entrate nel registro
> dopo il 2026-09-03 (il totale è passato da `216` a `223` in un giorno) più le sezioni che la
> ripartizione non ha ancora. 🔑 **Il metodo diretto va corretto o ritirato**, e finché non lo è la
> tabella è l'unica misura di classe C: due metodi che divergono non sono *«due metodi indipendenti che
> concordano»*, che è ciò che questo documento chiede da sé.

> 🔴 **Rimisurata il 2026-09-03, e il difetto del 2026-08-13 e del 2026-08-25 si è ripetuto una terza volta,
> identico: mancavano sei sezioni intere.** La tabella dichiarava **141** su quattordici righe; il registro ha
> **venti** sezioni di classe C, e la somma si è mossa di **34** — da `141` a `175`. La scomposizione, che
> deve chiudere per intero o non è un audit:
>
> · **12** dalle sei sezioni che mancavano del tutto — *La sonda di movimento* `3`, *Le coordinate sul
>   pavimento* `2`, *Velo e obiettivo* `2`, *Scenari compositi* `3`, *PC Gym* `1`, *Gate visivo end-to-end* `1`;
> · **22** da **otto** righe rimaste indietro — *Checklist* `48→56` (+8), *Il gesto dell'autore* `4→9` (+5),
>   *Contenuto della v0.1* `22→26` (+4), e a +1 ciascuna *M6*, *Strumenti di leggibilità*, *Mini Autobattle*,
>   *Scenario Test Harness* e *Durata, ritmo e scala*.
>
> `12 + 22 = 34`, e il totale torna. ⚠️ **La prima stesura di questa nota non chiudeva**: diceva `11 + 21 = 32`
> contro un salto di 34, perché contava *Scenari compositi* a `2` — mentre la sua stessa tabella dice `3`, da
> quando questa PR ha aggiunto `PIE-ACC-GUARDBRACE` — e dichiarava **sette** righe indietro invece di otto.
> Trovato da una code review. Una somma che non chiude in un audit dei conteggi è il difetto che l'audit
> cerca, commesso dall'audit: *«una somma giusta fa credere corretti gli addendi»*, e una sbagliata li fa
> credere tutti da rifare.
>
> 🔑 **La causa è quella già scritta nel 2026-08-25, e la previsione che quella nota faceva si è avverata**:
> *«chi aggiunge una sezione al registro PIE non ha modo di sapere che esiste questa tabella»*. Nessun gate
> confronta le due, e da **D-182** non c'è più nemmeno l'inventario dei documenti. Finché è così, questa
> tabella si rimisura **col comando qui sotto a ogni tocco del registro** — non periodicamente, e mai
> incrementandola a mano.

> 🔴 **Rimisurata il 2026-08-25, e il difetto del 2026-08-13 si è ripetuto identico: mancavano tre sezioni
> intere.** La tabella dichiarava **112** su **dieci** righe; il registro ha **quattordici** sezioni di
> classe C. Fuori c'erano *Mini v0.1 Autobattle* (`2`, E47, aggiunta il 2026-08-22), *Frontend shell*
> (`6`, E46, il 2026-08-24) e *Il gesto dell'autore* (`4`, #712, il **2026-08-13** — cioè aggiunta al
> registro lo **stesso giorno** in cui questa nota dichiarava di aver chiuso il difetto, e mai entrata qui).
> Tre righe erano inoltre indietro: **Checklist** `43 → 48`, **M6** `16 → 21`, **Durata** `5 → 6`.
>
> ⚠️ **Il totale non torna sommando: `12` sezioni mancanti più `11` di arretrato più le `6` di questo giro.**
> Chi avesse scritto `112 + 6 = 118` avrebbe pubblicato un numero sbagliato di ventitré con la somma che
> *sembrava* tornare — ed è esattamente il caso che il registro PIE registra per sé: *«una somma giusta fa
> credere corretti gli addendi»*. I due metodi indipendenti sono il comando qui sotto, sezione per sezione,
> e il conteggio diretto `164 − 21 PIE-VIS − 2 PIE-MUT = 141`.
>
> 🔑 **E la ragione per cui si ripete non è la distrazione**: chi aggiunge una sezione al registro PIE non ha
> modo di sapere che esiste questa tabella. Il gate che avrebbe potuto dirlo non c'è mai stato, e da
> **D-182** non c'è più nemmeno l'inventario dei documenti. Finché è così, questa riga si rimisura **a ogni
> tocco del registro** — non periodicamente.

> 🔴 **Rimisurata il 2026-08-13, e il difetto non era in un numero: era in una sezione mancante.** Questa
> tabella dichiarava **95** e ne elencava nove sezioni; il registro ne ha **dieci** di classe C. Mancava
> *«Verifiche di mutazione»* per intero — comprese le due `PIE-MUT-*` che la §2 conta come fuori classe, e
> `PIE-V01-ARENA` che non lo è. Due sezioni erano inoltre indietro: **Checklist** da `31` a `43`,
> **Contenuto della v0.1** da `18` a `22`.
>
> ⚠️ **La prima passata di oggi aveva corretto la §2 e si era fermata lì**, lasciando questa tabella a
> dichiarare `95`. Il documento sarebbe uscito dalla correzione **contraddicendosi ancora**, che è esattamente
> il difetto che quella correzione dichiarava di aver chiuso. Il confine «la scomposizione per classe è
> umana, non la tocco» vale per le righe `A` e `D` — che hanno per soggetto `Scenarios/` — e **non** per
> questa, che ha per soggetto il registro PIE ed è misurabile con lo stesso comando.
>
> ```bash
> awk '/^#{2,3} /{s=$0} /^\| \*\*PIE-/{c[s]++} END{for(k in c) print c[k], k}' \
>     docs/technical/test-manuali-pie.md | sort -rn
> ```

**Una parte della classe C si riproduce con uno scenario, e vale la pena saperlo**: `PIE-PREVIEW-AREA` si
allestisce in un clic con `Scenario To Run = Combat.FriendlyFire` e `Scenario Turn Pause Seconds = 30`, grazie
al campo `previewUnit`. Non la rende automatica — l'oracolo resta l'occhio — ma toglie l'allestimento a mano,
che è la parte che fa saltare le sedute. Dove un allestimento del genere è possibile e non c'è, è lavoro
utile: **`previewUnit` è presentazione e non cambia l'esito**, verificato da
`Scenario.PreviewUnitDoesNotChangeTheOutcome`.

**La finestra di reazione si apre al giocatore solo con `playerReactionWindows`** ([#3634](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3634)). Nell'auto-run
il ramo dello scenario esce dal `BeginPlay` del GameMode prima di `HookReactionWindow`, quindi senza la chiave una
guardia di un'unità non-bot esce `NoDecider` e a schermo non compare niente. Con la chiave la sessione aggancia il
view model del controller che guarda e lo sgancia al teardown; uno slot già legato resta di chi l'ha legato.
⚠️ **Non è presentazione pura come `previewUnit`**: in PIE risponde il giocatore, e il TurnLog porta `Timeout` o
`Chosen` dove headless c'è `NoDecider`. Le `expect` di uno scenario che la dichiara devono valere per ogni risposta,
e la premessa — che la finestra si apra davvero — la prova `Scenario.PlayerReactionWindowsOpenToTheController`. Il
loader la rifiuta con `decisions` e con `freeRun`. ⛔ **E la finestra si apre per ogni proprietario non-bot,
anche avversario**: in partita la squadra avversaria è del bot e il caso non esiste, in uno scenario sì. Uno scenario
con la chiave arma reazioni solo sulla squadra di chi guarda, o dà al bot quelle dell'altra. Il primo banco è
`Visual.Reaction.OverwatchWindow`; accanto a lui, per i testi plurali dell'`HOLD` di D-411 ([#3807](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3807)), `Visual.Reaction.OverwatchWindowTwoEntries` (due entrati e due offerti) e `Visual.Reaction.OverwatchWindowThreeEntries` (tre entrati, due offerti da una condizione dichiarata).

---

## 6. Classe D — dichiarato, non eseguibile

### 6.1 Scritti e `BLOCKED` — le specifiche eseguibili

`Scenarios/Spec/` contiene scenari che descrivono una feature **che non esiste**. Dichiarano la capability in
`requires`, escono `BLOCKED` nominandola, e si accendono da soli quando atterra. `BLOCKED` è trattato
**verde** da `EveryShippedScenarioRuns`: trattarlo come rosso renderebbe irrazionale scriverne in anticipo.

> ✅ **Il meccanismo ha funzionato, e si è visto tre volte il 2026-08-09.** I sei `Spec.Facing.*` scritti per
> E16 hanno `requires` **vuoto** da quando l'epic è chiusa; `Spec.Cover.TemporaryCoverExpires` si è acceso con
> E9.5; e i tre `EnvironmentalActionOwner` con `#282`. Girano, giudicano, e sono di classe **A**. Nessuno ha
> dovuto ricordarsi di «promuoverli» — è la differenza fra uno scenario-spec e una nota in un documento.

Gli **otto** rimasti (l'elenco misurato era in
`scenariomap.shortlist.md` §1 — ⛔ file rimosso con **D-181**; oggi si rimisura col comando in coda alla tabella):

| ScenarioId | `requires` | Epic che lo accende |
|---|---|---|
| ~~`Spec.Objective.PointSurvivesKO`~~ | ~~`Objective`~~ | ✅ **acceso il 2026-09-03** da `#170`, che posa l'obiettivo su `RelayBasin` e sblocca la capability. È lo stesso file di cui §3 dichiara il `PASS` |
| ~~`Spec.Overwatch.HoldThenFire`~~ | ~~`DecisionBoundary` `Facing`~~ | ✅ **non è più bloccato**: `DecisionBoundary` è fra le disponibili da `#512` fase B, e `Facing` **non esisteva come capability** — era il doppione di `DeclaredRotation`, riconciliato il 2026-08-13. Il file oggi chiede `DecisionBoundary` e basta |
| `Spec.Perception.HeardNotSeen` | `Perception` | E13 (`#151`) |
| ~~`Spec.Predictive.WhiffOnEmptyCell`~~ | ~~`PredictiveAction`~~ | ✅ **acceso il 2026-08-10** da E18 (`#225`): `PASS`, 4/4 assertion su 2 turni |
| ~~`Spec.Brace.ProfileChangesResponse`~~ | ~~`DecisionBoundary` `ReactionClash`~~ | ✅ **acceso il 2026-08-19** dalla fetta 4: chiede `ReactionProfile`, uscita dalle non disponibili con quella slice. La coppia scritta qui non era più la sua da due settimane |
| `Spec.Clash.ReadBeatsStand` | `ReactionClash` | E14 · CP 14.7 |
| `Spec.Clash.StandBeatsShift` | `ReactionClash` | E14 · CP 14.7 |
| `Spec.Clash.ShiftBeatsRead` | `ReactionClash` | E14 · CP 14.7 |
| `Spec.Clash.TieAppliesOnce` | `ReactionClash` | E14 · CP 14.7 |
| `Spec.Movement.AntiDashTriggerIgnoresMove` | `SemanticTrigger` | `#704` |
| `Spec.Movement.TeleportSkipsIntermediateCells` | `Teleport` | `#704` |
| `Spec.Movement.TripwireOnCrossEdge` | `SpatialTrigger` `Teleport` | `#704` |

> 🔴 **Rimisurata il 2026-09-03, e la tabella sbagliava in tutti e tre i modi possibili.** Dichiarava
> **nove** bloccati e ne sono **otto**; tre dei nove elencati non lo erano più — due accesi da issue chiuse
> e uno mai bloccato da ciò che la riga diceva; e **tre mancavano del tutto**, i `Spec.Movement.*` di
> `#704`, che sono entrati nel corpus senza che nessuno aggiungesse la riga. ⚠️ **La contraddizione era
> già dentro questo documento**: §3 dichiarava `PointSurvivesKO` a `PASS` mentre §6.1 lo elencava fra i
> bloccati, e nessun gate confronta due sezioni dello stesso file. La misura non si incrementa a mano —
> si rifà incrociando i `requires` del corpus con `KnownUnavailableCapabilities()`:
>
> ```bash
> # i requires di ogni scenario, contro le capability dichiarate NON disponibili in RTScenarioSession.cpp
> python - <<'PY'
> import json, os
> unavail = {"ReactionClash","Perception","SpatialTrigger","SemanticTrigger","Teleport","NeverAvailable"}
> for root, _, names in os.walk("Scenarios"):
>     for n in [x for x in names if x.endswith(".json") and not x.startswith("_")]:
>         d = json.load(open(os.path.join(root, n), encoding="utf-8-sig"))
>         req = set(d.get("requires") or [])
>         for t in d.get("turns", []): req |= set(t.get("requires") or [])
>         if req & unavail: print(d["scenarioId"], sorted(req & unavail))
> PY
> ```
>
> ⚠️ **L'allowlist va riletta dal codice, non da qui**: `KnownUnavailableCapabilities()` è la sua unica
> fonte, e una copia in questo documento sarebbe la seconda lista da tenere allineata — il difetto che
> `RTScenarioSession.cpp` documenta per sé nello stesso punto in cui separa i due insiemi.

> **`EnvironmentalActionOwner` era diversa dalle altre**, e la differenza si è vista nell'esito: il sistema
> **esisteva ed era chiuso** (CP 8.3, 8.5, 9.4 verdi), mancava solo **chi possiede** le azioni. Non era
> un'epic da costruire ma una issue di cablaggio — `#282` — e infatti è l'unica delle cinque capability
> mancanti che sia stata chiusa in giornata. Il confine resta dichiarato nel codice: la capability **non**
> copre `Action.Ignite` né `Action.ModifyArc`, che per [D-046](../../decisions/RT_PDR_00_Decision_Log.md)
> restano senza owner in v0.1.

### 6.2 Pianificati nel Feature Registry — non ancora scritti · **63**

Dichiarati in `feature-registry.yaml` sotto `scenarios: {planned: [...]}`, il che li fa comparire come
**warning** in `feature_registry.py validate`. ⛔ Quel validator è uscito con **D-181** (2026-08-21) e il warning con lui: oggi non c'è meccanismo. Era questo: un piano che non diventa un file
resta visibile invece di sparire.

> 🔴 **Questa cella diceva `56` ed era ferma di sette, misurato il 2026-08-16.** Non è una svista di
> battitura: il numero non aveva un comando in §7 — la sezione ne elenca otto, e nessuno contava i
> `planned`. La shortlist **generata** diceva già `59` nello stesso repository, quindi due viste
> divergevano e solo una si aggiornava da sola. Ora il comando c'è (§7, ultimo blocco) e il valore si
> rimisura invece di ricordarlo.

> ➕ **+4 il 2026-08-16 dal consolidamento *Mini v0.1 Autobattle*** (`D-145`, epic
> [#952](https://github.com/DegrassiAaron/refactor-tactics-main/issues/952)): i quattro `AutoBattle.*`
> di `RT-FEAT-MATCH-AUTOBATTLE`.
>
> | Scenario | Cosa dimostrerà |
> |---|---|
> | `AutoBattle.OpenField` | La partita non presidiata si chiude su terreno neutro: nessun input, un vincitore |
> | `AutoBattle.Obstacles` | Il layout cambia le decisioni — è il gate che dice che la mappa è gameplay e non sfondo |
> | `AutoBattle.Hazard` | Una superficie pericolosa modifica l'esito in modo deterministico |
> | `AutoBattle.Objective` | La partita può finire per obiettivo, non solo per eliminazione |
>
> ⏻ **SUPERATO il 2026-09-28: i quattro esistono, versionati.** `git ls-files 'Scenarios/AutoBattle/*.json'`
> elenca `ArenaV01`, `Hazard`, `Objective`, `Obstacles`, `OpenField` — e `Objective.json` porta turni veri,
> non uno stub. Li ha sbloccati **`E47.4`**, chiusa il 2026-08-21, esattamente come la riga qui sotto
> prevedeva. ⚠️ Il capoverso resta leggibile perche' la ragione che descriveva era **reale finche' lo e'
> stata**, e perche' [#2477](https://github.com/DegrassiAaron/refactor-tactics-main/issues/2477) lo citava
> come stantio: chi arriva da quella issue deve trovare qui la correzione, non il silenzio.
>
> ~~**Restano `planned` per l'oracolo, non per il tempo**~~, come i sei di CP 11.8: il formato di scenario
> enumera i turni uno per uno (`FRTScenarioTurn`) e una partita autobattle **non sa in anticipo quanti
> turni durerà**. Scriverli oggi produrrebbe un `ERROR` — difetto del test — non un `BLOCKED`, che è la
> forma legittima di una specifica anticipata. Li sblocca **E47.4**
> ([#957](https://github.com/DegrassiAaron/refactor-tactics-main/issues/957)), che **segue** — senza esserne
> bloccata — il seam `DecisionProvider` di [D-101](../../decisions/RT_PDR_00_Decision_Log.md)
> ([#542](https://github.com/DegrassiAaron/refactor-tactics-main/issues/542)).
> 🔴 **La riga diceva «non si apre prima», ed erano due errori in uno** (corretti il 2026-08-16):
> il free-run non è bloccato da nulla — `PlanBotsForTest()` esiste, serve un ciclo — e il numero era in
> conflitto col grafo, che scriveva `#512`. Sono issue diverse: `#512` è il `DecisionProvider` delle
> **finestre di reazione** (CP 15.3 metà B), `#542` è il seam **generale**.
>
> ⚠️ **Quattro scenari, una sola arena.** `FRTScenarioCell` permette già a uno scenario di modificare le
> celle che gli interessano sull'arena generata — ostacoli, costo, blocco della vista — quindi non servono
> quattro mappe versionate. È la clausola che la sorgente stessa chiedeva.

> ➕ **+6 il 2026-08-12 dal reconciliation di roadmap** — tutti e sei di
> `RT-FEAT-UI-POINTER-INTERACTION` (CP 11.8): cinque `Visual.UI.*` e uno `Spec.Privacy.*`.
> Restano `planned` per la ragione dichiarata in testa a questa sezione — **manca l'oracolo**, non il tempo:
> l'esito atteso di un click è la casella della matrice di
> [`spec-pointer-interaction.md`](../systems/spec-pointer-interaction.md) §5, e finché il `PlayerController` non ha un
> **contesto esplicito** quell'esito non è leggibile da uno scenario in nessun formato. `Spec.Privacy.HiddenEnemyHoverNoLeak`
> ha in più una dipendenza di contenuto: il filtro di rilevamento sull'hover è E13.
> Referto: [`../../archive/roadmap-plans/roadmap-reconciliation-2026-08-12.md`](../../archive/roadmap-plans/roadmap-reconciliation-2026-08-12.md).

> 🔴 **E un settimo non si aggiunge, il 2026-08-13.** Un sorgente di consolidamento proponeva di estendere la
> grammatica di scenario con `hover` / `lmb` / `rmb` / `pointerMode` per coprire il contratto del puntatore.
> **Rifiutato, e per la regola di questa cartella**: il formato non ha quelle chiavi, e aggiungerle prima che
> esista un produttore runtime renderebbe l'harness il **primo** produttore della capability — cioè più
> capace del gioco. È lo stesso criterio che tiene `DeclaredRotation` fuori dalle capability disponibili.
> I quattro nomi proposti (`Spec.UI.Mouse.EnemyInspectIsReadOnly`, `…TargetCellUnderUnit`,
> `…InteractionReasonPrivacy`, `…GhostFocusDoesNotEdit`) sono già coperti, per contenuto, dai sei `planned`
> qui sopra: non servono altri nomi, serve l'oracolo.
>
> ✅ **Lo stesso criterio era violato altrove, e si è chiuso in giornata.** La capability `PredictiveAction`
> era dichiarata disponibile in `RTScenarioSession.cpp` motivandolo con *«un canale che il gioco ha già»*:
> alla misura del 2026-08-13 **mattina** quel canale non esisteva — `PlannedAttackCell` non aveva alcun
> produttore in `Player/` o `UI/`. I quattro scenari che usano `targetCell`
> (`Spec/Cover/TemporaryCoverExpires`, `Spec/Facing/FrontHitOnCoverIsSilent`,
> `Spec/Facing/RearHitOnCoverIsTraced`, `Spec/Predictive/WhiffOnEmptyCell`) erano stati lasciati verdi per
> scelta, col debito su [`#737`](https://github.com/DegrassiAaron/refactor-tactics-main/issues/737).
> **La sera `#737` è atterrata**: `ARTPlayerController::HandleTargetCell` scrive i due campi, la motivazione
> è tornata vera e quei verdi ora dicono qualcosa di vero sul giocatore.
>
> ✅ **E `DeclaredRotation` è entrata la sera stessa** — l'ultima delle tre asimmetrie storiche di
> quell'elenco, dopo `ReactionPlanning` (#601) e `PredictiveAction`. La chiave `facing` è in
> `FRTScenarioIntent`, la capability è disponibile, e i due scenari nuovi dimostrano la rotazione dichiarata
> sul percorso reale: `Spec.Facing.IllegalDeclaredRotationIsRejected` (rifiutata, non corretta) e
> `Spec.Facing.StationaryDeclaredRotationApplies` (da fermo si ruota liberi). Il secondo esiste perché il
> primo, da solo, passerebbe anche con un resolver che rifiuta **ogni** rotazione.
>
> 🔴 **E qui è emerso un buco che non riguarda solo il facing.** Togliendo `DeclaredRotation` dalle
> capability, i due scenari passano a `BLOCKED` e **l'intera suite resta verde**: `EveryShippedScenarioRuns`
> accetta `BLOCKED` per costruzione — giustamente, è il meccanismo che permette di versionare uno scenario
> prima della sua capability — ma per uno scenario che *oggi gira davvero* quell'accettazione lascia
> scoperta proprio la regressione che conta. Il rimedio esisteva già per la reazione (#601) e ora c'è anche
> qui: `RefactorTactics.Scenario.DeclaredRotationScenariosPass` pinna l'esito a `Pass`.
>
> ⚠️ **Vale per ogni scenario che passa da `BLOCKED` a verde**: quando una capability atterra, l'ancora va
> scritta **nello stesso commit**, o la capacità appena guadagnata può sparire in silenzio.
>
> 🔎 **E i sei `planned` qui sopra ora hanno l'oracolo.** Il contesto esplicito esiste
> (`ARTPlayerController::GetPointerContext`), quindi la ragione dichiarata in testa — *manca l'oracolo, non
> il tempo* — non vale più per tutti e sei. Restano bloccati da altro:
> `Visual.UI.DoorHoverAndInteract` da #74/#613, `Visual.UI.ReactionWindowPreemptsWorldInput` da E14,
> `Spec.Privacy.HiddenEnemyHoverNoLeak` da E13, e i due `Visual.UI.SelectMoveCancel`/`TargetEnemyConfirmCancel`
> dalla grammatica di scenario per il puntatore, che resta deliberatamente non aggiunta.

> 🔴 **Perché i `planned` non si scrivono tutti in una volta — misurato il 2026-08-12.** Tentando di
> scriverli fino alla v0.2 (**42**: 23 in v0.1, 19 in v0.2), l'ostacolo non è il tempo ma l'**oracolo**: uno
> scenario si scrive solo se il numero atteso esiste già nel repository. Il conto:
>
> | Motivo per cui non si scrive | Quanti |
> |---|---:|
> | i valori sono `PROPOSED FOR PLAYTEST`, non canone (`Spec.TimeBank.*`, `Spec.Clash.*`) | 13 |
> | dipende da una **decisione aperta** (`BAS-1`…`BAS-4` per i profili, `AE-2` per le soglie) | 10 |
> | la feature è `DESIGNED` e il comportamento non esiste (`Spec.Map.*`, `Spec.Bot.*` tattici) | 11 |
> | il roster non esiste ancora (`Team.Sentinel.*`, `Team.Resonance.*` sono E35/v0.2) | 2 |
> | ✅ **scritto e verde** | **1** |
>
> ⚠️ E una scoperta che vale oltre il conteggio: **`requires` copre il runtime mancante, non un `ActionId`
> inesistente**. `Spec.ActionEconomy.OverwatchReservesMovementSlot` è stato scritto, eseguito e **rimosso**:
> il loader rifiuta il file perché `Action.Overwatch` **non è nel catalogo core** (`grep` → zero occorrenze),
> e un file che non si carica fa fallire `ShippedScenariosAreValid` — cioè rompe il gate per tutti. Un
> `BLOCKED` dichiarato con `requires` presuppone che il **dato** esista e manchi solo il **codice**.
>
> ➕ **+6 il 2026-08-12 dal consolidamento dell'action economy** — quattro `RT-FEAT-ACTION-MOVEMENT-COMPAT`,
> uno `RT-FEAT-ACTION-PLAN-VALIDATION`, uno `RT-FEAT-ACTION-COOLDOWNS`. Il kit ne proponeva **dodici**
> (`AE-S01`…`AE-S12`), in una convenzione di nomi che il repository non usa. Sei sono caduti per ragioni
> diverse, e la differenza conta: due **contraddicono `D-028`** (`Dash + attacco + Move` e
> `Brace + attacco + movimento` non sono legali come regola generale — lo scatto occupa lo slot movimento, e
> `Brace` occupa la principale); due sono **bloccati su `FAC-12`** e si scrivono quando la decisione esiste,
> non prima; due sono **assorbiti** — «densità da fermo» non ha un fatto proprio, e la privacy del piano è
> già di `RT-FEAT-NET-PRIVATE-PLANNING`. Il sesto sopravvissuto è riformulato:
> `OverwatchReservesMovementSlot` asserisce la **causa** di [D-070](../../decisions/RT_PDR_00_Decision_Log.md)
> invece del divieto di `Dash`, che è una conseguenza.
>
> ⚠️ **Uno dei sei non si scriverà con questa epic**, e resta `planned` di proposito: `Spec.ActionEconomy.PathLengthChangesEffect` dipende dai **fatti del percorso** (`AE-3`), non dal profilo di movimento, ed è dichiarato *in prestito* sotto `RT-FEAT-ACTION-MOVEMENT-COMPAT` finché `AE-3` non ha una feature propria. Stesso motivo per cui `Spec.ActionEconomy.SprintEnhancesMomentum` è scrivibile solo a metà: la parte «lo Sprint potenzia» esiste, la parte «di quanto» dipende da quante celle hai percorso. Registrato in [`../../gameplay/spec-compatibilita-azioni-movimento.md`](../../gameplay/spec-compatibilita-azioni-movimento.md) §6. Referto:
> [`../../archive/roadmap-plans/action-economy-consolidamento-2026-08-12.md`](../../archive/roadmap-plans/action-economy-consolidamento-2026-08-12.md) §6.
>
> ➕ **+13 il 2026-08-11 dal consolidamento Bot/AI** — tre `RT-FEAT-BOT-FAIRNESS`, cinque
> `RT-FEAT-BOT-TACTICAL`, tre `RT-FEAT-BOT-BELIEF`, due `RT-FEAT-BOT-PREDICTIVE`. Il sorgente ne proponeva
> **33**, in una convenzione di nomi (`AI.<Area>.<Caso>`) che il repository non usa: sarebbe stato un secondo
> spazio di nomi accanto a quello che l'indice e l'harness già risolvono. Venti dei 33 descrivevano
> comportamenti di feature senza spec né gate — un nome pianificato per un sistema che non ha ancora una
> forma è un nome che verrà rinominato. Referto:
> [`../../archive/roadmap-plans/bot-ai-consolidamento-2026-08-11.md`](../../archive/roadmap-plans/bot-ai-consolidamento-2026-08-11.md) §4.4.
>
> ⚠️ **Il titolo di questa sezione diceva «38» mentre il suo primo paragrafo diceva «trentaquattro»**, ed
> erano entrambi vecchi. Rimisurato il 2026-08-11 su `scenariomap.shortlist.md`, che è **generato**: è la
> sola cifra di questa pagina che non si scrive a mano, e va letta di lì.

> ⚠️ **Erano dichiarati «13», poi ventuno, poi ventitré, poi trentotto, poi trentaquattro**: tredici
> fra `Clash` e `TimeBank`, dieci fra `State.*`/`Team.*`/`Stress.*`, sei fra `Brace` e `Overwatch`, cinque
> `Spec.Map.*`. **È la prima volta che il numero SCENDE**, e per due motivi diversi che vale la pena non
> confondere: dei **quattro di `BAL-1`**, tre sono stati **scritti** il 2026-08-10 (`#401`, verdi al primo
> run) e il quarto — `Spec.Brace.PushBeyondGuardThreshold` — è stato **cancellato**, non rinviato: chiedeva
> una spinta di 2 che [D-074](../../decisions/RT_PDR_00_Decision_Log.md) ha deciso di non introdurre, quindi
> non ha più un soggetto. Un piano che sparisce perché la decisione l'ha reso privo di oggetto non è un
> piano evaso.
> I `TimeBank` sono passati da 8 a 10 con la riconciliazione di `#361` (sotto); i sei di Brace/Overwatch e i
> cinque di `Spec.Map.*` arrivano dai triage del 2026-08-10, da **due rami diversi** — ed è così che il
> numero è andato fuori sincrono un'altra volta: ogni ramo aveva ricalcolato il totale sulla **propria** base,
> uno diceva 28 e l'altro 29, e nessuno dei due era giusto sull'unione.
>
> ⛔ **Il numero non si rimisura più con un generatore.** `feature_registry.py shortlist` e
> `scenariomap.shortlist.md` sono usciti il 2026-08-21 (**D-181**) col Feature Registry, e con loro il
> registro degli scenari pianificati da cui il conteggio si ricavava.
>
> ⚠️ **E un comando scritto a mano qui aveva già sbagliato**: il `python -c` che questa nota portava prima
> del generatore camminava solo le voci `- planned:` in forma di lista e non vedeva la forma `planned:` a
> chiave nuda — dava **24** dove il vero numero era **34**. Chi ne riscrive uno parta da lì, e conti
> **entrambe** le forme.

| ScenarioId pianificato | Feature | Release |
|---|---|---|
| `Stress.4v4.CoreRoster` | `RT-FEAT-STRESS-4V4` | v0.1 · E17 (`#221`) |
| `Team.Conflux.GadgetPhase.ConductiveFlood` | `RT-FEAT-FACTION-SCENARIOS` | v0.2 |
| `Team.Constrine.RiktorWraith.OnlyExit` | idem | v0.2 |
| `Team.Sentinel.SteelMurdock.HoldTheLine` | idem | v0.2 · richiede E35 |
| `Team.Resonance.AuroraKwang.FrozenAnchor` | idem | v0.2 · richiede E35 |
| `State.Phase.Flow` · `State.Gadget.Charged` · `State.Riktor.Bulwark` · `State.Howitzer.Siege` · `State.MultiState.Stress` | `RT-FEAT-CHARACTER-STATE` | v0.4 · E34 (`#244`) |
| `Spec.Clash.HiddenUntilReveal` · `Spec.Clash.RevealIsFixedDeadline` · `Spec.Clash.Determinism` | `RT-FEAT-REACTION-CLASH` | v0.1 · E14 · CP 14.7 |
| `Spec.Brace.AnchorResistsDisplacement` · `…FlowRedirectsToLegalHexOnly` · `…DeflectOffersOnlyLegalSides` | `RT-FEAT-REACTION-PROFILE` | v0.1 · E14 · CP 14.7 |
| `Spec.Overwatch.ConductiveDischargeUsesStandardConduction` · `…PressurePushChangesResolvedPath` · `…FrontlineFollowsFacing` | `RT-FEAT-REACTION-OVERWATCH` | v0.1 · E14 · CP 14.4 |
| `Spec.TimeBank.GraceDoesNotDrain` · `…DrainsAfterGrace` · `…NeverBelowZero` · `…TimeoutCostsFullWindow` · `…TimeoutSpendsNoCharge` · `…ClashCostsFullWindow` · `…BotDrainsLikePlayer` · `…ExhaustionKeepsResponsesLegal` · `…ReplayReadsRecordedBank` · `…PacketOrderInvariant` · `…ControlLoadScalesInitialBank` · `…ControlLoadNeverExtendsWindow` · `…TimeoutIgnoresPreferredResponse` | `RT-FEAT-CORE-DECISION-TIME-BANK` | v0.1 · E14 · CP 14.8 |
| `Spec.Map.WallCrossesCellStillStandable` · `…FootprintCollisionBlocksCell` · `…NinetyDegreeCornerBakesCorrectly` | `RT-FEAT-MAP-STANDABILITY` | v0.1 · E23 · CP 23.6 |
| `Spec.Map.ValidCellsBlockedTransition` · `…DoorOpensTransition` | `RT-FEAT-MAP-TRANSITION-CLEARANCE` | v0.1 · E23 · CP 23.7 |
| ✅ `Spec.Map.Interaction.SwitchOpensDoor` · ✅ `…SwitchControlsMultipleDoors` · ✅ `…OpenFailsDependentMoveBlocks` | `RT-FEAT-MAP-INTERACTION-GRAPH` | v0.1 · E23 · CP 23.4 (`#833`) |

> ✅ **Tutti e tre esistono dal 2026-09-02** ([#833](https://github.com/DegrassiAaron/refactor-tactics-main/issues/833)),
> in `Scenarios/Spec/Map/Interaction/`, eseguiti dai tre test `RefactorTactics.InteractionGraph.*Scenario`.
> Erano dichiarati qui da agosto e non erano scrivibili: fino ad allora il formato scenario non sapeva dire
> né una **porta** né un **binding**.
>
> ⚠️ **Il terzo ha richiesto un corridoio, e la ragione vale per chiunque ne scriva altri**: nella prima
> stesura l'unità arrivava a destinazione lo stesso, non attraversando la porta chiusa a chiave ma
> **aggirandola**. Un movimento che il motore può deviare non è «dipendente» dall'apertura, e l'assertion di
> posizione misurava il pathfinding invece della porta. Sette celle `blocksMovement` rendono quel bordo
> l'unico ingresso.
>
> 🔑 E la posizione da sola non basterebbe comunque: con un'operazione **atomica** il rollback lascerebbe
> tutto chiuso e l'unità ferma **lo stesso**. È il conteggio `DoorOpened == 1` a separare `D-150` dal suo
> contrario — verificato mutando `D2` da `Locked` a `Closed`, che fa cadere **entrambe** le assertion.

> ➕ **I `Spec.TimeBank.*` passano da dieci a TREDICI il 2026-08-17** ([D-156](../../decisions/RT_PDR_00_Decision_Log.md),
> [D-157](../../decisions/RT_PDR_00_Decision_Log.md)): `ControlLoadScalesInitialBank`,
> `ControlLoadNeverExtendsWindow` e `TimeoutIgnoresPreferredResponse`. Il numero è la somma delle righe
> marcate `harness` nella tabella §13 di [`../../gameplay/spec-decision-time-bank.md`](../../gameplay/spec-decision-time-bank.md),
> **riparsata**, non incrementata a mano — ed è la stessa disciplina che questa pagina ha già dovuto imparare
> due volte qui sotto.
> ⚠️ **Quattro voci nate nello stesso giro NON entrano in questo conteggio, e la ragione è il livello, non
> l'importanza**: `PreferredResponseFallsBackWhenStale`, `PreselectionSpendsNoCharge` e
> `PreferredResponseKeepsAllowedResponses` sono `estende` — le ospita un test C++ che esiste già, e
> duplicarle come file darebbe due verità sullo stesso comportamento; `QuickConfirmReachableWithinGrace` è
> `funzionale · UI`, perché la **preselezione è uno stato di interfaccia** e il TurnLog registra la risposta
> committata, non ciò che era evidenziato. Un oracolo che l'harness non ha non diventa harness perché lo
> scriviamo nella colonna.
> ⚠️ **I conteggi delle note datate qui sotto non sono stati riscritti**: dicono ciò che era vero alla loro
> data, e correggerli li renderebbe falsi due volte.

> ✅ **I tre `Spec.Clash.*` e i dieci `Spec.TimeBank.*` sono scrivibili — rimisurato il 2026-08-13.** Questa
> sezione ha portato per giorni le due note qui sotto, che li dichiaravano *impossibili*: erano vere quando
> furono scritte e hanno smesso di esserlo il **2026-08-10**, senza che nessuno le riaprisse.
> `ERTAssertionKind` ha oggi **otto** assertion, non cinque — alle cinque di stato finale (`UnitAtCell`,
> `TurnsCompleted`, `UnitHpEquals`, `UnitAlive`, `UnitFacing`) si sono aggiunte `LogEventCount` e
> `LogEventOrder` (`#318`) e `LogEventAmount` (`#361`, commit `a7e4677b`, verificata su parser, valutatore e
> test). Le tre leggono il TurnLog, che è esattamente ciò che mancava. Restano **da scrivere**: li scrivono
> CP 14.7 e CP 14.8, e non aspettano più nulla dell'harness.

> ~~⚠️ **I tre `Spec.Clash.*` non sono «da scrivere»: oggi sono *impossibili*.**~~ *(superata il 2026-08-10)*
> Era la stessa situazione già incontrata dal facing prima di CP 16.1: le assertion leggevano **tutte lo stato
> finale**, e questi tre chiedono esattamente il contrario — che una scelta non sia visibile *prima* di un
> certo evento, che il reveal non anticipi, che due run producano lo stesso `LogHash`. Gli altri quattro
> `Spec.Clash.*` esistevano già perché il loro esito è osservabile nello stato finale.

> ~~⚠️ **Gli otto `Spec.TimeBank.*` hanno lo stesso problema, ma per intero.**~~ *(superata, e sbagliata due
> volte nel frattempo)* Sono **dieci** dalla riconciliazione di `#361`, non otto; e la frase «nessuno dei tre»
> con cui la nota si apriva non aveva alcun antecedente — nel blocco non c'era nessun «tre». Il contenuto che
> resta vero è il **perché**: riguardano quanto tempo è stato speso, cioè un valore che vive nel TurnLog e non
> nello stato finale della mappa, ed è per questo che l'assertion sul contatore era il blocco. Il conteggio di
> ciò che quella capability ha sbloccato è **tredici** — tre `Spec.Clash.*` più dieci `Spec.TimeBank.*` — mai
> undici.

> 🔴 **La lezione è la forma del difetto, non i numeri.** `#318` e `#361` sono state chiuse il 2026-08-09 e la
> terza assertion è atterrata poche ore dopo; le righe che le dichiaravano bloccanti sono rimaste in **quattro**
> derivati — questa sezione, il commento di `feature-registry.yaml`,
> `scenariomap.shortlist.md` §6.2 e il «prerequisito bloccante» di
> [`#319`](https://github.com/DegrassiAaron/refactor-tactics-main/issues/319) — per **quattro giorni**, tutte
> con lo stesso numero sbagliato. Chiudere l'issue che porta una capability non chiude le righe che la
> dichiaravano assente: quelle si cercano per **numero di issue**, non per argomento.

> ✅ **I cinque `Spec.Map.*` sono il caso opposto, e vale la pena dirlo.** Non chiedono nessuna assertion
> nuova: «l'unità è arrivata» e «l'unità è rimasta dov'era» si scrivono con `UnitAtCell`, che c'è. Quello che
> manca è **il dato**, non l'oracolo — le celle cotte da geometria arrivano con CP 23.6/23.7, in v0.2. Sono
> quindi `planned` per una ragione diversa dai tredici sopra, e non entrano nel conteggio di ciò che `#318`
> e `#361` hanno sbloccato.
>
> Con un'eccezione da non nascondere: `Spec.Map.NinetyDegreeCornerBakesCorrectly` verifica anche LOS e
> traiettoria vicino all'angolo, e lì l'oracolo diretto non esiste — si osserverebbe **di rimbalzo**, dal
> danno andato a segno o no (`UnitHpEquals`). È un oracolo indiretto, e un test che misura la vista contando
> ferite è più fragile di quanto sembri. Va deciso quando `MAP-2` si chiude.

> ✅ **I tre `Spec.Map.Interaction.*` sono stati scelti, non trascritti — 2026-08-14, [D-138](../../decisions/RT_PDR_00_Decision_Log.md).**
> Il consolidamento del dominio muri/porte
> ([referto](../../roadmap/plans/walls-doors-interaction-spec-panel-2026-08-13.md)) ne proponeva **quattordici**,
> distribuiti su privacy, rete, Operations e authoring. Tre sono entrati, e il criterio è l'unico che conti:
> **hanno un oracolo oggi**. «L'unità è arrivata oltre la porta» e «l'unità è rimasta dov'era» si scrivono con
> `UnitAtCell`, che c'è.
>
> Gli altri undici sono rimasti fuori, e non per prudenza:
>
> - i cinque di **privacy** (`HiddenControllerRelation`, `NoHiddenRelationLeak`, `KnownToOneTeamOnly`…)
>   passerebbero **per assenza di rete**, non per correttezza — un test che non può fallire non è un test.
>   Il loro oracolo nasce con `E27` (v0.3, Team Knowledge) e diventa verificabile con `E40` (v0.5);
> - i tre di **identità e validazione** (`StableIdSurvivesCook`, `DuplicateBindingFailsValidation`…) non sono
>   scenari: nessuna delle otto `ERTAssertionKind` legge l'identità di una struttura o l'esito di una
>   validazione d'asset. Vivono in automation, e le issue `#832`/`#833` li elencano lì;
> - i tre di **scala** (`Gate.MultiTransitionLarge`, `Operations.InteractionScale`…) misurano performance su
>   mappe che `E30` (v0.4) non ha ancora prodotto.
>
> 🔴 È la stessa forma già pagata dai `Spec.Clash.*`, ruotata: **là** un oracolo mancante teneva bloccati
> scenari scrivibili, e le righe che li dichiaravano impossibili sono sopravvissute quattro giorni alla
> capability che li sbloccava. **Qui** il rischio è l'opposto — scrivere lo scenario prima dell'oracolo e
> lasciarlo verde per assenza. Un `BLOCKED` che scivola in verde non lo denuncia nessuno.

<!-- rename-exempt: racconta il 2026-08-10, quando il file si chiamava cosi' -->
> ✅ **I `BAL-1` non sono più in questa lista: chiusi il 2026-08-10** (`#401`, `#402`). Tre scritti e verdi
> al primo run — `Spec.Brace.GuardAndBraceOnMixedHit`, `Spec.Brace.BraceWinsOnSecondHit` (oggi `…GuardWinsOnFrontalHits`) e
<!-- rename-exempt: la riga dichiara la rinomina: sostituirla la renderebbe muta -->
> `Spec.Combat.RiktorIsPushedLikeAnyone`, quest'ultimo **rinominato** da `…BastionIgnoresAllPushes` perché
> [D-075](../../decisions/RT_PDR_00_Decision_Log.md) ha deciso dall'altra parte e il nome previsto avrebbe
> significato il contrario del file. Il quarto, `Spec.Brace.PushBeyondGuardThreshold`, **non nasce**: chiedeva
> una spinta di 2 che [D-074](../../decisions/RT_PDR_00_Decision_Log.md) ha deciso di non introdurre, riscrivendo
> invece la clausola di `Brace`. Oracolo e fixture erano quelli previsti — `UnitHpEquals`, `UnitAtCell` e
> `Hero.Muiren.PressureJet` (16 danni **e** `Push 1` nello stesso colpo) — e nessuna capability nuova è servita.
>
> Vale la pena notare **perché** questi quattro mancavano: `Guard` e `Brace` hanno ciascuno i propri scenari
> e nessuno li guarda **insieme**. È la stessa forma del *dato senza consumatore*, ruotata — qui i
> consumatori ci sono, manca il test che li confronta.

> ✅ **Aggiornato il 2026-08-09** (`#318`, PR di `feat/318-assertion-turnlog`). Le prime due primitive
> esistono: `LogEventCount` (con `value: 0` per l'assenza) e `LogEventOrder`. **I tre `Spec.Clash.*` sono
> quindi scrivibili** — restano da scrivere, ed è lavoro di CP 14.7, non di #318.

> ⚠️ **I sei `Spec.Brace.*` / `Spec.Overwatch.*` del 2026-08-10 sono bloccati da altro, e la differenza
> conta.** Non aspettano una capability dell'harness — un anti-displacement e una lista di risposte legali si
> osservano benissimo con `UnitAtCell` — aspettano una **decisione**: quali siano i quattro profili di `Brace`
> e di `Overwatch` è `BAS-1` e `BAS-2` in [`../../OPEN_DECISIONS.md`](../../OPEN_DECISIONS.md). Scriverli prima
> significherebbe fissare in un file eseguibile un contenuto che nessuno ha approvato, ed è il modo più
> efficace di far sembrare decisa una proposta. Sono in **classe D per scelta**, non per debito tecnico.
> Origine e triage: [`../../roadmap/plans/baseaction-signatures-spec-panel-2026-08-10.md`](../../roadmap/plans/baseaction-signatures-spec-panel-2026-08-10.md).
>
> Per i `Spec.TimeBank.*` l'affermazione «una sola capability li sblocca tutti» **non reggeva alla verifica**.
> I tre punti sono stati riconciliati il 2026-08-09 con l'issue **`#361`**, e il risultato è questo:
>
> 1. **il contatore ha un formato deciso.** `spec-turnlog.md` §4.2 dichiara una categoria `Decision` in coda a
>    `ERTLogCategory` e **due** voci — `BankConsumed` e `BankAfter` — con il valore in `Amount`. Non tre:
>    `BankBeforeMs` è la somma delle due voci adiacenti della stessa decisione, e ciò che §6 della spec del
>    bank vieta è ricostruire il residuo sommando la *storia*, non leggere due numeri scritti accanto. Nessun
>    campo nuovo in `FRTTurnLogEntry`, quindi il formato serializzato non cambia versione;
> 2. **il livello è deciso e vale `harness`** per dieci scenari. §13 li classificava `golden` perché, quando
>    fu scritta, un file non poteva verificarli: con `LogEventCount`/`LogEventOrder` (`#318`) e il contatore
>    di cui sopra, possono — ed è la forma migliore, per la stessa ragione di §6.3. Due (`OverwatchTimeoutIsHold`,
>    `HoldKeepsReactionArmed`) **estendono un test C++ esistente** e non diventano file: duplicarli darebbe due
>    verità sullo stesso comportamento;
> 3. **le liste non divergono più, e la divergenza era descritta male.** Misurata: §13 elenca **20 nomi** in 18
>    righe (non 13), questa mappa ne elencava 8, e gli orfani erano **zero** — `ClashCostsFullWindow` e
>    `PrivacyNoBankLeak` esistono entrambi nella spec. Mancavano invece qui `NeverBelowZero`,
>    `ExhaustionKeepsResponsesLegal` e `PacketOrderInvariant`; ed era di troppo `PrivacyNoBankLeak`, che è
>    `funzionale · M10` — multiplayer, quindi fuori dalla v0.1 offline.
>
> Conteggio onesto dopo la riconciliazione: **tredici** scenari sbloccati — i tre `Spec.Clash.*` e i dieci
> `Spec.TimeBank.*` — e nessuno di essi è scritto. Li scrivono CP 14.7 e CP 14.8.
> ✅ **L'assertion sul contatore è fatta**, e questa riga diceva il contrario fino al 2026-08-13:
> `LogEventAmount` è atterrata il **2026-08-10** con `a7e4677b`, poche ore dopo la decisione di formato che la
> sbloccava. Dei tredici scenari non ne resta bloccato **nessuno** dall'harness — restano da scrivere, che è
> un'altra cosa.

Le **10 voci `PIE-STATE-*`** del registro sono la controparte umana di questi cinque: nascono ⏳ e restano ⏳
finché E34 non esiste. Stanno nel registro perché il ciclo *docs → epic → scenario → PIE* resti chiuso, non
perché siano eseguibili.

### 6.3 Dichiarati e mai scritti — la fascia D che non è atterrata

La **fascia D** di [`scenari-validazione-visiva.md`](../runbooks/scenari-validazione-visiva.md) elenca 8 scenari `Visual.*`
descritti come «scritti adesso con `requires`». **Nessuno degli otto file esiste**, verificato il 2026-08-09:
nessun `Visual.*` del corpus dichiara un `requires` diverso da `Reaction`, che è disponibile.

Quattro dei temi sono stati poi scritti come **`Spec.*`** (Overwatch, Predictive, Objective, Perception), che
è la forma migliore — una specifica eseguibile invece di una vetrina cieca. I restanti quattro
(`Visual.Facing.Cone`, `Visual.Intercept.Revalidation`, `Visual.CoverWindow.OpenFireSeal`,
`Visual.Interaction.DoorGraph`) non esistono in nessuna forma.

Non è un difetto da correggere scrivendo otto file: è una **fascia da riscrivere** come intenzione, perché
oggi promette file che non ci sono. Registrato in §8.

> 🔵 **La camera non è nemmeno in fascia D, ed è un caso diverso da quello sopra** *(2026-08-14)*.
> `RT-FEAT-UI-TACTICAL-CAMERA` ha `scenarios: []` e gate `scenario: todo`: **zero** scenari, né scritti né
> pianificati né promessi. `grep -ci camera docs/technical/scenario-map.md` rispondeva **0** prima di questa
> riga. Non è una promessa non mantenuta come i quattro `Visual.*` — è un'assenza che **nessun documento
> dichiarava**, e la differenza conta: una fascia D sbagliata si corregge riscrivendo l'intenzione, un vuoto
> non dichiarato non ha niente da correggere finché qualcuno non decide cosa vada verificato.
>
> Il consolidamento del *Camera Roadmap v1.0* ne ha proposti **34**
> ([triage](../../roadmap/plans/camera-roadmap-v1-triage-2026-08-14.md)), e **nessuno è stato aggiunto qui**:
> i loro nomi (`CAMERA-BASIC-PAN-ZOOM-ROTATE`, `CAMERA-CUTAWAY-ROOF`, …) non seguono la convenzione del
> corpus — `Visual.*`, `Spec.*`, `Movement.*` — e **la maggior parte** verifica sistemi che non esistono:
> Strategic View, Camera Director, `ActiveLayer`, cutaway, spectator, marker verticali. Uno ScenarioId
> scritto prima del suo soggetto è una voce che esce `BLOCKED` e resta a sembrare copertura.
> ⚠️ **«La maggior parte» è deliberatamente non un numero.** La prima stesura diceva «trenta dei
> trentaquattro», che nessuna partizione dei 34 nomi produce — e stava accanto a un `grep -ci camera → 0`
> misurato, quindi si leggeva come misurato anch'esso. Contarli richiederebbe decidere caso per caso se un
> nome descrive un sistema assente, e quella classificazione non è stata fatta. Trovato in code review.
>
> ✅ **La classificazione ORA È FATTA — §11.3, dal 2026-09-23 (`#1809`).** Le tre colonne sono
> `scrivibile ora 6 · bloccato da <issue> 24 · scartato con ragione 4`, somma **34**. 🔑 **E «la maggior
> parte» era giusta in sostanza e sbagliata in ampiezza**: i nomi che verificano un sistema assente sono
> **24**, non trenta — quattro degli altri non sono bloccati ma **non sono scenari affatto** (un'opzione
> di accessibilità, una misura di tempo, un gate packaged, un canary che ha già un owner), e sei hanno il
> soggetto **vivo e coperto da test**. Il numerale resta fuori da questa riga: sta in §11.3 con la tabella
> che lo produce.
>
> Quello che oggi **è** verificabile senza inventare sistemi sono `FocusOn` e `FrameOwnTeam`, e non serve
> uno scenario: sono automation test puri, aperti come
> [#865](https://github.com/DegrassiAaron/refactor-tactics-main/issues/865). La camera entra in questo
> documento quando avrà qualcosa che un occhio deve guardare — non prima. Registrato in §9.
>
> ➕ **E da quando avrà quel qualcosa, il nome si forma con §11**, che `#1809` ha scritto per questo:
> prefisso `Visual.Camera.*`, tre segmenti, e un criterio a due comandi per dire se il soggetto esiste.
> ⛔ **§11 non aggiunge nessun nome qui**: la riga qui sopra — *«non prima»* — resta in vigore parola per
> parola, e i sei nomi `scrivibile ora` sono nomi **coniabili**, non scenari.

---

### 6.4 Voci del registro che descrivono un sistema che non esiste · **10**

Le prime tre fasce di classe D sono **scenari**. Questa è la quarta, ed è fatta di **voci del registro
PIE** — stessa proprietà, popolazione diversa: *dichiarate, non eseguibili*.

| Sezione del registro | Voci | Perché non è classe C |
|---|---:|---|
| Stati del personaggio (**E34**, `post-v0.1`) — `PIE-STATE-01` … `PIE-STATE-10` | 10 | Non aspettano **una persona**: aspettano **un sistema**. Nessun operatore può eseguirle oggi, per quanto tempo abbia — e una voce che nessun operatore può eseguire non appartiene alla classe che misura il lavoro umano. Epic [#244](https://github.com/DegrassiAaron/refactor-tactics-main/issues/244) · owner [`brief-stati-personaggio-e-trasformazioni.md`](../../gameplay/brief-stati-personaggio-e-trasformazioni.md) |

> ⏱️ **Spostate qui dalla classe C il 2026-09-05.** ⚠️ **Non è una scoperta**: la riga di §5 che le contava
> le dichiarava già *«classe D travestita da C»*, e l'intestazione della loro sezione nel registro dice
> *«tutte dipendenti da un sistema che non esiste… non perché siano eseguibili oggi»*. La contraddizione
> era **scritta in due sedi e conservata in una terza** — la somma di classe C — per il tempo che serve a
> nessuno. 🔑 **Il difetto non era il numero: era che una classificazione poteva restare smentita dalla
> propria didascalia senza che niente lo impedisse.**
>
> **Conseguenza sui conteggi**, e va letta prima di rimisurare: classe C passa da `179` a `169` (§5);
> la riga `D` della §2 porta ora **due popolazioni che non si sommano** — 8 scenari `BLOCKED`,
> 66 `planned`, 10 voci di registro. ⛔ **Il metodo diretto di §7** (`totale − PIE-VIS − PIE-MUT`)
> **non vale più** per la classe C: assumeva che ogni voce non-`VIS` non-`MUT` fosse umana, e da oggi
> dieci non lo sono.

---

## 7. Come si rimisura

Nessun numero di questo documento va aggiornato a memoria. Tutti si ricalcolano:

> 🔴 **I tre numeri del primo blocco erano STANTII, corretti il 2026-09-23 da `#1809` rieseguendo i loro
> stessi comandi.** Dicevano `54 · 21 · 19`, misurati il **2026-08-19** (`3ab24161`) e mai più toccati
> mentre il corpus cresceva sotto di loro: oggi `138 · 38 · 76`. ⚠️ **Erano tre e non due**: `#1809`
> ne dichiarava due, perché il 2026-08-30 `Scenarios/Visual` dava ancora `21` ed era l'unico giusto —
> nel frattempo è passato a `38`. È il difetto nella sezione che esiste per prevenirlo, e la correzione
> da sola non basta: **ogni comando porta ora la data della propria misura**, così il prossimo che scade
> si distingue da quello che regge. Un numero senza data non si può rimisurare, si può solo credere.

```bash
# Classe A + B + D-scritti — il corpus versionato
find Scenarios -name '*.json' ! -name '_*' | wc -l                        # 138  (2026-09-23)
find Scenarios/Visual -name '*.json' | wc -l                              #  38  (2026-09-23)  (B)
find Scenarios/Spec   -name '*.json' | wc -l                              #  76  (2026-09-23)

# Registro PIE — i totali della tabella §2 e della §5
# ⚠️ Aggiunti il 2026-08-13: la §2 diceva 117 e la §5 diceva 95 perche' NESSUN comando qui sotto
#    produceva quei due numeri. Il blocco `awk` seguente conta i marcatori, non le voci.
grep -c '^| \*\*PIE-'     docs/technical/test-manuali-pie.md            # 135  totale
grep -c '^| \*\*PIE-VIS-' docs/technical/test-manuali-pie.md            #  21  classe B
grep -c '^| \*\*PIE-MUT-' docs/technical/test-manuali-pie.md            #   2  fuori classe
#                                                        classe C = 135 - 21 - 2 = 112

# La ripartizione per sezione della §5 — deve sommare a 112 una volta tolte le due PIE-MUT-*
awk '/^#{2,3} /{s=$0} /^\| \*\*PIE-/{c[s]++} END{for(k in c) print c[k], k}' \
    docs/technical/test-manuali-pie.md | sort -rn

# Registro PIE — verdi / parziali / fallite / aperte
# 🔴 L'alternanza NON aveva `❌` fino al 2026-09-09, come quella del subset qui sotto: `senza-marcatore`
#    restava 0 e le fallite non risultavano MANCANTI, risultavano ALTRO — il primo glifo noto che compare
#    più avanti nella stessa cella. È il difetto di #1248, che la sua chiusura del 2026-08-21 dichiarava
#    corretto «nel comando stampato nel registro»: lo era in `test-manuali-pie.md` (due comandi, entrambi
#    con `❌` dal 2026-08-21), e NON qui — due consumatori fuori dal censimento, per diciannove giorni.
awk -F'|' '/^\| \*\*PIE-/ {s=$(NF-1);
  if (match(s, /✅|🟡|❌|⏳/)) c[substr(s, RSTART, RLENGTH)]++; else c["nessuno"]++ }
  END {printf "verde=%d parziale=%d fallita=%d aperta=%d senza-marcatore=%d\n",
       c["✅"], c["🟡"], c["❌"], c["⏳"], c["nessuno"]}' docs/technical/test-manuali-pie.md

# Classe B — ogni scenario Visual deve avere UNA QUALCHE voce PIE che lo guarda.
# ⚠️ Il comando precedente contava le voci `PIE-VIS-*` e le confrontava col numero di file: misurava il
#    FORMATO dell'ID, non il fatto. `PIE-PC-GYM` copre `Visual.Input.PcGym` senza chiamarsi `PIE-VIS-`,
#    e veniva contata come un buco. Questo incrocia gli ScenarioId con TUTTE le righe `PIE-`:
comm -23 \
  <(grep -rhoE '"scenarioId": "[^"]+"' Scenarios/Visual | grep -oE 'Visual\.[A-Za-z0-9.]+' | sort -u) \
  <(grep -hoE 'Visual\.[A-Za-z0-9.]+' <(grep '^| \*\*PIE-' docs/technical/test-manuali-pie.md) | sort -u)
# Deve stampare NULLA. 2026-08-31: stampa `Visual.Map.SightWallIsWalkable` e
# `Visual.Map.TwoLayersSameColumn` — due scenari PASS che nessuna voce guarda. `Visual.Map.GrayKitYard`
# compare anch'esso ed e' l'unica assenza legittima: e' una FIXTURE, non uno scenario-verifica.

# Subset di release: deve valere quanto la tabella §8
grep -c '^| \*\*PIE-[A-Za-z0-9.-]*\*\* `RELEASE-V01`' docs/technical/test-manuali-pie.md    # 17

# ...e il suo stato, che è ciò che G9 deve poter leggere senza contare a mano.
# ⚠️ Ancorato al MARCATORE come il grep qui sopra, non alla riga: `/RELEASE-V01/` nudo cattura anche le
#    voci la cui prosa dichiara di NON farne parte, e dà 19 invece di 17 — `PIE-BAL1` e `PIE-FMTVER`,
#    entrambi ⏳, cioè +2 sulla sola colonna "aperta".
# 🔴 **L'alternanza NON aveva `❌`, e il 2026-09-09 questo ha prodotto il difetto che il comando esiste per
#    impedire.** Senza quel ramo l'oracolo non salta la voce fallita: salta al PRIMO glifo che conosce, che
#    può stare centinaia di caratteri più avanti nella stessa cella — e una cella che si apre con `❌` e più
#    avanti porta un `✅` in una nota interna veniva contata **verde**. Successo davvero: la rigiudicazione di
#    `PIE-HEXPLAY-6` ha aggiunto alla cella una nota che comincia con `✅`, e il conteggio è passato da
#    `15 · 2 · 0` a `16 · 1 · 0` mentre il verdetto umano scritto nella stessa cella era ❌.
# 🔑 **Un oracolo cieco a un esito non lo riporta assente: lo riporta come l'esito successivo che sa vedere.**
#    Ed è peggio del silenzio, perché il gate legge un numero e nessuno conta a mano.
awk -F'|' '/^\| \*\*PIE-[A-Za-z0-9.-]*\*\* `RELEASE-V01`/ {s=$(NF-1);
  if (match(s, /✅|🟡|❌|⏳/)) c[substr(s, RSTART, RLENGTH)]++ }
  END {printf "verde=%d parziale=%d fallita=%d aperta=%d totale=%d\n",
       c["✅"], c["🟡"], c["❌"], c["⏳"], c["✅"]+c["🟡"]+c["❌"]+c["⏳"]}' \
  docs/technical/test-manuali-pie.md

# Il controllo che mancava: i due comandi del subset devono dare lo STESSO totale. Se divergono, uno dei
# due è rotto — ed è il modo in cui il difetto qui sopra è sopravvissuto per settimane senza segnalarsi.
test "$(grep -c '^| \*\*PIE-[A-Za-z0-9.-]*\*\* `RELEASE-V01`' docs/technical/test-manuali-pie.md)" \
   = "$(awk '/^\| \*\*PIE-[A-Za-z0-9.-]*\*\* `RELEASE-V01`/{n++} END{print n+0}' \
        docs/technical/test-manuali-pie.md)" \
  && echo 'subset: i due comandi coincidono' || echo 'subset: DIVERGONO, uno dei due è rotto'
```

```bash
# I `planned` della §6.2 — ⛔ QUESTO COMANDO NON GIRA PIU'.
# `docs/roadmap/feature-registry.yaml` e' uscito dal repository il 2026-08-21 con D-181, insieme al
# Feature Registry che lo produceva. Resta qui perche' dice DA DOVE veniva il numero della §6.2: quel
# numero non ha piu' una fonte eseguibile, ed e' tornato a essere un numero senza comando.
python - <<'PY'
import yaml
d = yaml.safe_load(open('docs/roadmap/feature-registry.yaml', encoding='utf-8'))
n = []
for f in d['features']:
    raw = f.get('scenarios') or []
    if isinstance(raw, dict):
        n += list(raw.get('planned') or [])
    else:
        for it in raw:
            if isinstance(it, dict) and 'planned' in it:
                n += it['planned'] or []
print(len(n), 'planned ·', len(set(n)), 'unici')   # 63 · 63
PY
```

> ⚠️ **Un numero senza comando va fuori sincrono, e questa sezione ne è la prova al contrario**: i comandi
> qui sopra tengono in riga i loro numeri, mentre l'unico che ne era privo — i `planned` della §6.2 —
> è l'unico che aveva divergito. Il rimedio non è ricordarsi di aggiornarlo: è il blocco qui sopra.
>
> 🔴 **E il caso si è ripresentato dal lato opposto il 2026-08-21**: il comando dei `planned` esiste
> ancora, ma la sua fonte no — `feature-registry.yaml` è uscito con **D-181**. Quel numero è tornato
> senza copertura, e un comando che **non può girare** mente esattamente quanto uno approssimativo.

> ⚠️ Il conteggio del subset **non** si fa con `grep -c 'RELEASE-V01'` nudo: il marcatore compare anche nella
> prosa che lo spiega, e quella forma dà **24**. È lo stesso difetto del comando di conteggio del registro
> PIE, che per settimane ha cercato `✅` *ovunque* nella cella invece che come primo carattere — un comando
> approssimativo mente con l'autorevolezza di una misura.

Il terzo comando è quello che mancava: è il controllo che avrebbe trovato subito le tre voci `PIE-VIS-*`
assenti. Va eseguito **quando si aggiunge uno scenario `Visual.*`**, non quando si sospetta un buco.

---

## 8. Il subset `RELEASE-V01` — gate G9

**Il criterio, dichiarato**: una voce entra nel subset se **senza di essa la v0.1 non è consegnabile**. La DoD
nomina tre cose — *la partita completa su hex multilivello, la fine partita a tre vie, la leggibilità minima* —
e questa tabella non ne aggiunge una quarta.

**Cosa resta fuori, e perché**: gli strumenti dell'editor (non entrano nella build di gioco), le voci che
producono **numeri di playtest** (G11 chiede di *avere* i numeri, non di centrarli), il corpus `Visual.*`
(leggibilità, non consegnabilità — e la regola è già coperta dalle assertion), le voci di E34 e della v0.2.

🔄 **La colonna «Oggi» è stata riallineata al registro il 2026-09-09** (`main = 5ab19332`, durante `#2534`).
Era **stantia su sei voci su diciassette** — `PIE-HEXPLAY-4` ⏳→✅, `PIE-HEXPLAY-6` 🟡→❌, `PIE-FACING-1`
🟡→✅, `PIE-HEXPLAY-10` 🟡→✅, `PIE-V01-LOG` 🟡→✅, `PIE-V01-ROSTER` 🟡→✅ — e in cinque casi su sei
**dichiarava aperto ciò che era stato chiuso**, che è la forma di deriva più costosa: fa riaprire lavoro finito.
⚠️ **Questa tabella è una copia, non l'originale**: l'unico owner del verdetto è
[`test-manuali-pie.md`](../test-manuali-pie.md), e ogni icona qui va letta dalla **prima icona di stato per
posizione** nella cella di quel file — cioè la prima fra `✅ 🟡 ❌ ⏳`, ignorando `⚠️` e `🔴`, che aprono
molte celle come marcatori di prosa e non sono esiti. ⚠️ Detto senza quella precisazione il criterio non
riproduce i numeri: `PIE-HEXPLAY-4` apre con `⚠️` e la sua ✅ arriva 631 caratteri dopo.

| Voce | Cosa gate | Oggi |
|---|---|---|
| `PIE-HEXPLAY-1` | la partita si allestisce su esagoni, unità sui centri-cella | ⏳ *(2026-11-28: la griglia che l'attesa nomina è cambiata, [#4192](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4192); il verdetto del 2026-08-10 resta scritto nel [registro](../test-manuali-pie.md))* |
| `PIE-HEXPLAY-2` | selezione e cella sotto il cursore, **layer giusto** su multilivello | ⏳ *(2026-11-28: l'evidenziazione della cella è cambiata, [#4192](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4192); il verdetto del 2026-08-24 resta scritto nel [registro](../test-manuali-pie.md))* |
| `PIE-HEXPLAY-3` | pianificazione entro budget, con anteprima visibile | ⏳ *(2026-11-28: le celle del percorso sono disegnate in un altro modo, [#4192](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4192); il verdetto del 2026-08-10 resta scritto nel [registro](../test-manuali-pie.md))* |
| `PIE-HEXPLAY-4` | risoluzione e playback senza deriva | ✅ |
| `PIE-HEXPLAY-5` | collisione simultanea, nessuna sovrapposizione | ✅ |
| `PIE-HEXPLAY-6` | LOS esagonale, e che il giocatore capisca perché il colpo non parte | ✅ |
| `PIE-HEXPLAY-8` | **multilivello**: il movimento via arco, esplicitamente nominato da G10 | ✅ *(criterio ridotto alla metà osservabile il 2026-09-12 — [`D-402`](../../decisions/RT_PDR_00_Decision_Log.md), #2911: la terza parte esce dal criterio, non dalla copertura)* |
| `PIE-HEXPLAY-9` | HUD e anteprima piani sui centri esagonali | ✅ |
| `PIE-FACING-1` | l'orientamento che si **vede** è quello che il resolver ha **usato** | ✅ |
| `PIE-HEXPLAY-10` | **partita completa fino alla vittoria** — è G10 | ✅ |
| `PIE-CAM-START` | la partita si apre sulla propria squadra | ✅ |
| `PIE-V01-MATCHEND` | **fine partita a tre vie**, a schermo, e `R` riavvia | ✅ |
| `PIE-V01-HUD` | HUD di partita completo. Il **valore** del limite di round viene già dal formato (`RTHUD.cpp:403`), la **parola** no — `:405` stampa `"Turno"`, il DoD prescrive *round*. Resta sul Canvas: lo Screen HUD §4.1 di CP 11.7 (`#613`) avrà una voce propria | ✅ |
| `PIE-V01-LOG` | combat log con reason code leggibili | ✅ |
| `PIE-V01-INTENT` | intenti alleati e **nessun** intento avversario visibile | ✅ |
| `PIE-V01-ROSTER` | i quattro eroi si sentono diversi da giocare | ✅ |
| `PIE-PREVIEW-AREA` | **leggibilità minima**: si capisce cosa si sta per colpire, prima del lock-in | ⏳ *(2026-11-28: la resa delle aree è cambiata, [#4192](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4192); il verdetto del 2026-08-09 resta scritto nel [registro](../test-manuali-pie.md))* |

**17 voci: 10 verdi, 6 parziali, 1 aperta** — misurate col comando **ancorato** di §7, non contate a mano
dalla tabella. ⏱️ **Rimisurate il 2026-08-25**, e **11 righe su 17** erano stantie: la tabella dichiarava
`2 / 7 / 8`, cioè lo stato di un progetto molto più indietro. Nessuna era regredita — tutte e undici in
avanti. ⚠️ Il comando conta `✅` senza distinguere le **1** voci chiuse *«con riserva»*
(`PIE-V01-MATCHEND`): la riserva si legge nel registro, non qui.

`PIE-PREVIEW-AREA` è passata a ✅ il 2026-08-09 dopo **tre** difetti, nessuno dei quali un test poteva vedere:
un contorno disegnato sotto il cilindro, un linguaggio che parlava di celle mentre la domanda era sulle unità,
e una selezione che non selezionava. Lascia dietro `PIE-PREVIEW-PERSIST`, ⏳: l'avviso di fuoco amico spariva
al cambio di selezione, cioè **proprio mentre** si finisce il turno. **Non l'ho messa nel subset** — è il
residuo di una voce che c'è già, e il criterio conta le capacità, non i difetti aperti su di esse. Se il
playtest dice che l'avviso che svanisce rende la voce padre inaffidabile, allora entra: sarebbe una revisione
del criterio, non una svista. ➕ *2026-11-28: la voce è tornata ⏳ per la resa nuova delle aree
([#4192](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4192)), e la colonna «Oggi» qui sopra la dice.*

**Tutte e diciassette stanno in una seduta dichiarata del registro.** Le nove del subset `RELEASE-V01`:
`PIE-HEXPLAY-1` in **U2**, `-2` e `-3` in **U3**, `-8` e `PIE-FACING-1` in **U6**, `PIE-V01-ROSTER` in
**U11**, `PIE-V01-HUD`, `-INTENT` e `-LOG` in **U15**.

> ⚠️ **Corretto il 2026-08-12.** Questo paragrafo diceva «**nove non stanno in nessuna**» e concludeva che
> «assegnarle a una seduta è il prossimo passo naturale di G9». Misurando i campi `verifies:` di
> `editor-sessions.yaml`, l'assegnazione **c'è per tutte e nove**: l'affermazione era vera quando è stata
> scritta e nessuno l'ha rimisurata dopo che U11 e U15 sono nate. Il prossimo passo di G9 è **eseguirle**.
> Il conteggio delle voci davvero orfane — 55, nessuna nel subset — viveva in
> `../../roadmap/editormap.shortlist.md`. ⛔ *Quella vista è uscita col Feature Registry il 2026-08-21
> (`D-181`) e nessuno script la rigenera: il conteggio corrente vive in
> [`../../roadmap/plans/roadmap-esecuzione-pie-2026-09-03.md`](../../roadmap/plans/roadmap-esecuzione-pie-2026-09-03.md),
> che lo rimisura col comando canonico — corretto il 2026-09-06.*

`PIE-FACING-1` è entrata col merge di E16, e non per completezza: dal CP 16.2 l'emisfero posteriore è
**scoperto**, quindi il facing decide il danno. Un orientamento visibile diverso da quello che il resolver ha
usato rende impianificabile la difesa direzionale — è leggibilità minima nel senso stretto, non presentazione.

> ⚠️ Il registro descrive la **sessione D** in due modi che non coincidono — `PIE-HEXPLAY-1..9` nel titolo
> della seduta, `HEXPLAY-4/4b/5/6/6b/6c/7/9/10` nella tabella dei gruppi. Finché divergono, «quante ne copre
> la seduta D» non è una domanda con una risposta: per questo la riga qui sopra conta **sette** senza
> ripartirle, invece di scegliere una delle due letture e farla sembrare misurata.

> Il subset è una **proposta motivata, non un decreto**: spostarne una voce è legittimo, purché la si sposti
> nel registro e qui insieme, e purché il motivo sia il criterio e non la comodità. Quello che non è
> legittimo è lasciarlo vuoto: era lo stato del 2026-08-08, e rendeva G9 non verificabile.

---

## 9. Buchi dichiarati

Nessuno di questi si chiude scrivendo un file: sono limiti del **formato** o del **canale di presentazione**,
e stanno qui perché «tutte le feature della v0.1» non diventi un traguardo che il corpus non può raggiungere.

| Buco | Effetto sulla mappa | Owner |
|---|---|---|
| **Effetti muti** — `Wet`, `Burning`, reazione armata e cella conduttiva non emettono alcun evento | Due scenari di classe B non si possono scrivere (`Visual.Water.Wet`, `Visual.Conductive.Network`): si aprirebbero mostrando il terreno che c'era già | `scenari-validazione-visiva.md` §8.1 |
| ~~**Azioni core senza possessore**~~ — ✅ **chiuso il 2026-08-09** (`#282`, `75b8264`): `Flux.ConductiveNode` è `Action.Electrify` e `Riva.FluidTrail` è `Action.CreateWater` | I tre scenari sono passati in classe **A**. `Ignite` e `ModifyArc` restano **senza owner per decisione**, non per debito ([D-046](../../decisions/RT_PDR_00_Decision_Log.md)): nessun eroe del roster ha affinità col fuoco, i ponti non appartengono a nessun kit | — | <!-- rename-exempt: misura datata: riscriverla la renderebbe falsa -->
| **Fascia D mai atterrata** — 8 `Visual.*` descritti come scritti, 0 file | Il catalogo promette vetrine che non esistono; 4 temi vivono come `Spec.*` | §6.3, da riscrivere in `scenari-validazione-visiva.md` |
| **La camera non ha copertura, e non è un debito rinviato** — `RT-FEAT-UI-TACTICAL-CAMERA` ha `scenarios: []` e gate `scenario: todo`: zero scenari, né scritti né pianificati né promessi | Nessuno **oggi**: ciò che è verificabile della camera attuale sono automation test puri ([#865](https://github.com/DegrassiAaron/refactor-tactics-main/issues/865)), non scenari. Il buco si apre davvero quando esisterà qualcosa da *guardare* — marker verticali, cutaway, transizione Strategic — e allora servirà anche una convenzione di ScenarioId per la camera, che non esiste | §6.3 · [`../../roadmap/plans/camera-roadmap-v1-triage-2026-08-14.md`](../../roadmap/plans/camera-roadmap-v1-triage-2026-08-14.md) |
| **`Visual.Reaction.*` esiste, `Spec` no** — il campo `reaction` nell'intent c'è ed è validato | Nessuno: è un buco **chiuso**, registrato perché la documentazione lo dichiarava aperto per una working copy indietro di qualche commit | `scenari-validazione-visiva.md` §8.2 |
| ~~**Nessuna assertion su punteggio e conoscenza**~~ — 🔴 **la metà PUNTEGGIO è chiusa dal 2026-09-03 (`#170`), e non con l'assertion che questa riga chiedeva.** Diceva che mancava un `TeamScoreEquals`; la `_nota_da_completare` di `Spec.Objective.PointSurvivesKO` — che questa riga dichiara come propria fonte — ora argomenta il contrario: *«un `TeamScoreEquals` non serve, e sarebbe stato **più debole** di ciò che serviva»*, perché direbbe che il punto c'è e non che è stato assegnato **dopo** il KO, cioè la metà che quello scenario esiste per misurare. Ciò che mancava era che la categoria `Objective` fosse asseribile: `OutcomeEnumForCategory` non aveva il proprio caso e uno scenario che la nominasse falliva il **caricamento**. Aggiunto quello, l'ordine si scrive col `LogEventOrder` che c'era già, e `PointSurvivesKO` porta oggi **otto** assertion. ⚠️ **Resta aperta la metà CONOSCENZA**: `Spec.Perception.HeardNotSeen` è ancora `BLOCKED` e la sua nota lo dichiara — non esiste un modo di asserire sulla conoscenza di una squadra | Uno scenario-spec su due. `Spec.Objective.*` è verde e dimostra la propria tesi; `Spec.Perception.HeardNotSeen` non potrà diventarlo nemmeno quando la capability `Perception` atterra | `_nota_da_completare` di `Spec.Perception.HeardNotSeen` |
| ~~**Nessuna assertion che legga il TurnLog**~~ — ✅ **chiuso il 2026-08-09** (`#318`): `LogEventCount` e `LogEventOrder` leggono il log accumulato dalla sessione, e l'evento si nomina per nome | I tre `Spec.Clash.*` sono **scrivibili** (li scrive CP 14.7). Gli otto `Spec.TimeBank.*` **no**: manca il contatore, e prima serve la decisione su come tre valori in millisecondi entrano in un `FRTTurnLogEntry` che ha un solo `Amount` — vedi §6.2 | `test-automatico-unreal.md` §5.1 |
| ~~**Il contatore del log, e le due liste `Spec.TimeBank.*` che divergono**~~ — ✅ **chiuso il 2026-08-09** (`#361`): `spec-turnlog.md` §4.2 dichiara la categoria `Decision` e due voci (`BankConsumed`, `BankAfter`) con il valore in `Amount`; le liste sono riconciliate a **dieci** scenari `harness`. I conteggi della riga precedente erano sbagliati in entrambi i sensi: §13 elencava **20** nomi, non 13, e gli orfani erano **zero** | I dieci `Spec.TimeBank.*` sono **scrivibili** appena esiste l'assertion sul contatore, che ora ha un formato da leggere. Li scrive CP 14.8 | §6.2 · `spec-turnlog.md` §4.2 |
| ~~**L'assertion sul contatore del log**~~ — ✅ **chiusa il 2026-08-09** (`#361`): `LogEventAmount` legge `Amount` della prima voce che corrisponde, in coda all'enum come `UnitFacing` e `LogEventCount` prima di lei | I dieci `Spec.TimeBank.*` non hanno più un ostacolo tecnico: restano **da scrivere**, ed è lavoro di CP 14.8 | `test-automatico-unreal.md` §5.1 |
| **Il frontend non ha copertura di nessuna classe, e le sue sei voci di classe C non sono scrivibili da chi le ha specificate** *(2026-08-16)* — le quattro feature `RT-FEAT-UI-FRONTEND-*` di **E46** nascono con `scenario: na` e `automation: todo`: ~~il repository non ha infrastruttura di test UI, quindi non esiste né uno scenario né un automation test che istanzi un widget e ne verifichi la navigazione~~ 🔴 **falso dal 2026-08-16**: CP 46.1 ([`#936`](https://github.com/DegrassiAaron/refactor-tactics-main/issues/936)) ha prodotto **17 automation test** che fanno esattamente questo — istanziano un widget e verificano la navigazione, senza `.uasset`. Resta vero che **nessuno scenario** copre il frontend, ed è corretto: uno scenario descrive una partita, e il menu non è in partita (`scenario: na` nel registry) | Oggi **nessuno**, perché E46 è `SPECIFIED` e non c'è codice. Il buco si apre al primo checkpoint implementato: i sei DoD nominano `PIE-V01-FRONTEND-NAV`, `-ERROR`, `-MAIN`, `-PLAY`, `-RESULT`, `-PAUSE`, e **nessuna di quelle voci esiste nel registro**. ⚠️ Non sono state create per un vincolo di processo, non per dimenticanza: [`test-manuali-pie.md`](../test-manuali-pie.md) appartiene dal 2026-08-16 alla track **`playtest`** e D-139 dice che un file non assegnato è uno **stop**. La procedura non è aspettare: quella track dichiara che *«chi finisce una feature che ha una voce `PIE-*` non scrive il proprio esito qui: lo **propone** in handoff»*. Le sei voci si propongono quando il primo checkpoint di E46 produce qualcosa da guardare. Finché non succede i conteggi della §2 e della §5 **non** includono E46, il che è corretto: contarle sarebbe dichiarare un registro che non le contiene | [`spec-frontend-navigazione.md`](../architecture/spec-frontend-navigazione.md) §8 · [D-144](../../decisions/RT_PDR_00_Decision_Log.md) |
| **Nessuna assertion sul determinismo** — e non deve esserci: `HashTurnLog` **ordina** prima di mescolare, quindi è invariante per permutazione e non vede l'ordine; un hash letterale in un JSON si romperebbe alla prima voce nuova del log | `Spec.Clash.Determinism` va scritto sull'ordine (`LogEventOrder`), non su un checksum. Il determinismo vero si verifica **eseguendo due volte**: è una proprietà del runner | `test-automatico-unreal.md` §5.1 |
| **Un'aspettativa non dichiara la propria natura, e questo è ciò che manca al Tactical Designer** *(2026-08-17, [D-154](../../decisions/RT_PDR_00_Decision_Log.md))* — `ERTAssertionKind` dice **cosa** si verifica (`UnitAtCell`, `LogEventCount`, …), non **di che natura** è l'aspettativa. Le quattro nature sono distinte in [`spec-tactical-designer.md`](spec-tactical-designer.md) §7 — invariante forte · aspettativa di design · soglia di bilanciamento · osservazione di telemetria — e nel formato non esistono | Oggi **nessuno**: con un corpus intero scritto a mano da chi conosce il proprio caso, la distinzione vive nella testa dell'autore. Il buco si apre al primo confronto `baseline ↔ variante`, quando qualcosa dovrà **classificare** una differenza: una soglia di bilanciamento superata è un'informazione, un'invariante caduta è un difetto, e trattarle uguali produce l'errore in entrambi i versi — un nerf che sembra una regressione, o una regressione archiviata come nerf. ⚠️ **Non si chiude con una convenzione sui nomi**: dedurre la natura dal prefisso dello `ScenarioId` sarebbe lo string matching fragile proprio dove serve robustezza. È un DoD di `RT-FEAT-TOOL-SKILL-WORKBENCH`, non un lavoro separato | [`spec-tactical-designer.md`](spec-tactical-designer.md) §7 · `RTTestScenario.h` |
| **Le due feature del Tactical Designer nascono con `scenario: todo` e zero scenari, ed è corretto** *(2026-08-17)* — `RT-FEAT-TOOL-SCENARIO-COMPOSER` e `RT-FEAT-TOOL-SKILL-WORKBENCH` sono `DESIGNED`, senza codice e senza issue aperte | Nessuno **oggi**, e il conteggio della §2 non le include — contarle dichiarerebbe un corpus che non esiste. ⚠️ Quando atterreranno, la loro copertura è di **classe A** e non B: *«l'authoring visuale produce lo stesso `FRTTestScenario` di una fixture scritta a mano»* è una proprietà di **round-trip**, che una macchina giudica meglio di un occhio. La classe C resta per la sola **leggibilità** della timeline, e vive nella seduta **U26** | [`spec-tactical-designer.md`](spec-tactical-designer.md) §9 · `../../roadmap/feature-registry.yaml` |

## 10. Rapporto con gli altri documenti

| Documento | Rapporto |
|---|---|
| [`test-manuali-pie.md`](../test-manuali-pie.md) | **Owner** delle voci: stato ed esito atteso si scrivono lì. Qui se ne classifica l'esecutore e se ne dichiara il subset di release |
| [`scenari-validazione-visiva.md`](../runbooks/scenari-validazione-visiva.md) | **Owner** della classe B: cosa si guarda, con quale fixture e quali numeri |
| [`scenario-index-e-tag.md`](scenario-index-e-tag.md) | **Owner** dell'identità come **meccanismo**: che un `ScenarioId` sia stabile, dichiarato dal file e univoco; i tag; i redirect; l'indice. ⚠️ **Non la regola di formazione dei nomi**, che è §11 di questo file: là si risponde *«come funziona un ID»*, qui *«quale ID è lecito scrivere, e quando»* |
| [`../../roadmap/v0.1-definition-of-done.md`](../../roadmap/v0.1-definition-of-done.md) | **Consumer**: G9 punta al subset di §8 |
| `../../roadmap/feature-registry.yaml` | **Consumer e sorgente**: il gate `scenario` di una feature è `done` solo se uno scenario la **dimostra**; gli `planned` di §6.2 vengono da lì |
| [`test-e-diagnosi.md`](../runbooks/test-e-diagnosi.md) | Come si scrive ed esegue uno scenario, e come si legge un report fallito |

---

## 11. La convenzione di `ScenarioId` — quando un nome è scrivibile

> Scritta il **2026-09-23** da [`#1809`](https://github.com/DegrassiAaron/refactor-tactics-main/issues/1809)
> (`CAM-11a`), misurata su `origin/main` `d1df1cc8`.
>
> **Cosa possiede questa sezione**: la regola di **formazione** dei nomi — quale prefisso, quale
> granularità, e soprattutto **quando un nome è scrivibile e quando è ancora una promessa**.
>
> ⛔ **Non possiede il modello di identità**, che è di
> [`scenario-index-e-tag.md`](scenario-index-e-tag.md): che un `ScenarioId` sia stabile, dichiarato dal
> file e univoco; che i tag siano un asse separato; che il percorso sia storage senza promesse. Il confine
> è netto e vale la pena scriverlo, perché i due si somigliano: **quello possiede il meccanismo — questa
> il vocabolario**. La regola qui sotto sta in questo documento e non là perché la domanda che decide un
> nome — *esiste qualcosa da verificare, e chi lo verifica?* — è la sola domanda di cui questo file è
> owner.
>
> 🔵 **Nasce per la camera e non è una regola della camera.** `#1809` la chiede perché 34 `ScenarioId`
> camera sono fermi dal 2026-08-14 senza un vocabolario in cui esprimerli, ma ciò che segue vale per ogni
> dominio che entri nel corpus.

### 11.1 Le cinque domande, e le loro risposte

#### (1) Il prefisso è `Camera.*`, oppure la camera vive dentro `Visual.*`?

**`Visual.Camera.*`.** Nessun sesto prefisso.

La ragione non è di gusto, ed è **misurata**: l'harness degli scenari conosce **dieci** tipi di
assertion — `TurnsCompleted`, `UnitAlive`, `UnitAtCell`, `UnitFacing`, `UnitHpEquals`, `LogEventCount`,
`LogEventAmount`, `LogEventOrder`, `EffectiveTargetEquals`, `OriginalTargetEquals` — e **tutte e dieci
parlano dello stato di simulazione**. Nessuna parla della vista.

∴ uno scenario camera **non può essere di classe A**: non esiste un modo di asserire dove sia la camera.
Può solo allestire una scena e far guardare una persona, che è esattamente la definizione di **classe B**,
cioè di `Visual.*`. Rispondere `Camera.*` aprirebbe un prefisso per una classe che ne ha già uno.

⚠️ **L'obiezione che questa risposta deve reggere** — sollevata da `#1809` — è che `Visual.*` ha già un
owner, [`scenari-validazione-visiva.md`](../runbooks/scenari-validazione-visiva.md), e una semantica di
fixture. Regge: la camera **è** validazione visiva, e finirci sotto è corretto, non un effetto collaterale.
Ciò che ne consegue va dichiarato e non scoperto dopo: chi scrive il primo `Visual.Camera.*` aggiunge un
caso a quel runbook, e `scenari-validazione-visiva.md` ne diventa l'owner come per ogni altro `Visual.*`.

#### (2) Qual è la granularità?

**Tre segmenti: `Visual.Camera.<Caso>`.** Il terzo segmento nomina il caso in CamelCase, come fa il corpus.

Misurato sul corpus, interrogando il campo `scenarioId` e non i nomi delle cartelle:

| Prefisso | 1 seg. | 2 seg. | 3 seg. | 4 seg. |
|---|--:|--:|--:|--:|
| `Spec.*` | | | 73 | 3 |
| `Visual.*` | | | **38** | |
| `Combat.*` | | 10 | | |
| `Movement.*` | | 8 | | |
| `AutoBattle.*` | | 5 | | |
| `RT_Showcase_Relay_v01` | 1 | | | |

🔑 **Per `Visual.*` non è una scelta: è l'unanimità.** Tutti e 38 gli scenari `Visual.*` hanno tre
segmenti, senza una sola eccezione. I prefissi a due segmenti — `Combat`, `Movement`, `AutoBattle` — sono
i più vecchi e non portano un dominio; i tre `Spec.*` a quattro sono un sotto-raggruppamento
(`Spec.Map.Interaction.*`). Una convenzione camera a due o a quattro segmenti sarebbe l'unica anomalia
dentro il prefisso che la ospita.

∴ `Visual.Camera.CutawayRoofFades`, **non** `Visual.Camera.Cutaway` né
`Visual.Camera.Cutaway.RoofFadesWhenUnitEnters`.

#### (3) Che cosa qualifica un soggetto come **esistente**?

Due comandi, e nessun giudizio. Un nome è **scrivibile ora** se chi lo scrive può rispondere a entrambi
nominando qualcosa:

```bash
# (1) il simbolo-testimone risolve in produzione
grep -rl "<Simbolo>" Source/ --include=*.h --include=*.cpp | grep -v '/Tests/'

# (2) un automation test NOMINA il soggetto — per la camera:
grep -oE '"RefactorTactics\.Camera\.[A-Za-z0-9.]+"' \
     Source/RefactorTactics/Tests/Camera/RTCameraPawnTests.cpp | sort -u
```

⚠️ **La gamba (2) si misura sul NOME del test, non sul simbolo dentro il file di test**, e la differenza
non è teorica: `UpdateStrategicState` non compare in nessun file di `Tests/` — il test che lo copre lo
esercita da fuori, con `AddZoom` e `IsStrategicView` — e un criterio scritto come *«il simbolo compare in
un test»* avrebbe dichiarato assente un soggetto che ha **due** test verdi. È lo stesso difetto che §7 di
questo documento registra due volte: misurare il **formato** invece del **fatto**.

⛔ **E il testimone dev'essere la RESA, non il dato che la alimenta.** `CAMERA-LAST-KNOWN-MARKER` trova
`LastKnown` in `TeamKnowledge` con quattordici file e otto test: è il **dato** della posizione ricordata,
non il marker che la disegna. Uno `ScenarioId` `Visual.Camera.*` che citasse quel testimone misurerebbe un
omonimo a monte e passerebbe il criterio a vuoto — che è precisamente ciò che il triage aveva già trovato
sui `feature_id`, *«nomi plausibili di feature che non ci sono»*, due dei quali con un omonimo semantico.

#### (4) Che ne è di `RT_Showcase_Relay_v01`?

**Grandfathered, con la ragione scritta, e la deroga ha un confine.**

Non è uno scenario-verifica: è un **deliverable di prodotto**. La sua spec è
`docs/product/showcase-v0.1.md`, la sua geometria è protetta da `ShowcaseRelay.BasinLayoutMatchesSpec`, e
il suo nome vive **fuori dal corpus** — negli handoff del 2026-08-07 e 2026-08-08 e nella spec di
prodotto. Rinominarlo romperebbe il legame con il nome che il prodotto usa per chiamarlo, e guadagnerebbe
soltanto una riga di tabella più ordinata.

⛔ **Il confine della deroga**: vale per uno scenario che **è** un deliverable nominato altrove, non per
uno che verifica una regola. Una seconda showcase seguirebbe questa stessa deroga; un secondo
scenario-verifica no. Senza questa riga l'eccezione diventerebbe il precedente della seconda, che è il
rischio che `#1809` nomina.

#### (5) Un nome che non si può ancora scrivere — dove vive?

**Da nessuna parte nel corpus.** Vive nella issue che lo sbloccherà, e in nessun altro posto.

La ragione è misurata, e non è la prudenza: **il corpus non ha modo di esprimere quell'attesa.** Un
turno dichiara ciò che gli manca con `requires: <Capability>`, e il vocabolario è chiuso — **15**
capability disponibili (`FixtureReference`, `Reaction`, `Environment`, `Cover`, `Structures`,
`CreateCover`, `EnvironmentalActionOwner`, `PredictiveAction`, `BotPlanning`, `ReactionPlanning`,
`DeclaredRotation`, `DecisionBoundary`, `InterceptRevalidation`, `ReactionProfile`, `Objective`) e **7**
note-ma-indisponibili (`ReactionClash`, `Perception`, `SpatialTrigger`, `SemanticTrigger`, `Teleport`,
`ArcModification`, `NeverAvailable`). **Nessuna delle ventidue riguarda la camera**, nemmeno fra le
indisponibili.

∴ uno `ScenarioId` camera scritto in anticipo non può nemmeno **dichiararsi bloccato**: un nome fuori
vocabolario vale `Error`, non `Blocked`.

🔴 **E il modo in cui fallisce è peggio dell'errore, perché è già successo.**
`Spec.Map.BridgeBreaksThePath` non aveva un nome per ciò che gli mancava e ha **ripiegato** su
`EnvironmentalActionOwner`, che era disponibile: è uscito `PASS 2/2` con `intents: []`
([`#2549`](https://github.com/DegrassiAaron/refactor-tactics-main/issues/2549)). Un verde a vuoto, in un
gate che conta i verdi. È esattamente *«resta a sembrare copertura»*, misurato su uno scenario vero.

⚠️ **La conseguenza operativa, per chi apre una `CAM-*`**: il nome si conia **nella PR che porta il
soggetto**, insieme al file. Non prima, e non in un elenco di nomi previsti.

### 11.2 La regola provata all'indietro sul corpus

Una convenzione che bocciasse metà del corpus che descrive sarebbe una convenzione sbagliata, non un
corpus sbagliato — e questo si scopre solo provandola al contrario. Misurato il 2026-09-23:

```bash
find Scenarios -name '*.json' ! -name '_*' | wc -l    # 138 file
```

| La regola dice | Conformi | Note |
|---|--:|---|
| prefisso fra i cinque in uso | **137** | l'unico fuori è `RT_Showcase_Relay_v01`, derogato in (4) |
| tre segmenti, dentro `Visual.*` | **38 su 38** | nessuna eccezione |
| tre segmenti, dentro `Spec.*` | **73 su 76** | i 3 a quattro sono `Spec.Map.Interaction.*`, un sotto-raggruppamento |

⚠️ **La regola NON boccia i prefissi a due segmenti** (`Combat.*`, `Movement.*`, `AutoBattle.*`, 23 file):
sono anteriori al dominio e restano validi. Prescrivere tre segmenti *a loro* rinominerebbe 23 file per
un guadagno estetico — e `scenario-index-e-tag.md` dichiara che un `ScenarioId` è **stabile**. La regola
vincola **i nomi nuovi**, non riscrive quelli vecchi.

### 11.3 I 34 nomi del triage camera, classificati

Il [triage del 2026-08-14](../../roadmap/plans/camera-roadmap-v1-triage-2026-08-14.md) ricevette 34
`ScenarioId` camera e ne recepì zero. La §6.3 di questo documento dichiarava che *«la maggior parte»*
verifica sistemi che non esistono, con la nota che **«la maggior parte» non è un numero** e che la
classificazione caso per caso non era stata fatta. È questa.

⚠️ **I nomi sono 34 e un `grep` ne trova 35**: `CAMERA-DIRECTOR` compare nell'handoff come nome di
**capability** (*«una nuova Feature tipo `STRATEGIC-CAMERA` / `CAMERA-DIRECTOR`»*), non come `ScenarioId`.
È lo stesso difetto dei tronconi che `test-manuali-pie.md` registra per i propri glob: la fonte
autoritativa è il blocco `text` del §7 dell'handoff, non il `grep`.

#### `scrivibile ora` — **6**

Il soggetto risolve in `Source/` **e** un test `RefactorTactics.Camera.*` lo nomina.

| Nome del triage | Nome nella convenzione | Test che lo coprono |
|---|---|---|
| `CAMERA-BASIC-PAN-ZOOM-ROTATE` | `Visual.Camera.PanZoomRotate` | `PanIsRelativeToTheView` · `YawTurnsInStepsAndStaysNormalized` · `PitchIsAdjustableAndClampedInCode` · `RotatingDoesNotResetZoom` |
| `CAMERA-CURSOR-ZOOM-ANCHOR` | `Visual.Camera.ZoomAnchorsToTheCursor` | `ZoomTowardsKeepsTheAnchorWithinHalfACell` · `ZoomAlphaSpansTheRealLimitsAndIsMonotonic` |
| `CAMERA-SOFT-BOUNDS` | `Visual.Camera.SoftBounds` | `PanStopsThreeCellsPastTheMapEdge` · `EffectivePivotBoundsShrinkWithZoomPitchAndAspect` |
| `CAMERA-FOCUS-PRESERVES-ORIENTATION` | `Visual.Camera.FocusPreservesOrientation` | `FocusMovesToTargetAndKeepsZoom` · `FocusIsClampedLikeEveryOtherPivotWrite` · `FocusOnUnitFramesTheCellPlaneNotTheModel` |
| `CAMERA-STRATEGIC-ENTER-EXIT-HYSTERESIS` | `Visual.Camera.StrategicHysteresis` | `StrategicViewHasHysteresisAndDoesNotOscillate` · `StrategicThresholdsAreOrderedInCodeNotOnlyInDocs` |
| `CAMERA-STRATEGIC-OVERVIEW-RETURN` | `Visual.Camera.OverviewReturn` | `RecenterAlsoResetsRotation` · `RecenterRestoresTheDefaultPitch` · `RecenterKeepsArmWithinZoomLimits` · `FrameOwnTeamFramesTheControllersTeam` |

🔴 **Uno dei sei contraddice la prosa della issue che lo possiede, e il criterio è servito a questo.**
[`#1774`](https://github.com/DegrassiAaron/refactor-tactics-main/issues/1774) (`CAM-05`) dichiara *«La
Strategic View non esiste. Zero codice»*: era vero quando fu scritta, e oggi `UpdateStrategicState` è in
`RTCameraPawn.cpp`, le soglie hanno un ordine verificato e **due** test la coprono. La issue è
parzialmente atterrata e la sua riga non è stata aggiornata. ⛔ **Non è corretta qui** — la chiusura
spetta al suo owner — ma il nome è scrivibile, e a dirlo è un comando invece di una lettura.

#### `bloccato da <issue>` — **24**

| Nome del triage | Bloccato da | Perché |
|---|---|---|
| `CAMERA-ABILITY-LINE-FRAMING` | #1769 | nessun `CAM-*` possiede l'inquadratura per abilità: zero simboli di framing |
| `CAMERA-ABILITY-AOE-FRAMING` | #1769 | idem |
| `CAMERA-ABILITY-DASH-FRAMING` | #1769 | idem |
| `CAMERA-LAYER-ACTIVE-SELECTION` | #1775 | `CAM-06`: `ActiveLayer` esiste **solo per l'authoring**; in partita non c'è un piano attivo |
| `CAMERA-LAYER-MARKER-ABOVE-BELOW` | #1835 | `CAM-14`: il piano attivo non si vede |
| `CAMERA-LAYER-MARKER-STACK` | #1835 | idem |
| `CAMERA-LAST-KNOWN-MARKER` | #1769 | il **dato** c'è (`TeamKnowledge`), il marker che lo disegna no — l'omonimo a monte di (3) |
| `CAMERA-ACOUSTIC-AREA-MARKER` | #151 | la capability `Perception` copre l'udito ed è **nota e indisponibile** |
| `CAMERA-HIDDEN-ENEMY-NO-ORACLE` | #1769 | nessuna issue camera la possiede. ⌫ Fino al 2026-10-15 l'owner era #1836 (`CAM-15`, il pan limitato all'esplorato), chiusa senza codice per [`D-373`](../../decisions/RT_PDR_00_Decision_Log.md): la forma della board è pubblica, e il pan non era un oracolo sui nemici. Gli oracoli possibili — hover, validità del click, focus su un nemico mai percepito — dipendono da `BLIND-3` di [`OPEN_DECISIONS.md`](../../OPEN_DECISIONS.md), aperta; #1837 esclude solo quello di `Home` |
| `CAMERA-CUTAWAY-ROOF` | #1779 | `CAM-10`: *«zero cutaway, zero fade»* |
| `CAMERA-OCCLUSION-WALL` | #1779 | idem |
| `CAMERA-OCCLUSION-BRIDGE` | #1779 | idem |
| `CAMERA-TUNNEL-CUTAWAY` | #1779 | idem |
| `CAMERA-SAFETY-COLLISION` | #1779 | `CAM-10`: la collisione SpringArm *«resta spenta apposta»* — il simbolo risolve, il sistema è spento |
| `CAMERA-STRATEGIC-MULTILAYER-LOD` | #1775 | `CAM-05` possiede la **transizione**, il **contenuto** della vista Strategic è `CAM-06` |
| `CAMERA-STRATEGIC-ACTIVE-LAYER-SWITCH` | #1775 | idem |
| `CAMERA-CROSS-LAYER-TARGETING-KNOWLEDGE-SAFE` | #1777 | `CAM-08`: la mappa ha quattro domini spaziali e il repository ne conosce uno |
| `CAMERA-REACTION-FOCUS` | #1781 | `CAM-12`, Camera Director — e la issue si dichiara **backlog** |
| `CAMERA-DIRECTOR-GROUPED-EVENTS` | #1781 | idem |
| `CAMERA-DIRECTOR-MANUAL-OVERRIDE` | #1781 | idem |
| `CAMERA-DIRECTOR-SIMULTANEOUS-DISTANT-EVENTS` | #1781 | idem |
| `CAMERA-REPLAY-MANUAL` | #1781 | il replay c'è (#472 chiusa), la **camera del replay** no |
| `CAMERA-REPLAY-AUTO` | #1781 | idem |
| `CAMERA-SPECTATOR-INFORMATION-POLICY` | #1781 | la camera dello spettatore non esiste; la policy di informazione ha già un owner in `CR-NET` |

#### `scartato con ragione` — **4**

Non sono `ScenarioId`: sono altre forme di evidenza, e il nome lo dichiara.

| Nome del triage | Perché non entra |
|---|---|
| `CAMERA-REDUCE-MOTION` | è un'**opzione di accessibilità**. Si verifica che un'impostazione cambi la resa, e un'impostazione si guarda a schermo con una voce PIE — non c'è uno stato di simulazione da asserire, e non esiste né l'impostazione né chi la possieda |
| `CAMERA-STRESS-MULTILAYER` | è una **misura di tempo**, e nessuna delle dieci assertion esprime una soglia temporale. Le misure di performance hanno già una sede: `U16` in `editor-sessions.yaml`, e la tabella KPI di `v0.1-definition-of-done.md` §4 |
| `CAMERA-PACKAGED-SMOKE` | è un **gate packaged**, e il corpus gira headless o in PIE. `AGENTS.md` tiene le tre evidenze separate — *«Packaged verifica ciò che viene realmente distribuito»* — e questa ha già il suo posto in `PIE-V01-PACKAGED` (`U23`) |
| `CAMERA-NETWORK-PRIVACY-CANARY` | il canary anti-leak **ha già un owner e una voce**: `PIE-NET-CANARY-PACKAGED`, checkpoint `M10.3`, [`#589`](https://github.com/DegrassiAaron/refactor-tactics-main/issues/589), con la procedura in [`../systems/procedura-canary-anti-leak.md`](../systems/procedura-canary-anti-leak.md). Un `ScenarioId` gemello sarebbe un secondo owner della stessa verifica |

#### La somma

```
scrivibile ora        6
bloccato da <issue>  24
scartato con ragione  4
                     --
                     34
```

⚠️ **La somma va scritta e non dedotta.** §7 di questo documento registra un caso in cui una somma che
sembrava tornare nasconde addendi sbagliati; qui le tre colonne si contano dalle tabelle qui sopra.

### 11.4 Cosa questa sezione NON autorizza

- ⛔ **Non aggiunge un solo file sotto `Scenarios/`**, e i sei nomi `scrivibile ora` **non sono scenari**:
  sono nomi che oggi si potrebbero coniare. Scriverli qui come elenco di ID previsti riprodurrebbe
  esattamente il difetto del triage.
- ⛔ **Non decide quali scenari camera si scriveranno**: decide come si chiameranno quando esisteranno.
- ⛔ **Non tocca le voci `PIE-CAM-*`**, che non sono `ScenarioId` e hanno un altro owner.


### 11.5 Le rinomine di `ScenarioId` — dove si ritrova un nome vecchio

Un `ScenarioId` si cambia quando il suo nome dichiara il contrario di ciò che il file asserisce, oppure nomina un
meccanismo ritirato. Rinominare è **due gesti**: cambiare `scenarioId` e aggiungere una riga a
`Scenarios/_redirects.json` ([`scenario-index-e-tag.md`](scenario-index-e-tag.md) §5), che è il ponte che
l'harness legge — `rt.Test.Scenario <nome di prima>` risolve al file di oggi.

I documenti **vivi** citano il nome di oggi, tranne dove raccontano uno stato passato: lì tengono il nome di allora
e dicono «oggi …». I documenti **datati** — il Decision Log e i piani in `docs/roadmap/plans/` — citano il nome di
prima, come devono: sono la storia di quando era vero, e questa tabella dice dove ritrovarlo.

| Nome di prima | Nome di oggi | Perché | Quando |
|---|---|---|---|
| `Spec.Brace.BraceWinsOnSecondHit` | `Spec.Brace.GuardWinsOnFrontalHits` | dopo [D-408] su due colpi frontali vince la Guardia, il nome diceva l'opposto | 2026-10-27 · [#3223](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3223) |
| `Visual.Combat.GuardReducesFirstHit` | `Visual.Combat.GuardReducesEveryFrontalHit` | la Guardia riduce ogni colpo frontale, non il primo | 2026-10-27 · [#3223](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3223) |
| `Spec.Combat.GuardPoolSpansMultipleHits` | `Spec.Combat.GuardSpansMultipleHits` | il pool è ritirato da [D-408] | 2026-10-27 · [#3223](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3223) |
| `Spec.Combat.AreaGuardFromImpactCenterKeepsPool` | `Spec.Combat.AreaGuardFromImpactCenterHolds` | il pool è ritirato da [D-408] | 2026-10-27 · [#3223](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3223) |
| `Visual.Combat.GuardVsBraceUnderSmallHits` | `Visual.Combat.DefenseVsNoneUnderSmallHits` | non confronta più le due difese: chiudono entrambe allo stesso numero | 2026-10-27 · [#3223](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3223) |

I contenuti dei file della tabella non sono cambiati, solo i nomi e le note che annunciavano il rinvio. Per trovare
dove un nome vecchio è ancora citato: `git grep -E 'BraceWinsOnSecondHit|GuardReducesFirstHit|GuardPoolSpansMultipleHits|AreaGuardFromImpactCenterKeepsPool|GuardVsBraceUnderSmallHits'`.
