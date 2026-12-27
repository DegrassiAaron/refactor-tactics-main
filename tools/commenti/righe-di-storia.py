# -*- coding: utf-8 -*-
"""Le righe di storia nei commenti aggiunti al codice di produzione (#4215, `D-641` (3)).

    Uso:  python tools/commenti/righe-di-storia.py [--base <git-ref>]
          python tools/commenti/righe-di-storia.py --inventario [<percorso> ...]
          python tools/commenti/righe-di-storia.py --autotest

`--inventario` legge invece TUTTE le righe dei file di produzione sotto i percorsi dati (predefinito: `Source/` e
`Plugins/`), non solo quelle aggiunte: e' la misura della pulizia di #4216, che porta a zero le forme di una cartella.
Esce 1 se ne trova, 0 se non ne trova.

Legge le righe AGGIUNTE fra la base e l'albero di lavoro nei file C++ di produzione (`.h`, `.cpp`, `.inl` sotto
`Source/` e sotto la `Source/` di un plugin in `Plugins/`, fuori da ogni cartella `Tests`), e segnala quelle il cui commento
racconta la storia del codice invece della sua regola. Esce 1 se ne trova, e stampa file, riga e forma; esce 0 se
non ne trova, e dice quante righe di commento ha letto, o che non c'era niente da leggere; esce 2 se la base non si
risolve o il controllo non riesce a leggere qualcosa, perche' un errore non sembri un referto.

La base predefinita e' il merge-base fra `HEAD` e `origin/main` (o `main`): cio' che il branch aggiunge, non cio'
che `main` ha fatto nel frattempo. Il confronto e' con l'ALBERO DI LAVORO, non con `HEAD`: su un albero pulito e'
la stessa cosa, e con modifiche non committate le legge invece di tacere. I file non tracciati contano come
interamente aggiunti. Le rinomine non si seguono: un file spostato ha tutte le righe aggiunte, e a dire quali
c'erano gia' e' il confronto con la base, qui sotto.

## La regola

`AGENTS.md` §15, da `D-641` (3): *«Un commento dice l'invariante, il perche' e il rimando alla decisione; la
storia va in commit, PR e Decision Log. Un controllo blocca le nuove righe di storia»*. Le forme sono in `FORME`.
L'autore le ha scelte il 2026-12-27 in #4215: *«⏱️, ⌫, e «fino a/al/ad/alla» seguito da una issue (#N), una
decisione (D-N), una data o un CP»*. Lettura dell'assistente: la formattazione fra «fino a» e il riferimento
(un backtick, una parentesi, un asterisco) non conta, e «fino a `#3508`» e' «fino a» seguito da una issue.

Una riga gia' nella base non conta, anche se si e' spostata in un altro file: e' il caso del codice che esce da
`ARTTurnManager` con i suoi commenti. Se quei commenti andassero ripuliti quando si spostano lo lasciava aperto
`D-641` (7b) fino alla pulizia di #4216; dopo, l'inventario non trova piu' forme di storia in `Source`. «Gia' nella base» vuol dire: il testo del suo commento e'
IDENTICO a quello di una riga di produzione della base, ed e' lungo almeno `_MINIMO_PER_RICONOSCERE` caratteri.

## Cosa NON copre

* ⛔ **Le forme che non sono in `FORME`.** «Questa riga diceva…», «era `8` prima di…», «dal 2026-09-18» senza un
  glifo sono storia, e il controllo non le vede. Nemmeno «fino alla issue #4189», «fino al merge di [#641]», «fino a
  E38 CP 38.16», dove fra «fino a» e il riferimento c'e' una parola, e l'autore ha scelto «seguito da»; ne' «fino ai
  #12» o «fino allo», preposizioni che l'autore non ha elencato. La regola vale per tutte; il controllo ne ferma
  alcune.
* ⛔ **I test** (ogni percorso con una cartella `Tests`), i `.cs`, `Content/`, `docs/`.
* ⛔ **Il commento spostato e riformattato.** Se lo spostamento l'ha spezzato su righe diverse, o ha cambiato il
  marcatore (da `//` a ` * `), conta come nuovo. Una riga breve, sotto la soglia, conta sempre come nuova.
* ⛔ **Il C++ che il lexer di `commenti_per_riga` non conosce**: i trigrafi, i commenti dentro le macro su piu'
  righe con stringhe aperte. Il lexer conosce stringhe, caratteri, stringhe grezze, separatori delle cifre e
  continuazioni con la barra.
* ⛔ **Un file che git legge come binario** (UTF-16, un NUL): non lo legge, ed esce 2 invece di un verde.
* ⛔ **Non blocca il merge da solo**: non c'e' una CI che lo lanci. E' nell'elenco dei controlli di `AGENTS.md` §9
  e nel template delle PR, e lo lancia chi apre la PR.
"""

