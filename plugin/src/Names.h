#pragma once

namespace ds::names
{
	// Gives every named form (items, characters, places, quests, spells...) and every
	// quest objective a two-language name, or puts the original back for categories
	// that are switched off. Call on the main thread; safe to call repeatedly.
	void Apply();

	// Puts back the player's own name if a save from version 2.0.0 stored it with a translation.
	void RepairPlayerName();
}
