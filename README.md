# Dual Language Subtitles (Skyrim SE/AE)

Shows the game's text in its own language and a second language at the same time: subtitles, dialogue choices,
item/character/place/spell/quest names, quest objectives, books (facing pages), notes, loading tips and message boxes.
Three styles: grammatically correct, gloss of the foreign line, and word for word. Settings live in a SkyUI MCM.

Player-facing notes: [package/DualSubtitles_README.txt](package/DualSubtitles_README.txt). Release zip: `dist/`.

## How it works

- **No game text is shipped.** Recent Skyrim versions include every language's string tables in their BSAs. The
  SKSE plugin reads the game language's and the second language's tables at runtime (`BSResourceNiBinaryStream`), so
  any language pair works and the second language can change mid-game. String IDs are identical across languages.
- **Text in menus** is rewritten at the Scaleform level, with no engine-address hooks: the plugin wraps the
  ActionScript functions the engine calls (`HUD ShowSubtitle`, `DialogueMenu ShowDialogueText` /
  `PopulateDialogueLists`, `BookMenu SetBookText`, `LoadingMenu SetLoadingText`, `MessageBox SetMessage`). Each wrapper
  maps the text back to its string-table entry (exact match, or a tag-tolerant match for lines with `<Alias=...>`
  substitutions) and composes both languages. Wrappers are installed from the menu creators and from
  `MenuOpenCloseEvent`.
- **Names** (items, NPCs, places, spells, perks, quests, objectives) are swapped in memory on `TESFullName` and
  `BGSQuestObjective`, with originals kept so categories can be turned off. That also covers inventory, crafting,
  enchanting, alchemy, the map and the crosshair prompt.
- **Books** are re-paginated: the plugin measures each page with the book's own `ReferenceTextField` and emits
  `[pagebreak]`s so each spread shows the same passage on both pages.
- **Gloss / word-for-word** use word-level dictionaries (`Data/SKSE/Plugins/DualSubs/gloss_<from>_<to>.tsv`).
  `dict.bat` builds them for free and offline: IBM Model 1 word alignment over the game's own EN/RU line pairs
  (both directions), the Argos Translate models via CTranslate2 for the words the game text doesn't settle, and a
  few hand-written overrides (`tools/gloss_overrides_*.tsv`). `gloss.bat` is an optional, paid alternative that asks
  Claude instead. Without dictionaries those modes fall back to the official translation.
- **Fonts:** `Interface/fontconfig.txt` is the game's own `fontconfig_ru.txt`, whose `fonts_ru.swf` has Latin and
  Cyrillic.

## Build

Build machine only (players need none of this): VS Build Tools with MSVC, CMake, Ninja and vcpkg (`plugin/build.bat`
looks in `C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools`), and Python 3.

```powershell
py tools/make_release.py
```

builds the DLL, compiles the Papyrus scripts with Caprica, generates `DualSubs.esp`, and zips everything into
`dist/DualSubtitles_v<ver>.zip`. `--no-build` reuses the last DLL.

Gloss dictionaries, free and offline (a few minutes; needs `deps/argos-models/en_ru` and `ru_en`, unpacked from
the Argos `translate-en_ru-1_9` / `translate-ru_en-1_9` packages). Results go to `data/gloss/`, with a per-word
report in `build/gloss/dict_report_*.tsv`:

```powershell
.\dict.bat
```

Optional paid alternative with Claude: `.\gloss.bat estimate`, then `pilot --yes`, `submit --yes`, `status`,
`collect` (`pilot` and `submit` refuse to run without `--yes`).

## Layout

| Path | What |
|---|---|
| `plugin/` | SKSE plugin (C++23, CommonLibSSE-NG, Address Library): `Strings` (tables), `UI` (menu wrappers), `Book`, `Names`, `Compose`, `Gloss`, `Settings`, `Papyrus` (MCM natives) |
| `papyrus/` | `DualSubs.psc` (native declarations) and `DualSubs_MCM.psc` (SkyUI menu) |
| `tools/make_release.py` | builds and zips the release |
| `tools/make_esp.py`, `tools/esp.py` | writes `DualSubs.esp` (ESL quest hosting the MCM) |
| `tools/make_dict.py`, `dict.bat` | free offline dictionaries: game-text word alignment + Argos Translate |
| `tools/gloss_overrides_*.tsv` | hand-written glosses that win over both |
| `tools/make_mod_tables.py`, `modtables.bat` | translation tables for English-only mods in the load order (Alternate Start, the Unofficial Patch): edited vanilla text gets the official translation through the original record's string ID; new text goes through Argos sentence by sentence. Writes `Data/SKSE/Plugins/DualSubs/mods/<plugin>.english_russian.tsv` in the game, which the DLL loads; `--zip FILE` packs them as a separate mod for Vortex/MO2 instead. Per-user: not shipped (it contains the game's text). Lightly edited lines don't need it: the DLL near-matches them (`Near.cpp`) |
| `tools/check_match.py` | replays the DLL's tag-tolerant matcher on a logged text, offline |
| `tools/make_gloss.py`, `gloss.bat` | optional paid alternative: word lists via Claude Message Batches |
| `tools/bsa.py`, `tools/strings_file.py` | BSA (v105, LZ4) and string-table reader |
| `tools/swf.py`, `tools/as2dis.py`, `tools/extract.py` | inspection helpers (fonts, menu ActionScript) |
| `tools/build_mod.py` | v1 generator (data-only build with merged string tables); kept for the font/zip helpers |
| `deps/CommonLibSSE-NG/` | CommonLib (alandtse fork, `ng` branch) |
| `deps/caprica/` | Caprica Papyrus compiler |
| `deps/skyui-sdk/`, `deps/papyrus-stubs/` | SkyUI script sources and compile-only stubs |
| `deps/pyenv/` | private Python environment (numpy, ctranslate2, sentencepiece; `anthropic` for `gloss.bat`) |
| `deps/argos-models/` | Argos Translate EN->RU and RU->EN models (about 350 MB, build machine only) |
| `deps/ffdec/` | JPEXS Flash decompiler (unused by the build) |

## Getting the build dependencies

These aren't in the repository (size or licence). Put them under `deps/`:

| Folder | Source |
|---|---|
| `deps/CommonLibSSE-NG/` | `git clone --depth 1 -b ng https://github.com/alandtse/CommonLibVR deps/CommonLibSSE-NG` |
| `deps/caprica/` | `Caprica.exe` from https://github.com/Orvid/Caprica/releases (v0.3.0) |
| `deps/skyui-sdk/` | `dist/Data/Scripts/Source/*.psc` from https://github.com/schlangster/skyui |
| `deps/papyrus-stubs/SKI_PlayerLoadGameAlias.psc` | copy it from `deps/skyui-sdk/` |
| `deps/argos-models/en_ru`, `ru_en` | unzip `translate-en_ru-1_9.argosmodel` / `translate-ru_en-1_9.argosmodel` from the Argos Translate package index |
| `deps/pyenv/` | made automatically by `dict.bat`, `modtables.bat` or `gloss.bat` |

## Licence

Copyright (C) 2026 scruffy-the-bear

Dual Language Subtitles is free software: you can redistribute it and/or modify it under the terms of the
GNU General Public License as published by the Free Software Foundation, either version 3 of the License, or
(at your option) any later version. It is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See
[LICENSE.txt](LICENSE.txt) for the full text.

The SKSE plugin is built on [CommonLibSSE-NG](https://github.com/alandtse/CommonLibVR) (GPL-3.0), which is why
the whole mod is GPL-3.0.