import argparse
import os
import re
import shutil
import stat
import subprocess
import sys
import tempfile
from pathlib import Path, PurePosixPath

ESTENSIONI = (".h", ".cpp", ".inl")
RADICI = ("Source", "Plugins")

# Un riferimento a qualcosa che ha una data: una issue, una decisione, una data, un checkpoint di un epic.
_RIFERIMENTO = r"(?:#\d+|D-\d+|\d{4}-\d{2}-\d{2}|CP ?\d)"

# La forma e il suo nome, che il referto stampa accanto alla riga. Sono quelle che l'autore ha scelto; la formattazione
# ammessa fra «fino a» e il riferimento e' una lettura dell'assistente, dichiarata nel docstring.
FORME = (
    ("glifo \u23f1\ufe0f", re.compile("\u23f1")),
    ("glifo \u232b", re.compile("\u232b")),
    ("«fino a» con un riferimento", re.compile(r"\b[Ff]ino (?:a|ad|al|alla) [`\[(*]*" + _RIFERIMENTO)),
)

# Sotto questa lunghezza un commento e' troppo corto per riconoscerlo nella base: «⌫ fino al #12» identico a uno
# vecchio puo' essere una riga nuova, e passerebbe per spostata.
_MINIMO_PER_RICONOSCERE = 20

# Ogni opzione che una configurazione dell'utente potrebbe cambiare e' fissata qui: `-U0` e l'unione degli hunk
# decidono quali righe risultano aggiunte, e un `diff.interHunkContext` farebbe passare il contesto per aggiunto.
_DIFF = ("diff", "-U0", "--inter-hunk-context=0", "--no-renames", "--no-color", "--no-ext-diff", "--no-textconv",
         "--no-relative")


class Errore(Exception):
    pass


# Le variabili `GIT_*` dell'ambiente cambiano cio' che git legge e dove: `GIT_LITERAL_PATHSPECS` rende `:(literal)` un
# percorso che non esiste (verde muto), `GIT_DIFF_OPTS` vince su `-U0`, `GIT_DIR` porterebbe l'autotest a lavorare su
# un altro repository. Nessuna serve al controllo, e si tolgono tutte, a ogni chiamata.
def _ambiente():
    return {k: v for k, v in os.environ.items() if not k.upper().startswith("GIT_")}


def _git(repo, *argomenti, controlla=True):
    esito = subprocess.run(["git", "-C", str(repo), "-c", "core.quotePath=false", *argomenti],
                           capture_output=True, env=_ambiente())
    if controlla and esito.returncode != 0:
        raise Errore("git %s: %s" % (" ".join(argomenti), esito.stderr.decode("utf-8", "replace").strip()))
    return esito


def di_produzione(percorso):
    parti = PurePosixPath(percorso).parts
    sotto = ((len(parti) > 1 and parti[0] == "Source")
             or (len(parti) > 3 and parti[0] == "Plugins" and "Source" in parti[2:-1]))
    return sotto and PurePosixPath(percorso).suffix in ESTENSIONI and "Tests" not in parti


def risolvi_base(repo, base):
    """Il commit della base, e da dove viene. `Errore` se non si risolve: un verde senza base sarebbe muto."""
    if base:
        esito = _git(repo, "rev-parse", "--verify", "--quiet", base + "^{commit}", controlla=False)
        if esito.returncode != 0:
            raise Errore("la base %r non e' un commit" % base)
        return esito.stdout.decode().strip(), "--base %s" % base
    for riferimento in ("origin/main", "main"):
        esito = _git(repo, "merge-base", "HEAD", riferimento, controlla=False)
        if esito.returncode == 0:
            return esito.stdout.decode().strip(), "merge-base con %s" % riferimento
    raise Errore("nessun merge-base con origin/main o main: passa --base")


def righe_aggiunte(repo, base):
    """`{percorso: insieme dei numeri di riga aggiunti}`; `None` per un file non tracciato, tutto aggiunto.

    Un `git diff` per file, e del suo testo si leggono solo le righe `@@`: le intestazioni non si interpretano, quindi
    prefissi, percorsi con spazi e righe aggiunte che iniziano con `++` non possono confonderlo.
    """
    nomi = _git(repo, "diff", "--name-only", "-z", "--no-renames", "--no-relative", "--diff-filter=d", base,
                "--", *RADICI)
    aggiunte = {}
    for percorso in nomi.stdout.decode("utf-8", "replace").split("\0"):
        if not percorso or not di_produzione(percorso):
            continue
        diff = _git(repo, *_DIFF, base, "--", ":(literal)" + percorso)
        numeri = set()
        if diff.stdout.startswith(b"Binary files") or b"\nBinary files " in diff.stdout:
            raise Errore("%s e' binario per git (UTF-16? un NUL?): il controllo non sa leggerlo" % percorso)
        for riga in diff.stdout.decode("utf-8", "replace").split("\n"):
            if riga.startswith("@@ "):
                m = re.match(r"@@ -\S+ \+(\d+)(?:,(\d+))? @@", riga)
                if not m:
                    raise Errore("hunk illeggibile in %s: %r" % (percorso, riga))
                inizio, quante = int(m.group(1)), int(m.group(2) or "1")
                numeri.update(range(inizio, inizio + quante))
        if numeri:
            aggiunte[percorso] = numeri
    nuovi = _git(repo, "ls-files", "--others", "--exclude-standard", "-z", "--", *RADICI)
    for percorso in nuovi.stdout.decode("utf-8", "replace").split("\0"):
        if percorso and di_produzione(percorso):
            aggiunte[percorso] = None
    return aggiunte


