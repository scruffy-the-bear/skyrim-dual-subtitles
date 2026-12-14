#pragma once

namespace ds::book
{
	// Rewrites the text given to BookMenu.SetBookText.
	// Books: left page = one language, right page = the other, re-paginated so each
	// spread shows the same passage. Notes (single page): both texts one after the other.
	std::optional<std::string> Layout(RE::GFxValue* a_bookMenu, std::string_view a_text, bool a_isNote);
}
