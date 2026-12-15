"""Build the release zip for MO2 / Vortex / manual install.

    py tools/make_release.py [--game DIR] [--no-build]

Steps: build the SKSE plugin (plugin/build.bat), compile the MCM scripts with Caprica,
generate DualSubs.esp, copy the gloss dictionaries (data/gloss) and the Russian UI font
config from the game, then zip it all as Data-relative paths:

    SKSE/Plugins/DualSubs.dll
    SKSE/Plugins/DualSubs/gloss_<from>_<to>.tsv
    DualSubs.esp
    Scripts/DualSubs.pex, Scripts/DualSubs_MCM.pex (+ Scripts/Source/*.psc)
    Interface/fontconfig.txt
    DualSubtitles_README.txt

-> dist/DualSubtitles_v<ver>.zip
"""
import argparse
import os
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)
import build_mod  # noqa: E402
import make_esp  # noqa: E402
from bsa import BSA  # noqa: E402

VERSION = "2.1.0"
STAGE = os.path.join(ROOT, "build", "release")
DEPS = os.path.join(ROOT, "deps")


def run(cmd, **kw):
    print("  >", " ".join(cmd) if isinstance(cmd, list) else cmd)
    r = subprocess.run(cmd, capture_output=True, text=True, **kw)
    if r.returncode != 0:
        print(r.stdout[-4000:], r.stderr[-4000:])
        sys.exit(f"failed: {cmd}")
    return r.stdout


def build_plugin():
    print("== SKSE plugin")
    run(["cmd", "/c", os.path.join(ROOT, "plugin", "build.bat")])
    return os.path.join(ROOT, "plugin", "build", "DualSubs.dll")


def build_scripts(out_dir):
    print("== Papyrus (Caprica)")
    src = os.path.join(ROOT, "papyrus")
    stubs = os.path.join(DEPS, "papyrus-stubs")
    run([os.path.join(DEPS, "caprica", "Caprica.exe"), "-g", "skyrim", "--ignorecwd", "-q",
         "-f", os.path.join(stubs, "TESV_Papyrus_Flags.flg"),
         "-i", f"{src};{stubs}", "-o", out_dir, "DualSubs.psc", "DualSubs_MCM.psc"], cwd=src)
    os.makedirs(os.path.join(out_dir, "Source"), exist_ok=True)
    for fn in ("DualSubs.psc", "DualSubs_MCM.psc"):
        shutil.copy2(os.path.join(src, fn), os.path.join(out_dir, "Source", fn))
    for leftover in os.listdir(out_dir):
        if leftover.endswith(".pas"):
            os.remove(os.path.join(out_dir, leftover))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--game")
    ap.add_argument("--no-build", action="store_true", help="use the DLL already in plugin/build")
    a = ap.parse_args()
    game = a.game or build_mod.find_game_dir()
    if not game:
        sys.exit("Skyrim Special Edition not found; pass --game")

    shutil.rmtree(STAGE, ignore_errors=True)
    plugins = os.path.join(STAGE, "SKSE", "Plugins")
    os.makedirs(plugins)

    dll = os.path.join(ROOT, "plugin", "build", "DualSubs.dll") if a.no_build else build_plugin()
    shutil.copy2(dll, plugins)

    build_scripts(os.path.join(STAGE, "Scripts"))

    print("== DualSubs.esp")
    make_esp.build(os.path.join(STAGE, "DualSubs.esp"))

    print("== gloss dictionaries")
    gloss_src = os.path.join(ROOT, "data", "gloss")
    found = [f for f in os.listdir(gloss_src) if f.startswith("gloss_") and f.endswith(".tsv")] if os.path.isdir(gloss_src) else []
    if found:
        os.makedirs(os.path.join(plugins, "DualSubs"))
        for f in found:
            shutil.copy2(os.path.join(gloss_src, f), os.path.join(plugins, "DualSubs", f))
            print("  ", f)
    else:
        print("  none yet (run gloss.bat); the word-by-word modes will fall back to the full translation")

    print("== Interface/fontconfig.txt (Cyrillic-capable UI font)")
    iface = BSA(os.path.join(game, "Data", "Skyrim - Interface.bsa"))
    os.makedirs(os.path.join(STAGE, "Interface"))
    with open(os.path.join(STAGE, "Interface", "fontconfig.txt"), "wb") as f:
        f.write(iface.read("interface\\fontconfig_ru.txt"))

    dist = os.path.join(ROOT, "dist")
    os.makedirs(dist, exist_ok=True)
    zpath = os.path.join(dist, f"DualSubtitles_v{VERSION}.zip")
    readme = os.path.join(ROOT, "package", "DualSubtitles_README.txt")
    build_mod.make_zip(STAGE, zpath, [(readme, "DualSubtitles_README.txt")])
    print(f"-> {os.path.relpath(zpath, ROOT)} ({os.path.getsize(zpath) / 1e6:.2f} MB)")


if __name__ == "__main__":
    main()
