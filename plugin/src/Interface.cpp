#include "Interface.h"

#include "Settings.h"
#include "Strings.h"

namespace ds::iface
{
	namespace
	{
		using WMap = std::unordered_map<std::wstring, std::wstring>;

		WMap        g_originals;      // key, exactly as the game has it -> the game's own value
		WMap        g_second;         // key -> second-language value
		WMap        g_secondLower;    // lower-case key -> second-language value
		int         g_loadedLang{ -2 };
		std::size_t g_lastSize{ 0 };

		std::wstring Lower(std::wstring_view a_text)
		{
			std::wstring out(a_text);
			for (auto& c : out) {
				c = static_cast<wchar_t>(std::towlower(c));
			}
			return out;
		}

		// "$KEY<TAB>Value" lines of a UTF-16 translation file.
		std::size_t Parse(const std::string& a_raw)
		{
			std::wstring_view w(reinterpret_cast<const wchar_t*>(a_raw.data()), a_raw.size() / sizeof(wchar_t));
			if (!w.empty() && w.front() == 0xFEFF) {
				w.remove_prefix(1);
			}
			std::size_t n = 0;
			while (!w.empty()) {
				const auto nl = w.find(L'\n');
				auto       line = w.substr(0, nl);
				w = nl == std::wstring_view::npos ? std::wstring_view{} : w.substr(nl + 1);
				if (!line.empty() && line.back() == L'\r') {
					line.remove_suffix(1);
				}
				const auto tab = line.find(L'\t');
				if (line.empty() || line.front() != L'$' || tab == std::wstring_view::npos) {
					continue;
				}
				const auto key = line.substr(0, tab);
				const auto value = line.substr(tab + 1);
				g_second.try_emplace(std::wstring(key), value);
				g_secondLower.try_emplace(Lower(key), value);
				++n;
			}
			return n;
		}

		void LoadSecond(int a_lang)
		{
			g_second.clear();
			g_secondLower.clear();
			g_loadedLang = a_lang;
			if (a_lang < 0 || a_lang == Translator::Get().GameLang()) {
				return;
			}
			const auto lang = kLangFiles[a_lang];
			std::size_t n = 0;
			if (auto raw = ReadDataFile(std::format("Interface/translate_{}.txt", lang))) {
				n += Parse(*raw);
			}
			// Mods' own files, named after their plugin: Interface/Translations/SkyUI_SE_russian.txt
			std::vector<std::string_view> plugins;
			if (auto dh = RE::TESDataHandler::GetSingleton()) {
				for (auto file : dh->files) {
					if (file) {
						plugins.push_back(file->GetFilename());
					}
				}
			}
			for (auto name : plugins) {
				const auto dot = name.rfind('.');
				const auto stem = name.substr(0, dot);
				if (auto raw = ReadDataFile(std::format("Interface/Translations/{}_{}.txt", stem, lang))) {
					n += Parse(*raw);
				}
			}
			logger::info("Menu text: {} {} entries", n, lang);
		}

		RE::BSScaleformTranslator* GetTranslator()
		{
			auto mgr = RE::BSScaleformManager::GetSingleton();
			if (!mgr || !mgr->loader) {
				return nullptr;
			}
			// One reference is kept for good: the translator lives as long as the game.
			auto state = mgr->loader->GetStateAddRef(RE::GFxState::StateType::kTranslator);
			return state ? skyrim_cast<RE::BSScaleformTranslator*>(state) : nullptr;
		}

		bool HasLetter(std::wstring_view a_text)
		{
			return std::ranges::any_of(a_text, [](wchar_t c) { return std::iswalpha(c) != 0; });
		}

		std::wstring Combine(const std::wstring& a_game, std::wstring_view a_second)
		{
			const bool short_ = a_game.size() <= 40 && a_second.size() <= 40 &&
			                    a_game.find(L'\n') == std::wstring::npos && a_second.find(L"\\n") == std::wstring_view::npos;
			const std::wstring_view sep = short_ ? L" / " : L"\n";
			return Settings::Get().translationAbove ? std::wstring(a_second) + std::wstring(sep) + a_game :
			                                          a_game + std::wstring(sep) + std::wstring(a_second);
		}
	}

	void Apply()
	{
		auto tr = GetTranslator();
		if (!tr) {
			logger::warn("Menu text: the game's interface translator wasn't found");
			return;
		}
		const int second = Translator::Get().SecondLang();
		if (second != g_loadedLang) {
			LoadSecond(second);
		}
		const bool  on = Settings::Get().On(kInterface) && !g_second.empty();
		std::size_t changed = 0;
		auto&       map = tr->translator.translationMap;
		for (auto& entry : map) {
			const wchar_t* key = entry.first.c_str();
			if (!key || !*key) {
				continue;
			}
			const wchar_t* cur = entry.second.c_str();
			auto [it, inserted] = g_originals.try_emplace(key, cur ? cur : L"");
			const std::wstring& original = it->second;
			std::wstring        want = original;
			if (on && HasLetter(original) && original.find(L'{') == std::wstring::npos) {
				const std::wstring* sec = nullptr;
				if (auto e = g_second.find(key); e != g_second.end()) {
					sec = &e->second;
				} else if (auto l = g_secondLower.find(Lower(key)); l != g_secondLower.end()) {
					sec = &l->second;
				}
				if (sec && !sec->empty() && *sec != original && sec->find(L'{') == std::wstring::npos) {
					want = Combine(original, *sec);
				}
			}
			if (!cur || want != cur) {
				entry.second = RE::BSFixedStringW(want.c_str());
				++changed;
			}
		}
		g_lastSize = map.size();
		logger::info("Menu text: {} of {} entries changed", changed, g_lastSize);
	}

	void Refresh()
	{
		auto tr = GetTranslator();
		if (tr && tr->translator.translationMap.size() != g_lastSize) {
			Apply();
		}
	}
}
