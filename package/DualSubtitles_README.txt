DUAL LANGUAGE SUBTITLES                                      v2.2.1
Skyrim Special Edition / Anniversary Edition
====================================================================

Shows the game's text in two languages at once, for learning a language
while you play:

  * spoken subtitles and the dialogue window
  * your dialogue choices (the highlighted one shows its translation,
    so the list stays as long as in the plain game)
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
  Gloss foreign line      the official translation, plus a third line
                          spelling out one of the lines word by word
                          ("Gloss line explains" in the menu): the
                          translation, in your game language (default),
                          or the game line, in the second language
  Word for word           your game-language line, with each word swapped
                          for its equivalent in the second language

PAUSE TO READ
-------------
Press K (change it in the menu) to freeze the game, like the console's
"tfc 1", with the subtitles and the conversation window still on
screen. Press it again to continue. It does nothing while a menu that
already pauses the game is open.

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
  Install the zip like any other mod. The installer asks which two
  languages you will use, to pick the right font:
    English and Russian ............ the game's Cyrillic font
    English, French, German,
    Italian or Spanish ............. the game's own font (nothing added)
    Polish ......................... the game's Polish font
  Then enable it. DualSubs.esp is flagged as light (ESL), so it does
  not use a load-order slot. If you change languages later, reinstall
  and choose again; the mod's menu shows "Font: Needs changing" when the
  font doesn't suit your languages.

Manual:
  Copy the contents of the zip's Core folder into
  ...\Skyrim Special Edition\Data\ . For English and Russian also copy
  Fonts\Cyrillic's contents there; for Polish, Fonts\Polish's. Enable
  DualSubs.esp in the game's Creations / load order menu.

Then turn subtitles on in the game:
  Settings > Display > Dialogue Subtitles = ON
                     > General Subtitles  = ON   (NPC chatter around you)

Settings: Esc > Mod Configuration > Dual Subtitles.


GOOD TO KNOW
------------
* No game text is copied into this mod. It reads both languages' text
  from your own game files while the game runs.
* Lines another mod lightly edited (the Unofficial Patch's typo fixes)
  are recognised as the original line and get its official translation.
  Text a mod adds itself (Alternate Start) has no translation to show.
  modtables.bat in the source code builds machine translations for the
  mods in your load order; with them a Russian game also shows Russian
  instead of those mods' English, with the English underneath.
* Menus & character creation: the pause menu, tabs, buttons and race
  descriptions in both languages. Long words can make some tab headers
  tight; turn the category off in the menu if that bothers you.
* Your character's own name is never changed. Saves made with 2.0.0,
  which renamed the character "Prisoner / Пленник", are fixed on load.
* Paid Anniversary Edition Creations are covered when their own files
  include the second language.
* Changing the second language or turning a category off applies straight
  away. Text already on screen updates the next time it is shown.
* Fonts: no font in the game has both Cyrillic and accented Latin
  letters. The Cyrillic one draws é, è, ñ, ü as Cyrillic letters (é as
  й), so Russian pairs best with English. Japanese and Chinese are not
  supported as the second language.
* Conflicts: other mods that replace Interface\fontconfig.txt (font mods).
  If a font mod wins, its font needs the second language's letters, or
  that line shows blank.
* Log file: Documents\My Games\Skyrim Special Edition\SKSE\DualSubs.log
  For a bug report, turn on Troubleshooting > Detailed log in the menu,
  repeat the problem, and attach the log.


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
