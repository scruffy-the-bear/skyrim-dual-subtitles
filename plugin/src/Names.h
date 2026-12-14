#pragma once

namespace ds::names
{
	// Gives every named form (items, characters, places, quests, spells...) and every
	// quest objective a two-language name, or puts the original back for categories
	// that are switched off. Call on the main thread; safe to call repeatedly.
	void Apply();
}
