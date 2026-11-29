# Azioni comuni, Guard e Hold Ground: spec panel del 2026-11-29

> `REFERTO` · **Decisione**: [`D-639`](../../decisions/RT_PDR_00_Decision_Log.md) · **Voci a monte**: `D-636`, `D-637`, `D-638` · **Issue**: [#4197](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4197), [#3940](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3940), [#403](https://github.com/DegrassiAaron/refactor-tactics-main/issues/403)
> Misure su `origin/main` = `99d689373`. Il panel è stato fatto in linea dall'assistente, senza agenti separati, sui fatti già raccolti lo stesso giorno per `D-636`, `D-637` e `D-638`. Non ha eseguito niente: nessuna build, nessuna suite, nessuna PIE.

## 1. Che cosa c'era da chiudere

L'autore ha chiesto il panel con una parola, «chiudiamo», e l'elenco dei punti rimasti aperti dopo `D-638`:

1. se l'Irrigidimento continui ad armare il profilo di reazione, che `D-636` e `D-637` avevano messo sulla Guardia dell'eroe;
2. se `D-204`, `D-205` e `D-208` siano superate per l'Irrigidimento o restino da implementare;
3. il nome del comando, e se cambi l'identificatore `Action.Brace`;
4. in che cosa le due difese si distinguono (`BAL-1`);
5. la forma di una Guardia propria, i tre profili in codice, la Guardia di ciascun eroe.

## 2. Fatti su cui il panel ha lavorato

| Fatto | Dove |
|---|---|
| `Action.Guard`: Prep, ricarica 0, il solo `Status.Guarded`. Toglie un numero a ogni colpo dell'arco frontale (`URTHeroData::GuardReduction`, default `GuardReductionDefault = 100`, uguale per tutti); regge una spinta fino a `GuardResistedPushDistance = 1` | `Source/RefactorTactics/Ability/Catalog/RTCatalogLibrary.cpp`, `Source/RefactorTactics/Combat/RTCombatLibrary.h`, `Source/RefactorTactics/Ability/RTHeroData.h` |
| `Action.Brace`: Prep, ricarica 1, `Status.Braced` e `Status.Root`. Toglie `BraceDamageReduction = 60` a ogni colpo da ogni lato; la prima spinta non la sposta, a qualunque distanza | stessi file; il ramo `Braced` di `Source/RefactorTactics/Turn/RTTurnManager_Blast.cpp` |
| Solo `Action.Sprint` nega la reazione: Guardia e Irrigidimento la lasciano disponibile | `ShippedAction`, in `RTCatalogLibrary.cpp` |
| Il profilo di reazione scatta nel ramo `Braced`, quando un colpo sta per spostare l'unità. Dei tre profili ha effetti il solo `Profile.Sidestep` | `GetReactionProfileCatalog`, `BraceExecutableResponses` |
| I profili sono di Gadget (`Profile.Grounding`), Muiren (`Profile.Sidestep`) e Ivrin (`Profile.Glance`). `D-586` (2) ritira le abilità di Muiren e di Ivrin | `Source/RefactorTactics/Ability/Catalog/RTHeroCatalogLibrary.cpp` |
| I nomi mostrati sono «Guardia» e «Irrigidimento»; le risposte della finestra di reazione sono `HOLD`, `HOLD GROUND`, `SIDESTEP` | `GenericActionDisplayName`; `Source/RefactorTactics/UI/Reaction/RTReactionResponseText.cpp` |
| Lo Stable ID `Action.Brace` è usato da scenari e test | `git grep -l 'Action\.Brace' -- Scenarios Source/RefactorTactics/Tests` |
| Per `D-589` (3) la Guard è una riduzione piatta sottratta dopo la formula; per `D-633` (7) la copertura bassa resta piatta, contro la percentuale del catalogo | registro |
| `D-407` (2) e `D-409` danno a ogni personaggio una difesa caratteristica con uno slot proprio; non è in codice. La barra provvisoria di `D-612` (4) non la prevede | registro |

## 3. Il panel, punto per punto

È il testo che l'autore ha letto prima delle domande, ricopiato dal contesto della sessione: quando il referto è stato scritto la trascrizione su disco non lo portava ancora.

⚠️ Al punto 3 il testo dice che le skill dei kit sono già in inglese. È vero nel catalogo dell'autore, non nel gioco di oggi: in codice i nomi mostrati delle abilità dei kit sono italiani (`HeroActionDisplayName`). La correzione è in `D-639` (9c).

**1 · Profilo di reazione.** *Fowler*: una sede sola. `D-636` dice «scatta dalla Guardia **invece che** dall'Irrigidimento»; due sedi vogliono dire due strade verso la stessa risposta. *Nygard*: un Hold Ground senza finestra ha un esito fisso e non ferma mai la risoluzione. *Adzic*: oggi l'unica risposta che funziona è lo scarto di Muiren, che esce (`D-586`). → **Solo la Guardia arma il profilo; Hold Ground ha esito fisso.**

**2 · `D-204`, `D-205`, `D-208`.** *Wiegers*: due testi accettati che si contraddicono; vince l'ultimo solo se lo si scrive. *Cockburn*: «Teniamolo … com'è oggi» è chiaro. *Crispin*: se si dichiarano superate, `PIE-BAL1` smette di essere «non eseguibile» e la seduta `U20` si può fare sul gioco di oggi; la #3940 si chiude. → **Superate, per l'Irrigidimento.**

**3 · Nome.** *Fowler*: l'identificatore `Action.Brace` non si tocca: lo usano tracce, scenari e test, ed è il motivo per cui `D-407` scartò di rinominarlo. Cambia solo il nome mostrato. *Cockburn*: le skill dei kit e le risposte sono già in inglese (Electrocute, SIDESTEP); i comandi comuni in italiano (Guardia, Irrigidimento). Se il punto 1 passa, la risposta «HOLD GROUND» non compare più in nessuna finestra, e la coincidenza di nome sparisce. → **Guard e Hold Ground, in inglese.**

**4 · In che cosa si distinguono.** *Adzic*, coi numeri di oggi: colpo di fronte, Guard toglie 100 e Hold Ground 60; colpo alle spalle, Guard 0 e Hold Ground 60; spinta di due celle, Guard viene spostata e Hold Ground no; dopo, chi è in Guard si muove, chi è in Hold Ground resta fermo e ha ricarica 1. *Cockburn*: la domanda del giocatore è «da dove arriva il colpo, e devo muovermi?». *Wiegers*: «leggibile» si giudica a schermo, non in un documento. → **La differenza è questa; la conferma resta alla seduta `U20`.**

**5 · Guardia propria.** *Fowler*: una sola formula del danno. Per `D-589` la Guard è un numero tolto dopo la formula, e il 20 novembre hai tenuto piatta anche la copertura, contro la percentuale del catalogo. Una Guardia in percentuale è un secondo tipo di termine. → **Piatta: cambia il numero, i lati, l'effetto in più.** I tre profili in codice restano dati finché non si accettano i kit degli eredi. Resta da decidere se la Guardia propria è la «difesa caratteristica» di `D-407` o un'altra cosa.

## 4. Esito

L'autore ha seguito la raccomandata in sei risposte su sette. Sulla prima ha scritto una risposta sua, che ha cambiato la domanda.

| Punto | Risposta dell'autore | Che cosa ne segue |
|---|---|---|
| 1 · chi arma il profilo | «GUARD e HOLD GROUND non sono reaction. si aspettano di ricevere un colpo di qualche tipo» | Nessuna delle due arma un profilo. La raccomandazione del panel, la sola Guardia, è respinta |
| 1 · che fine fa il profilo | «Esce (Recommended)» | Esito fisso per tutte e due, nessuna finestra di scelta; il meccanismo e i tre profili escono dal codice |
| 2 · le decisioni di agosto | «Superate (Recommended)» | Hold Ground resta com'è nel codice; la #3940 si chiude; `U20` si può fare sul gioco di oggi |
| 3 · il nome | «Guard e Hold Ground (Recommended)» | Nomi mostrati in inglese; `Action.Brace` non cambia |
| 4 · la differenza | «È questa la differenza (Recommended)» | La domanda di disegno di `BAL-1` è chiusa; resta la seduta |
| 5 · la forma | «Piatta, come oggi (Recommended)» | Una sola formula del danno; le percentuali del catalogo si traducono |
| 5 · lo slot | «Non serve più (Recommended)» | La difesa caratteristica come slot a parte esce |

## 5. Che cosa il panel non ha verificato

- se nel codice Guard e Hold Ground si possano pianificare tutte e due nello stesso turno;
- quali test e scenari cadono togliendo il profilo di reazione. Si elencano con `git grep -l -E 'ReactionProfile|Profile\.(Sidestep|Grounding|Glance)|BraceExecutableResponses' -- Source Scenarios`;
- la voce `PIE-BAL1` di [`test-manuali-pie.md`](../../technical/test-manuali-pie.md) porta ancora la condizione che la dichiara non eseguibile finché `D-204`…`D-208` non sono implementate: il panel non ha toccato il registro PIE, che va aggiornato con la #403;
- nessuna misura di gioco: la differenza fra le due difese è giudicata sui numeri del catalogo, non a schermo.

## Appendice A. Il testo che l'autore ha visto, alla lettera

Estratto dalla trascrizione della sessione. «(Recommended)» è l'etichetta dell'assistente.

### A.1 Giro 1

**Domanda 1** (titolo: «Profilo»). Profilo di reazione: chi lo arma? Oggi nel codice scatta quando un'unità in Irrigidimento viene spinta, e l'unica risposta che funziona è lo scarto di Muiren, che esce (D-586). Oggi hai già scelto due volte che il profilo è della Guardia dell'eroe (D-636, D-637).

- **Solo la Guardia (Recommended)**: Il profilo scatta dalla Guardia dell'eroe e basta. Hold Ground ha un esito fisso: toglie 60, non si fa spostare, nessuna finestra di scelta. Una sede sola; va spostato nel codice il ramo che oggi sta sull'Irrigidimento.
- **Tutti e due**: Scatta dalla Guardia e anche da Hold Ground, com'è oggi nel codice per l'Irrigidimento. Niente da togliere, ma due strade verso la stessa risposta.
- **Solo Hold Ground**: Resta dov'è nel codice. Cambia le due scelte di oggi: il profilo non sarebbe più della Guardia.

Risposta dell'autore: **GUARD e HOLD GROUND non sono reaction. si aspettano di ricevere un colpo di qualche tipo**

**Domanda 2** (titolo: «Agosto»). Tre tue decisioni di agosto, mai arrivate in codice, descrivono l'Irrigidimento diversamente da «com'è oggi»: D-204 (protegge solo dal colpo a cui risponde, non per tutto il turno), D-205 (smette di inchiodare) e D-208 (si muove a portata ridotta e non tiene una reazione pronta). Che cosa ne facciamo, per Hold Ground?

- **Superate (Recommended)**: Hold Ground resta com'è nel codice: inchioda, protegge per tutto il turno, la reazione del kit resta disponibile. Le tre decisioni si dichiarano superate per l'Irrigidimento, la #3940 si chiude, e la seduta U20 / PIE-BAL1 si può fare sul gioco di oggi.
- **Da implementare**: Hold Ground cambia: non inchioda più (portata ridotta), vale solo sul colpo a cui risponde, niente reazione pronta. Non è più «com'è oggi», e U20 resta ferma finché il codice non c'è.

Risposta dell'autore: **Superate (Recommended)**

**Domanda 3** (titolo: «Nome»). Come si chiamano i due comandi nell'interfaccia? Oggi nel codice sono «Guardia» e «Irrigidimento»; le skill dei kit e le risposte delle reazioni sono in inglese (Electrocute, SIDESTEP). L'identificatore nel codice, Action.Brace, non cambia in nessun caso: lo usano tracce, scenari e test.

- **Guard e Hold Ground (Recommended)**: In inglese tutti e due, come li hai scritti tu e come le skill dei kit. «Guardia» diventa «Guard», «Irrigidimento» diventa «Hold Ground». Attesa e Interagisci restano come sono.
- **Guardia e Hold Ground**: Cambia solo l'Irrigidimento. Un comando resta in italiano e l'altro va in inglese.
- **Guardia e un nome italiano**: Tutti e due in italiano: Hold Ground prende un nome italiano, per esempio «Tieni la posizione». Lo scegli tu.

Risposta dell'autore: **Guard e Hold Ground (Recommended)**

**Domanda 4** (titolo: «Differenza»). In che cosa GUARD e HOLD GROUND si distinguono (BAL-1)? Coi numeri di oggi: di fronte Guard toglie 100 e Hold Ground 60; alle spalle Guard 0 e Hold Ground 60; con una spinta di due celle Guard viene spostata e Hold Ground no; chi è in Guard può muoversi, chi è in Hold Ground resta fermo e ha ricarica 1.

- **È questa la differenza (Recommended)**: Guard: davanti, e ti muovi. Hold Ground: da ogni lato e non ti spostano, ma resti fermo. La domanda di disegno è chiusa; se a schermo si capisce lo dice la seduta U20 / PIE-BAL1. Una Guardia propria non deve rifare ciò che fa Hold Ground.
- **Non basta: cambiamo i numeri**: La differenza va resa più netta toccando i valori (100, 60, la ricarica). BAL-1 resta aperta e si decide con i numeri in mano.
- **Lo decide la seduta**: Nessuna risposta scritta: BAL-1 resta aperta com'è, e si chiude solo dopo aver guardato U20 / PIE-BAL1.

Risposta dell'autore: **È questa la differenza (Recommended)**

### A.2 Giro 2

**Domanda 5** (titolo: «Profilo»). Se GUARD e HOLD GROUND non sono reazioni, che fine fa il profilo di reazione? È il meccanismo per cui un eroe spinto mentre è in Irrigidimento può scegliere una risposta sua invece di restare fermo. Nel codice ne esistono tre: lo scarto di Muiren (funziona; Muiren esce per D-586) e due senza effetti, di Ivrin (che esce) e di Gadget (Grounding, che il 23 novembre avevi lasciato «com'è», D-634).

- **Esce (Recommended)**: Guard e Hold Ground hanno un esito fisso e non aprono nessuna finestra di scelta. Le risposte d'eroe sono solo le reazioni del kit. Il meccanismo e i tre profili si tolgono dal codice. Supera D-047 e D-132, e le due scelte di oggi che mettevano il profilo sulla Guardia.
- **Diventa una reazione del kit**: Lo scarto e le altre risposte restano, ma come reazioni del kit dell'eroe: posto reazione e costo di reazione, scollegate da Guard e Hold Ground. Ogni eroe la progetta nella sua issue.

Risposta dell'autore: **Esce (Recommended)**

**Domanda 6** (titolo: «Forma»). La Guardia propria di un eroe: come riduce il danno? Oggi la Guard è un numero tolto dopo la formula del danno (D-589, tua scelta dell'8 novembre), e il 20 novembre hai tenuto piatta anche la copertura bassa, contro la percentuale del catalogo (D-633). Nel catalogo le Guard sono in percentuale («Riduce del 50%») o assorbono una quantità.

- **Piatta, come oggi (Recommended)**: Da un eroe all'altro cambiano il numero, i lati coperti e l'eventuale effetto in più. La formula del danno resta una sola. Le percentuali del catalogo si traducono in un numero quando si accetta il kit dell'eroe.
- **Come nel catalogo**: In percentuale o ad assorbimento, Guardia per Guardia. La formula del danno prende un termine nuovo, e va deciso dove sta rispetto a DEF e copertura.

Risposta dell'autore: **Piatta, come oggi (Recommended)**

**Domanda 7** (titolo: «Slot»). La «difesa caratteristica» del 13 settembre (D-407, D-409): uno slot a parte accanto alla Guardia, uno per personaggio, mai arrivato in codice. Il 13 novembre la barra provvisoria di Riktor (D-612) non lo prevede: un attacco base, sei abilità, due reazioni e l'Overclock. Resta?

- **Non serve più (Recommended)**: Le difese di un eroe sono la sua Guardia (tasto G), Hold Ground e le reazioni del kit. La difesa caratteristica come slot a parte esce: supera D-407 punto 2 e D-409.
- **Resta uno slot a parte**: Ogni eroe ha anche una difesa caratteristica accanto a Guard e Hold Ground: tre comandi difensivi, più le reazioni del kit.

Risposta dell'autore: **Non serve più (Recommended)**

