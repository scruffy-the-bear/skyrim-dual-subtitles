#include "Names.h"

#include "Compose.h"
#include "Settings.h"
#include "Strings.h"

namespace ds::names
{
	namespace
	{
		std::unordered_map<RE::FormID, std::string>           g_names;       // original names
		std::unordered_map<RE::BGSQuestObjective*, std::string> g_objectives;  // original objective text

		int CategoryFor(RE::FormType a_type)
		{
			using T = RE::FormType;
			switch (a_type) {
			case T::Weapon:
			case T::Armor:
			case T::Ammo:
			case T::AlchemyItem:
			case T::Ingredient:
			case T::Book:
			case T::Misc:
			case T::KeyMaster:
			case T::SoulGem:
			case T::Scroll:
			case T::Light:
			case T::Apparatus:
			case T::Activator:
			case T::TalkingActivator:
			case T::Container:
			case T::Door:
			case T::Furniture:
			case T::Flora:
			case T::Tree:
				return kItems;
			case T::NPC:
				return kCharacters;
			case T::Location:
			case T::Cell:
			case T::WorldSpace:
				return kPlaces;
			case T::Quest:
				return kQuests;
			case T::Spell:
			case T::MagicEffect:
			case T::Perk:
			case T::Shout:
			case T::WordOfPower:
			case T::Enchantment:
			case T::ActorValueInfo:
				return kMagic;
			default:
				return -1;
			}
		}

		// Sets `a_field` to the composed name (or back to the original); returns true if it changed.
		bool Update(RE::BSFixedString& a_field, const std::string& a_original, bool a_enabled)
		{
			std::string want = a_original;
			if (a_enabled) {
				want = Compose(a_original, Translator::Get().Translate(Kind::kStrings, a_original), Field::kName);
			}
			const char* cur = a_field.c_str();
			if (cur && want == cur) {
				return false;
			}
			a_field = RE::BSFixedString(want.c_str());
			return true;
		}
	}

	void Apply()
	{
		const auto& s = Settings::Get();
		auto [map, lock] = RE::TESForm::GetAllForms();
		if (!map) {
			return;
		}
		std::size_t                changed = 0;
		std::vector<RE::TESQuest*> quests;
		{
			RE::BSReadLockGuard guard{ lock.get() };
			for (auto& entry : *map) {
				RE::TESForm* form = entry.second;
				if (!form) {
					continue;
				}
				const int cat = CategoryFor(form->GetFormType());
				if (cat < 0) {
					continue;
				}
				if (cat == kQuests) {
					quests.push_back(form->As<RE::TESQuest>());
				}
				auto full = form->As<RE::TESFullName>();
				if (!full) {
					continue;
				}
				auto [it, inserted] = g_names.try_emplace(form->GetFormID());
				if (inserted) {
					const char* n = full->fullName.c_str();
					it->second = n ? n : "";
				}
				if (!it->second.empty() && Update(full->fullName, it->second, s.On(static_cast<Category>(cat)))) {
					++changed;
				}
			}
		}
		for (auto quest : quests) {
			if (!quest) {
				continue;
			}
			for (auto obj : quest->objectives) {
				if (!obj) {
					continue;
				}
				auto [it, inserted] = g_objectives.try_emplace(obj);
				if (inserted) {
					const char* t = obj->displayText.c_str();
					it->second = t ? t : "";
				}
				if (!it->second.empty() && Update(obj->displayText, it->second, s.On(kQuests))) {
					++changed;
				}
			}
		}
		logger::info("Names: {} changed ({} forms, {} objectives tracked)", changed, g_names.size(), g_objectives.size());
	}
}