def _separatore_di_cifre(testo, i):
    """L'apostrofo in `testo[i]` separa le cifre di un numero (`1'000`, `0xAB'CD`), non apre un carattere (`u8'a'`)."""
    j = i
    while j > 0 and (testo[j - 1].isalnum() or testo[j - 1] == "'"):
        j -= 1
    return j < i and testo[j].isdigit()


def _apre_stringa_grezza(testo, i):
    """Il `"` in `testo[i]` apre una stringa grezza: lo precede il prefisso `R` (o `u8R`, `uR`, `UR`, `LR`) da solo."""
    k = i
    while k > 0 and (testo[k - 1].isalnum() or testo[k - 1] == "_"):
        k -= 1
    if testo[k:i] not in ("R", "u8R", "uR", "UR", "LR"):
        return None
    return re.match(r'([^()\\\s"]{0,16})\(', testo[i + 1:i + 19])


def classifica(testo):
    """Per ogni riga del testo, la parte che e' commento e la parte che e' codice. Le stringhe sono codice, anche se
    contengono `//`; i marcatori `//`, `/*` e `*/` non sono ne' l'uno ne' l'altro.

    Le righe si contano sul solo `\\n`, come le conta git: `str.splitlines` spezza anche su caratteri che git non
    considera fine riga, e i numeri del diff smetterebbero di combaciare.
    """
    commenti, codici = [[]], [[]]
    stato = "codice"
    delimitatore = ""
    i, n = 0, len(testo)
    while i < n:
        c = testo[i]
        if c == "\n":
            # Una barra a fine riga continua la riga logica: il commento di riga e la stringa proseguono.
            continua = i > 0 and testo[i - 1 - (testo[i - 1] == "\r" and i > 1)] == "\\"
            if stato in ("riga", "stringa", "carattere") and not continua:
                stato = "codice"
            commenti.append([])
            codici.append([])
            i += 1
            continue
        if stato == "codice":
            if testo.startswith("//", i):
                stato, i = "riga", i + 2
                continue
            if testo.startswith("/*", i):
                stato, i = "blocco", i + 2
                continue
            if c == '"':
                grezza = _apre_stringa_grezza(testo, i)
                if grezza:
                    stato, delimitatore = "grezza", grezza.group(1)
                    codici[-1].append(testo[i:i + 1 + len(grezza.group(0))])
                    i += 1 + len(grezza.group(0))
                    continue
                stato = "stringa"
            elif c == "'" and not _separatore_di_cifre(testo, i):
                stato = "carattere"
            codici[-1].append(c)
        elif stato in ("riga", "blocco"):
            if stato == "blocco" and testo.startswith("*/", i):
                stato, i = "codice", i + 2
                continue
            commenti[-1].append(c)
        elif stato in ("stringa", "carattere"):
            if c == "\\" and i + 1 < n and testo[i + 1] not in "\r\n":
                codici[-1].append(testo[i:i + 2])
                i += 2
                continue
            if c == ('"' if stato == "stringa" else "'"):
                stato = "codice"
            codici[-1].append(c)
        elif stato == "grezza":
            if testo.startswith(")" + delimitatore + '"', i):
                codici[-1].append(testo[i:i + len(delimitatore) + 2])
                stato, i = "codice", i + len(delimitatore) + 2
                continue
            codici[-1].append(c)
        i += 1
    return ["".join(r) for r in commenti], ["".join(r) for r in codici]


def commenti_per_riga(testo):
    """Per ogni riga del testo, la parte che e' commento (vedi `classifica`)."""
    return classifica(testo)[0]


