#include "Book.h"

#include "Compose.h"
#include "Settings.h"
#include "Strings.h"

namespace ds::book
{
	namespace
	{
		constexpr std::string_view kPageBreak = "[pagebreak]";

		struct Tag
		{
			std::string name;  // lower case, e.g. "p", "font"
			std::string text;  // the full opening tag
		};

		struct Unit
		{
			std::string open;   // opening tags active where the unit starts
			std::string body;   // original text of the paragraph
			std::string close;  // closing tags for what's still open where it ends
			std::size_t chars{ 0 };
		};
		using Section = std::vector<Unit>;

		std::string OpenOf(const std::vector<Tag>& a_stack)
		{
			std::string s;
			for (auto& t : a_stack) {
				s += t.text;
			}
			return s;
		}

		std::string CloseOf(const std::vector<Tag>& a_stack)
		{
			std::string s;
			for (auto it = a_stack.rbegin(); it != a_stack.rend(); ++it) {
				s += "</" + it->name + ">";
			}
			return s;
		}

		std::string TagName(std::string_view a_tag)  // a_tag without < >
		{
			std::size_t i = a_tag.starts_with('/') ? 1 : 0;
			std::string n;
			while (i < a_tag.size() && std::isalpha(static_cast<unsigned char>(a_tag[i]))) {
				n += static_cast<char>(std::tolower(static_cast<unsigned char>(a_tag[i++])));
			}
			return n;
		}

		bool IsContainer(std::string_view a_name)
		{
			return a_name == "p" || a_name == "font" || a_name == "b" || a_name == "i" || a_name == "u" || a_name == "textformat";
		}

		// Splits book HTML into sections (at [pagebreak]) and paragraphs (at blank lines),
		// remembering which tags are open at each paragraph boundary.
		std::vector<Section> Parse(std::string_view a_text)
		{
			std::vector<Section> sections(1);
			std::vector<Tag>     stack;
			Unit                 cur;
			cur.open = OpenOf(stack);

			auto finishUnit = [&]() {
				const bool blank = std::ranges::all_of(cur.body, [](char c) { return std::isspace(static_cast<unsigned char>(c)); });
				cur.close = CloseOf(stack);
				if (!blank) {
					sections.back().push_back(std::move(cur));
				}
				cur = Unit{};
				cur.open = OpenOf(stack);
			};

			std::size_t i = 0;
			while (i < a_text.size()) {
				const char c = a_text[i];
				if (c == '[' && a_text.substr(i).starts_with(kPageBreak)) {
					finishUnit();
					if (!sections.back().empty()) {
						sections.emplace_back();
					}
					i += kPageBreak.size();
					continue;
				}
				if (c == '\n' || c == '\r') {
					// blank line = paragraph boundary
					std::size_t j = i;
					int         newlines = 0;
					while (j < a_text.size() && (a_text[j] == '\n' || a_text[j] == '\r' || a_text[j] == ' ' || a_text[j] == '\t')) {
						newlines += a_text[j] == '\n';
						++j;
					}
					if (newlines >= 2) {
						finishUnit();
						i = j;
						continue;
					}
					cur.body.append(a_text.substr(i, j - i));
					i = j;
					continue;
				}
				if (c == '<') {
					const auto gt = a_text.find('>', i);
					if (gt != std::string_view::npos) {
						const auto tag = a_text.substr(i, gt - i + 1);
						const auto inner = tag.substr(1, tag.size() - 2);
						const auto name = TagName(inner);
						if (IsContainer(name)) {
							if (inner.starts_with('/')) {
								for (auto it = stack.rbegin(); it != stack.rend(); ++it) {
									if (it->name == name) {
										stack.erase(std::next(it).base());
										break;
									}
								}
							} else {
								stack.push_back({ name, std::string(tag) });
							}
						}
						cur.body.append(tag);
						i = gt + 1;
						continue;
					}
				}
				cur.body.push_back(c);
				if ((static_cast<unsigned char>(c) & 0xC0) != 0x80) {
					++cur.chars;
				}
				++i;
			}
			finishUnit();
			std::erase_if(sections, [](const Section& s) { return s.empty(); });
			return sections;
		}

