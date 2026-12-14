#pragma once

namespace ds
{
	// Word-by-word dictionaries: Data/SKSE/Plugins/DualSubs/gloss_<from>_<to>.tsv
	// One "word<TAB>gloss" per line, word in lower case. Generated offline.
	class Gloss
	{
	public:
		static Gloss& Get();

		void Load();
		[[nodiscard]] bool Has(int a_from, int a_to) const;

		// Replaces every word it knows, keeps punctuation, HTML tags and unknown words.
		[[nodiscard]] std::string Apply(std::string_view a_text, int a_from, int a_to) const;

	private:
		using Dict = std::unordered_map<std::string, std::string>;
		std::map<std::pair<int, int>, Dict> dicts_;
	};

	// UTF-8 helpers shared with the book layout.
	std::u32string ToU32(std::string_view a_s);
	std::string    ToU8(std::u32string_view a_s);
	char32_t       LowerChar(char32_t c);
	bool           IsWordChar(char32_t c);
}
