"""Trasforma i manuali Markdown di docs/ in HTML impaginato e poi in PDF con Edge o Chrome (già presenti in Windows).

Uso:  python manuali.py <cartella docs> <cartella di uscita> [percorso del browser]

Il Markdown dei manuali è semplice (titoli, paragrafi, elenchi, tabelle, codice, citazioni, link): basta un
convertitore piccolo, senza librerie da installare.
"""

import html
import os
import re
import subprocess
import sys
import tempfile

# Nome del file .md -> titolo del PDF, nell'ordine in cui si leggono.
MANUALI = [
    ("installazione.md", "Installazione"),
    ("uso.md", "Manuale d'uso"),
    ("claude-desktop.md", "Essenza con Claude Desktop"),
    ("esempi-prompt.md", "Esempi di prompt"),
    ("suno.md", "Essenza e Suno"),
]

STILE = """
@page { size: A4; margin: 18mm 16mm 18mm 16mm; }
body { font-family: 'Segoe UI', sans-serif; font-size: 10.5pt; line-height: 1.5; color: #1d1d1f; }
h1 { font-size: 24pt; font-weight: 300; margin: 0 0 4mm; padding-bottom: 3mm; border-bottom: 2px solid #e0a83a; }
h2 { font-size: 15pt; font-weight: 600; margin: 8mm 0 2mm; break-after: avoid; }
h3 { font-size: 12pt; font-weight: 600; margin: 5mm 0 1.5mm; break-after: avoid; }
p { margin: 0 0 2.5mm; }
a { color: #8a5a00; text-decoration: none; }
code { font-family: 'Cascadia Mono', Consolas, monospace; font-size: 9pt; background: #f3efe6; padding: 0 2px; border-radius: 2px; }
pre { font-family: 'Cascadia Mono', Consolas, monospace; font-size: 8.6pt; line-height: 1.35; background: #f6f3ec;
      border-left: 3px solid #e0a83a; padding: 2.5mm 3mm; white-space: pre-wrap; break-inside: avoid; }
pre code { background: none; padding: 0; }
blockquote { margin: 2.5mm 0; padding: 1.5mm 4mm; border-left: 3px solid #c9c3b8; background: #faf8f4; color: #333; break-inside: avoid; }
blockquote p { margin: 0; }
table { border-collapse: collapse; width: 100%; margin: 2mm 0 4mm; font-size: 9.5pt; break-inside: auto; }
th, td { border: 1px solid #ddd6c8; padding: 1.2mm 2mm; text-align: left; vertical-align: top; }
th { background: #f3efe6; font-weight: 600; }
tr { break-inside: avoid; }
ul, ol { margin: 0 0 2.5mm; padding-left: 6mm; }
li { margin: 0.6mm 0; }
em { color: #555; }
.piede { margin-top: 10mm; font-size: 8pt; color: #888; border-top: 1px solid #ddd; padding-top: 2mm; }
"""


def inline(testo):
    """Codice, grassetto, corsivo e link dentro una riga."""
    pezzi = re.split(r"(`[^`]+`)", testo)
    uscita = []
    for pezzo in pezzi:
        if pezzo.startswith("`") and pezzo.endswith("`") and len(pezzo) > 1:
            uscita.append("<code>" + html.escape(pezzo[1:-1]) + "</code>")
            continue
        t = html.escape(pezzo, quote=False)
        t = re.sub(r"\[([^\]]+)\]\(([^)]+)\)", lambda m: '<a href="%s">%s</a>' % (m.group(2), m.group(1)), t)
        t = re.sub(r"\*\*([^*]+)\*\*", r"<strong>\1</strong>", t)
        t = re.sub(r"(?<![\w*])\*([^*\n]+)\*(?![\w*])", r"<em>\1</em>", t)
        uscita.append(t)
    return "".join(uscita)


def tabella(righe):
    # Una barra preceduta da \ è testo, non un bordo di cella.
    celle = [[c.strip().replace("\\|", "|") for c in re.split(r"(?<!\\)\|", r.strip().strip("|"))] for r in righe]
    testa, corpo = celle[0], celle[2:]
    h = "<table><thead><tr>" + "".join("<th>%s</th>" % inline(c) for c in testa) + "</tr></thead><tbody>"
    for r in corpo:
        h += "<tr>" + "".join("<td>%s</td>" % inline(c) for c in r) + "</tr>"
    return h + "</tbody></table>"


def elenco(righe):
    """Elenchi puntati e numerati, anche annidati per rientro, con paragrafi e blocchi di codice dentro le voci."""
    def livello(riga):
        return len(riga) - len(riga.lstrip(" "))

    def costruisci(i, rientro):
        numerato = re.match(r"\s*\d+\.\s", righe[i]) is not None
        tag = "ol" if numerato else "ul"
        h = "<%s>" % tag
        while i < len(righe):
            riga = righe[i]
            m = re.match(r"(\s*)([-*]|\d+\.)\s+(.*)", riga)
            if m and len(m.group(1)) == rientro:
                contenuto = [m.group(3)]
                i += 1
                figli = ""
                while i < len(righe):
                    r = righe[i]
                    m2 = re.match(r"(\s*)([-*]|\d+\.)\s+", r)
                    if m2 and len(m2.group(1)) <= rientro:
                        break
                    if m2 and len(m2.group(1)) > rientro:
                        sotto, i = costruisci(i, len(m2.group(1)))
                        figli += sotto
                        continue
                    contenuto.append(r)
                    i += 1
                h += "<li>" + blocchi([c[rientro + 2:] if c.startswith(" " * (rientro + 2)) else c.strip() for c in contenuto], dentro=True) + figli + "</li>"
            elif m and len(m.group(1)) < rientro:
                break
            else:
                i += 1
        return h + "</%s>" % tag, i

    h, _ = costruisci(0, livello(righe[0]))
    return h


