#pragma once

namespace ds::iface
{
	// Menu text that goes through the game's interface translation files ("$QUICKSAVE" ->
	// "QUICKSAVE"): adds the second language to every entry, or puts the originals back when
	// "Menus & character creation" is off. Call on the main thread; safe to call repeatedly.
	void Apply();

	// Re-applies if the game has added entries since the last Apply (plugin translation files).
	void Refresh();
}