def _commenti_gia_nella_base(repo, base, chiavi):
    """Delle chiavi, quelle che sono il commento, identico, di una riga di produzione della base.

    Un solo `git grep` trova i file della base che contengono una chiave; di quei file si legge il commento riga per
    riga con lo stesso lexer, e si confronta per uguaglianza: un commento che e' la sola coda di uno vecchio e' nuovo.
    """
    chiavi = {c for c in chiavi if len(c) >= _MINIMO_PER_RICONOSCERE}
    if not chiavi:
        return set()
    descrittore, elenco = tempfile.mkstemp(prefix="rt-righe-di-storia-", suffix=".txt")
    try:
        with os.fdopen(descrittore, "wb") as file:
            file.write("\n".join(sorted(chiavi)).encode("utf-8"))
        esito = _git(repo, "grep", "-F", "-I", "-l", "-z", "--no-color", "-f", elenco, base, "--", *RADICI,
                     controlla=False)
    finally:
        os.unlink(elenco)
    if esito.returncode not in (0, 1):
        raise Errore("git grep nella base: %s" % esito.stderr.decode("utf-8", "replace").strip())
    trovate = set()
    for voce in esito.stdout.decode("utf-8", "replace").split("\0"):
        percorso = voce.split(":", 1)[-1]
        if not voce or not di_produzione(percorso):
            continue
        testo = _git(repo, "show", "%s:%s" % (base, percorso)).stdout.decode("utf-8-sig", "replace")
        trovate |= chiavi & {commento.strip() for commento in commenti_per_riga(testo)}
        if trovate == chiavi:
            break
    return trovate


def controlla(repo, base):
    """Il referto: le righe di storia nuove, quelle gia' nella base, e quante righe di commento ha letto."""
    referto = {"storia": [], "gia_nella_base": [], "righe_di_commento": 0, "file": 0}
    candidate = []
    for percorso, numeri in sorted(righe_aggiunte(repo, base).items()):
        grezzo = (Path(repo) / percorso).read_bytes()
        if b"\0" in grezzo:
            raise Errore("%s contiene un NUL (UTF-16?): il controllo non sa leggerlo" % percorso)
        testo = grezzo.decode("utf-8-sig", "replace")
        commenti = commenti_per_riga(testo)
        sorgente = testo.split("\n")
        numeri = range(1, len(commenti) + 1) if numeri is None else sorted(numeri)
        referto["file"] += 1
        for numero in numeri:
            if numero > len(commenti) or not commenti[numero - 1].strip():
                continue
            referto["righe_di_commento"] += 1
            forme = [nome for nome, schema in FORME if schema.search(commenti[numero - 1])]
            if forme:
                candidate.append((percorso, numero, forme, sorgente[numero - 1].strip(), commenti[numero - 1].strip()))
    gia = _commenti_gia_nella_base(repo, base, {chiave for *_, chiave in candidate})
    for percorso, numero, forme, riga, chiave in candidate:
        referto["gia_nella_base" if chiave in gia else "storia"].append((percorso, numero, forme, riga))
    return referto


def inventario(repo, percorsi):
    """`(file letti, [(percorso, riga, forme, testo)])`: ogni riga dei file di produzione sotto i percorsi."""
    elenco = _git(repo, "ls-files", "-z", "--cached", "--others", "--exclude-standard", "--", *percorsi)
    letti, voci = 0, []
    for percorso in sorted({p for p in elenco.stdout.decode("utf-8", "replace").split("\0") if p}):
        file = Path(repo) / percorso
        if not di_produzione(percorso) or not file.is_file():
            continue
        grezzo = file.read_bytes()
        if b"\0" in grezzo:
            raise Errore("%s contiene un NUL (UTF-16?): il controllo non sa leggerlo" % percorso)
        testo = grezzo.decode("utf-8-sig", "replace")
        letti += 1
        sorgente = testo.split("\n")
        for numero, commento in enumerate(commenti_per_riga(testo), 1):
            forme = [nome for nome, schema in FORME if schema.search(commento)]
            if forme:
                voci.append((percorso, numero, forme, sorgente[numero - 1].strip()))
    return letti, voci


def stampa_inventario(letti, voci, percorsi):
    dove = ", ".join(percorsi)
    if letti == 0:
        print("⚪ nessun file di produzione sotto %s: niente da leggere." % dove)
        return 0
    if voci:
        for percorso, numero, forme, riga in voci:
            print("   %s:%d  [%s]\n      %s" % (percorso, numero, ", ".join(forme), riga[:160]))
        print("❌ %d righe con una forma di storia in %d file di produzione letti sotto %s."
              % (len(voci), len({v[0] for v in voci}), dove))
        return 1
    print("✅ nessuna forma di storia in %d file di produzione sotto %s." % (letti, dove))
    return 0


