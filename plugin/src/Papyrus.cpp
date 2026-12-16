#include "Papyrus.h"

#include "Gloss.h"
#include "Interface.h"
#include "Names.h"
#include "Settings.h"
#include "Strings.h"

namespace ds
{
	int GameLanguage()
	{
		if (auto ini = RE::INISettingCollection::GetSingleton()) {
			if (auto setting = ini->GetSetting("sLanguage:General")) {
				if (const char* v = setting->GetString()) {
					if (const int l = LangFromFileName(v); l >= 0) {
						return l;
					}
				}
			}
		}
		return LangFromFileName("english");
	}

	int EffectiveSecondLanguage()
	{
		const int chosen = Settings::Get().secondLang;
		const int game = GameLanguage();
		if (chosen >= 0 && chosen != game) {
			return chosen;
		}
		const int russian = LangFromFileName("russian");
		return game == russian ? LangFromFileName("english") : russian;
	}

	void Refresh(bool a_reloadTables)
	{
		if (a_reloadTables) {
			Translator::Get().Load(GameLanguage(), EffectiveSecondLanguage());
		}
		names::Apply();
		iface::Apply();
	}
}

namespace ds::papyrus
{
	namespace
	{
		void Queue(bool a_reload)
		{
			Settings::Get().Save();
			SKSE::GetTaskInterface()->AddTask([a_reload]() { Refresh(a_reload); });
		}

		std::int32_t GetLanguageCount(RE::StaticFunctionTag*) { return kLangCount; }

		RE::BSFixedString GetLanguageName(RE::StaticFunctionTag*, std::int32_t a_i)
		{
			return a_i >= 0 && a_i < kLangCount ? RE::BSFixedString(kLangNames[a_i]) : RE::BSFixedString("");
		}

		std::int32_t GetGameLanguage(RE::StaticFunctionTag*) { return GameLanguage(); }
		std::int32_t GetSecondLanguage(RE::StaticFunctionTag*) { return EffectiveSecondLanguage(); }

		void SetSecondLanguage(RE::StaticFunctionTag*, std::int32_t a_lang)
		{
			if (a_lang < 0 || a_lang >= kLangCount) {
				return;
			}
			Settings::Get().secondLang = a_lang;
			Queue(true);
		}

		std::int32_t GetMode(RE::StaticFunctionTag*) { return static_cast<std::int32_t>(Settings::Get().mode); }

		void SetMode(RE::StaticFunctionTag*, std::int32_t a_mode)
		{
			if (a_mode < 0 || a_mode >= static_cast<std::int32_t>(Mode::kCount)) {
				return;
			}
			Settings::Get().mode = static_cast<Mode>(a_mode);
			Queue(false);
		}

		// Whether the dictionaries for a mode exist for the current language pair.
		bool HasModeData(RE::StaticFunctionTag*, std::int32_t a_mode)
		{
			const int g = GameLanguage();
			const int x = EffectiveSecondLanguage();
			switch (static_cast<Mode>(a_mode)) {
			case Mode::kGloss:
				return Settings::Get().glossOfGame ? Gloss::Get().Has(g, x) : Gloss::Get().Has(x, g);
			case Mode::kWordForWord:
				return Gloss::Get().Has(g, x);
			default:
				return true;
			}
		}

		bool GetTranslationAbove(RE::StaticFunctionTag*) { return Settings::Get().translationAbove; }

		void SetTranslationAbove(RE::StaticFunctionTag*, bool a_above)
		{
			Settings::Get().translationAbove = a_above;
			Queue(false);
		}

		bool GetGlossOfGameLine(RE::StaticFunctionTag*) { return Settings::Get().glossOfGame; }

		void SetGlossOfGameLine(RE::StaticFunctionTag*, bool a_on)
		{
			Settings::Get().glossOfGame = a_on;
			Queue(false);
		}

		std::int32_t GetPauseKey(RE::StaticFunctionTag*) { return Settings::Get().pauseKey; }

