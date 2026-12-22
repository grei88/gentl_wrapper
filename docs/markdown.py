#!/usr/bin/env python3
"""Erzeugt die API-Dokumentation als Markdown.

Aufruf: python docs/markdown.py [Zielordner]
Vorgabe für den Zielordner ist build/doxygen/markdown.

Doxygen kennt keine Ausgabe in Markdown. Das Skript lässt es deshalb mit docs/Doxyfile zusätzlich XML erzeugen und
wandelt daraus die öffentliche Schnittstelle um: die Gruppen aus gentl_wrapper.h und den Namensraum gtw aus gtw.hpp.
Es braucht Python ab 3.9 und Doxygen im PATH oder in der Umgebungsvariablen DOXYGEN, sonst nichts.
"""
import os
import re
import subprocess
import sys
import xml.etree.ElementTree as ET
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
XML = ROOT / "build/doxygen/xml"
GROUPS = ["basics", "cameras", "features", "frames", "chunks", "events", "files"]
SECTIONS = {"define": "Makros", "typedef": "Typen", "enum": "Aufzählungen", "func": "Funktionen",
            "public-func": "Methoden", "public-static-func": "Statische Methoden", "public-attrib": "Felder"}
HIDDEN = ("private", "protected", "friend")

links = {}  # Doxygen-ID -> (Datei, Anker)
page = ""   # Datei, die gerade geschrieben wird


def run_doxygen():
    """Ruft Doxygen mit docs/Doxyfile und eingeschalteter XML-Ausgabe auf."""
    config = (ROOT / "docs/Doxyfile").read_text(encoding="utf-8")
    config += "\nGENERATE_XML = YES\nXML_PROGRAMLISTING = NO\n"
    (ROOT / "build/doxygen").mkdir(parents=True, exist_ok=True)
    subprocess.run([os.environ.get("DOXYGEN", "doxygen"), "-"], input=config.encode("utf-8"), cwd=ROOT, check=True)


def load(name):
    """Liest die Beschreibung eines Bausteins (compounddef)."""
    return ET.parse(XML / f"{name}.xml").getroot().find("compounddef")


def plain(e):
    """Text ohne Auszeichnung, Leerraum zusammengefasst."""
    return "" if e is None else " ".join("".join(e.itertext()).split())


def escape(s):
    """Schützt Zeichen, die in Markdown eine Bedeutung haben. Unterstriche in Wörtern sind harmlos."""
    s = re.sub(r"([\\`*\[\]])", r"\\\1", s)
    s = re.sub(r"(?<!\w)_|_(?!\w)", r"\\_", s)
    return s.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")


def code(s):
    """Text als Code in der Zeile."""
    fence = "``" if "`" in s else "`"
    return f"{fence}{s}{fence}"


def link(refid, text):
    """Verweis auf refid. Ist das Ziel nicht Teil der Ausgabe, bleibt nur der Text."""
    if refid not in links:
        return text
    file, anchor = links[refid]
    target = ("" if file == page else file) + (f"#{anchor}" if anchor else "")
    return f"[{text}]({target or file})"


def listing(e):
    """Codebeispiel. Doxygen schreibt Leerzeichen als <sp/>."""
    def text(x):
        return (" " if x.tag == "sp" else x.text or "") + "".join(text(c) + (c.tail or "") for c in x)
    return "```cpp\n" + "\n".join(text(line).rstrip() for line in e.iter("codeline")) + "\n```"


def item(text):
    """Listenpunkt, Folgezeilen eingerückt."""
    return "- " + text.replace("\n", "\n  ").replace("\n  \n", "\n\n")


def parameters(e):
    """Liste von Parametern oder Ausnahmen."""
    title = {"param": "Parameter", "exception": "Ausnahmen", "templateparam": "Template-Parameter",
             "retval": "Rückgabewerte"}[e.get("kind")]
    rows = []
    for p in e.findall("parameteritem"):
        names = p.findall("parameternamelist/parametername")
        way = {None: "", "in": " (in)", "out": " (out)", "inout": " (in, out)"}[names[0].get("direction")]
        rows.append(item(", ".join(code(plain(n)) for n in names) + way + ": " + body(p.find("parameterdescription"))))
    return f"**{title}**\n\n" + "\n".join(rows)


