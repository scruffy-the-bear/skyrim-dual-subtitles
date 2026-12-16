#pragma once

namespace ds
{
	inline constexpr std::array<std::string_view, 9> kLangFiles{
		"english", "french", "german", "italian", "spanish", "polish", "russian", "japanese", "chinese"
	};
	inline constexpr std::array<std::string_view, 9> kLangNames{
		"English", "French", "German", "Italian", "Spanish", "Polish", "Russian", "Japanese", "Chinese"
	};
	inline constexpr int kLangCount = static_cast<int>(kLangFiles.size());

	int LangFromFileName(std::string_view a_name);  // -1 if unknown

	enum class Mode : int
	{
		kGrammatical = 0,  // official translation
		kGloss = 1,        // official translation + word-by-word meaning of it
		kWordForWord = 2,  // game-language line rendered word by word in the second language
		kCount
	};

	enum Category : int
	{
		kSubtitles,
		kTopics,
		kItems,
		kCharacters,
		kPlaces,
		kBooks,
		kLoading,
		kMessages,
		kQuests,
		kMagic,
		kInterface,
		kCategoryCount
	};
	inline constexpr std::array<std::string_view, kCategoryCount> kCategoryNames{
		"Subtitles", "Dialogue options", "Items & objects", "Character names", "Places",
		"Books & notes", "Loading screens", "Messages & popups", "Quests", "Magic, perks & skills",
		"Menus & character creation"
	};

	struct Settings
	{
		int                                 secondLang{ -1 };  // -1 = automatic (Russian, or English when playing in Russian)
		Mode                                mode{ Mode::kGrammatical };
		bool                                translationAbove{ false };
		bool                                glossOfGame{ false };  // Gloss style: gloss the game line (in the second language) instead of the translation
		int                                 pauseKey{ 0x25 };      // DirectInput scan code; K. 0 = off
		bool                                detailedLog{ false };  // log every text the menus send, for bug reports
		std::array<bool, kCategoryCount>    categories{};
		std::string                         color{ "#D8C9A3" };
		std::string                         glossColor{ "#9FC3D8" };

		Settings() { categories.fill(true); }

		static Settings& Get();
		void             Load();
		void             Save() const;

		[[nodiscard]] bool On(Category a_cat) const { return categories[a_cat]; }
	};
}