def stampa(referto, base, origine):
    testa = "base %s (%s), contro l'albero di lavoro" % (base[:9], origine)
    if referto["file"] == 0:
        print("⚪ nessuna riga aggiunta nel codice di produzione: niente da controllare (%s)." % testa)
        return 0
    for percorso, numero, forme, riga in referto["gia_nella_base"]:
        print("·  %s:%d  [%s]  c'era gia' nella base: non conta" % (percorso, numero, ", ".join(forme)))
    if referto["storia"]:
        print("❌ righe di storia nei commenti aggiunti (AGENTS.md §15, D-641 (3)):")
        for percorso, numero, forme, riga in referto["storia"]:
            print("   %s:%d  [%s]\n      %s" % (percorso, numero, ", ".join(forme), riga[:160]))
        print("   Il commento dica l'invariante, il perche' e il rimando alla decisione; la storia va nel commit, "
              "nella PR o nel Decision Log.")
        print("   %s" % testa)
        return 1
    print("✅ nessuna riga di storia: lette %d righe di commento aggiunte in %d file di produzione (%s)."
          % (referto["righe_di_commento"], referto["file"], testa))
    return 0


# --------------------------------------------------------------------------------------------------------------
# --autotest: la prova che il controllo sa fallire (D-188). Un repository sintetico, una base, e un caso per
# modifica dell'albero di lavoro. Una chiave `git:` nel dizionario di un caso e' un comando git da eseguire prima.

_REGOLA = "#pragma once\n/**\n * Una regola.\n */\nint Regola();\n"
_VECCHIA = "// ⏱️ *Fino al 2026-01-01 questa funzione prendeva due argomenti, poi uno solo.*\n"
_LUNGO = "".join("int V%d;\n" % k if k != 10 else "// ⌫ #9 era\n" for k in range(1, 31))

_BASE = {
    "Source/Mod/Vecchio.h": "#pragma once\n" + _VECCHIA + "// ⌫ fino al #12\n"
                            "// Nota del 2026: ⏱️ Fino al #4189 la mappa usava X.\n"
                            "int A; /* ⏱️ Fino al #1 qui c'era altro codice */\n"
                            "int Vecchia();\n",
    "Source/Mod/Tests/VecchioTests.cpp": "// ⌫ *Questa riga di un test racconta come era il test prima.*\n",
    "Source/Mod/Regola.h": _REGOLA,
    "Source/Mod/Lungo.cpp": _LUNGO,
    "Source/Mod/Con spazio.h": "int S;\n",
    "Source/Mod/A[1].h": "int A;\nint B;\n// ⌫ #3 era\n",
    "Source/Mod/A1.h": "int X;\nint Y;\n",
}


