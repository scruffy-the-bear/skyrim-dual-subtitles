#pragma once

namespace ds
{
	// How the target text field renders what we give it.
	enum class Field
	{
		kHtml,           // htmlText, and the game line is already HTML (HUD subtitles)
		kHtmlFromPlain,  // htmlText, but the game line arrived as plain text: escape it first
		kHtmlParagraphs, // the same, with a blank line before the translation (long descriptions)
		kHtmlBoth,       // htmlText, and both lines are HTML already (item effects with styled numbers)
		kPlain,          // text: lines joined with a newline, no markup
		kName,           // a single-line name: "Iron Sword / Железный меч"
		kNameHtml,       // the same, as HTML with the translation coloured
	};

	// Escapes &, <, > for htmlText and turns line breaks into <br>.
	std::string HtmlEscape(std::string_view a_text);

	// The lines to show for one piece of text, before joining.
	struct Lines
	{
		std::string game;                    // the game-language line, as given
		std::string second;                  // official translation or word-for-word rendering
		std::string gloss;                   // word-by-word meaning of `second` (Gloss mode only)
		bool        secondIsLiteral{ false };  // `second` came from the dictionary, not the translation
	};

	// Builds the lines for the current mode. Returns nullopt when there's nothing to add.
	std::optional<Lines> BuildLines(std::string_view a_game, std::string_view a_second);

	// Joins the lines for a field type, honouring colour and "translation above".
	std::string Join(const Lines& a_lines, Field a_field);

	// Shortcut: BuildLines + Join, or the original text when nothing applies.
	std::string Compose(std::string_view a_game, const std::optional<std::string>& a_second, Field a_field);
}
