# -*- coding: utf-8 -*-
"""Il codice senza commenti e' identico fra la base e l'albero di lavoro (#4216, `D-641` (3)).

    Uso:  python tools/commenti/codice-identico.py [--base <git-ref>]
          python tools/commenti/codice-identico.py --autotest

La pulizia dei commenti cambia solo commenti, e questo controllo lo prova file per file. Per ogni file C++ di
produzione modificato fra la base e l'albero di lavoro, toglie i commenti con lo stesso lexer di
`righe-di-storia.py` (`classifica`) e confronta il codice che resta, riga per riga. Una riga di solo commento non
c'e' piu'; degli spazi conta tutto, tranne quelli in coda alla riga. Esce 0 se il codice e' identico in ogni file,
e dice quanti file ha confrontato; esce 1 alla prima riga di codice diversa di ogni file, o se un file di
produzione e' stato aggiunto, cancellato o non e' tracciato (una pulizia non ne crea e non ne toglie); esce 2 su un
errore. La base predefinita e' il merge-base con `origin/main`, come per `righe-di-storia.py`.

## Cosa NON copre

* ⛔ **Il codice fuori dalla produzione**: i test, i `.cs`, i dati. Una pulizia che li tocca non e' provata qui.
* ⛔ **Il significato del commento.** Prova che il codice non e' cambiato, non che il commento nuovo dica il vero o
  che la conoscenza tolta stia altrove: quello lo prova la lettura della PR.
* ⛔ **Una riga di codice spezzata o unita.** Il confronto e' per riga, quindi le vede come differenze e le rifiuta:
  e' voluto, ma una pulizia che riformatta il codice non passa.
"""

import argparse
import difflib
import importlib.util
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

_SPEC = importlib.util.spec_from_file_location("righe_di_storia", Path(__file__).with_name("righe-di-storia.py"))
rds = importlib.util.module_from_spec(_SPEC)
_SPEC.loader.exec_module(rds)
Errore = rds.Errore


def codice(testo):
    """Le righe di codice, senza commenti e senza gli spazi in coda; le righe che restano vuote non ci sono."""
    return [riga.rstrip() for riga in rds.classifica(testo)[1] if riga.strip()]


def confronta(repo, base):
    """`(file confrontati, [(percorso, motivo)])`: le differenze, una per file."""
    elenco = rds._git(repo, "diff", "--name-status", "-z", "--no-renames", "--no-relative", base, "--", *rds.RADICI)
    voci = elenco.stdout.decode("utf-8", "replace").split("\0")
    differenze, confrontati = [], 0
    for stato, percorso in zip(voci[0::2], voci[1::2]):
        if not rds.di_produzione(percorso):
            continue
        if stato != "M":
            differenze.append((percorso, "stato %s: una pulizia non aggiunge e non cancella file" % stato))
            continue
        prima = rds._git(repo, "show", "%s:%s" % (base, percorso)).stdout.decode("utf-8-sig", "replace")
        dopo = (Path(repo) / percorso).read_bytes().decode("utf-8-sig", "replace")
        confrontati += 1
        a, b = codice(prima), codice(dopo)
        if a != b:
            for blocco in difflib.SequenceMatcher(a=a, b=b, autojunk=False).get_opcodes():
                if blocco[0] != "equal":
                    _, i1, i2, j1, j2 = blocco
                    differenze.append((percorso, "codice diverso: prima %r, dopo %r"
                                       % (a[i1:i2][:2], b[j1:j2][:2])))
                    break
    nuovi = rds._git(repo, "ls-files", "--others", "--exclude-standard", "-z", "--", *rds.RADICI)
    for percorso in nuovi.stdout.decode("utf-8", "replace").split("\0"):
        if percorso and rds.di_produzione(percorso):
            differenze.append((percorso, "non tracciato: una pulizia non aggiunge file"))
    return confrontati, differenze


# --------------------------------------------------------------------------------------------------------------
# --autotest: la prova che il controllo sa fallire (D-188).

_BASE = ("#pragma once\n"
         "// Una regola. ⏱️ *Fino al #12 era un'altra.*\n"
         "int A = /* il valore */ 1; // in coda\n"
         "const char* S = \"// non e' un commento\";\n"
         "int B = 2;\n"
         "int C = 3;\n")