def blocks(e):
    """Zerlegt ein Element mit Text und Blöcken in fertige Absätze. Unbekannte Elemente sind ein Fehler."""
    out, line = [], [escape(e.text or "")]

    def flush():
        text = " ".join("".join(line).split())
        if text:
            out.append(text)
        line.clear()

    for c in e:
        if c.tag == "ref":
            # Doxygen verweist auch bei gewöhnlichen Wörtern wie "Feature" auf die Klasse gleichen Namens.
            name = escape(plain(c))
            line.append(name if name.isalpha() else link(c.get("refid"), name))
        elif c.tag == "computeroutput":
            refs = c.findall("ref")
            alone = len(refs) == 1 and plain(refs[0]) == plain(c)
            line.append(link(refs[0].get("refid"), code(plain(c))) if alone else code(plain(c)))
        elif c.tag == "bold":
            line.append(f"**{escape(plain(c))}**")
        elif c.tag == "emphasis":
            line.append(f"*{escape(plain(c))}*")
        elif c.tag == "ulink":
            line.append(f"[{escape(plain(c))}]({c.get('url')})")
        elif c.tag == "ndash":
            line.append("–")
        elif c.tag == "linebreak":
            line.append("<br>")
        else:
            flush()
            if c.tag == "para":
                out += blocks(c)
            elif c.tag == "parameterlist":
                out.append(parameters(c))
            elif c.tag == "simplesect":
                title = {"return": "Rückgabe", "warning": "Achtung", "note": "Hinweis", "see": "Siehe auch",
                         "since": "Seit"}[c.get("kind")]
                out.append(f"**{title}:** " + body(c))
            elif c.tag in ("itemizedlist", "orderedlist"):
                out.append("\n".join(item(body(i)) for i in c.findall("listitem")))
            elif c.tag == "programlisting":
                out.append(listing(c))
            else:
                raise ValueError(f"Unbekanntes Element <{c.tag}> in {page}")
        line.append(escape(c.tail or ""))
    flush()
    return out


def body(e):
    """Alle Absätze eines Elements als ein Text."""
    return "" if e is None else "\n\n".join(blocks(e))


def description(e):
    """Kurze und ausführliche Beschreibung."""
    return [t for t in (body(e.find("briefdescription")), body(e.find("detaileddescription"))) if t]


def table(head, rows):
    """Tabelle, senkrechte Striche und Umbrüche in den Zellen werden geschützt."""
    lines = [head, ["---"] * len(head)] + rows
    return "\n".join("| " + " | ".join(c.replace("|", r"\|").replace("\n\n", "<br>").replace("\n", " ") for c in row) + " |"
                     for row in lines)


def anchor(refid):
    """Sprungmarke für einen Eintrag dieser Seite."""
    return f'<a id="{links[refid][1]}"></a>'


def documented(m):
    """Ob ein Eintrag beschrieben ist. Ohne Beschreibung sind nur gelöschte Kopierfunktionen."""
    return bool(plain(m.find("briefdescription")) or plain(m.find("detaileddescription")))


def signature(m):
    """Deklaration eines Eintrags."""
    name, kind = m.findtext("name"), m.get("kind")
    if kind == "define":
        params = [plain(p) for p in m.findall("param")]
        return f"#define {name}{'(' + ', '.join(params) + ')' if params else ''} {plain(m.find('initializer'))}".strip()
    if kind == "typedef":
        return m.findtext("definition") + ";"
    prefix = ""
    if m.find("templateparamlist") is not None:
        prefix = "template <" + ", ".join(
            " ".join(filter(None, [plain(p.find("type")), plain(p.find("declname"))]))
            for p in m.findall("templateparamlist/param")) + ">\n"
    words = ["static"] * (m.get("static") == "yes") + ["explicit"] * (m.get("explicit") == "yes")
    return prefix + " ".join(filter(None, words + [plain(m.find("type")), name + m.findtext("argsstring")])) + ";"


