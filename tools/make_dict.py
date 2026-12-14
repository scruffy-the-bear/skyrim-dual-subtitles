"""Free, offline word lists for the "Gloss" and "Word for word" styles (no API, no account).

    dict.bat            (runs this with the project's private Python environment)

1. Game text: every line exists in English and Russian under the same string ID. Short line pairs
   are fed to IBM Model 1, trained in both directions, which learns which word matches which.
   This gets Skyrim's own vocabulary right, in the official spellings (Whiterun -> Вайтран).
2. Offline translator: words the game text can't settle go through the Argos Translate models
   (deps/argos-models, run with CTranslate2). Proper nouns it would garble are left out instead,
   so the game shows them unchanged.
3. tools/gloss_overrides_<from>_<to>.tsv: a few hand-written entries (articles, particles) win over both.

Writes data/gloss/gloss_english_russian.tsv and data/gloss/gloss_russian_english.tsv,
plus build/gloss/dict_report_<from>_<to>.tsv (each word, its gloss, and where the gloss came from).
"""
import argparse
import os
import sys
import time
from collections import Counter, defaultdict

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)
from make_gloss import TAGS, TOKEN, lower_char, PLUGINS  # noqa: E402  (same tokenizer as the plugin)

OUT = os.path.join(ROOT, "data", "gloss")
WORK = os.path.join(ROOT, "build", "gloss")
MODELS = os.path.join(ROOT, "deps", "argos-models")
MAX_LEN = 40
NEVER = {"pagebreak"}  # book markup ([pagebreak]); glossing it would break pagination  # longer lines (books, long descriptions) align poorly and cost the most


def say(*a):
    print(*a, flush=True)


SENTENCE_START = set(".!?:…\"«»“”—–-([")


def is_cyr(w):
    return any("\u0400" <= ch <= "\u04FF" for ch in w)


def tokens(text):
    """(lowercase word, starts with a capital, starts a sentence) for each word, split as Gloss.cpp does."""
    text = TAGS.sub(" ", text)
    out = []
    for m in TOKEN.finditer(text):
        w = m.group().lstrip("'’-").rstrip("'’-")
        if not w or any(ch.isdigit() for ch in w):
            continue
        before = text[:m.start()].rstrip()
        initial = not before or before[-1] in SENTENCE_START
        out.append(("".join(lower_char(ch) for ch in w), w[0] != lower_char(w[0]), initial))
    return out


# ------------------------------------------------------------------ corpus

def load_corpus(game):
    from bsa import BSA
    import strings_file as sf
    bsa = BSA(os.path.join(game, "Data", "Skyrim - Interface.bsa"))
    freq = {"english": Counter(), "russian": Counter()}
    # Capitals in the middle of sentences mark names. English item names are Title Case, so for
    # English only dialogue and books (DL/ILSTRINGS) count; Russian names use sentence case.
    mid = {"english": Counter(), "russian": Counter()}
    midcap = {"english": Counter(), "russian": Counter()}
    pairs = set()
    for stem in PLUGINS:
        for ext in ("strings", "dlstrings", "ilstrings"):
            tables = {lang: sf.parse(bsa.read(f"strings\\{stem}_{lang}.{ext}"), ext != "strings")
                      for lang in ("english", "russian")}
            for sid, en_raw in tables["english"].items():
                ru_raw = tables["russian"].get(sid)
                if ru_raw is None:
                    continue
                en = tokens(en_raw.decode("utf-8", "replace"))
                ru = tokens(ru_raw.decode("utf-8", "replace"))
                for lang, toks in (("english", en), ("russian", ru)):
                    for w, cap, initial in toks:
                        freq[lang][w] += 1
                        if not initial and (lang == "russian" or ext != "strings"):
                            mid[lang][w] += 1
                            midcap[lang][w] += cap
                if en and ru and len(en) <= MAX_LEN and len(ru) <= MAX_LEN and 0.4 <= len(ru) / len(en) <= 2.5:
                    pairs.add((tuple(t[0] for t in en), tuple(t[0] for t in ru)))
    return freq, mid, midcap, sorted(pairs)


# ------------------------------------------------------------------ IBM Model 1

