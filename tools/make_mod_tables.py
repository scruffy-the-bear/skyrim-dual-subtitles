"""Translation tables for mods whose text is English only (Alternate Start, the Unofficial Patch, ...).

    modtables.bat [plugin.esp ...]   (default: every enabled plugin in plugins.txt that isn't localized)

For every text field in the mod (names, dialogue, topics, quest objectives and log, descriptions, messages):
  * an edited Bethesda record: the official Russian for that field, found through the original
    record's string ID, so a typo fix or rewording still gets the official translation. Unchanged
    English is skipped: the plugin already finds it in the game's own tables;
  * new text: translated sentence by sentence with the offline Argos model (deps/argos-models).
Writes <game>/Data/SKSE/Plugins/DualSubs/mods/<plugin>.english_russian.tsv, which DualSubs.dll loads:
  kind <TAB> english <TAB> russian <TAB> source   (kind s/d/i = strings/dlstrings/ilstrings;
  \\t \\n \\\\ escaped)
"""
import argparse
import difflib
import os
import re
import struct
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)
import esp  # noqa: E402
import strings_file as sf  # noqa: E402
from bsa import BSA  # noqa: E402

MODELS = os.path.join(ROOT, "deps", "argos-models")

# (record type or "*", subrecord) -> which table the game would keep it in
FIELDS = {
    ("*", "FULL"): "s",
    ("INFO", "NAM1"): "i",
    ("INFO", "RNAM"): "s",
    ("QUST", "NNAM"): "s",
    ("QUST", "CNAM"): "d",
    ("MESG", "DESC"): "d",
    ("MESG", "ITXT"): "s",
    ("NPC_", "SHRT"): "s",
    ("MGEF", "DNAM"): "d",
}
for _t in ("BOOK", "LSCR", "SPEL", "PERK", "WEAP", "ARMO", "AMMO", "SCRL", "SHOU", "AVIF", "CLAS", "RACE", "ALCH", "INGR", "MISC"):
    FIELDS[(_t, "DESC")] = "d"
EXT = {"s": "strings", "d": "dlstrings", "i": "ilstrings"}


def say(*a):
    print(*a, flush=True)


def kind_of(rtype, sub):
    return FIELDS.get((rtype, sub)) or (FIELDS.get(("*", sub)) if sub == "FULL" else None)


def header(path):
    with open(path, "rb") as f:
        buf = f.read(64 * 1024)
    size = struct.unpack_from("<I", buf, 4)[0]
    flags = struct.unpack_from("<I", buf, 8)[0]
    masters = [d.rstrip(b"\0").decode("cp1252") for t, d in esp.subrecords(buf[24:24 + size]) if t == "MAST"]
    return flags, masters


def decode(b):
    b = b.rstrip(b"\0")
    try:
        return b.decode("utf-8")
    except UnicodeDecodeError:
        return b.decode("cp1252", "replace")


def text_fields(path, localized, want_ids=None):
    """{(formID, subrecord, index): value}; value is text, or a string ID for a localized file."""
    out = {}
    for rtype, fid, _, data in esp.iter_records(path, want_ids=want_ids):
        idx = {}
        for sub, d in esp.subrecords(data):
            k = kind_of(rtype, sub)
            if not k:
                continue
            i = idx.get(sub, 0)
            idx[sub] = i + 1
            if localized:
                if len(d) == 4:
                    out[(fid, rtype, sub, i)] = struct.unpack("<I", d)[0]
            else:
                t = decode(d).strip()
                if t:
                    out[(fid, rtype, sub, i)] = t
    return out