def _casi():
    r = "Source/Mod/Regola.h"
    sesta = [(r, 6)]
    return [
        # (nome, {percorso: contenuto nuovo}, esito atteso, righe di storia attese [(percorso, riga)], controllo)
        ("nessuna modifica: lo dichiara", {}, 0, [], "vuoto"),
        ("⏱️ in un commento aggiunto", {r: _REGOLA + "// ⏱️ *Prima stava altrove.*\n"}, 1, sesta, None),
        ("«fino al #4189»", {r: _REGOLA + "// La riga diceva altro fino al #4189.\n"}, 1, sesta, None),
        ("«fino al 2026-11-11»", {r: _REGOLA + "// Valeva 8 fino al 2026-11-11.\n"}, 1, sesta, None),
        ("una durata di gioco non si ferma",
         {r: _REGOLA + "// Il marchio vale fino al lock-in successivo.\n"}, 0, [], "letta"),
        ("una quantita' di gioco non si ferma",
         {r: _REGOLA + "// Si pianifica fino a 2 passi, fino al doppio del budget.\n"}, 0, [], "letta"),
        ("«Fino a `#3267`»", {r: _REGOLA + "// Fino a `#3267` stava inline.\n"}, 1, sesta, None),
        ("«fino a [D-408]»", {r: _REGOLA + "// Erano due fino a [D-408].\n"}, 1, sesta, None),
        ("«Fino al CP 53.3c»", {r: _REGOLA + "// Fino al CP 53.3c non c'era.\n"}, 1, sesta, None),
        ("«fino ad *#41*»", {r: _REGOLA + "// Valeva altro fino ad *#41*.\n"}, 1, sesta, None),
        ("«fino al merge di [#641]» non e' fra le forme scelte",
         {r: _REGOLA + "// Assoluti fino al merge di [#641].\n"}, 0, [], "letta"),
        ("⌫ in un commento aggiunto", {r: _REGOLA + "// ⌫ *Qui c'era un'altra funzione.*\n"}, 1, sesta, None),
        ("una riga gia' nella base, spostata in un altro file",
         {r: _REGOLA + _VECCHIA, "Source/Mod/Vecchio.h": "#pragma once\nint Vecchia();\n"}, 0, [], "gia"),
        ("un commento a blocco in coda, spostato",
         {r: _REGOLA + "int A; /* ⏱️ Fino al #1 qui c'era altro codice */\n"}, 0, [], "gia"),
        ("una riga breve identica a una della base conta come nuova",
         {r: _REGOLA + "// ⌫ fino al #12\n"}, 1, sesta, None),
        ("un commento che e' la coda di uno della base conta come nuovo",
         {r: _REGOLA + "// ⏱️ Fino al #4189 la mappa usava X.\n"}, 1, sesta, None),
        ("una riga che nella base c'era solo in un test conta come nuova",
         {r: _REGOLA + "// ⌫ *Questa riga di un test racconta come era il test prima.*\n"}, 1, sesta, None),
        ("un test spostato in produzione con git mv conta come nuovo",
         {"git:mv": ("Source/Mod/Tests/VecchioTests.cpp", "Source/Mod/Vecchio2.cpp")},
         1, [("Source/Mod/Vecchio2.cpp", 1)], None),
        ("i test non contano", {"Source/Mod/Tests/NuovoTests.cpp": "// ⏱️ *Fino al #12 il test era un altro.*\n"},
         0, [], "vuoto"),
        ("un plugin annidato e' produzione",
         {"Plugins/Negozio/Foo/Source/Foo/Private/A.cpp": "// ⏱️ Fino al #5 era altro.\n"},
         1, [("Plugins/Negozio/Foo/Source/Foo/Private/A.cpp", 1)], None),
        ("«fino» dentro una parola non e' la forma",
         {r: _REGOLA + "// Confino al #12 della mappa, raffino al D-12 il valore.\n"}, 0, [], "letta"),
        ("un file UTF-16 non e' un verde", {"Source/Mod/Utf16.h": "int U;\n// ⏱️ Fino al #3 era altro.\n"},
         None, [], "errore"),
        ("un file UTF-16 non tracciato non e' un verde",
         {"Source/Mod/Utf16.h": "int U;\n// ⏱️ Fino al #3 era altro.\n"}, None, [], "errore_nuovo"),
        ("i plugin sono produzione",
         {"Plugins/Strumento/Source/Strumento/Private/A.cpp": "// ⏱️ Fino al #5 era altro.\n"},
         1, [("Plugins/Strumento/Source/Strumento/Private/A.cpp", 1)], None),
        ("una stringa non e' un commento",
         {r: _REGOLA + 'const char* S = "// ⏱️ fino al #1 \\" // ancora stringa";\n'}, 0, [], None),
        ("un commento in coda al codice", {r: _REGOLA + 'const char* S = "a//b"; // ⌫ *Prima era \'c\'.*\n'},
         1, sesta, None),
        ("un separatore delle cifre non apre un carattere", {r: _REGOLA + "int X = 1'000; // ⌫ *Prima era 10.*\n"},
         1, sesta, None),
        ("un separatore dopo una cifra esadecimale",
         {r: _REGOLA + "int Y = 0xAB'CD; // ⏱️ Fino al #1 era un altro.\n"}, 1, sesta, None),
        ("un carattere col prefisso u8", {r: _REGOLA + "auto C = u8'a'; // ⏱️ Fino al #1 era un altro.\n"},
         1, sesta, None),
        ("una stringa grezza con una virgoletta non e' un commento",
         {r: _REGOLA + 'const char* S = R"x(" // ⏱️ fino al #1 ")x";\n'}, 0, [], None),
        ("un nome che finisce per R non apre una stringa grezza",
         {r: _REGOLA + 'FOOBAR"(" ; // ⏱️ Fino al #4 era altro.\n'}, 1, sesta, None),
        ("un commento di riga continuato con la barra",
         {r: _REGOLA + "// nota \\\n⏱️ Fino al #1 e' storia.\n"}, 1, [(r, 7)], None),
        ("un apostrofo aperto in una direttiva non nasconde la riga dopo",
         {r: _REGOLA + "#error don't\n// ⏱️ Fino al #3 era altro.\n"}, 1, [(r, 7)], None),
        ("una riga di un blocco senza l'asterisco",
         {r: "#pragma once\n/**\n * Una regola.\n   ⏱️ e prima era un'altra.\n */\nint Regola();\n"},
         1, [(r, 4)], None),
        ("un file nuovo non tracciato", {"Source/Mod/Nuovo.cpp": "int A;\n\n// Fino a #77 era altrove.\n"},
         1, [("Source/Mod/Nuovo.cpp", 3)], None),
        ("il numero di riga in un file CRLF",
         {r: (_REGOLA + "int B;\n// ⌫ *Diceva altro.*\n").replace("\n", "\r\n")}, 1, [(r, 7)], None),
        ("una riga cambiata che prende la storia",
         {r: "#pragma once\n/**\n * Una regola. ⏱️ *Prima era un'altra.*\n */\nint Regola();\n"}, 1, [(r, 3)], None),
        ("un percorso con uno spazio", {"Source/Mod/Con spazio.h": "int S;\n// ⏱️ Fino al #2 era altro.\n"},
         1, [("Source/Mod/Con spazio.h", 2)], None),
        ("la configurazione git dell'utente non cambia le righe aggiunte",
         {"git:config": (("diff.noprefix", "true"), ("diff.dstPrefix", "nuovo/"), ("diff.interHunkContext", "50"),
                         ("diff.relative", "true")),
          "env:": (("GIT_LITERAL_PATHSPECS", "1"), ("GIT_DIFF_OPTS", "-u3")),
          "Source/Mod/Lungo.cpp": _LUNGO.replace("int V3;\n", "++ i;\n").replace(
              "int V25;\n", "// ⏱️ Fino al #4189 era altro.\n")},
         1, [("Source/Mod/Lungo.cpp", 25)], "nessuna_gia"),
        ("un percorso con le parentesi quadre non e' un glob",
         {"Source/Mod/A[1].h": "int A2;\nint B;\n// ⌫ #3 era\n", "Source/Mod/A1.h": "int X;\nint Y;\nint Z;\n"},
         0, [], None),
        ("un file che non e' C++ non conta",
         {"Source/Mod/Mod.Build.cs": "// ⏱️ fino al #3\n", "Source/Mod/Note.md": "⏱️ fino al #3\n"}, 0, [], "vuoto"),
    ]


