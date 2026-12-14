"""Build the word-by-word dictionaries used by the "Gloss" and "Word for word" modes.

Output: data/gloss/gloss_english_russian.tsv and data/gloss/gloss_russian_english.tsv
("word<TAB>gloss" per line, word in lower case, "-" = no equivalent, drop the word).

Steps. Only `pilot` and `submit` send paid requests, and both refuse to run without --yes.
  extract                 list every word form in the game's English and Russian text (offline)
  estimate                tokens and dollars per model (offline)
  pilot    --yes          one small request per direction, saved for review (well under $0.01 on Haiku)
  submit   --yes          everything, as Message Batches (half price); saves the batch ids
  status                  batch progress
  collect                 download results and write the .tsv files (re-run `submit --yes` after it
                          to resend only the words that are still missing)

Credentials come from the environment (ANTHROPIC_API_KEY or an `ant auth login` profile);
this script never reads, prints or stores a key.
"""
import argparse
import json
import os
import random
import re
import sys
import time
from collections import Counter

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)

WORK = os.path.join(ROOT, "build", "gloss")
OUT = os.path.join(ROOT, "data", "gloss")
PLUGINS = ["skyrim", "update", "dawnguard", "hearthfires", "dragonborn"]
CHUNK = 300  # words per request

# $ per million tokens (input, output), standard API. Batches are half of this.
PRICES = {
    "claude-haiku-5-5": (0.10, 0.50),
    "claude-sonnet-5-5": (2.00, 10.00),
    "claude-opus-5-5": (4.00, 20.00),
}
DEFAULT_MODEL = "claude-haiku-5-5"

DIRECTIONS = {
    ("english", "russian"): (
        "You are writing a word-by-word glossary for a language-learning mod for the video game Skyrim. "
        "The player reads a line in one language with each word replaced by its gloss.\n"
        "For each numbered English word form, give its most common Russian equivalent as used in Skyrim's "
        "dialogue and books.\n"
        "Rules:\n"
        "- 1 to 3 Russian words, no explanations, no alternatives.\n"
        "- Use the dictionary form (nominative singular noun, masculine singular adjective, infinitive verb) "
        "unless the English form clearly needs another (plural nouns stay plural, 'went' -> 'пошёл').\n"
        "- Skyrim names and places: the spelling used by the official Russian localization (Whiterun -> Вайтран).\n"
        "- Words with no Russian equivalent (the articles 'a', 'an', 'the'): answer -\n"
        "Output exactly one line per input word: the number, a tab, the gloss. Nothing else."
    ),
    ("russian", "english"): (
        "You are writing a word-by-word glossary for a language-learning mod for the video game Skyrim. "
        "The player reads a line in one language with each word replaced by its gloss.\n"
        "For each numbered Russian word form, give a short literal English gloss of that exact form, as used "
        "in Skyrim's dialogue and books.\n"
        "Rules:\n"
        "- 1 to 3 English words, no explanations, no alternatives.\n"
        "- Show the form where English can: past tense (пошёл -> went), plural (мечи -> swords), and case with a "
        "preposition when it carries meaning (мечом -> with sword, дома -> at home).\n"
        "- Skyrim names and places: the official English game name (Вайтран -> Whiterun).\n"
        "- Particles with no English equivalent (же, ли, -то): answer -\n"
        "Output exactly one line per input word: the number, a tab, the gloss. Nothing else."
    ),
}


def tag(src, dst):
    return f"{src}_{dst}"


def say(*a):
    print(*a, flush=True)


# ------------------------------------------------------------------ word extraction (mirrors Gloss.cpp)

def lower_char(c):
    o = ord(c)
    if 0x41 <= o <= 0x5A or (0xC0 <= o <= 0xDE and o != 0xD7) or 0x410 <= o <= 0x42F:
        return chr(o + 32)
    if 0x400 <= o <= 0x40F:
        return chr(o + 80)
    if 0x100 <= o <= 0x17F and o % 2 == 0:
        return chr(o + 1)
    return c


TOKEN = re.compile(r"[0-9A-Za-zÀ-ÖØ-öø-ɏЀ-ӿ'’-]+")
TAGS = re.compile(r"<[^>]*>")


def words_of(text):
    for m in TOKEN.finditer(TAGS.sub(" ", text)):
        w = m.group().lstrip("'’-").rstrip("'’-")
        if len(w) < 1 or any(ch.isdigit() for ch in w):
            continue
        yield "".join(lower_char(ch) for ch in w)


def game_dir():
    from build_mod import find_game_dir
    return find_game_dir()


def cmd_extract(args):
    from bsa import BSA
    import strings_file as sf
    data = os.path.join(args.game or game_dir(), "Data")
    bsa = BSA(os.path.join(data, "Skyrim - Interface.bsa"))
    os.makedirs(WORK, exist_ok=True)
    for lang in ("english", "russian"):
        counts = Counter()
        for stem in PLUGINS:
            for ext in ("strings", "dlstrings", "ilstrings"):
                table = sf.parse(bsa.read(f"strings\\{stem}_{lang}.{ext}"), ext != "strings")
                for raw in table.values():
                    counts.update(words_of(raw.decode("utf-8", "replace")))
        path = os.path.join(WORK, f"words_{lang}.txt")
        with open(path, "w", encoding="utf-8", newline="\n") as f:
            for w, n in sorted(counts.items(), key=lambda kv: (-kv[1], kv[0])):
                f.write(f"{w}\t{n}\n")
        say(f"{lang}: {len(counts)} word forms -> {path}")


