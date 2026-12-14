#include "Gloss.h"

#include "Settings.h"

namespace ds
{
	std::u32string ToU32(std::string_view a_s)
	{
		std::u32string out;
		out.reserve(a_s.size());
		for (std::size_t i = 0; i < a_s.size();) {
			const auto c = static_cast<unsigned char>(a_s[i]);
			char32_t   cp = c;
			std::size_t n = 1;
			if (c >= 0xF0 && i + 3 < a_s.size()) {
				cp = ((c & 0x07u) << 18) | ((a_s[i + 1] & 0x3Fu) << 12) | ((a_s[i + 2] & 0x3Fu) << 6) | (a_s[i + 3] & 0x3Fu);
				n = 4;
			} else if (c >= 0xE0 && i + 2 < a_s.size()) {
				cp = ((c & 0x0Fu) << 12) | ((a_s[i + 1] & 0x3Fu) << 6) | (a_s[i + 2] & 0x3Fu);
				n = 3;
			} else if (c >= 0xC0 && i + 1 < a_s.size()) {
				cp = ((c & 0x1Fu) << 6) | (a_s[i + 1] & 0x3Fu);
				n = 2;
			}
			out.push_back(cp);
			i += n;
		}
		return out;
	}

	std::string ToU8(std::u32string_view a_s)
	{
		std::string out;
		out.reserve(a_s.size() * 2);
		for (char32_t c : a_s) {
			if (c < 0x80) {
				out.push_back(static_cast<char>(c));
			} else if (c < 0x800) {
				out.push_back(static_cast<char>(0xC0 | (c >> 6)));
				out.push_back(static_cast<char>(0x80 | (c & 0x3F)));
			} else if (c < 0x10000) {
				out.push_back(static_cast<char>(0xE0 | (c >> 12)));
				out.push_back(static_cast<char>(0x80 | ((c >> 6) & 0x3F)));
				out.push_back(static_cast<char>(0x80 | (c & 0x3F)));
			} else {
				out.push_back(static_cast<char>(0xF0 | (c >> 18)));
				out.push_back(static_cast<char>(0x80 | ((c >> 12) & 0x3F)));
				out.push_back(static_cast<char>(0x80 | ((c >> 6) & 0x3F)));
				out.push_back(static_cast<char>(0x80 | (c & 0x3F)));
			}
		}
		return out;
	}

	char32_t LowerChar(char32_t c)
	{
		if (c >= U'A' && c <= U'Z') return c + 32;
		if (c >= 0xC0 && c <= 0xDE && c != 0xD7) return c + 32;           // Latin-1
		if (c >= 0x410 && c <= 0x42F) return c + 32;                      // А-Я
		if (c >= 0x400 && c <= 0x40F) return c + 80;                      // Ѐ-Џ (Ё)
		if (c >= 0x100 && c <= 0x17F && (c % 2) == 0) return c + 1;       // Latin Extended-A (mostly paired)
		return c;
	}

	bool IsWordChar(char32_t c)
	{
		return (c >= U'a' && c <= U'z') || (c >= U'A' && c <= U'Z') || (c >= U'0' && c <= U'9') ||
		       (c >= 0xC0 && c <= 0x24F && c != 0xD7 && c != 0xF7) || (c >= 0x400 && c <= 0x4FF) ||
		       c == U'\'' || c == 0x2019 || c == U'-';
	}

	Gloss& Gloss::Get()
	{
		static Gloss g;
		return g;
	}

