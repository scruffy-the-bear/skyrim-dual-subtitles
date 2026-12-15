#include "Compose.h"

#include "Gloss.h"
#include "Settings.h"
#include "Strings.h"

namespace ds
{
	std::optional<Lines> BuildLines(std::string_view a_game, std::string_view a_second)
	{
		const auto& s = Settings::Get();
		const auto& tr = Translator::Get();
		const auto& gl = Gloss::Get();
		const int   g = tr.GameLang();
		const int   x = tr.SecondLang();
		if (x < 0 || a_second.empty()) {
			return std::nullopt;
		}

		Lines lines;
		lines.game = a_game;
		switch (s.mode) {
		case Mode::kWordForWord:
			if (gl.Has(g, x)) {
				lines.second = gl.Apply(a_game, g, x);
				lines.secondIsLiteral = true;
			} else {
				lines.second = a_second;
			}
			break;
		case Mode::kGloss:
			lines.second = a_second;
			if (gl.Has(x, g)) {
				lines.gloss = gl.Apply(a_second, x, g);
			}
			break;
		default:
			lines.second = a_second;
			break;
		}
		if (lines.second == lines.game) {
			return std::nullopt;
		}
		return lines;
	}

	std::string HtmlEscape(std::string_view a_text)
	{
		std::string out;
		out.reserve(a_text.size() + 16);
		for (std::size_t i = 0; i < a_text.size(); ++i) {
			const char c = a_text[i];
			switch (c) {
			case '&':
				out += "&amp;";
				break;
			case '<':
				out += "&lt;";
				break;
			case '>':
				out += "&gt;";
				break;
			case '\r':
				if (i + 1 < a_text.size() && a_text[i + 1] == '\n') {
					break;  // the \n that follows becomes the <br>
				}
				out += "<br>";
				break;
			case '\n':
				out += "<br>";
				break;
			default:
				out += c;
			}
		}
		return out;
	}

	std::string Join(const Lines& a_lines, Field a_field)
	{
		const auto& s = Settings::Get();
		const bool  fromPlain = a_field == Field::kHtmlFromPlain || a_field == Field::kHtmlParagraphs;
		const bool  html = a_field == Field::kHtml || fromPlain;
		if (a_field == Field::kName || a_field == Field::kNameHtml) {
			const bool  colour = a_field == Field::kNameHtml;
			const auto  game = colour ? HtmlEscape(a_lines.game) : a_lines.game;
			std::string second = colour ? std::format("<font color='{}'>{}</font>", s.color, HtmlEscape(a_lines.second)) : a_lines.second;
			if (!a_lines.gloss.empty() && a_lines.gloss != a_lines.game) {
				second += colour ? std::format(" <font color='{}'>({})</font>", s.glossColor, HtmlEscape(a_lines.gloss)) : " (" + a_lines.gloss + ")";
			}
			return s.translationAbove ? second + " / " + game : game + " / " + second;
		}
		std::vector<std::string> extra;
		if (html) {
			extra.push_back(std::format("<font color='{}'>{}</font>", s.color, HtmlEscape(a_lines.second)));
			if (!a_lines.gloss.empty()) {
				extra.push_back(std::format("<font color='{}'>{}</font>", s.glossColor, HtmlEscape(a_lines.gloss)));
			}
		} else {
			extra.push_back(a_lines.second);
			if (!a_lines.gloss.empty()) {
				extra.push_back(a_lines.gloss);
			}
		}
		const std::string      game = fromPlain ? HtmlEscape(a_lines.game) : a_lines.game;
		const std::string_view sep = a_field == Field::kHtmlParagraphs ? "<br><br>"sv : html ? "<br>"sv : "\n"sv;
		std::string            out;
		if (s.translationAbove) {
			for (auto& e : extra) {
				out += e;
				out += sep;
			}
			out += game;
		} else {
			out = game;
			for (auto& e : extra) {
				out += sep;
				out += e;
			}
		}
		return out;
	}

	std::string Compose(std::string_view a_game, const std::optional<std::string>& a_second, Field a_field)
	{
		const bool escapeGame = a_field == Field::kHtmlFromPlain || a_field == Field::kHtmlParagraphs || a_field == Field::kNameHtml;
		const auto lines = a_second ? BuildLines(a_game, *a_second) : std::nullopt;
		if (lines) {
			return Join(*lines, a_field);
		}
		return escapeGame ? HtmlEscape(a_game) : std::string(a_game);
	}
}