		std::string Chunk(const Section& a_units, std::size_t a_from, std::size_t a_to)
		{
			if (a_from >= a_to) {
				return {};
			}
			std::string s = a_units[a_from].open;
			for (std::size_t k = a_from; k < a_to; ++k) {
				if (k > a_from) {
					s += "\r\n\r\n";
				}
				s += a_units[k].body;
			}
			s += a_units[a_to - 1].close;
			return s;
		}

		// Splits a too-long paragraph into `n` pieces at sentence ends.
		std::vector<Unit> SplitUnit(const Unit& a_unit, std::size_t a_n)
		{
			std::vector<std::size_t> cuts;  // byte offsets right after a sentence end
			const auto&              b = a_unit.body;
			for (std::size_t i = 0; i + 1 < b.size(); ++i) {
				if ((b[i] == '.' || b[i] == '!' || b[i] == '?' || b[i] == ';') && b[i + 1] == ' ') {
					cuts.push_back(i + 1);
				}
			}
			std::vector<Unit> out;
			if (cuts.empty() || a_n < 2) {
				out.push_back(a_unit);
				return out;
			}
			std::size_t start = 0;
			for (std::size_t piece = 1; piece < a_n; ++piece) {
				const auto target = b.size() * piece / a_n;
				const auto best = *std::ranges::min_element(cuts, {}, [&](std::size_t c) { return c > target ? c - target : target - c; });
				if (best <= start) {
					continue;
				}
				Unit u{ a_unit.open, b.substr(start, best - start), a_unit.close, 0 };
				u.chars = u.body.size();
				out.push_back(std::move(u));
				start = best + 1;
			}
			Unit last{ a_unit.open, b.substr(start), a_unit.close, 0 };
			last.chars = last.body.size();
			out.push_back(std::move(last));
			return out;
		}

		class Measurer
		{
		public:
			explicit Measurer(RE::GFxValue* a_menu)
			{
				if (!a_menu || !a_menu->GetMember("ReferenceTextField", &field_) || !field_.IsObject()) {
					return;
				}
				RE::GFxValue h;
				if (a_menu->GetMember("iMaxPageHeight", &h) && h.IsNumber()) {
					maxHeight_ = h.GetNumber();
				}
				RE::GFxValue top;
				top.SetString("top");
				field_.SetMember("verticalAutoSize", top);
				ok_ = maxHeight_ > 50.0;
			}

			[[nodiscard]] bool Ok() const { return ok_; }

			bool Fits(const std::string& a_html)
			{
				if (a_html.empty()) {
					return true;
				}
				std::array<RE::GFxValue, 2> args;
				args[0].SetString(a_html.c_str());
				args[1].SetBoolean(true);
				field_.Invoke("SetText", nullptr, args.data(), args.size());
				RE::GFxValue h;
				if (!field_.GetMember("textHeight", &h) || !h.IsNumber()) {
					return true;
				}
				return h.GetNumber() + 8.0 <= maxHeight_;  // small margin for the last line's leading
			}

		private:
			RE::GFxValue field_;
			double       maxHeight_{ 0.0 };
			bool         ok_{ false };
		};

		// Maps a paragraph boundary on the left to the closest one on the right by text share.
		std::size_t MapBoundary(const Section& a_l, const Section& a_r, std::size_t a_i)
		{
			if (a_l.size() == a_r.size()) {
				return a_i;
			}
			if (a_i >= a_l.size()) {
				return a_r.size();
			}
			double totalL = 0, totalR = 0;
			for (auto& u : a_l) totalL += static_cast<double>(u.chars);
			for (auto& u : a_r) totalR += static_cast<double>(u.chars);
			double before = 0;
			for (std::size_t k = 0; k < a_i; ++k) before += static_cast<double>(a_l[k].chars);
			const double share = totalL > 0 ? before / totalL : 0;
			std::size_t  best = 0;
			double       bestDiff = 2.0, acc = 0;
			for (std::size_t j = 0; j <= a_r.size(); ++j) {
				const double diff = std::abs((totalR > 0 ? acc / totalR : 0) - share);
				if (diff < bestDiff) {
					bestDiff = diff;
					best = j;
				}
				if (j < a_r.size()) acc += static_cast<double>(a_r[j].chars);
			}
			return best;
		}