class Tables:
    """The game's own English/Russian string tables, by plugin stem, read on demand."""

    def __init__(self, data):
        self.data = data
        self.iface = BSA(os.path.join(data, "Skyrim - Interface.bsa"))
        self.cache = {}

    def get(self, stem, ext, lang):
        key = (stem, ext, lang)
        if key not in self.cache:
            name = f"strings\\{stem}_{lang}.{ext}"
            raw = None
            loose = os.path.join(self.data, "Strings", f"{stem}_{lang}.{ext}")
            if os.path.exists(loose):
                raw = open(loose, "rb").read()
            else:
                for arc in (self.iface, self._own_bsa(stem)):
                    if arc is not None and name in {n.lower() for n in arc.names()}:
                        raw = arc.read(name)
                        break
            self.cache[key] = {k: v.decode("utf-8", "replace").strip() for k, v in sf.parse(raw, ext != "strings").items()} if raw else {}
        return self.cache[key]

    def names(self):
        """English -> Russian for every name-like string (STRINGS) of the base game and DLC."""
        if not hasattr(self, "_names"):
            self._names = {}
            for stem in ("skyrim", "update", "dawnguard", "hearthfires", "dragonborn"):
                en, ru = self.get(stem, "strings", "english"), self.get(stem, "strings", "russian")
                for k, v in en.items():
                    if v and ru.get(k) and len(v) < 60:
                        self._names.setdefault(v, ru[k])
        return self._names

    def vanilla(self):
        """Every English text of the base game and DLC: the plugin already translates these."""
        if not hasattr(self, "_vanilla"):
            self._vanilla = set()
            for stem in ("skyrim", "update", "dawnguard", "hearthfires", "dragonborn"):
                for ext in EXT.values():
                    self._vanilla.update(self.get(stem, ext, "english").values())
        return self._vanilla

    def _own_bsa(self, stem):
        p = os.path.join(self.data, f"{stem}.bsa")
        return BSA(p) if os.path.exists(p) else None


# ------------------------------------------------------------------ offline translation

TAG = re.compile(r"(<[^>]+>)")
SENT = re.compile(r"(?<=[.!?])\s+(?=[A-Z\"'(\[])")


class MT:
    def __init__(self):
        import ctranslate2
        import sentencepiece as spm
        d = os.path.join(MODELS, "en_ru", "translate-en_ru-1_9")
        self.sp = spm.SentencePieceProcessor(model_file=os.path.join(d, "sentencepiece.model"))
        self.tr = ctranslate2.Translator(os.path.join(d, "model"), device="cpu", inter_threads=os.cpu_count() or 4)

    def pieces(self, text):
        """Sentences to translate, keeping tags and line breaks out of the model's way."""
        out = []
        for line in text.split("\n"):
            for part in TAG.split(line):
                if part and not TAG.fullmatch(part) and re.search(r"[A-Za-z]", part):
                    out.extend(s for s in SENT.split(part.strip()) if s)
        return out

    def translate(self, texts):
        todo = sorted({p for t in texts for p in self.pieces(t)}, key=len)
        done = {}
        t0 = time.time()
        for i in range(0, len(todo), 32):
            part = todo[i:i + 32]
            res = self.tr.translate_batch([self.sp.encode(p, out_type=str) for p in part],
                                          beam_size=3, max_decoding_length=256)
            for p, r in zip(part, res):
                done[p] = self.sp.decode(r.hypotheses[0])
            if i % 640 == 0:
                say(f"    {i + len(part)}/{len(todo)} sentences, {time.time() - t0:.0f}s")
        out = {}
        for t in texts:
            lines = []
            for line in t.split("\n"):
                segs = []
                for part in TAG.split(line):
                    if part and not TAG.fullmatch(part) and re.search(r"[A-Za-z]", part):
                        lead = part[:len(part) - len(part.lstrip())]
                        trail = part[len(part.rstrip()):]
                        segs.append(lead + " ".join(done.get(s, s) for s in SENT.split(part.strip()) if s) + trail)
                    else:
                        segs.append(part)
                lines.append("".join(segs))
            out[t] = "\n".join(lines)
        return out


class NameInfo(dict):
    """The official names, plus the vanilla texts used to tell names from ordinary words."""

    def __init__(self, names, vanilla_texts):
        super().__init__(names)
        self.vanilla_texts = vanilla_texts


