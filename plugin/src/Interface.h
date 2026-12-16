#pragma once

namespace ds::iface
{
	// Menu text that goes through the game's interface translation files ("$QUICKSAVE" ->
	// "QUICKSAVE"): adds the second language to every entry, or puts the originals back when
	// "Menus & character creation" is off. Call on the main thread; safe to call repeatedly.
	void Apply();

	// Re-applies if the game has added entries since the last Apply (plugin translation files).
	void Refresh();

	// The second-language text of a menu string, found by its game-language text ("ОК" -> "Ok").
	std::optional<std::string> TranslateText(std::string_view a_game);

	// Empty when the installed UI font can show both languages; otherwise what is wrong and how
	// to fix it. The Cyrillic font draws accented Latin letters as Cyrillic ones (é as й).
	std::string FontAdvice(int a_gameLang, int a_secondLang);
}