def fields(members):
    """Tabelle der Felder eines Structs."""
    rows = []
    for m in members:
        default = plain(m.find("initializer"))
        rows.append([anchor(m.get("id")) + code(m.findtext("name")),
                     code(plain(m.find("type")) + (m.findtext("argsstring") or "") + (f" {default}" if default else "")),
                     "<br>".join(description(m))])
    return table(["Feld", "Typ", "Beschreibung"], rows)


def values(enum):
    """Tabelle der Werte einer Aufzählung."""
    return table(["Name", "Wert", "Beschreibung"],
                 [[anchor(v.get("id")) + code(v.findtext("name")), plain(v.find("initializer")).lstrip("= "),
                   "<br>".join(description(v))] for v in enum.findall("enumvalue")])


def sections(compound):
    """Sichtbare, beschriebene Einträge als Liste von (Art, Überschrift, Einträge), Reihenfolge wie im Header."""
    out = []
    for s in compound.findall("sectiondef"):
        kind = s.get("kind")
        members = [m for m in s.findall("memberdef") if documented(m)]
        if members and not kind.startswith(HIDDEN):
            out.append((kind, s.findtext("header") or SECTIONS[kind], members))
    return sorted(out, key=lambda s: int(s[2][0].find("location").get("line")))


def entry(m, level):
    """Eintrag mit Überschrift, Deklaration und Beschreibung."""
    title = m.findtext("name") + ("()" if m.get("kind") == "function" else "")
    return [anchor(m.get("id")), f"{'#' * level} {escape(title)}", f"```cpp\n{signature(m)}\n```"] + description(m)


def register(file, compound, used):
    """Vergibt die Sprungmarken aller Einträge. Überladungen bekommen eine Nummer."""
    def add(refid, name):
        base = re.sub(r"\W+", "-", name.replace("~", "destruct-")).strip("-").lower()
        base, n = base or "operator", 1
        while (key := base if n == 1 else f"{base}-{n}") in used:
            n += 1
        used.add(key)
        links[refid] = (file, key)

    owner = compound.findtext("compoundname").split("::")[-1]
    prefix = "" if compound.get("kind") in ("group", "namespace") else owner + "-"
    if prefix:
        add(compound.get("id"), owner)
    for _, _, members in sections(compound):
        for m in members:
            if m.get("kind") != "enum":
                add(m.get("id"), prefix + m.findtext("name"))
            for v in m.findall("enumvalue"):
                add(v.get("id"), v.findtext("name"))


def write(folder, file, parts):
    """Schreibt eine Seite mit Verweis zurück zur Übersicht."""
    if file != "README.md":
        parts = parts + ["---", "[Zur Übersicht](README.md)"]
    (folder / file).write_text("\n\n".join(parts) + "\n", encoding="utf-8", newline="\n")


def group_page(group, structs):
    """Seite einer Gruppe der C-API. Werte und Felder stehen direkt beim zugehörigen Typ."""
    found = sections(group)
    typedefs = {m.get("id") for kind, _, members in found if kind == "typedef" for m in members}
    enums = {}
    for kind, _, members in found:
        for m in members if kind == "enum" else []:
            # Die Aufzählungen haben keinen Namen, "Werte für #gtw_status." nennt den Typ.
            owner = next((r.get("refid") for r in m.find("briefdescription").iter("ref")), None)
            if owner not in typedefs:
                raise ValueError(f"Aufzählung ohne Typ: {plain(m.find('briefdescription'))}")
            enums[owner] = m
    parts = [f"# {escape(group.findtext('title'))}"] + description(group)
    for kind, title, members in found:
        if kind == "enum":
            continue
        parts.append(f"## {title}")
        for m in members:
            parts += entry(m, 3)
            if m.get("id") in enums:
                parts.append(values(enums[m.get("id")]))
            if kind == "typedef" and m.findtext("name") in structs:
                parts += [fields(ms) for _, _, ms in sections(structs[m.findtext("name")])]
    return parts