def translate_texts(mt, texts, names):
    """Machine translation with two helpers: tags become numbers so sentences stay whole, and short
    Title Case names are lowercased (the model reads "Elk Pelt" as a proper noun)."""
    if not hasattr(translate_texts, "lower_words"):
        translate_texts.lower_words = {w for v in names.vanilla_texts for w in re.findall(r"\b[a-z][a-z'-]*\b", v)}
    lower_words = translate_texts.lower_words
    prepared = {}
    for t in texts:
        tags = TAG.findall(t)
        src = t
        for i, tag in enumerate(tags):
            src = src.replace(tag, str(7301 + i), 1)
        words = src.split()
        is_name = 0 < len(words) <= 6 and not src.rstrip().endswith((".", "!", "?")) and not tags
        if is_name:  # keep capitals only for real names: words the game never writes in lower case
            src = " ".join(w.lower() if w.lower() in lower_words else w for w in words)
        prepared[t] = (src, tags, is_name)
    out = mt.translate(sorted({src for src, _, _ in prepared.values()}))
    result = {}
    for t, (src, tags, is_name) in prepared.items():
        r = out.get(src, "")
        if tags:
            if all(str(7301 + i) in r for i in range(len(tags))):
                for i, tag in enumerate(tags):
                    r = r.replace(str(7301 + i), tag, 1)
            else:  # a placeholder got lost: translate the pieces between the tags instead
                r = mt.translate([t]).get(t, "")
        if is_name and r:
            r = r[0].upper() + r[1:]
        result[t] = r
    return result


# ------------------------------------------------------------------ main

def esc(s):
    return s.replace("\\", "\\\\").replace("\t", "\\t").replace("\r", "").replace("\n", "\\n")


def enabled_plugins():
    path = os.path.join(os.environ.get("LOCALAPPDATA", ""), "Skyrim Special Edition", "plugins.txt")
    out = []
    if os.path.exists(path):
        for line in open(path, encoding="utf-8", errors="replace"):
            line = line.strip()
            if line.startswith("*"):
                out.append(line[1:])
    return out


