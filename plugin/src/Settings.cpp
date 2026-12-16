#include "Settings.h"

namespace ds
{
	namespace
	{
		constexpr auto kPath = "Data/SKSE/Plugins/DualSubs.ini"sv;

		std::string Trim(std::string_view a_s)
		{
			const auto b = a_s.find_first_not_of(" \t\r\n");
			if (b == std::string_view::npos) {
				return {};
			}
			const auto e = a_s.find_last_not_of(" \t\r\n");
			return std::string(a_s.substr(b, e - b + 1));
		}

		bool IsHexColor(std::string_view a_s)
		{
			return a_s.size() == 7 && a_s[0] == '#' &&
			       std::all_of(a_s.begin() + 1, a_s.end(), [](char c) { return std::isxdigit(static_cast<unsigned char>(c)) != 0; });
		}
	}

	int LangFromFileName(std::string_view a_name)
	{
		std::string lower(a_name);
		std::ranges::transform(lower, lower.begin(), [](char c) { return static_cast<char>(std::tolower(static_cast<unsigned char>(c))); });
		for (int i = 0; i < kLangCount; ++i) {
			if (kLangFiles[i] == lower) {
				return i;
			}
		}
		return -1;
	}

	Settings& Settings::Get()
	{
		static Settings s;
		return s;
	}

	void Settings::Load()
	{
		std::ifstream in{ std::string(kPath) };
		if (!in) {
			logger::info("No {} yet, using defaults", kPath);
			return;
		}
		std::string line;
		while (std::getline(in, line)) {
			const auto eq = line.find('=');
			if (eq == std::string::npos || line.starts_with(';') || line.starts_with('[')) {
				continue;
			}
			const auto key = Trim(std::string_view(line).substr(0, eq));
			auto rest = std::string_view(line).substr(eq + 1);
			if (const auto semi = rest.find(';'); semi != std::string_view::npos) {
				rest = rest.substr(0, semi);  // inline comment
			}
			const auto val = Trim(rest);
			try {
				if (key == "SecondLanguage") {
					secondLang = val == "auto" ? -1 : LangFromFileName(val);
				} else if (key == "Mode") {
					mode = static_cast<Mode>(std::clamp(std::stoi(val), 0, static_cast<int>(Mode::kCount) - 1));
				} else if (key == "TranslationAbove") {
					translationAbove = val == "1";
				} else if (key == "GlossOfGameLine") {
					glossOfGame = val == "1";
				} else if (key == "DetailedLog") {
					detailedLog = val == "1";
				} else if (key == "PauseKey") {
					pauseKey = std::clamp(std::stoi(val), 0, 255);
				} else if (key == "Color" && IsHexColor(val)) {
					color = val;
				} else if (key == "GlossColor" && IsHexColor(val)) {
					glossColor = val;
				} else if (key.starts_with("Category")) {
					const auto idx = std::stoi(key.substr(8));
					if (idx >= 0 && idx < kCategoryCount) {
						categories[idx] = val == "1";
					}
				}
			} catch (...) {
				logger::warn("Ignoring bad setting line: {}", line);
			}
		}
	}

	void Settings::Save() const
	{
		std::error_code ec;
		std::filesystem::create_directories(std::filesystem::path(kPath).parent_path(), ec);
		std::ofstream out{ std::string(kPath), std::ios::trunc };
		if (!out) {
			logger::warn("Could not write {}", kPath);
			return;
		}
		out << "; Dual Language Subtitles settings (changed from the in-game MCM)\n[General]\n";
		out << "SecondLanguage=" << (secondLang < 0 ? std::string("auto") : std::string(kLangFiles[secondLang])) << "\n";
		out << "Mode=" << static_cast<int>(mode) << "\n";
		out << "TranslationAbove=" << (translationAbove ? 1 : 0) << "\n";
		out << "GlossOfGameLine=" << (glossOfGame ? 1 : 0) << " ; 0 = gloss the translation, 1 = gloss the game line\n";
		out << "PauseKey=" << pauseKey << " ; DirectInput scan code, 0 = off\n";
		out << "DetailedLog=" << (detailedLog ? 1 : 0) << " ; 1 = log every text, for bug reports\n";
		out << "Color=" << color << "\n";
		out << "GlossColor=" << glossColor << "\n";
		for (int i = 0; i < kCategoryCount; ++i) {
			out << "Category" << i << "=" << (categories[i] ? 1 : 0) << " ; " << kCategoryNames[i] << "\n";
		}
	}
}