def load_words(lang):
    path = os.path.join(WORK, f"words_{lang}.txt")
    if not os.path.exists(path):
        sys.exit(f"{path} is missing: run `extract` first")
    with open(path, encoding="utf-8") as f:
        return [line.split("\t")[0] for line in f if line.strip()]


# ------------------------------------------------------------------ requests

def user_prompt(words):
    return "\n".join(f"{i + 1}\t{w}" for i, w in enumerate(words))


def params(model, src, dst, words):
    p = {
        "model": model,
        "max_tokens": 8000,
        "system": DIRECTIONS[(src, dst)],
        "messages": [{"role": "user", "content": user_prompt(words)}],
    }
    # Thinking would multiply the output bill for a lookup task like this one.
    if model.startswith("claude-haiku-5"):
        p["thinking"] = {"type": "disabled"}
        p["output_config"] = {"effort": "low"}
    elif model.startswith("claude-sonnet-5-5"):
        p["thinking"] = {"type": "between_tools"}
        p["output_config"] = {"effort": "low"}
    else:  # Opus 5.5 cannot turn thinking off; keep it as short as possible
        p["output_config"] = {"effort": "low"}
    return p


def parse_reply(text, words):
    out = {}
    for line in text.splitlines():
        m = re.match(r"\s*(\d+)\s*[\t.:)]\s*(.+?)\s*$", line)
        if not m:
            continue
        i = int(m.group(1)) - 1
        gloss = m.group(2).strip().strip('"').strip()
        if 0 <= i < len(words) and gloss and "\t" not in gloss and len(gloss) <= 60:
            out[words[i]] = gloss
    return out


def chunks(words):
    words = sorted(words)  # alphabetical: inflections of one word share a request, so glosses stay consistent
    return [words[i:i + CHUNK] for i in range(0, len(words), CHUNK)]


# ------------------------------------------------------------------ estimate

def est_tokens(s):
    cyr = sum(1 for ch in s if "Ѐ" <= ch <= "ӿ")
    return (len(s) - cyr) / 3.2 + cyr / 2.0  # deliberately pessimistic


def cmd_estimate(args):
    rows = []
    tot_in = tot_out = 0.0
    for (src, dst), system in DIRECTIONS.items():
        words = load_words(src)
        reqs = chunks(words)
        tin = sum(est_tokens(system) + est_tokens(user_prompt(c)) + 20 for c in reqs)
        per_word_out = 9.0 if dst == "russian" else 6.0  # "123<TAB>gloss\n"
        tout = len(words) * per_word_out
        rows.append((f"{src} -> {dst}", len(words), len(reqs), tin, tout))
        tot_in += tin
        tot_out += tout
    say(f"{'direction':20} {'words':>7} {'requests':>9} {'input tok':>10} {'output tok':>11}")
    for name, n, r, tin, tout in rows:
        say(f"{name:20} {n:7d} {r:9d} {tin:10.0f} {tout:11.0f}")
    say(f"{'total':20} {'':7} {'':9} {tot_in:10.0f} {tot_out:11.0f}")
    say("")
    say(f"{'model':20} {'standard':>10} {'batch (used)':>13}")
    for model, (pi, po) in PRICES.items():
        std = tot_in / 1e6 * pi + tot_out / 1e6 * po
        note = "  (plus thinking tokens; cannot be turned off)" if model.startswith("claude-opus") else ""
        say(f"{model:20} {'$%.2f' % std:>10} {'$%.2f' % (std / 2):>13}{note}")


# ------------------------------------------------------------------ API steps

def client():
    try:
        import anthropic
    except ImportError:
        sys.exit("The anthropic package is missing: run this through gloss.bat, which installs it.")
    return anthropic, anthropic.Anthropic()


def cost(usage, model, batch):
    pi, po = PRICES.get(model, PRICES["claude-opus-5-5"])
    c = usage.input_tokens / 1e6 * pi + usage.output_tokens / 1e6 * po
    return c / 2 if batch else c


def need_yes(args, what):
    if not args.yes:
        sys.exit(f"{what} sends paid requests. Check `estimate` first, then add --yes.")


def cmd_pilot(args):
    need_yes(args, "pilot")
    anthropic, c = client()
    os.makedirs(WORK, exist_ok=True)
    rng = random.Random(7)
    total = 0.0
    for (src, dst) in DIRECTIONS:
        words = load_words(src)
        sample = words[:150] + rng.sample(words[150:], 150)
        msg = c.messages.create(**params(args.model, src, dst, sorted(sample)))
        if msg.stop_reason == "refusal":
            say(f"{src} -> {dst}: the model declined this request")
            continue
        text = "".join(b.text for b in msg.content if b.type == "text")
        got = parse_reply(text, sorted(sample))
        spent = cost(msg.usage, args.model, False)
        total += spent
        path = os.path.join(WORK, f"pilot_{tag(src, dst)}.tsv")
        with open(path, "w", encoding="utf-8", newline="\n") as f:
            for w in sorted(sample):
                f.write(f"{w}\t{got.get(w, '???')}\n")
        say(f"{src} -> {dst}: {len(got)}/{len(sample)} words, {msg.usage.input_tokens} in / "
            f"{msg.usage.output_tokens} out tokens, ${spent:.4f} -> {path}")
    say(f"pilot total: ${total:.4f}")