def blocchi(righe, dentro=False):
    h = []
    i = 0
    paragrafo = []

    def chiudi():
        if paragrafo:
            testo = inline(" ".join(r.strip() for r in paragrafo))
            h.append(testo if dentro and not h else "<p>%s</p>" % testo)
            paragrafo.clear()

    while i < len(righe):
        riga = righe[i]
        s = riga.strip()
        if s.startswith("```"):
            chiudi()
            rientro = len(riga) - len(riga.lstrip(" "))
            i += 1
            codice = []
            while i < len(righe) and not righe[i].strip().startswith("```"):
                codice.append(righe[i][rientro:] if righe[i].startswith(" " * rientro) else righe[i])
                i += 1
            i += 1
            h.append("<pre><code>%s</code></pre>" % html.escape("\n".join(codice)))
        elif s == "":
            chiudi()
            i += 1
        elif re.match(r"#{1,6}\s", s):
            chiudi()
            n = len(s) - len(s.lstrip("#"))
            h.append("<h%d>%s</h%d>" % (n, inline(s[n:].strip()), n))
            i += 1
        elif s.startswith("|"):
            chiudi()
            t = []
            while i < len(righe) and righe[i].strip().startswith("|"):
                t.append(righe[i])
                i += 1
            h.append(tabella(t))
        elif s.startswith(">"):
            chiudi()
            q = []
            while i < len(righe) and righe[i].strip().startswith(">"):
                q.append(righe[i].strip()[1:].lstrip())
                i += 1
            h.append("<blockquote>%s</blockquote>" % blocchi(q))
        elif re.match(r"([-*]|\d+\.)\s", s):
            chiudi()
            e = []
            while i < len(righe):
                r = righe[i]
                if r.strip() == "":
                    # una riga vuota dentro un elenco: continua se la riga dopo è ancora rientrata o una voce
                    if i + 1 < len(righe) and (righe[i + 1].startswith("  ") or re.match(r"\s*([-*]|\d+\.)\s", righe[i + 1])):
                        e.append(r)
                        i += 1
                        continue
                    break
                if not (r.startswith(" ") or re.match(r"([-*]|\d+\.)\s", r.strip())) and e and not r.startswith(" "):
                    if not re.match(r"([-*]|\d+\.)\s", r.strip()):
                        break
                e.append(r)
                i += 1
            h.append(elenco(e))
        else:
            paragrafo.append(riga)
            i += 1
    chiudi()
    return "\n".join(h)


def pagina(md, titolo):
    corpo = blocchi(md.splitlines())
    # I link fra i manuali puntano ai .md: nel PDF diventano testo semplice col nome del manuale.
    corpo = re.sub(r'<a href="[^"#]*\.md(#[^"]*)?">([^<]+)</a>', r"<strong>\2</strong>", corpo)
    return ("<!doctype html><html lang=it><head><meta charset=utf-8><title>%s</title><style>%s</style></head>"
            "<body>%s<div class=piede>Essenza Base — %s</div></body></html>") % (html.escape(titolo), STILE, corpo, html.escape(titolo))


def trova_browser():
    for p in [r"C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe",
              r"C:\Program Files\Microsoft\Edge\Application\msedge.exe",
              r"C:\Program Files\Google\Chrome\Application\chrome.exe",
              r"C:\Program Files (x86)\Google\Chrome\Application\chrome.exe"]:
        if os.path.exists(p):
            return p
    return None


def main():
    docs, uscita = sys.argv[1], sys.argv[2]
    browser = sys.argv[3] if len(sys.argv) > 3 else trova_browser()
    if not browser:
        sys.exit("Non trovo Edge né Chrome per fare i PDF")
    os.makedirs(uscita, exist_ok=True)
    profilo = tempfile.mkdtemp(prefix="essenza-pdf-")

    for nome, titolo in MANUALI:
        md = open(os.path.join(docs, nome), encoding="utf-8").read()
        file_html = os.path.join(uscita, os.path.splitext(nome)[0] + ".html")
        open(file_html, "w", encoding="utf-8").write(pagina(md, titolo))
        pdf = os.path.join(uscita, titolo.replace("'", " ") + ".pdf")
        subprocess.run([browser, "--headless=new", "--disable-gpu", "--no-first-run", "--user-data-dir=" + profilo,
                        "--no-pdf-header-footer", "--print-to-pdf=" + pdf, "file:///" + file_html.replace("\\", "/")],
                       check=True, timeout=120, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        os.remove(file_html)
        print("PDF:", pdf)


if __name__ == "__main__":
    main()
