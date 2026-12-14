"""Replays the plugin's tag-tolerant matcher (Strings.cpp MatchTagged) on a text, offline.

    py tools/check_match.py ilstrings "text as logged by the plugin"
"""
import sys
sys.path.insert(0, __import__("os").path.dirname(__file__))
from bsa import BSA
import strings_file as sf

PLUGINS = ["skyrim", "update", "dawnguard", "hearthfires", "dragonborn"]


def split_tags(t):
    lits, tags, pos = [], [], 0
    while True:
        lt = t.find("<", pos)
        if lt < 0:
            break
        gt = t.find(">", lt + 1)
        nxt = t.find("<", lt + 1)
        if gt < 0 or (0 <= nxt < gt):
            break
        lits.append(t[pos:lt]); tags.append(t[lt + 1:gt]); pos = gt + 1
    lits.append(t[pos:])
    return lits, tags


PREFIXES = ("alias", "global=", "basename", "mag", "dur", "area", "token", "relationshiprank")


def is_placeholder(tag):
    t = tag.lower()
    return t.startswith(PREFIXES) or (tag != "" and all(c.isdigit() or c == "%" for c in tag))


def make_pattern(lits, tags):
    """Mirrors Strings.cpp MakePattern: non-placeholder tags become literal text."""
    out_l, out_t = [lits[0]], []
    for i, tag in enumerate(tags):
        if is_placeholder(tag):
            out_t.append(tag); out_l.append(lits[i + 1])
        else:
            out_l[-1] += "<" + tag + ">" + lits[i + 1]
    letters = sum(len(l.encode("utf-8")) - len(l.encode("utf-8").translate(None, bytes(range(0x80)))) * 0 for l in out_l)
    letters = sum(sum(1 for b in l.encode("utf-8") if chr(b).isalpha() or b >= 0x80) for l in out_l)
    if not out_t or letters < 8:
        return None
    return out_l, out_t


def matches(lits, tags, text):
    first, last = lits[0], lits[-1]
    if len(text) < len(first) + len(last) or not text.startswith(first) or not text.endswith(last):
        return False
    pos, end = len(first), len(text) - len(last)
    for i in range(len(tags)):
        nxt = lits[i + 1]
        if i + 1 == len(tags):
            return end >= pos
        if nxt:
            f = text.find(nxt, pos)
            if f < 0 or f > end:
                return False
            pos = f + len(nxt)
    return True


def main():
    sys.stdout.reconfigure(encoding="utf-8")
    ext, text = sys.argv[1], sys.argv[2].strip()
    b = BSA(r"C:\Program Files (x86)\Steam\steamapps\common\Skyrim Special Edition\Data\Skyrim - Interface.bsa")
    n = 0
    for stem in PLUGINS:
        en = sf.parse(b.read(f"strings\\{stem}_english.{ext}"), ext != "strings")
        ru = sf.parse(b.read(f"strings\\{stem}_russian.{ext}"), ext != "strings")
        for k, v in en.items():
            g = v.decode("utf-8", "replace").strip()
            x = ru.get(k, b"").decode("utf-8", "replace").strip()
            if not x or g == x:
                continue
            lits, tags = split_tags(g)
            pat = make_pattern(lits, tags) if tags else None
            if pat and matches(pat[0], pat[1], text):
                n += 1
                if n <= 8:
                    print(f"{stem} {hex(k)}: {g[:90]!r} -> {x[:60]!r}")
    print(n, "patterns match")


if __name__ == "__main__":
    main()