def _scrivi(radice, file):
    for percorso, contenuto in file.items():
        if percorso == "env:":
            for chiave, valore in contenuto:
                os.environ[chiave] = valore
        elif percorso == "git:mv":
            _git(radice, "mv", *contenuto)
        elif percorso == "git:config":
            for chiave, valore in contenuto:
                _git(radice, "config", chiave, valore)
        else:
            destinazione = radice / percorso
            destinazione.parent.mkdir(parents=True, exist_ok=True)
            destinazione.write_bytes(contenuto.encode("utf-8"))


def _ripristina(radice):
    for chiave in ("GIT_LITERAL_PATHSPECS", "GIT_DIFF_OPTS"):
        os.environ.pop(chiave, None)
    _git(radice, "config", "--remove-section", "diff", controlla=False)
    _git(radice, "reset", "-q", "--hard")
    _git(radice, "clean", "-fdq")


def _cancella(radice):
    # Gli oggetti di `.git` sono di sola lettura su Windows: senza togliere il flag, `rmtree` li lascia in %TEMP%.
    def riprova(funzione, percorso, *_):
        os.chmod(percorso, stat.S_IWRITE)
        funzione(percorso)
    if sys.version_info >= (3, 12):
        shutil.rmtree(radice, onexc=riprova)
    else:
        shutil.rmtree(radice, onerror=riprova)


