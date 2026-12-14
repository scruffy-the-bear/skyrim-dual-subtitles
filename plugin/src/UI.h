#pragma once

namespace ds::ui
{
	// Wraps the ActionScript functions the engine calls to show text (subtitles,
	// dialogue options, books, loading screens, message boxes) so each piece of
	// text can be shown in two languages. Works at the Scaleform level, so it does
	// not depend on engine function addresses.
	void Install();
}