def model1(pairs, iters):
    """pairs: (source ids, target ids). Returns (src, tgt, p(tgt|src), expected count) for every
    co-occurring pair. The source side gets a NULL word (id -1 -> vs) that absorbs function words."""
    vs = 1 + max(max(s) for s, _ in pairs)
    vt = 1 + max(max(t) for _, t in pairs)
    keys, groups = [], []
    g0 = 0
    for s, t in pairs:
        sa = np.array(list(s) + [vs], dtype=np.int64)
        ta = np.array(t, dtype=np.int64)
        keys.append((ta[:, None] + sa[None, :] * vt).ravel())
        groups.append(np.repeat(np.arange(g0, g0 + len(ta), dtype=np.int64), len(sa)))
        g0 += len(ta)
    keys = np.concatenate(keys)
    groups = np.concatenate(groups).astype(np.int32)
    uniq, inv = np.unique(keys, return_inverse=True)
    del keys
    inv = inv.astype(np.int32)
    src = (uniq // vt).astype(np.int32)
    tgt = (uniq % vt).astype(np.int32)
    t = np.ones(len(uniq))
    cnt = None
    for it in range(iters):
        vals = t[inv]
        z = np.bincount(groups, weights=vals, minlength=g0)
        c = vals / z[groups]
        del vals
        cnt = np.bincount(inv, weights=c, minlength=len(uniq))
        del c
        tot = np.bincount(src, weights=cnt, minlength=vs + 1)
        t = cnt / tot[src]
        say(f"    iteration {it + 1}/{iters}")
    keep = src != vs
    return src[keep], tgt[keep], t[keep], cnt[keep]


def align(pairs, vocab_a, vocab_b, iters):
    """Both directions; returns {a_word: (b_word, score, expected count)} and the reverse."""
    ia = {w: i for i, w in enumerate(vocab_a)}
    ib = {w: i for i, w in enumerate(vocab_b)}
    num = [(tuple(ia[w] for w in a), tuple(ib[w] for w in b)) for a, b in pairs]
    say("  English -> Russian")
    s1, t1, p_ba, c1 = model1(num, iters)                       # p(b|a)
    say("  Russian -> English")
    s2, t2, p_ab, c2 = model1([(b, a) for a, b in num], iters)  # p(a|b)
    nb = len(vocab_b)
    # Join the two directions on the word pair (a, b).
    k1 = s1.astype(np.int64) * nb + t1
    k2 = t2.astype(np.int64) * nb + s2
    order2 = np.argsort(k2)
    k2s, p_abs = k2[order2], p_ab[order2]
    pos = np.clip(np.searchsorted(k2s, k1), 0, len(k2s) - 1)
    pab = np.where(k2s[pos] == k1, p_abs[pos], 0.0)
    # score(a, b) = p(b|a) * p(a|b): high only when each is the other's best match
    score = p_ba * pab
    a_ok = np.array([not is_cyr(w) for w in vocab_a])  # English side: Latin script
    b_ok = np.array([is_cyr(w) for w in vocab_b])      # Russian side: Cyrillic
    score = np.where(a_ok[s1] & b_ok[t1], score, 0.0)
    a_ids, b_ids = s1.astype(np.int64), t1.astype(np.int64)

    def best(by, other, vocab_by, vocab_other):
        order = np.lexsort((-score, by))
        first = np.r_[True, by[order][1:] != by[order][:-1]]
        sel = order[first]
        sel = sel[score[sel] > 0]
        return {vocab_by[i]: (vocab_other[j], s, c)
                for i, j, s, c in zip(by[sel].tolist(), other[sel].tolist(), score[sel].tolist(), c1[sel].tolist())}

    return best(a_ids, b_ids, vocab_a, vocab_b), best(b_ids, a_ids, vocab_b, vocab_a)


# ------------------------------------------------------------------ offline translator

class Translator:
    def __init__(self, pair):
        import ctranslate2
        import sentencepiece as spm
        d = os.path.join(MODELS, pair, f"translate-{pair}-1_9")
        if not os.path.isdir(d):
            sys.exit(f"{d} is missing: unpack deps/argos-models/translate-{pair}-1_9.argosmodel there")
        self.sp = spm.SentencePieceProcessor(model_file=os.path.join(d, "sentencepiece.model"))
        self.tr = ctranslate2.Translator(os.path.join(d, "model"), device="cpu", inter_threads=os.cpu_count() or 4)

    def words(self, words, cache_path, batch=128):
        out = {}
        if os.path.exists(cache_path):  # earlier runs' translations: the model is deterministic
            with open(cache_path, encoding="utf-8") as f:
                for line in f:
                    k, _, v = line.rstrip("\n").partition("\t")
                    out[k] = v
        cached = len(out)
        words = sorted((w for w in words if w not in out), key=len)
        say(f"    {cached} cached, {len(words)} to translate")
        t0 = time.time()
        for i in range(0, len(words), batch):
            part = words[i:i + batch]
            res = self.tr.translate_batch([self.sp.encode(w, out_type=str) for w in part],
                                          beam_size=2, max_decoding_length=10)
            for w, r in zip(part, res):
                out[w] = self.sp.decode(r.hypotheses[0])
            if (i // batch) % 100 == 0:
                say(f"    {i + len(part)}/{len(words)} words, {time.time() - t0:.0f}s")
        os.makedirs(os.path.dirname(cache_path), exist_ok=True)
        with open(cache_path, "w", encoding="utf-8", newline="\n") as f:
            for k in sorted(out):
                f.write(f"{k}\t{out[k]}\n")
        return out


def clean(gloss, src_word):
    g = gloss.strip().strip(".,!?;:\"'«»()[]").strip()
    g = " ".join(g.split()[:3])
    if not g or "\t" in g or g.lower() == src_word:
        return None
    return g.lower()  # the plugin re-capitalises to match the word it replaces


# ------------------------------------------------------------------ build

def read_overrides(src, dst):
    path = os.path.join(HERE, f"gloss_overrides_{src}_{dst}.tsv")
    d = {}
    if os.path.exists(path):
        with open(path, encoding="utf-8") as f:
            for line in f:
                line = line.rstrip("\n")
                if line and not line.startswith("#") and "\t" in line:
                    k, v = line.split("\t", 1)
                    d[k.strip()] = v.strip()
    return d


def build(src, dst, freq, mid, midcap, aligned, args):
    overrides = read_overrides(src, dst)
    entries, origin = {}, {}
    proper_left = 0
    to_translate = []
    for w, n in freq.items():
        if is_cyr(w) != (src == "russian") or w in NEVER:  # stray word in the other alphabet, or markup
            continue
        if w in overrides:
            entries[w], origin[w] = overrides[w], "manual"
            continue
        a = aligned.get(w)
        # Accept the game-text match when it is mutual enough and seen more than once
        # (or the word is rare but the match is very clean, e.g. one-word names).
        if a and ((a[1] >= args.min_score and a[2] >= 1.5) or (a[1] >= 0.5 and a[2] >= 0.9)):
            entries[w], origin[w] = a[0], "game"
            continue
        if mid[w] and midcap[w] >= 0.8 * mid[w] and not (w == "i" or w.startswith("i'")):
            # a name the game text didn't settle: leave it as it is
            proper_left += 1
            continue
        to_translate.append(w)
    say(f"  {len(entries)} from game text or manual, {len(to_translate)} for the translator, {proper_left} names left as is")
    pair = f"{src[:2]}_{dst[:2]}"
    translated = {} if args.skip_translator else Translator(pair).words(
        to_translate, os.path.join(WORK, f"translator_cache_{pair}.tsv"))
    for w, g in translated.items():
        g = clean(g, w)
        if g:
            entries[w], origin[w] = g, "translator"
    os.makedirs(OUT, exist_ok=True)
    os.makedirs(WORK, exist_ok=True)
    path = os.path.join(OUT, f"gloss_{src}_{dst}.tsv")
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        for w in sorted(entries):
            f.write(f"{w}\t{entries[w]}\n")
    with open(os.path.join(WORK, f"dict_report_{src}_{dst}.tsv"), "w", encoding="utf-8", newline="\n") as f:
        f.write("word\tcount\tgloss\tsource\tgame_match\tscore\texpected\n")
        for w, n in freq.most_common():
            a = aligned.get(w) or ("", 0.0, 0.0)
            f.write(f"{w}\t{n}\t{entries.get(w, '')}\t{origin.get(w, 'none')}\t{a[0]}\t{a[1]:.3f}\t{a[2]:.1f}\n")
    by = Counter(origin.values())
    say(f"  -> {path}: {len(entries)} words ({dict(by)})")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--game", help="Skyrim Special Edition folder (default: from the registry)")
    ap.add_argument("--iters", type=int, default=6)
    ap.add_argument("--min-score", type=float, default=0.06)
    ap.add_argument("--skip-translator", action="store_true", help="game text and overrides only (for tuning)")
    args = ap.parse_args()
    sys.stdout.reconfigure(encoding="utf-8")
    from build_mod import find_game_dir
    game = args.game or find_game_dir()
    t0 = time.time()
    say("Reading the game's English and Russian text")
    freq, mid, midcap, pairs = load_corpus(game)
    say(f"  {len(pairs)} line pairs, {len(freq['english'])} English and {len(freq['russian'])} Russian word forms")
    say("Learning word matches (IBM Model 1)")
    en_vocab = sorted({w for a, _ in pairs for w in a})
    ru_vocab = sorted({w for _, b in pairs for w in b})
    en_ru, ru_en = align(pairs, en_vocab, ru_vocab, args.iters)
    say(f"  {time.time() - t0:.0f}s so far")
    say("English -> Russian")
    build("english", "russian", freq["english"], mid["english"], midcap["english"], en_ru, args)
    say("Russian -> English")
    build("russian", "english", freq["russian"], mid["russian"], midcap["russian"], ru_en, args)
    say(f"done in {time.time() - t0:.0f}s")


if __name__ == "__main__":
    main()