		void PaginatePair(Section a_l, Section a_r, Measurer& a_m, std::string& a_out)
		{
			std::size_t i = 0, j = 0;
			int         guard = 0;
			while ((i < a_l.size() || j < a_r.size()) && guard++ < 2000) {
				std::size_t i2 = (std::min)(i + 1, a_l.size());
				std::size_t j2 = i2 >= a_l.size() ? a_r.size() : (std::max)(j, MapBoundary(a_l, a_r, i2));
				if (j2 == j && j < a_r.size() && i2 == a_l.size()) {
					j2 = a_r.size();
				}
				// A single paragraph that overflows a page: split it at sentence ends.
				const bool lFits = a_m.Fits(Chunk(a_l, i, i2));
				const bool rFits = a_m.Fits(Chunk(a_r, j, j2));
				if ((!lFits || !rFits) && i2 == i + 1 && j2 <= j + 1) {
					// Split both sides' paragraph in two so the pages stay aligned, then retry.
					auto splitAt = [](Section& a_sec, std::size_t a_idx) {
						if (a_idx >= a_sec.size() || a_sec[a_idx].body.size() < 120) {
							return false;
						}
						auto parts = SplitUnit(a_sec[a_idx], 2);
						if (parts.size() < 2) {
							return false;
						}
						a_sec.erase(a_sec.begin() + static_cast<std::ptrdiff_t>(a_idx));
						a_sec.insert(a_sec.begin() + static_cast<std::ptrdiff_t>(a_idx), parts.begin(), parts.end());
						return true;
					};
					const bool lSplit = splitAt(a_l, i);
					const bool rSplit = splitAt(a_r, j);
					if (lSplit || rSplit) {
						continue;
					}
					// A single sentence longer than a page: let the book flow it over.
				}
				// Grow the spread while both pages still fit.
				while (i2 < a_l.size()) {
					const std::size_t i3 = i2 + 1;
					const std::size_t j3 = i3 >= a_l.size() ? a_r.size() : (std::max)(j2, MapBoundary(a_l, a_r, i3));
					if (!a_m.Fits(Chunk(a_l, i, i3)) || !a_m.Fits(Chunk(a_r, j, j3))) {
						break;
					}
					i2 = i3;
					j2 = j3;
				}
				a_out += Chunk(a_l, i, i2);
				a_out += "\r\n[pagebreak]\r\n";
				a_out += Chunk(a_r, j, j2);
				a_out += "\r\n[pagebreak]\r\n";
				i = i2;
				j = j2;
			}
		}
	}

	std::optional<std::string> Layout(RE::GFxValue* a_bookMenu, std::string_view a_text, bool a_isNote)
	{
		const auto found = Translator::Get().Lookup(Kind::kDLStrings, a_text);
		if (!found.second) {
			return std::nullopt;
		}
		const auto lines = BuildLines(found.game, *found.second);
		if (!lines) {
			return std::nullopt;
		}
		// Gloss mode: foreign text on the left, its word-by-word meaning on the right.
		// Gloss of the game line: game text on the left, its word-by-word rendering on the right.
		const bool  glossTranslation = !lines->gloss.empty() && !Settings::Get().glossOfGame;
		std::string left = glossTranslation ? lines->second : lines->game;
		std::string right = lines->gloss.empty() ? lines->second : lines->gloss;
		if (Settings::Get().translationAbove) {
			std::swap(left, right);
		}
		if (a_isNote) {
			return left + "\r\n\r\n<p align='center'>~</p>\r\n\r\n" + right;
		}

		Measurer m(a_bookMenu);
		if (!m.Ok()) {
			logger::warn("Book menu layout fields not found; showing texts one after the other");
			return left + "\r\n[pagebreak]\r\n" + right;
		}
		auto ls = Parse(left);
		auto rs = Parse(right);
		std::string out;
		if (ls.size() == rs.size()) {
			for (std::size_t s = 0; s < ls.size(); ++s) {
				PaginatePair(std::move(ls[s]), std::move(rs[s]), m, out);
			}
		} else {
			Section l, r;
			for (auto& s : ls) l.insert(l.end(), s.begin(), s.end());
			for (auto& s : rs) r.insert(r.end(), s.begin(), s.end());
			PaginatePair(std::move(l), std::move(r), m, out);
		}
		return out;
	}
}
