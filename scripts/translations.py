#!/usr/bin/env python3
"""Checks launcher/launcher/levi/lang and makes lang/errors, lang/contexts.json and levi.qrc.

python scripts/translations.py            check, and write what is made
python scripts/translations.py <lang>     also write the missing texts of a language, empty, to fill in

To add a language, make lang/<key>.json with a key of Prism Launcher's language list (ja, pt_BR, zh_TW).
"""
import collections, json, re, subprocess, sys, tempfile, xml.etree.ElementTree as ET
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
LEVI = ROOT / "launcher/launcher/levi"
LANG = LEVI / "lang"
LOCALES = ROOT / "engine/frontend/src/assets/locales"
LUPDATE = ROOT / ".toolchain/Qt/6.10.3/msvc2022_64/bin/lupdate.exe"
# Names, the same in every language
NAMES = {"LeviLamina %1", "LeviMC", "GDK", "UWP", "OK"}
RENAME = {"zh_CN": "zh", "zh_HK": "zh_TW", "en_US": None}


def texts_of(folder):
    """{text: [contexts]} of the tr() calls below folder."""
    with tempfile.TemporaryDirectory() as tmp:
        ts = Path(tmp) / "x.ts"
        subprocess.run([LUPDATE, "-silent", "-no-obsolete", "-locations", "none", folder, "-ts", ts], check=True, stderr=subprocess.DEVNULL)
        out = collections.OrderedDict()
        for context in ET.parse(ts).getroot().iter("context"):
            for message in context.iter("message"):
                out.setdefault(message.find("source").text, []).append(context.find("name").text)
        return out


def write(path, data):
    path.parent.mkdir(exist_ok=True)
    path.write_text(json.dumps(data, ensure_ascii=False, indent=0) + "\n", encoding="utf8", newline="\n")


def marks(text):
    return sorted(re.findall(r"%(?:\d|n)", text))


prism, ours = texts_of(ROOT / "upstream/PrismLauncher/launcher"), texts_of(ROOT / "launcher/launcher")
new = [s for s, contexts in ours.items() if s not in NAMES and set(contexts) - set(prism.get(s, []))]
shared = {s: prism[s] for s in sorted(new) if s in prism}
needed = [s for s in new if s not in prism]
write(LANG / "contexts.json", shared)

problems = 0
for path in sorted(LANG.glob("*.json")):
    if path.stem == "contexts":
        continue
    texts = json.loads(path.read_text(encoding="utf8"))
    missing = [s for s in needed if not texts.get(s)]
    if path.stem in sys.argv[1:]:
        write(path, {**texts, **{s: "" for s in missing}})
    for s, t in texts.items():
        if s not in ours:
            print(f"{path.stem}: not used any more: {s!r}")
        elif t and (marks(s) != marks(t) or s.count("\n") != t.count("\n") or ("&" in s) != ("&" in t)):
            print(f"{path.stem}: does not fit: {s!r} -> {t!r}")
        else:
            continue
        problems += 1
    for s in missing:
        print(f"{path.stem}: missing: {s!r}")
    problems += len(missing)
    print(f"{path.stem}: {len(needed) - len(missing)} of {len(needed)}")

english = json.loads((LOCALES / "en_US.json").read_text(encoding="utf8"))["errors"]
for path in sorted(LOCALES.glob("*.json")):
    key = RENAME.get(path.stem, path.stem.split("_")[0])
    if key is None:
        continue
    errors = json.loads(path.read_text(encoding="utf8")).get("errors", {})
    out = {k: v for k, v in sorted(errors.items()) if k.startswith("ERR_") and isinstance(v, str) and v and "{{" not in v and v != english.get(k)}
    if key == "ja":
        out = {k: v.replace("インスタンス", "起動構成") for k, v in out.items()}  # Prism's word
    write(LANG / "errors" / f"{key}.json", out)

files = sorted(p.relative_to(LEVI).as_posix() for p in LANG.rglob("*.json"))
(LEVI / "levi.qrc").write_text('<RCC><qresource prefix="/levi">\n' + "".join(f"<file>{f}</file>\n" for f in files) + "</qresource></RCC>\n", encoding="utf8", newline="\n")
sys.exit(1 if problems else 0)