		void SetPauseKey(RE::StaticFunctionTag*, std::int32_t a_key)
		{
			Settings::Get().pauseKey = a_key > 0 && a_key < 256 ? a_key : 0;
			Settings::Get().Save();
		}

		RE::BSFixedString GetFontAdvice(RE::StaticFunctionTag*)
		{
			return RE::BSFixedString(iface::FontAdvice(GameLanguage(), EffectiveSecondLanguage()).c_str());
		}

		bool GetDetailedLog(RE::StaticFunctionTag*) { return Settings::Get().detailedLog; }

		void SetDetailedLog(RE::StaticFunctionTag*, bool a_on)
		{
			Settings::Get().detailedLog = a_on;
			Settings::Get().Save();
			logger::info("Detailed log {}", a_on ? "on" : "off");
		}

		std::int32_t GetCategoryCount(RE::StaticFunctionTag*) { return kCategoryCount; }

		RE::BSFixedString GetCategoryName(RE::StaticFunctionTag*, std::int32_t a_i)
		{
			return a_i >= 0 && a_i < kCategoryCount ? RE::BSFixedString(kCategoryNames[a_i]) : RE::BSFixedString("");
		}

		bool GetCategory(RE::StaticFunctionTag*, std::int32_t a_i)
		{
			return a_i >= 0 && a_i < kCategoryCount && Settings::Get().categories[a_i];
		}

		void SetCategory(RE::StaticFunctionTag*, std::int32_t a_i, bool a_on)
		{
			if (a_i < 0 || a_i >= kCategoryCount) {
				return;
			}
			Settings::Get().categories[a_i] = a_on;
			Queue(false);
		}

		RE::BSFixedString GetStatus(RE::StaticFunctionTag*)
		{
			const auto& tr = Translator::Get();
			if (!tr.Ready()) {
				return "Not active (second language = game language?)";
			}
			return RE::BSFixedString(std::format("{} -> {}: {} lines", kLangNames[tr.GameLang()], kLangNames[tr.SecondLang()], tr.Count()));
		}
	}

	bool Register(RE::BSScript::IVirtualMachine* a_vm)
	{
		constexpr auto cls = "DualSubs"sv;
		a_vm->RegisterFunction("GetLanguageCount", cls, GetLanguageCount);
		a_vm->RegisterFunction("GetLanguageName", cls, GetLanguageName);
		a_vm->RegisterFunction("GetGameLanguage", cls, GetGameLanguage);
		a_vm->RegisterFunction("GetSecondLanguage", cls, GetSecondLanguage);
		a_vm->RegisterFunction("SetSecondLanguage", cls, SetSecondLanguage);
		a_vm->RegisterFunction("GetFontAdvice", cls, GetFontAdvice);
		a_vm->RegisterFunction("GetDetailedLog", cls, GetDetailedLog);
		a_vm->RegisterFunction("SetDetailedLog", cls, SetDetailedLog);
		a_vm->RegisterFunction("GetGlossOfGameLine", cls, GetGlossOfGameLine);
		a_vm->RegisterFunction("SetGlossOfGameLine", cls, SetGlossOfGameLine);
		a_vm->RegisterFunction("GetPauseKey", cls, GetPauseKey);
		a_vm->RegisterFunction("SetPauseKey", cls, SetPauseKey);
		a_vm->RegisterFunction("GetMode", cls, GetMode);
		a_vm->RegisterFunction("SetMode", cls, SetMode);
		a_vm->RegisterFunction("HasModeData", cls, HasModeData);
		a_vm->RegisterFunction("GetTranslationAbove", cls, GetTranslationAbove);
		a_vm->RegisterFunction("SetTranslationAbove", cls, SetTranslationAbove);
		a_vm->RegisterFunction("GetCategoryCount", cls, GetCategoryCount);
		a_vm->RegisterFunction("GetCategoryName", cls, GetCategoryName);
		a_vm->RegisterFunction("GetCategory", cls, GetCategory);
		a_vm->RegisterFunction("SetCategory", cls, SetCategory);
		a_vm->RegisterFunction("GetStatus", cls, GetStatus);
		return true;
	}
}
