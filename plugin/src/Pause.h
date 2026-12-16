#pragma once

namespace ds::pause
{
	// The "pause to read" key: freezes the world like the console's "tfc 1" does, without the
	// console in front, so subtitles and the dialogue window stay readable. Press again to resume.
	void Install();

	// Unfreezes if the key froze the game (on loading a save).
	void Reset();
}