	void Gloss::Load()
	{
		dicts_.clear();
		const std::filesystem::path dir{ "Data/SKSE/Plugins/DualSubs" };
		std::error_code             ec;
		if (!std::filesystem::exists(dir, ec)) {
			logger::info("No gloss folder ({}); word-by-word modes fall back to the full translation", dir.string());
			return;
		}
		for (int from = 0; from < kLangCount; ++from) {
			for (int to = 0; to < kLangCount; ++to) {
				if (from == to) {
					continue;
				}
				const auto path = dir / std::format("gloss_{}_{}.tsv", kLangFiles[from], kLangFiles[to]);
				std::ifstream in(path, std::ios::binary);
				if (!in) {
					continue;
				}
				Dict        dict;
				std::string line;
				while (std::getline(in, line)) {
					if (!line.empty() && line.back() == '\r') {
						line.pop_back();
					}
					const auto tab = line.find('\t');
					if (tab == std::string::npos || tab == 0 || tab + 1 >= line.size()) {
						continue;
					}
					dict.emplace(line.substr(0, tab), line.substr(tab + 1));
				}
				logger::info("Gloss {} -> {}: {} words", kLangFiles[from], kLangFiles[to], dict.size());
				dicts_.emplace(std::make_pair(from, to), std::move(dict));
			}
		}
	}

	bool Gloss::Has(int a_from, int a_to) const
	{
		return dicts_.contains({ a_from, a_to });
	}

	std::string Gloss::Apply(std::string_view a_text, int a_from, int a_to) const
	{
		const auto it = dicts_.find({ a_from, a_to });
		if (it == dicts_.end()) {
			return std::string(a_text);
		}
		const auto&    dict = it->second;
		const auto     text = ToU32(a_text);
		std::u32string out;
		out.reserve(text.size() * 2);
		std::size_t i = 0;
		while (i < text.size()) {
			const char32_t c = text[i];
			if (c == U'<' || c == U'[') {  // keep HTML / replacement tags and [pagebreak] untouched
				const auto gt = text.find(c == U'<' ? U'>' : U']', i);
				const auto end = gt == std::u32string::npos ? text.size() : gt + 1;
				out.append(text, i, end - i);
				i = end;
				continue;
			}
			if (!IsWordChar(c) || c == U'\'' || c == U'-' || c == 0x2019) {
				out.push_back(c);
				++i;
				continue;
			}
			std::size_t j = i;
			while (j < text.size() && IsWordChar(text[j])) {
				++j;
			}
			// Don't let a word end on an apostrophe or hyphen.
			while (j > i + 1 && (text[j - 1] == U'\'' || text[j - 1] == U'-' || text[j - 1] == 0x2019)) {
				--j;
			}
			std::u32string word(text, i, j - i);
			std::u32string lower = word;
			for (auto& ch : lower) {
				ch = LowerChar(ch);
			}
			const auto found = dict.find(ToU8(lower));
			if (found == dict.end()) {
				out += word;
			} else if (found->second == "-") {
				// No equivalent in the other language (articles, particles): drop the word
				// and the space after it.
				i = j;
				if (i < text.size() && text[i] == U' ' && (out.empty() || out.back() == U' ' || out.back() == U'\n')) {
					++i;
				}
				continue;
			} else {
				auto gloss = ToU32(found->second);
				// English "I" / "I'm" is capitalised mid-sentence; its gloss shouldn't be.
				const bool englishI = word[0] == U'I' && (word.size() == 1 || word[1] == U'\'' || word[1] == 0x2019);
				std::size_t k = out.size();
				while (k > 0 && out[k - 1] == U' ') {
					--k;
				}
				const bool sentenceStart = k == 0 || std::u32string_view(U".!?:…\"«—-\n").find(out[k - 1]) != std::u32string_view::npos;
				const bool capital = LowerChar(word[0]) != word[0] && (!englishI || sentenceStart);
				if (capital && !gloss.empty() && gloss[0] < 0x80 && gloss[0] >= U'a' && gloss[0] <= U'z') {
					gloss[0] -= 32;
				} else if (capital && !gloss.empty() && gloss[0] >= 0x430 && gloss[0] <= 0x44F) {
					gloss[0] -= 32;
				}
				out += gloss;
			}
			i = j;
		}
		return ToU8(out);
	}
}
