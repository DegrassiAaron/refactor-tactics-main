# `PIE-MAP-AREA-SOTTO-CURSORE`: la prima seduta dell'autore, 2026-11-30

Questa nota accompagna l'estratto del log di gioco [`seduta-autore-2026-11-30-estratto-del-log.txt`](seduta-autore-2026-11-30-estratto-del-log.txt) per la voce [`PIE-MAP-AREA-SOTTO-CURSORE`](../../test-manuali-pie.md) ([#3512](https://github.com/DegrassiAaron/refactor-tactics-main/issues/3512), terza fetta dell'epic [#4191](https://github.com/DegrassiAaron/refactor-tactics-main/issues/4191), [D-635](../../../decisions/RT_PDR_00_Decision_Log.md)). La misura finale della fetta aggiungerà in questa cartella i suoi file.

## Che cos'è l'estratto

Una scelta delle righe del log della finestra di gioco, fatta con un filtro: l'avvio dello scenario, le selezioni, le azioni armate, i click, le righe `Piano:` e i rifiuti, ciascuna copiata così come l'ha scritta il gioco. Il log intero non è nel repository: è rimasto nella cartella temporanea della sessione che ha lanciato la finestra, e riletto lì il 2026-12-06 ha in più, fra le righe che il filtro ha lasciato fuori, le righe d'avvio, le richieste di armare una posizione dallo slot della barra, due disarmi dallo slot della barra, l'armamento della reazione `Condensatore reattivo`, un passo `Back:` e la riga `piano DICHIARATO` di Muiren.

## La seduta

- **Quando**: 2026-11-30, circa quattro minuti.
- **Su che cosa**: i binari erano quelli del codice del commit `de4690645`, sul branch `feat/3512-area-sotto-il-cursore`; il working tree era a `7acc068de`, che aggiunge solo documenti (la seduta è cominciata alle 07:27 ora locale, il commit è delle 07:24). Le correzioni fatte sul branch dopo la seduta, fra cui la sola che si vede a schermo — il segno del rifiuto che tace sul corpo di un'unità che il click seleziona —, l'autore non le ha viste.
- **Come**: una finestra di gioco, `UnrealEditor.exe` con `-game`, lanciata dal worktree di questo branch (`.claude/worktrees/4192-aree-a-bordo`). **Non** la PIE dell'Editor e **non** il clone principale: il worktree non ha gli asset che stanno fuori da git. Scenario `Visual.Input.PcGym` (`-RTScenario=Visual.Input.PcGym`, sulla mappa `L_DevSandbox`).

## Che cosa mostra il log

Il log registra le azioni armate e i click, **non l'hover**: che cosa si vedeva sotto il cursore lo dice solo l'autore.

- Con Gadget: armato `Impulso ad arco`, posato un waypoint.
- Con Muiren: armata `Marea circolare`, poi un click su Riktor rifiutato («fuori portata (max 4)») e un click sulla cella (3,-2) rifiutato («fuori portata (max 4)»); poi armato `Velo di nebbia` e un click **accettato** sulla cella (-1,3).
- Né `Sovraccarico` né le due azioni a linea sono state armate.

L'estratto porta anche le selezioni delle due unità e i waypoint di Muiren; non è il log intero, ma le righe che il filtro ha scelto.

## Le parole dell'autore, alla lettera

> «si le aree vengono prese correttamente»

## Che cosa questa seduta non prova

- **Non è la PIE dell'Editor**, e non è il clone principale: è una finestra di gioco da un worktree, su un commit precedente a quello finale della fetta.
- **Il segno del rifiuto non è giudicato.** L'autore non ha detto niente del cerchio barrato, della parola, della linea tratteggiata. Gli è stato chiesto se il segno si è visto; la risposta, a questa stesura, non c'è.
- **Non sono giudicati** un'azione a linea sul corpo di un nemico, `Ctrl` tenuto, le altre parole del rifiuto (`Tiro interrotto`, `Altro piano`, `Troppo vicino`).
- **Non è una misura**: non si è presa nessuna cattura e non si è fatto nessun conteggio; se l'autore abbia confrontato le celle prima e dopo il click non si sa.

La voce [`PIE-MAP-AREA-SOTTO-CURSORE`](../../test-manuali-pie.md) **resta ⏳**: l'autore ha giudicato le aree, il resto non è giudicato.
