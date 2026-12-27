Closes #

<!--
⚠️ La riga qui sopra e' l'UNICA che chiude la issue. `fix(605)` nel messaggio di commit NON la chiude:
GitHub lo legge come uno scope Conventional Commits, non come un riferimento. Vedi `AGENTS.md` §12.

Se questa PR non chiude nessuna issue, cancella la riga invece di lasciarla vuota.
Se ne chiude piu' d'una, ripetila: `Closes #12` a capo `Closes #34` — un elenco separato da virgole
non funziona.

⛔ Se la base di questa PR NON e' il branch di default, `Closes` non chiude niente al merge: la issue
si chiudera' solo quando quel branch arrivera' a `main`. In quel caso chiudila a mano, o dillo qui.
-->

## Cosa cambia



## Perche'

<!-- La ragione, non il riassunto del diff. Se una scelta ha alternative scartate, nominale. -->

## Verifiche

<!--
Solo cio' che e' stato ESEGUITO, con l'esito reale. Cio' che non e' stato eseguito si scrive NOT RUN.
Un `git diff` non e' una verifica.
-->

- [ ] Build `RefactorTacticsEditor Win64 Development` → `Result: ?`
- [ ] Suite Automation (`UnrealEditor-Cmd -ExecCmds="Automation RunTests RefactorTactics;Quit"`) → `?/?` completati, `?` fallimenti
- [ ] `HEAD` e working tree invariati fra inizio e fine della misura (senza questo l'esito e' NON VALIDO, non verde)
- [ ] Verifica di mutazione → cosa e' stato indebolito, quale test e' caduto, ripristinato **e ricostruito**
- [ ] Gate documentali: `doc-links --check --with-archive` · `doc-tables --check` · `issue-refs --check`
- [ ] Se la PR tocca `Scenarios/` o un valore di bilanciamento: `scenario-notes --check` (la prosa di uno scenario contro ciò che il file asserisce)
- [ ] Se la PR tocca un file di `ARTTurnManager` (`Turn/RTTurnManager*`, o un file che ne definisce metodi): `python tools/architettura/misure-strutturali.py --check` → nessuna crescita, **oppure** il delta incollato qui con il perché ([E50 #1816](https://github.com/DegrassiAaron/refactor-tactics-main/issues/1816) — non è un veto, è «non in silenzio»)
- [ ] Se la PR aggiunge gameplay: sta in funzioni libere fuori da `ARTTurnManager` (`AGENTS.md` §15, [D-641] (4))
- [ ] I commenti aggiunti dicono l'invariante, il perché e il rimando alla decisione, non la storia (`AGENTS.md` §15, [D-641] (3)): `python tools/commenti/righe-di-storia.py` → exit 0
- [ ] Se la PR tocca `docs/roadmap/bot-competence.yaml`, uno dei suoi `consumers`, `Ability/Catalog/RTHeroCatalogLibrary.cpp`, `Scenarios/`, oppure **rinomina un nome Automation**: `python tools/bot-competence/check.py --check` (lo stato di competenza del bot regge ancora — [D-102], [#543](https://github.com/DegrassiAaron/refactor-tactics-main/issues/543))
- [ ] PIE / packaged → NOT RUN, oppure la voce eseguita

## Owner aggiornati

<!-- Il documento che possiede la regola cambiata. Se nessuno cambia, scrivi perche' nessuno cambia. -->