def _casi():
    f = "Source/Mod/A.h"
    return [
        # (nome, contenuto nuovo di A.h, file in piu', esito atteso)
        ("nessuna modifica", _BASE, {}, 0),
        ("un commento riscritto", _BASE.replace("⏱️ *Fino al #12 era un'altra.*", "Vale per tutte (#12)."), {}, 0),
        ("una riga di solo commento tolta", _BASE.replace("// Una regola. ⏱️ *Fino al #12 era un'altra.*\n", ""), {}, 0),
        ("un commento in coda tolto", _BASE.replace(" // in coda", ""), {}, 0),
        ("un commento a blocco riscritto", _BASE.replace("/* il valore */", "/* il valore iniziale */"), {}, 0),
        ("un commento su piu' righe", _BASE.replace("// Una regola.", "/**\n * Una regola.\n */\n//"), {}, 0),
        ("un valore cambiato", _BASE.replace("int B = 2;", "int B = 3;"), {}, 1),
        ("un valore cambiato su una riga con un commento", _BASE.replace("/* il valore */ 1", "/* il valore */ 2"), {}, 1),
        ("una stringa cambiata", _BASE.replace("non e' un commento", "non e un commento"), {}, 1),
        ("il commento tolto dentro una stringa", _BASE.replace('"// non e\' un commento"', '""'), {}, 1),
        ("due righe di codice unite", _BASE.replace("int B = 2;\nint C = 3;", "int B = 2; int C = 3;"), {}, 1),
        ("una riga di codice tolta", _BASE.replace("int C = 3;\n", ""), {}, 1),
        ("lo spazio dentro una riga", _BASE.replace("int B = 2;", "int B  = 2;"), {}, 1),
        ("l'indentazione cambiata", _BASE.replace("int B = 2;", "    int B = 2;"), {}, 1),
        ("un file cancellato", None, {}, 1),
        ("un file nuovo", _BASE, {"Source/Mod/Nuovo.h": "int N;\n"}, 1),
        ("un file di test cambiato non conta", _BASE, {"Source/Mod/Tests/ATests.cpp": "int T = 2;\n"}, 0),
    ]


def autotest():
    radice = Path(tempfile.mkdtemp(prefix="rt-codice-identico-"))
    falliti, casi = [], []
    try:
        rds._git(radice, "init", "-q")
        rds._git(radice, "config", "user.email", "autotest@example.invalid")
        rds._git(radice, "config", "user.name", "autotest")
        rds._git(radice, "config", "core.autocrlf", "false")
        rds._scrivi(radice, {"Source/Mod/A.h": _BASE, "Source/Mod/Tests/ATests.cpp": "int T = 1;\n"})
        rds._git(radice, "add", "-A")
        rds._git(radice, "commit", "-q", "-m", "base")
        base = rds._git(radice, "rev-parse", "HEAD").stdout.decode().strip()
        casi = _casi()
        for nome, contenuto, altri, atteso in casi:
            rds._ripristina(radice)
            if contenuto is None:
                (radice / "Source/Mod/A.h").unlink()
                rds._scrivi(radice, altri)
            else:
                rds._scrivi(radice, dict({"Source/Mod/A.h": contenuto}, **altri))
            confrontati, differenze = confronta(radice, base)
            esito = 1 if differenze else 0
            problemi = []
            if esito != atteso:
                problemi.append("esce %d invece di %d (%s)" % (esito, atteso, differenze))
            if atteso == 0 and contenuto not in (_BASE, None) and confrontati != 1:
                problemi.append("ha confrontato %d file invece di 1" % confrontati)
            print("%s %s%s" % ("✅" if not problemi else "❌", nome, "" if not problemi else ": " + "; ".join(problemi)))
            if problemi:
                falliti.append(nome)
        rds._ripristina(radice)
        rds._scrivi(radice, {"Source/Mod/A.h": _BASE.replace("int B = 2;", "int B = 9;")})
        cli = subprocess.run([sys.executable, "-I", str(Path(__file__).resolve()), "--base", base],
                             cwd=radice / "Source", capture_output=True)
        riuscito = cli.returncode == 1 and "Source/Mod/A.h" in cli.stdout.decode("utf-8", "replace")
        print("%s il comando vero esce 1 e nomina il file" % ("✅" if riuscito else "❌"))
        if not riuscito:
            falliti.append("comando")
    finally:
        rds._cancella(radice)
    if falliti:
        print("❌ autotest rosso: %s" % ", ".join(falliti))
        return 1
    print("✅ autotest verde — %d casi, e il controllo sa tornare 1." % (len(casi) + 1))
    return 0


def main():
    sys.stdout.reconfigure(encoding="utf-8")
    ap = argparse.ArgumentParser(description="Il codice senza commenti e' identico (#4216, D-641 (3))")
    ap.add_argument("--base", help="il commit contro cui confrontare (predefinito: merge-base con origin/main)")
    ap.add_argument("--autotest", action="store_true", help="la prova che il controllo sa fallire (D-188)")
    argomenti = ap.parse_args()
    if argomenti.autotest:
        return autotest()
    try:
        repo = Path(rds._git(Path.cwd(), "rev-parse", "--show-toplevel").stdout.decode().strip())
        base, origine = rds.risolvi_base(repo, argomenti.base)
        confrontati, differenze = confronta(repo, base)
    except Errore as errore:
        print("⛔ %s" % errore)
        return 2
    except Exception as errore:    # un errore non e' un referto: 1 vorrebbe dire «codice diverso»
        print("⛔ il controllo non e' riuscito a leggere: %s: %s" % (type(errore).__name__, errore))
        return 2
    testa = "base %s (%s), contro l'albero di lavoro" % (base[:9], origine)
    if differenze:
        print("❌ il codice senza commenti non e' identico:")
        for percorso, motivo in differenze:
            print("   %s: %s" % (percorso, motivo))
        print("   %s" % testa)
        return 1
    if confrontati == 0:
        print("⚪ nessun file di produzione modificato: niente da confrontare (%s)." % testa)
        return 0
    print("✅ codice identico, commenti a parte, in %d file di produzione (%s)." % (confrontati, testa))
    return 0


if __name__ == "__main__":
    sys.exit(main())
