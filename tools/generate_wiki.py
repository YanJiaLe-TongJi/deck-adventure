"""Build the portable game archive from the compiled campaign and training catalogs."""
import argparse
import json
from pathlib import Path
import re
import subprocess

ROOT = Path(__file__).resolve().parents[1]


def catalog(executable):
    rows = subprocess.check_output([str(executable.resolve())], encoding="utf-8").splitlines()
    entries = []
    for line in rows:
        kind, *parts = json.loads(line)
        if kind == "entry":
            group, key, name, tag, summary = parts
            entries.append(dict(group=group, id=key, name=name, tag=tag, summary=summary,
                                fields=[], links=[]))
        elif kind == "field":
            entries[-1]["fields"].append(parts)
        elif kind == "link":
            if parts[0] not in entries[-1]["links"]:
                entries[-1]["links"].append(parts[0])
        else:
            raise ValueError(f"Unknown catalog record: {kind}")
    entries += json.loads((ROOT / "tools/wiki/rules.json").read_text(encoding="utf-8"))
    by_id = {item["id"]: item for item in entries}
    if len(by_id) != len(entries):
        raise ValueError("Duplicate archive ID")
    for item in entries:
        for key in item["links"]:
            if key not in by_id:
                raise ValueError(f"{item['id']} references missing entry {key}")
    return entries


def hero_art():
    source = (ROOT / "view/chapter_art.cc").read_text(encoding="utf-8")
    rows = re.search(r"const SpriteRows hero\{([^}]+)", source).group(1)
    palette = re.search(r"Stamp\(c, hero, \{([^}]+)", source).group(1)
    return {"rows": re.findall(r'"([.0-6]+)"', rows),
            "colors": [f"#{int(c.strip(), 0):06x}" for c in palette.split(",")]}


def embed(data):
    return json.dumps(data, ensure_ascii=False, separators=(",", ":")).replace("<", "\\u003c")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("catalog", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    template = (ROOT / "tools/wiki/template.html").read_text(encoding="utf-8")
    page = template.replace("@@CATALOG@@", embed(catalog(args.catalog)))
    page = page.replace("@@HERO@@", embed(hero_art()))
    style = (ROOT / "tools/wiki/style.css").read_text(encoding="utf-8")
    page = page.replace("@@STYLE@@", style)
    script = (ROOT / "tools/wiki/app.js").read_text(encoding="utf-8")
    page = page.replace("<!-- APP -->", "<script>\n" + script + "</script>")
    with args.output.open("w", encoding="utf-8", newline="\n") as out:
        out.write(page)


if __name__ == "__main__":
    main()