def class_parts(c, level):
    """Klasse oder Struct aus gtw.hpp."""
    parts = [anchor(c.get("id")), f"{'#' * level} {escape(c.findtext('compoundname'))}"] + description(c)
    for kind, title, members in sections(c):
        if kind == "public-attrib":
            parts.append(fields(members))
        else:
            parts.append(f"{'#' * (level + 1)} {title}")
            for m in members:
                parts += entry(m, level + 2)
    return parts


def main():
    global page
    folder = Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else ROOT / "build/doxygen/markdown"
    run_doxygen()

    groups = {f"c-{g}.md": load(f"group__{g}") for g in GROUPS}
    structs = {}
    for g in groups.values():
        for c in g.findall("innerclass"):
            s = load(c.get("refid"))
            # Handles wie gtw_camera sind nach außen nur ein Name, ihr Aufbau steht in src/.
            if s.find("location").get("file").startswith("include/"):
                structs[s.findtext("compoundname")] = s
    space = load("namespacegtw")
    inner = sorted((load(c.get("refid")) for c in space.findall("innerclass")),
                   key=lambda c: int(c.find("location").get("line")))
    classes = {f"cpp-{c.findtext('compoundname').split('::')[-1].lower()}.md": c for c in inner if c.get("kind") == "class"}
    records = [c for c in inner if c.get("kind") == "struct"]

    # Erst alle Sprungmarken, dann schreiben: Verweise zeigen auch auf spätere Seiten.
    links["gentl__wrapper_8h"] = ("README.md", "")
    links["gtw_8hpp"] = links["namespacegtw"] = ("cpp.md", "")
    typedefs = {}
    for file, g in groups.items():
        used = set()
        register(file, g, used)
        for m in g.iter("memberdef"):
            if m.get("kind") == "typedef":
                typedefs[m.findtext("name")] = links[m.get("id")]
                if m.findtext("name") in structs:
                    register(file, structs[m.findtext("name")], used)
    for g in groups.values():
        for c in g.findall("innerclass"):
            links[c.get("refid")] = typedefs[c.text]
    used = set()
    register("cpp.md", space, used)
    for c in records:
        register("cpp.md", c, used)
    for file, c in classes.items():
        register(file, c, set())

    folder.mkdir(parents=True, exist_ok=True)
    for page, g in groups.items():
        write(folder, page, group_page(g, structs))
    for page, c in classes.items():
        write(folder, page, class_parts(c, 1))

    page = "cpp.md"
    parts = ["# C++-Schnittstelle gtw.hpp"] + description(load("gtw_8hpp"))
    parts += ["## Klassen", table(["Klasse", "Beschreibung"],
                                [[f"[{c.findtext('compoundname')}]({f})", body(c.find("briefdescription"))]
                                 for f, c in classes.items()])]
    for _, title, members in sections(space):
        parts.append(f"## {title}")
        for m in members:
            parts += entry(m, 3)
    parts.append("## Structs")
    for c in records:
        parts += class_parts(c, 3)
    write(folder, page, parts)

    page = "README.md"
    version = ".".join(next(plain(m.find("initializer")) for m in groups["c-basics.md"].iter("memberdef")
                            if m.findtext("name") == f"GTW_VERSION_{part}") for part in ("MAJOR", "MINOR", "PATCH"))
    write(folder, page, [f"# gentl_wrapper {version}: API-Dokumentation"] + description(load("gentl__wrapper_8h")) + [
        "## C-API (gentl_wrapper.h)",
        table(["Bereich", "Inhalt"], [[f"[{g.findtext('title')}]({f})", body(g.find("briefdescription"))]
                                      for f, g in groups.items()]),
        "## C++ (gtw.hpp)",
        table(["Seite", "Inhalt"], [["[Überblick, Funktionen und Structs](cpp.md)", body(space.find("briefdescription"))]] +
              [[f"[{c.findtext('compoundname')}]({f})", body(c.find("briefdescription"))] for f, c in classes.items()])])
    print(f"{len(groups) + len(classes) + 2} Seiten in {folder}")


if __name__ == "__main__":
    main()