def load_json(name, default):
    path = os.path.join(WORK, name)
    if os.path.exists(path):
        with open(path, encoding="utf-8") as f:
            return json.load(f)
    return default


def save_json(name, obj):
    os.makedirs(WORK, exist_ok=True)
    with open(os.path.join(WORK, name), "w", encoding="utf-8") as f:
        json.dump(obj, f, ensure_ascii=False, indent=1)


def read_tsv(path):
    d = {}
    if os.path.exists(path):
        with open(path, encoding="utf-8") as f:
            for line in f:
                k, _, v = line.rstrip("\n").partition("\t")
                if k and v:
                    d[k] = v
    return d


def cmd_submit(args):
    need_yes(args, "submit")
    anthropic, c = client()
    from anthropic.types.message_create_params import MessageCreateParamsNonStreaming
    from anthropic.types.messages.batch_create_params import Request
    state = load_json("batches.json", {"batches": [], "chunks": {}})
    for (src, dst) in DIRECTIONS:
        done = read_tsv(os.path.join(OUT, f"gloss_{tag(src, dst)}.tsv"))
        todo = [w for w in load_words(src) if w not in done]
        if not todo:
            say(f"{src} -> {dst}: complete")
            continue
        n = len(state["batches"])
        reqs = []
        for i, part in enumerate(chunks(todo)):
            cid = f"{tag(src, dst)}-{n}-{i:04d}"
            state["chunks"][cid] = part
            reqs.append(Request(custom_id=cid, params=MessageCreateParamsNonStreaming(**params(args.model, src, dst, part))))
        batch = c.messages.batches.create(requests=reqs)
        state["batches"].append({"id": batch.id, "model": args.model, "direction": tag(src, dst), "collected": False})
        save_json("batches.json", state)
        say(f"{src} -> {dst}: {len(todo)} words in {len(reqs)} requests -> batch {batch.id}")
    say("Batches usually finish within an hour. Then run: gloss.bat collect")


def cmd_status(args):
    anthropic, c = client()
    for b in load_json("batches.json", {"batches": []})["batches"]:
        r = c.messages.batches.retrieve(b["id"])
        k = r.request_counts
        say(f"{b['direction']:18} {b['id']} {r.processing_status:12} ok={k.succeeded} err={k.errored} "
            f"waiting={k.processing} expired={k.expired}{'  (collected)' if b['collected'] else ''}")


def cmd_collect(args):
    anthropic, c = client()
    state = load_json("batches.json", {"batches": [], "chunks": {}})
    os.makedirs(OUT, exist_ok=True)
    spent = 0.0
    for b in state["batches"]:
        if b["collected"]:
            continue
        r = c.messages.batches.retrieve(b["id"])
        if r.processing_status != "ended":
            say(f"{b['direction']}: batch {b['id']} is still {r.processing_status}")
            continue
        path = os.path.join(OUT, f"gloss_{b['direction']}.tsv")
        have = read_tsv(path)
        added = failed = 0
        for res in c.messages.batches.results(b["id"]):
            if res.result.type != "succeeded":
                failed += 1
                continue
            msg = res.result.message
            spent += cost(msg.usage, b["model"], True)
            text = "".join(x.text for x in msg.content if x.type == "text")
            got = parse_reply(text, state["chunks"].get(res.custom_id, []))
            added += len(got)
            have.update(got)
        with open(path, "w", encoding="utf-8", newline="\n") as f:
            for k in sorted(have):
                f.write(f"{k}\t{have[k]}\n")
        b["collected"] = True
        save_json("batches.json", state)
        say(f"{b['direction']}: +{added} words ({failed} requests failed) -> {path} ({len(have)} total)")
    for (src, dst) in DIRECTIONS:
        have = read_tsv(os.path.join(OUT, f"gloss_{tag(src, dst)}.tsv"))
        missing = [w for w in load_words(src) if w not in have]
        say(f"{src} -> {dst}: {len(have)} glossed, {len(missing)} missing")
    say(f"cost of collected batches: ${spent:.4f}")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("step", choices=["extract", "estimate", "pilot", "submit", "status", "collect"])
    ap.add_argument("--model", default=DEFAULT_MODEL, choices=sorted(PRICES))
    ap.add_argument("--game", help="Skyrim Special Edition folder (default: from the registry)")
    ap.add_argument("--yes", action="store_true", help="confirm a step that sends paid requests")
    args = ap.parse_args()
    sys.stdout.reconfigure(encoding="utf-8")
    globals()[f"cmd_{args.step}"](args)


if __name__ == "__main__":
    main()