def build(data, plugin, tables, mt, out_dir):
    path = os.path.join(data, plugin)
    flags, masters = header(path)
    if flags & 0x80:
        say(f"{plugin}: localized, the plugin reads its own string files; skipped")
        return
    t0 = time.time()
    say(f"{plugin}: reading")
    mine = text_fields(path, False)
    entries, new_text = {}, []
    by_master = {}
    for key, text in mine.items():
        fid = key[0]
        m = fid >> 24
        if m < len(masters):
            by_master.setdefault(masters[m], []).append(key)
        else:
            new_text.append(key)
    official = unchanged = 0
    names = tables.names()
    for master, keys in by_master.items():
        mpath = os.path.join(data, master)
        if not os.path.exists(mpath):
            new_text += keys
            continue
        mflags, mmasters = header(mpath)
        if not mflags & 0x80:  # an edit of another English-only mod: treat as new text
            new_text += keys
            continue
        stem = os.path.splitext(master)[0].lower()
        local = {(k[0] & 0xFFFFFF) | (len(mmasters) << 24): k[0] for k in keys}
        say(f"  {master}: looking up {len(local)} edited records")
        theirs = text_fields(mpath, True, want_ids=set(local))
        # The same field of the original record, all occurrences: a mod may add, drop or reorder
        # quest log entries and responses, so match by text similarity, not by position.
        same_field = {}
        for (mfid, rtype, sub, _), sid in theirs.items():
            same_field.setdefault((mfid & 0xFFFFFF, sub), []).append(sid)
        for key in keys:
            kind = kind_of(key[1], key[2])
            en_t = tables.get(stem, EXT[kind], "english")
            ru_t = tables.get(stem, EXT[kind], "russian")
            cands = [(en_t.get(sid), ru_t.get(sid)) for sid in same_field.get((key[0] & 0xFFFFFF, key[2]), [])]
            cands = [(en, ru) for en, ru in cands if en and ru]
            text = mine[key]
            if any(en == text for en, _ in cands):
                unchanged += 1
                continue
            best = max(cands, key=lambda c: difflib.SequenceMatcher(None, c[0], text).ratio(), default=None)
            if best and difflib.SequenceMatcher(None, best[0], text).ratio() >= 0.8:
                entries[(kind, text)] = (best[1], "official")
                official += 1
            else:
                new_text.append(key)
    # New text that is (or is made of) an existing game name: use the official name.
    bracket = re.compile(r"^(.*?)\s*\[([^\]]+)\]$")
    named = 0
    later = {}
    for k in list(new_text):
        kind, text = kind_of(k[1], k[2]), mine[k]
        if (kind, text) in entries:
            continue
        if text in names:
            entries[(kind, text)] = (names[text], "official")
            named += 1
            continue
        m = bracket.match(text)
        place = m and (names.get(m.group(2)) or names.get("The " + m.group(2)))
        if place:
            main = names.get(m.group(1)) or names.get("The " + m.group(1))
            if main:
                entries[(kind, text)] = (f"{main} [{place}]", "official")
                named += 1
            else:
                later[(kind, text)] = (m.group(1), place)  # translate the name, keep the official place
    vanilla = tables.vanilla()
    texts = sorted({mine[k] for k in new_text if (kind_of(k[1], k[2]), mine[k]) not in entries and
                    (kind_of(k[1], k[2]), mine[k]) not in later and mine[k] not in vanilla}
                   | {main for main, _ in later.values()})
    say(f"  {unchanged} unchanged from the game, {official} edited (official translation), {named} official names, {len(texts)} new texts to translate")
    if texts:
        names_with_texts = NameInfo(names, vanilla)
        done = translate_texts(mt, texts, names_with_texts)
        for k in new_text:
            kind, text = kind_of(k[1], k[2]), mine[k]
            if (kind, text) not in entries and done.get(text) and done[text] != text:
                entries[(kind, text)] = (done[text], "machine")
        for (kind, text), (main, place) in later.items():
            entries[(kind, text)] = (f"{done.get(main, main)} [{place}]", "machine+official")
    os.makedirs(out_dir, exist_ok=True)
    out = os.path.join(out_dir, f"{plugin.lower()}.english_russian.tsv")
    with open(out, "w", encoding="utf-8", newline="\n") as f:
        f.write("# Made by Dual Subtitles' modtables tool. kind\tenglish\trussian\tsource\n")
        for (kind, en), (ru, src) in sorted(entries.items()):
            f.write(f"{kind}\t{esc(en)}\t{esc(ru)}\t{src}\n")
    say(f"  -> {out}: {len(entries)} entries in {time.time() - t0:.0f}s")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("plugins", nargs="*")
    ap.add_argument("--game")
    ap.add_argument("--out", help="output folder (default: the game's Data/SKSE/Plugins/DualSubs/mods)")
    ap.add_argument("--zip", metavar="FILE", help="write the tables into this zip instead, to install with "
                    "Vortex or MO2 as a mod of its own (for your own game only: it contains the game's text)")
    ap.add_argument("--zip-only", action="store_true", help="just zip the tables already in --out")
    a = ap.parse_args()
    sys.stdout.reconfigure(encoding="utf-8")
    from build_mod import find_game_dir
    data = os.path.join(a.game or find_game_dir(), "Data")
    out_dir = a.out or (os.path.join(ROOT, "build", "modtables") if a.zip else
                        os.path.join(data, "SKSE", "Plugins", "DualSubs", "mods"))
    if a.zip_only:
        return write_zip(out_dir, a.zip)
    plugins = a.plugins or [p for p in enabled_plugins() if os.path.exists(os.path.join(data, p))]
    plugins = [p for p in plugins if p.lower() != "dualsubs.esp"]
    if not plugins:
        sys.exit("No plugins given and none enabled in plugins.txt")
    tables = Tables(data)
    mt = MT()
    for p in plugins:
        build(data, p, tables, mt, out_dir)
    if a.zip:
        write_zip(out_dir, a.zip)


def write_zip(out_dir, zip_path):
    import zipfile
    files = sorted(f for f in os.listdir(out_dir) if f.endswith(".tsv")) if os.path.isdir(out_dir) else []
    if not files:
        sys.exit(f"No tables in {out_dir}")
    os.makedirs(os.path.dirname(os.path.abspath(zip_path)), exist_ok=True)
    with zipfile.ZipFile(zip_path, "w", zipfile.ZIP_DEFLATED) as z:
        for f in files:
            z.write(os.path.join(out_dir, f), f"SKSE/Plugins/DualSubs/mods/{f}")
    say(f"-> {zip_path}: {len(files)} tables. Install it as a separate mod; don't share it (it contains the game's text).")


if __name__ == "__main__":
    main()