def autotest():
    radice = Path(tempfile.mkdtemp(prefix="rt-righe-di-storia-"))
    falliti = []
    casi, comandi = [], []
    try:
        _git(radice, "init", "-q")
        _git(radice, "config", "user.email", "autotest@example.invalid")
        _git(radice, "config", "user.name", "autotest")
        _git(radice, "config", "core.autocrlf", "false")
        _scrivi(radice, _BASE)
        _git(radice, "add", "-A")
        _git(radice, "commit", "-q", "-m", "base")
        base = _git(radice, "rev-parse", "HEAD").stdout.decode().strip()
        casi = _casi()
        for nome, file, atteso, storia_attesa, controllo in casi:
            _ripristina(radice)
            if controllo in ("errore", "errore_nuovo"):
                # Il file e' scritto in UTF-16: tracciato e poi cambiato git lo vede binario, non tracciato ha i NUL.
                if controllo == "errore":
                    (radice / "Source/Mod/Utf16.h").write_bytes("int U;\n".encode("utf-16"))
                    _git(radice, "add", "Source/Mod/Utf16.h")
                for contenuto in file.values():
                    (radice / "Source/Mod/Utf16.h").write_bytes(contenuto.encode("utf-16"))
                try:
                    controlla(radice, base)
                    problemi = ["non ha sollevato un errore: il file UTF-16 e' passato in silenzio"]
                except Errore:
                    problemi = []
                print("%s %s%s" % ("✅" if not problemi else "❌", nome, "" if not problemi else ": " + problemi[0]))
                falliti.extend([nome] if problemi else [])
                continue
            _scrivi(radice, file)
            referto = controlla(radice, base)
            esito = 1 if referto["storia"] else 0
            trovate = [(p, n) for p, n, _, _ in referto["storia"]]
            problemi = []
            if esito != atteso:
                problemi.append("esce %d invece di %d" % (esito, atteso))
            if trovate != storia_attesa:
                problemi.append("righe %s invece di %s" % (trovate, storia_attesa))
            if controllo == "vuoto" and referto["file"] != 0:
                problemi.append("doveva non leggere nessun file, ne ha letti %d" % referto["file"])
            if controllo == "letta" and referto["righe_di_commento"] < 1:
                problemi.append("il verde non ha letto la riga")
            if controllo == "gia" and len(referto["gia_nella_base"]) != 1:
                problemi.append("la riga spostata non risulta gia' nella base")
            if controllo == "nessuna_gia" and referto["gia_nella_base"]:
                problemi.append("righe di contesto lette come aggiunte: %s" % referto["gia_nella_base"])
            print("%s %s%s" % ("✅" if not problemi else "❌", nome, "" if not problemi else ": " + "; ".join(problemi)))
            if problemi:
                falliti.append(nome)
        _ripristina(radice)

        # Il comando vero, non le sue funzioni: l'uscita e' cio' che legge chi lo lancia. Dalla sottocartella, perche'
        # i percorsi del diff partono dalla radice.
        def comando(*argomenti):
            esito = subprocess.run([sys.executable, "-I", str(Path(__file__).resolve()), *argomenti],
                                   cwd=radice / "Source", capture_output=True)
            return esito.returncode, esito.stdout.decode("utf-8", "replace")

        codice, testo = comando("--base", base)
        comandi.append(("un albero senza modifiche esce 0 e lo dice", codice == 0 and "niente da controllare" in testo))
        _scrivi(radice, {"Source/Mod/Regola.h": _REGOLA + "// Fino a #9 era altrove.\n"})
        codice, testo = comando("--base", base)
        comandi.append(("una riga di storia esce 1 e nomina file e riga",
                        codice == 1 and "Source/Mod/Regola.h:6" in testo))
        _scrivi(radice, {"Source/Mod/Regola.h": _REGOLA + "// Vale fino al Cleanup.\n"})
        codice, testo = comando("--base", base)
        comandi.append(("un commento senza storia esce 0 e dice quante righe ha letto",
                        codice == 0 and "lette 1 righe di commento" in testo))
        codice, testo = comando("--base", "nessuno")
        comandi.append(("una base che non si risolve esce 2", codice == 2))
        _ripristina(radice)
        codice, testo = comando("--inventario", "Mod")
        comandi.append(("l'inventario trova le forme della base, fuori dai test, e nomina la riga",
                        codice == 1 and "Source/Mod/Vecchio.h:2  [" in testo and "Source/Mod/Vecchio.h:3  [" in testo
                        and "Source/Mod/Vecchio.h:1  [" not in testo and "Tests" not in testo))
        codice, testo = comando("--inventario", "Mod/Regola.h")
        comandi.append(("l'inventario di un file senza forme esce 0 e dice quanti ne ha letti",
                        codice == 0 and "in 1 file" in testo))
        for nome, riuscito in comandi:
            print("%s %s" % ("✅" if riuscito else "❌", nome))
            if not riuscito:
                falliti.append(nome)
    finally:
        _cancella(radice)
    if falliti:
        print("❌ autotest rosso: %s" % ", ".join(falliti))
        return 1
    print("✅ autotest verde — %d casi, e il controllo sa tornare 1." % (len(casi) + len(comandi)))
    return 0


def main():
    # Prima di tutto: il referto stampa glifi, e una console cp1252 morirebbe al primo `✅`.
    sys.stdout.reconfigure(encoding="utf-8")
    ap = argparse.ArgumentParser(description="Righe di storia nei commenti aggiunti (#4215, D-641 (3))")
    ap.add_argument("--base", help="il commit contro cui confrontare (predefinito: merge-base con origin/main)")
    ap.add_argument("--inventario", nargs="*", metavar="PERCORSO",
                    help="tutte le righe dei file di produzione sotto i percorsi, non solo le aggiunte")
    ap.add_argument("--autotest", action="store_true", help="la prova che il controllo sa fallire (D-188)")
    argomenti = ap.parse_args()
    if argomenti.autotest:
        return autotest()
    try:
        # La radice del repository, non la cartella corrente: i percorsi del diff partono da li'.
        repo = Path(_git(Path.cwd(), "rev-parse", "--show-toplevel").stdout.decode().strip())
        if argomenti.inventario is not None:
            percorsi = [Path(os.path.relpath(Path(p).resolve(), repo.resolve())).as_posix()
                        for p in argomenti.inventario] or list(RADICI)
            return stampa_inventario(*inventario(repo, percorsi), percorsi)
        base, origine = risolvi_base(repo, argomenti.base)
        return stampa(controlla(repo, base), base, origine)
    except Errore as errore:
        print("⛔ %s" % errore)
        return 2
    except Exception as errore:    # un errore non e' un referto: 1 vorrebbe dire «righe di storia trovate»
        print("⛔ il controllo non e' riuscito a leggere: %s: %s" % (type(errore).__name__, errore))
        return 2


if __name__ == "__main__":
    sys.exit(main())
