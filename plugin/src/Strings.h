#pragma once

#include "Near.h"

namespace ds
{
	// Which localized string table a text lives in.
	enum class Kind : int
	{
		kStrings = 0,    // names, dialogue options, objectives, short UI text
		kDLStrings = 1,  // book text, descriptions, loading screens, message bodies
		kILStrings = 2,  // spoken dialogue
		kCount
	};

	// Reads a file from Data, loose or in any loaded archive; nullptr if it doesn't exist.
	std::unique_ptr<std::string> ReadDataFile(const std::string& a_path);

	// A piece of text as it should be shown: `game` is the game-language line (corrected when a mod
	// left it in the second language), `second` the translation, if there is one.
	struct Found
	{
		std::string                game;
		std::optional<std::string> second;
	};

	// Maps text in the game's language to the same entry in the second language.
	// Both languages come straight from the game's own string tables (same IDs).
	class Translator
	{
	public:
		static Translator& Get();

		// Loads every localized plugin's tables for both languages. Safe to call again
		// after the second language changes.
		void Load(int a_gameLang, int a_secondLang);

		// Exact match first, then tolerant of text-replacement tags (<Alias=...>, <mag>...).
		[[nodiscard]] std::optional<std::string> Translate(Kind a_kind, std::string_view a_text) const;
		[[nodiscard]] std::optional<std::string> TranslateAny(std::string_view a_text) const;

		// Text that is in the second language because a mod isn't translated (the Unofficial Patch's
		// English names in a Russian game): the game-language text it stands for.
		[[nodiscard]] std::optional<std::string> Fix(Kind a_kind, std::string_view a_text) const;

		// Translate, or else Fix: what to show for a text the game displays.
		[[nodiscard]] Found Lookup(Kind a_kind, std::string_view a_text) const;
		[[nodiscard]] Found LookupAny(std::string_view a_text) const;

		[[nodiscard]] int         GameLang() const { return gameLang_; }
		[[nodiscard]] int         SecondLang() const { return secondLang_; }
		[[nodiscard]] std::size_t Count() const;
		[[nodiscard]] bool        Ready() const { return ready_; }

	private:
		struct Tagged
		{
			std::vector<std::string_view> lits;  // literal text around the tags (tags.size() + 1)
			std::vector<std::string_view> tags;  // tag bodies, without < >
			std::string_view              target;
		};

		struct Table
		{
			std::unordered_map<std::string_view, std::string_view> exact;
			std::vector<Tagged>                                    tagged;
			std::unordered_map<std::string_view, std::string_view> fix;  // second language -> game language
			std::vector<Tagged>                                    fixTagged;
			NearIndex                                              similar;     // lightly edited lines -> exact
			NearIndex                                              similarFix;  // the same for fix
		};

		using NameMap = std::unordered_map<std::string_view, std::string_view>;
		std::optional<std::string> MatchTagged(const std::vector<Tagged>& a_patterns, std::string_view a_text, const NameMap* a_names) const;
		static bool                AddFix(Table& a_table, std::string_view a_second, std::string_view a_game);
		std::size_t                LoadModTables();  // caller holds lock_

		std::vector<std::unique_ptr<std::string>> buffers_;  // raw file bytes; the maps point into these
		std::array<Table, static_cast<int>(Kind::kCount)> tables_;
		int                                               gameLang_{ 0 };
		int                                               secondLang_{ -1 };
		bool                                              ready_{ false };
		mutable std::shared_mutex                         lock_;
	};
}
