DUAL LANGUAGE SUBTITLES                                      v2.1.0
Skyrim Special Edition / Anniversary Edition
====================================================================

Shows the game's text in two languages at once, for learning a language
while you play:

  * spoken subtitles and the dialogue window
  * your dialogue choices
  * item, character, place, spell, perk and quest names (inventory,
    crafting, enchanting, alchemy, the map, and the crosshair prompt
    "Take Iron Sword / Железный меч")
  * quest objectives
  * books: left page in one language, right page in the other
  * notes and letters: both texts, one after the other
  * loading screen tips and message boxes

The first language is the one the game runs in. The second is any other
language the game ships with. To play in Russian with English as the
helper, switch the game to Russian in Steam (right-click the game >
Properties > General > Language) and pick English as the second
language in the menu.


TRANSLATION STYLES (in the menu)
--------------------------------
  Grammatically correct   the official translation, as written by the
                          translators
  Gloss foreign line      the official translation, plus a word-by-word
                          meaning of it in your game language
  Word for word           your game-language line, with each word swapped
                          for its equivalent in the second language

The word-by-word styles use word lists for English <-> Russian, learned
from the game's own paired English and Russian text, with the offline
Argos Translate models (trained on OPUS data) filling in the rest. Being
word by word, they are rough by nature. Other language pairs fall back
to the official translation.


REQUIREMENTS
------------
  * Skyrim SE / AE, game version 1.6 or 1.7 (built and tested on 1.7.104)
  * SKSE64 for your game version
  * Address Library for SKSE Plugins
  * SkyUI, for the settings menu. Without SkyUI the mod still works; change
    settings in Data\SKSE\Plugins\DualSubs.ini instead.

If you installed version 1.x (no SKSE, loose Strings files), remove it
first.


INSTALL
-------
Mod Organizer 2 / Vortex:
  Install the zip like any other mod and enable it. DualSubs.esp is
  flagged as light (ESL), so it does not use a load-order slot.

Manual:
  Extract the zip into   ...\Skyrim Special Edition\Data\
  and enable DualSubs.esp in the game's Creations / load order menu.

Then turn subtitles on in the game:
  Settings > Display > Dialogue Subtitles = ON
                     > General Subtitles  = ON   (NPC chatter around you)

Settings: Esc > Mod Configuration > Dual Subtitles.


GOOD TO KNOW
------------
* No game text is copied into this mod. It reads both languages' text
  from your own game files while the game runs.
* Mods without a translation (Alternate Start, the Unofficial Patch...)
  show their own text in one language only. modtables.bat from the
  source package builds tables for the mods in your load order: edited
  Bethesda lines get the official translation, new text an offline
  machine translation. With them, a Russian game also shows Russian
  instead of the mods' leftover English, with the English underneath.
* Menus & character creation: the pause menu, tabs, buttons and race
  descriptions in both languages. Long words can make some tab headers
  tight; turn the category off in the menu if that bothers you.
* Your character's own name is never changed. Saves made with 2.0.0,
  which renamed the character "Prisoner / Пленник", are fixed on load.
* Paid Anniversary Edition Creations are covered when their own files
  include the second language.
* Changing the second language or turning a category off applies straight
  away. Text already on screen updates the next time it is shown.
* The UI uses the game's own Cyrillic version of its font, which also
  covers French, German, Italian, Spanish and most of Polish. Japanese and
  Chinese are not supported as the second language.
* Conflicts: other mods that replace Interface\fontconfig.txt (font mods).
  If a font mod wins, its font needs the second language's letters, or
  that line shows blank.
* Log file: Documents\My Games\Skyrim Special Edition\SKSE\DualSubs.log


UNINSTALL
---------
Disable or remove it in your mod manager. Names are changed in memory
only, never in your saves. Like any mod with a menu, it leaves a small
unused script record in saves made while it was installed; that is
harmless.


LICENCE
-------
Dual Language Subtitles
Copyright (C) 2026 scruffy-the-bear

This program is free software: you can redistribute it and/or modify it
under the terms of the GNU General Public License as published by the
Free Software Foundation, either version 3 of the License, or (at your
option) any later version.

This program is distributed in the hope that it will be useful, but
WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU General
Public License for more details.

You should have received a copy of the GNU General Public License along
with this program in LICENSE.txt. If not, see
<https://www.gnu.org/licenses/>.

Source code: https://github.com/scruffy-the-bear/skyrim-dual-subtitles

Built with CommonLibSSE-NG (GPL-3.0), spdlog (MIT) and xbyak (BSD).
The word lists were made with Argos Translate models (MIT), trained on
OPUS data.
