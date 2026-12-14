"""Build the Dual Language Subtitles mod from the game's own string tables.

Skyrim SE 1.6.1130+ / 1.7 ships every language's string tables inside
"Skyrim - Interface.bsa" (and each DLC / Creation BSA). Spoken dialogue lives in
the *.ILSTRINGS tables only, so the mod is just a set of replacement
<plugin>_english.ILSTRINGS files whose lines contain both languages, plus a
font config that points the UI at a font with the needed glyphs.

No SKSE, no plugin (.esp), no DLL: loose files only.

Usage:
    py build_mod.py [--game DIR] [--lang russian] [--order english-first|target-first]
                    [--color "#D8C9A3"] [--out DIR] [--zip NAME]
"""
import argparse
import os
import re
import sys
import zipfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import strings_file as sf  # noqa: E402
from bsa import BSA  # noqa: E402

BASE_LANG = "english"  # the language the game runs in (matches the English voice files)

# Languages shipped with the game and the font config that has their glyphs.
# None = the default English font already covers it.
LANGS = {
    "russian": "fontconfig_ru.txt",
    "polish": "fontconfig_pl.txt",
    "japanese": "fontconfig_ja.txt",
    "chinese": "fontconfig_cn.txt",
    "french": None,
    "german": None,
    "italian": None,
    "spanish": None,
}

TAG_RE = re.compile(rb"<[^<>]*>")
WS_RE = re.compile(rb"\s+")


def find_game_dir():
    try:
        import winreg
        for hive, key in [
            (winreg.HKEY_LOCAL_MACHINE, r"SOFTWARE\WOW6432Node\Bethesda Softworks\Skyrim Special Edition"),
            (winreg.HKEY_LOCAL_MACHINE, r"SOFTWARE\Bethesda Softworks\Skyrim Special Edition"),
        ]:
            try:
                with winreg.OpenKey(hive, key) as k:
                    path, _ = winreg.QueryValueEx(k, "installed path")
                    if os.path.isdir(os.path.join(path, "Data")):
                        return path
            except OSError:
                pass
    except ImportError:
        pass
    default = r"C:\Program Files (x86)\Steam\steamapps\common\Skyrim Special Edition"
    return default if os.path.isdir(default) else None


def visible(text):
    """Text as the player would see it: engine/actor tags like <Giggling> removed."""
    return WS_RE.sub(b" ", TAG_RE.sub(b"", text)).strip()


def combine(base, target, order, color, sep=b"\n"):
    """Merge one dialogue line. Both arguments and the result are UTF-8 bytes.

    The same ILSTRINGS line is shown in two places:
      * HUD subtitles      -> SubtitleText.SetText(text, true)   (HTML)
      * Dialogue menu line -> SubtitleText.SetText(text)         (plain text)
    HTML tags would print literally in the dialogue menu (seen in-game), so the
    data-only build uses a plain newline and no colour. `color` is kept for the
    command line but unused here; the SKSE build colours each view separately.
    """
    if not target or not visible(target):
        return base
    if visible(target).lower() == visible(base).lower():
        return base
    if not visible(base):
        return base
    if order == "english-first":
        return base.strip() + sep + target.strip()
    return target.strip() + sep + base.strip()


def collect_tables(data_dir, lang):
    """Yield (plugin_stem, base_table, target_table) for every archive with dialogue."""
    archives = sorted(f for f in os.listdir(data_dir) if f.lower().endswith(".bsa"))
    seen = set()
    for arc in archives:
        try:
            b = BSA(os.path.join(data_dir, arc))
        except Exception as e:  # unreadable/foreign archive: skip it
            print(f"  skip {arc}: {e}")
            continue
        suffix = f"_{BASE_LANG}.ilstrings"
        for name in b.names():
            if not (name.startswith("strings\\") and name.endswith(suffix)):
                continue
            stem = name[len("strings\\"):-len(suffix)]
            if stem in seen:
                continue
            tname = f"strings\\{stem}_{lang}.ilstrings"
            if tname not in b.entries:
                print(f"  {stem}: no {lang} table in {arc}, skipped")
                continue
            base = sf.parse(b.read(name), True)
            if not base:
                continue
            seen.add(stem)
            yield stem, arc, base, sf.parse(b.read(tname), True)


def build(game_dir, lang, order, color, out_dir):
    data_dir = os.path.join(game_dir, "Data")
    color_b = color.encode("ascii")
    os.makedirs(os.path.join(out_dir, "Strings"), exist_ok=True)
    written = []
    for stem, arc, base, target in collect_tables(data_dir, lang):
        merged = {}
        dual = 0
        for sid, text in base.items():
            new = combine(text, target.get(sid, b""), order, color_b)
            dual += new is not text
            merged[sid] = new
        path = os.path.join(out_dir, "Strings", f"{stem}_{BASE_LANG}.ilstrings")
        with open(path, "wb") as f:
            f.write(sf.build(merged, True))
        written.append(path)
        print(f"  {stem:<28} {len(base):>6} lines, {dual:>6} dual  (from {arc})")

    font_cfg = LANGS[lang]
    if font_cfg:
        iface = BSA(os.path.join(data_dir, "Skyrim - Interface.bsa"))
        cfg = iface.read("interface\\" + font_cfg)
        os.makedirs(os.path.join(out_dir, "Interface"), exist_ok=True)
        path = os.path.join(out_dir, "Interface", "fontconfig.txt")
        with open(path, "wb") as f:
            f.write(cfg)
        written.append(path)
        print(f"  Interface\\fontconfig.txt  <- {font_cfg} (adds {lang} glyphs to the UI font)")
    return written


def make_zip(src_dir, zip_path, extra_files=()):
    with zipfile.ZipFile(zip_path, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for root, _, files in os.walk(src_dir):
            for fn in files:
                full = os.path.join(root, fn)
                z.write(full, os.path.relpath(full, src_dir))
        for src, arcname in extra_files:
            z.write(src, arcname)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--game", help="Skyrim Special Edition folder (auto-detected)")
    ap.add_argument("--lang", default="russian", choices=sorted(LANGS))
    ap.add_argument("--order", default="english-first", choices=["english-first", "target-first"])
    ap.add_argument("--color", default="#D8C9A3", help="colour of the second (lower) line")
    ap.add_argument("--out", required=True, help="output folder (becomes the mod's Data root)")
    ap.add_argument("--zip", help="also write this .zip")
    ap.add_argument("--readme", help="text file to include in the zip")
    a = ap.parse_args()

    game = a.game or find_game_dir()
    if not game:
        sys.exit("Skyrim Special Edition not found; pass --game")
    if not re.fullmatch(r"#[0-9A-Fa-f]{6}", a.color):
        sys.exit("--color must look like #RRGGBB")
    print(f"Game: {game}\nLanguage: {lang_label(a.lang)}  order: {a.order}")
    build(game, a.lang, a.order, a.color, a.out)
    if a.zip:
        extra = [(a.readme, "DualSubtitles_README.txt")] if a.readme else []
        make_zip(a.out, a.zip, extra)
        print(f"Wrote {a.zip} ({os.path.getsize(a.zip) / 1e6:.1f} MB)")


def lang_label(lang):
    return f"{BASE_LANG} + {lang}"


if __name__ == "__main__":
    main()
