#include "UI.h"

#include "Book.h"
#include "Compose.h"
#include "Interface.h"
#include "Settings.h"
#include "Strings.h"

namespace ds::ui
{
	namespace
	{
		using Args = std::vector<RE::GFxValue>;
		using Storage = std::deque<std::string>;  // keeps rewritten strings alive during the call

		// Runs after the original ActionScript function, e.g. to switch a plain-text field to HTML.
		using Post = std::function<void(RE::GFxFunctionHandler::Params&, Args&)>;
		using Rewrite = void (*)(RE::GFxFunctionHandler::Params&, Args&, Storage&, Post&);

		// The first few texts of each kind go to the log, to see what the menus really send.
		std::mutex                                   g_logLock;
		std::unordered_map<std::string_view, int>    g_logCount;

		void LogSample(std::string_view a_where, std::string_view a_text)
		{
			std::scoped_lock l(g_logLock);
			if (++g_logCount[a_where] <= 10 || Settings::Get().detailedLog) {
				logger::info("[{}] {}", a_where, a_text.substr(0, 240));
			}
		}

		void SetStr(RE::GFxValue& a_value, Storage& a_storage, std::string a_text)
		{
			a_storage.push_back(std::move(a_text));
			a_value.SetString(a_storage.back().c_str());
		}

		std::optional<std::string_view> StrArg(Args& a_args, std::size_t a_i)
		{
			if (a_i < a_args.size() && a_args[a_i].IsString()) {
				const char* s = a_args[a_i].GetString();
				if (s && *s) {
					return std::string_view(s);
				}
			}
			return std::nullopt;
		}

		// Puts HTML into a text field that the menu filled as plain text.
		void SetHtml(RE::GFxValue a_field, const std::string& a_html)
		{
			if (!a_field.IsObject()) {
				return;
			}
			a_field.SetMember("html", RE::GFxValue(true));
			std::array<RE::GFxValue, 2> args;
			args[0].SetString(a_html.c_str());
			args[1].SetBoolean(true);
			RE::GFxValue setText;
			if (a_field.GetMember("SetText", &setText) && setText.IsObject()) {
				a_field.Invoke("SetText", nullptr, args.data(), args.size());  // also re-applies the menu's letter spacing
			} else {
				a_field.SetMember("htmlText", args[0]);
			}
		}

		Post HtmlInto(const char* a_fieldName, std::string a_html)
		{
			return [a_fieldName, html = std::move(a_html)](RE::GFxFunctionHandler::Params& a_params, Args&) {
				RE::GFxValue field;
				if (a_params.thisPtr && a_params.thisPtr->GetMember(a_fieldName, &field)) {
					SetHtml(field, html);
				}
			};
		}

		// A spoken line. The HUD adds the speaker as "<font color='#888888'>Ralof</font>: ";
		// that prefix is split off so the line itself can be found in the tables.
		std::string Spoken(std::string_view a_text, Field a_field)
		{
			const auto& tr = Translator::Get();
			constexpr auto kSpeakerEnd = "</font>: "sv;
			if (a_text.starts_with("<font")) {
				if (const auto p = a_text.find(kSpeakerEnd); p != std::string_view::npos && p < 300) {
					const auto prefix = a_text.substr(0, p + kSpeakerEnd.size());
					const auto rest = a_text.substr(p + kSpeakerEnd.size());
					const auto f = tr.Lookup(Kind::kILStrings, rest);
					return std::string(prefix) + Compose(f.game, f.second, a_field);
				}
			}
			if (auto f = tr.Lookup(Kind::kILStrings, a_text); f.second) {
				return Compose(f.game, f.second, a_field);
			}
			for (auto p = a_text.find(": "); p != std::string_view::npos && p < 200; p = a_text.find(": ", p + 1)) {
				const auto rest = a_text.substr(p + 2);
				if (auto f = tr.Lookup(Kind::kILStrings, rest); f.second) {
					const auto prefix = a_text.substr(0, p + 2);
					return (a_field == Field::kHtmlFromPlain ? HtmlEscape(prefix) : std::string(prefix)) + Compose(f.game, f.second, a_field);
				}
			}
			return a_field == Field::kHtmlFromPlain ? HtmlEscape(a_text) : std::string(a_text);
		}

		// HUDMenu.ShowSubtitle(text) -> htmlText
		void HudSubtitle(RE::GFxFunctionHandler::Params&, Args& a_args, Storage& a_st, Post&)
		{
			if (auto t = StrArg(a_args, 0); t && Settings::Get().On(kSubtitles)) {
				LogSample("subtitle", *t);
				SetStr(a_args[0], a_st, Spoken(*t, Field::kHtml));
			}
		}

		// DialogueMenu.ShowDialogueText(text) -> SubtitleText as plain text; we switch it to HTML afterwards
		// The dialogue window's subtitle grows downwards from a fixed top, so a long speech plus its
		// translation can run off the bottom of the screen. Lift it just enough to stay visible, and
		// put it back where the menu had it for the next line.
		void KeepOnScreen(RE::GFxMovie* a_movie, RE::GFxValue& a_field)
		{
			RE::GFxValue top;
			if (!a_field.GetMember("DualSubs_top", &top) || !top.IsNumber()) {
				if (!a_field.GetMember("_y", &top) || !top.IsNumber()) {
					return;
				}
				a_field.SetMember("DualSubs_top", top);
			}
			a_field.SetMember("_y", top);
			RE::GFxValue height, parent;
			if (!a_movie || !a_field.GetMember("_height", &height) || !height.IsNumber() || height.GetNumber() <= 0 ||
				!a_field.GetMember("_parent", &parent) || !parent.IsObject()) {
				return;
			}
			const auto toStage = [&](double a_y) -> std::optional<double> {
				RE::GFxValue point;
				a_movie->CreateObject(&point);
				point.SetMember("x", RE::GFxValue(0.0));
				point.SetMember("y", RE::GFxValue(a_y));
				RE::GFxValue y;
				if (!parent.Invoke("localToGlobal", nullptr, &point, 1) || !point.GetMember("y", &y) || !y.IsNumber()) {
					return std::nullopt;
				}
				return y.GetNumber();
			};
			const double localTop = top.GetNumber();
			const auto   stageTop = toStage(localTop);
			const auto   stageBottom = toStage(localTop + height.GetNumber());
			const auto   frame = static_cast<RE::GFxMovieView*>(a_movie)->GetVisibleFrameRect();  // menus are movie views
			if (!stageTop || !stageBottom || *stageBottom <= *stageTop || frame.bottom <= frame.top) {
				return;
			}
			const double limit = frame.bottom - (frame.bottom - frame.top) * 0.04;
			if (*stageBottom > limit) {
				const double scale = (*stageBottom - *stageTop) / height.GetNumber();
				a_field.SetMember("_y", RE::GFxValue(localTop - (*stageBottom - limit) / scale));
			}
		}

		void DialogueText(RE::GFxFunctionHandler::Params&, Args& a_args, Storage& a_st, Post& a_post)
		{
			if (auto t = StrArg(a_args, 0); t && Settings::Get().On(kSubtitles)) {
				LogSample("dialogue", *t);
				const std::string original(*t);
				auto              plain = Spoken(original, Field::kPlain);
				std::string       html = plain != original ? Spoken(original, Field::kHtmlFromPlain) : std::string();
				a_post = [html = std::move(html)](RE::GFxFunctionHandler::Params& a_params, Args&) {
					RE::GFxValue field;
					if (a_params.thisPtr && a_params.thisPtr->GetMember("SubtitleText", &field) && field.IsObject()) {
						if (!html.empty()) {
							SetHtml(field, html);
						}
						KeepOnScreen(a_params.movie, field);
					}
				};
				SetStr(a_args[0], a_st, std::move(plain));
			}
		}

		// Game-language option text -> the same with the translation coloured, for the highlighted option.
		std::mutex                                   g_topicLock;
		std::unordered_map<std::string, std::string> g_topicHtml;

		// DialogueMenu.PopulateDialogueLists(text, isNew, index, text, isNew, index, ...)
		// The options keep their game-language text, so the list is as long as without the mod;
		// the highlighted option adds its translation (TopicEntry).
		void Topics(RE::GFxFunctionHandler::Params& a_params, Args& a_args, Storage& a_st, Post&)
		{
			if (!Settings::Get().On(kTopics)) {
				return;
			}
			RE::GFxValue list;
			if (a_params.thisPtr && a_params.thisPtr->GetMember("TopicList", &list) && list.IsObject()) {
				list.SetMember("DualSubs_layoutFor", RE::GFxValue(-1.0));  // a new list: lay out again
			}
			std::scoped_lock l(g_topicLock);
			g_topicHtml.clear();
			for (std::size_t i = 0; i + 2 < a_args.size(); i += 3) {
				if (auto t = StrArg(a_args, i)) {
					LogSample("topic", *t);
					const auto f = Translator::Get().Lookup(Kind::kStrings, *t);
					auto       html = Compose(f.game, f.second, Field::kNameHtml);
					if (f.second && html != HtmlEscape(f.game)) {
						g_topicHtml[f.game] = std::move(html);
					}
					if (f.game != *t) {
						SetStr(a_args[i], a_st, f.game);  // a mod left it in the second language
					}
				}
			}
		}

		// Whether the list's highlighted option is this entry (dialogue entries carry topicIndex).
		bool IsHighlighted(const RE::GFxValue& a_list, const RE::GFxValue& a_entry)
		{
			RE::GFxValue selected, entries, entry, a, b;
			if (!a_list.GetMember("iSelectedIndex", &selected) || !selected.IsNumber() || selected.GetNumber() < 0 ||
				!a_list.GetMember("EntriesA", &entries) || !entries.IsArray() ||
				!entries.GetElement(static_cast<std::uint32_t>(selected.GetNumber()), &entry) || !entry.IsObject()) {
				return false;
			}
			return entry.GetMember("topicIndex", &a) && a_entry.GetMember("topicIndex", &b) && a.IsNumber() && b.IsNumber() &&
			       a.GetNumber() == b.GetNumber();
		}

		// TopicList.SetEntryText(entryClip, entryObject): the list sets entryObject.text as plain text.
		void TopicEntry(RE::GFxFunctionHandler::Params& a_params, Args& a_args, Storage&, Post& a_post)
		{
			if (a_args.size() < 2 || !a_args[0].IsObject() || !a_args[1].IsObject() || !a_params.thisPtr ||
				!IsHighlighted(*a_params.thisPtr, a_args[1])) {
				return;
			}
			RE::GFxValue text;
			if (!a_args[1].GetMember("text", &text) || !text.IsString()) {
				return;
			}
			std::string html;
			{
				std::scoped_lock l(g_topicLock);
				const auto       it = g_topicHtml.find(text.GetString());
				if (it == g_topicHtml.end()) {
					return;
				}
				html = it->second;
			}
			a_post = [html = std::move(html)](RE::GFxFunctionHandler::Params& a_params, Args& a_args) {
				RE::GFxValue field;
				if (!a_args[0].GetMember("textField", &field) || !field.IsObject()) {
					return;
				}
				// The list has just set textColor: white, or grey for topics already used.
				// Keep that for the game-language part and dim the translation to match.
				RE::GFxValue  colour;
				std::uint32_t rgb = 0xFFFFFF;
				if (field.GetMember("textColor", &colour) && colour.IsNumber()) {
					rgb = static_cast<std::uint32_t>(colour.GetNumber()) & 0xFFFFFF;
				}
				std::string inner = html;
				if (rgb != 0xFFFFFF) {
					const auto& c = Settings::Get().color;
					if (const auto pos = inner.find(c); pos != std::string::npos && c.size() == 7) {
						const auto v = std::stoul(c.substr(1), nullptr, 16);
						const auto half = [&](int shift) { return (((v >> shift) & 0xFF) + ((rgb >> shift) & 0xFF)) / 2; };
						inner.replace(pos, c.size(), std::format("#{:02X}{:02X}{:02X}", half(16), half(8), half(0)));
					}
				}
				SetHtml(field, std::format("<font color='#{:06X}'>{}</font>", rgb, inner));

				// The highlighted option is now taller: lay the list out again (once per highlight)
				// so it pushes the options below it down, and scroll if it no longer fits.
				auto&        list = *a_params.thisPtr;
				RE::GFxValue selected, done;
				if (!list.GetMember("iSelectedIndex", &selected) || !selected.IsNumber()) {
					return;
				}
				if (list.GetMember("DualSubs_layoutFor", &done) && done.IsNumber() && done.GetNumber() == selected.GetNumber()) {
					return;
				}
				list.SetMember("DualSubs_layoutFor", selected);
				list.Invoke("UpdateList");
				RE::GFxValue scroll, shown, maxScroll;
				if (list.GetMember("iScrollPosition", &scroll) && list.GetMember("iListItemsShown", &shown) &&
					list.GetMember("iMaxScrollPosition", &maxScroll) && scroll.IsNumber() && shown.IsNumber() && maxScroll.IsNumber() &&
					selected.GetNumber() >= scroll.GetNumber() + shown.GetNumber() && scroll.GetNumber() < maxScroll.GetNumber()) {
					const RE::GFxValue next(scroll.GetNumber() + 1);
					list.Invoke("__set__scrollPosition", nullptr, &next, 1);
				}
			};
		}

		// BookMenu.SetBookText(text, isNote)
		void BookText(RE::GFxFunctionHandler::Params& a_params, Args& a_args, Storage& a_st, Post&)
		{
			if (auto t = StrArg(a_args, 0); t && Settings::Get().On(kBooks)) {
				const bool isNote = a_args.size() > 1 && a_args[1].IsBool() && a_args[1].GetBool();
				LogSample(isNote ? "note" : "book", *t);
				if (auto laid = book::Layout(a_params.thisPtr, *t, isNote)) {
					SetStr(a_args[0], a_st, std::move(*laid));
				}
			}
		}

		// LoadingMenu.SetLoadingText(text) -> LoadingText as plain text; switched to HTML afterwards
		void LoadingText(RE::GFxFunctionHandler::Params&, Args& a_args, Storage& a_st, Post& a_post)
		{
			if (auto t = StrArg(a_args, 0); t && Settings::Get().On(kLoading)) {
				LogSample("loading", *t);
				const auto        f = Translator::Get().Lookup(Kind::kDLStrings, *t);
				const std::string original(*t);
				auto              plain = Compose(f.game, f.second, Field::kPlain);
				if (plain != original) {
					a_post = HtmlInto("LoadingText", Compose(f.game, f.second, Field::kHtmlFromPlain));
				}
				SetStr(a_args[0], a_st, std::move(plain));
			}
		}

		// MessageBox.SetMessage(text, isHtml): we always pass HTML so the translation can be coloured.
		void MessageText(RE::GFxFunctionHandler::Params&, Args& a_args, Storage& a_st, Post&)
		{
			if (auto t = StrArg(a_args, 0); t && Settings::Get().On(kMessages)) {
				const bool html = a_args.size() > 1 && a_args[1].IsBool() && a_args[1].GetBool();
				LogSample("message", *t);
				const auto f = Translator::Get().LookupAny(*t);
				if (!f.second) {
					return;  // leave untouched messages exactly as the game made them
				}
				SetStr(a_args[0], a_st, Compose(f.game, f.second, html ? Field::kHtml : Field::kHtmlFromPlain));
				if (a_args.size() > 1) {
					a_args[1].SetBoolean(true);
				} else {
					a_args.emplace_back(true);
				}
			}
		}

		// Names in a list the menu receives as flat arguments: (text, x, y, text, x, y, ...).
		// "$..." entries go through the game's interface translation and are left alone.
		void ListNames(Args& a_args, Storage& a_st, std::size_t a_stride, const char* a_where)
		{
			for (std::size_t i = 0; i < a_args.size(); i += a_stride) {
				if (auto t = StrArg(a_args, i); t && !t->starts_with('$')) {
					LogSample(a_where, *t);
					const auto f = Translator::Get().Lookup(Kind::kStrings, *t);
					auto       out = Compose(f.game, f.second, Field::kName);
					if (out != *t) {
						SetStr(a_args[i], a_st, std::move(out));
					}
				}
			}
		}

		// Character creation: race list (name, description, equipState), the race shown at the
		// bottom, the category tabs (text, flag) and the sliders (text + 7 numbers).
		void RaceList(RE::GFxFunctionHandler::Params&, Args& a_args, Storage& a_st, Post&)
		{
			if (Settings::Get().On(kInterface)) {
				ListNames(a_args, a_st, 3, "race");
			}
		}

		void RaceName(RE::GFxFunctionHandler::Params&, Args& a_args, Storage& a_st, Post&)
		{
			if (Settings::Get().On(kInterface)) {
				ListNames(a_args, a_st, 1, "race");
			}
		}

		void RaceCategories(RE::GFxFunctionHandler::Params&, Args& a_args, Storage& a_st, Post&)
		{
			if (Settings::Get().On(kInterface)) {
				ListNames(a_args, a_st, 2, "racemenu");
			}
		}

		void RaceSliders(RE::GFxFunctionHandler::Params&, Args& a_args, Storage& a_st, Post&)
		{
			if (Settings::Get().On(kInterface)) {
				ListNames(a_args, a_st, 8, "slider");
			}
		}

		// TextField.SetText(text) on a description field the menu fills as plain text: the
		// translation goes below as its own paragraph, in colour, so the field becomes HTML.
		template <Kind K, Category C>
		void DescriptionField(RE::GFxFunctionHandler::Params& a_params, Args& a_args, Storage& a_st, Post&)
		{
			if (!Settings::Get().On(C) || !a_params.thisPtr) {
				return;
			}
			const auto t = StrArg(a_args, 0);
			if (!t || (a_args.size() > 1 && a_args[1].IsBool() && a_args[1].GetBool())) {
				return;
			}
			LogSample("description", *t);
			const auto f = Translator::Get().Lookup(K, *t);
			if (!f.second) {
				return;
			}
			auto html = Compose(f.game, f.second, Field::kHtmlParagraphs);
			if (html == HtmlEscape(*t)) {
				return;
			}
			SetStr(a_args[0], a_st, std::move(html));
			a_params.thisPtr->SetMember("html", RE::GFxValue(true));
			if (a_args.size() > 1) {
				a_args[1].SetBoolean(true);
			} else {
				a_args.emplace_back(true);
			}
		}

		// MessageBox.setupButtons(x, label, label, ...): SkyUI's popup buttons, set as HTML.
		void Buttons(RE::GFxFunctionHandler::Params&, Args& a_args, Storage& a_st, Post&)
		{
			if (!Settings::Get().On(kMessages)) {
				return;
			}
			for (std::size_t i = 1; i < a_args.size(); ++i) {
				if (auto t = StrArg(a_args, i); t && *t != " " && !t->starts_with('$')) {
					LogSample("button", *t);
					auto f = Translator::Get().Lookup(Kind::kStrings, *t);
					if (!f.second) {
						f.second = iface::TranslateText(*t);  // "ОК" lives in the menu translation files
					}
					auto html = Compose(f.game, f.second, Field::kNameHtml);
					if (html != HtmlEscape(*t)) {
						SetStr(a_args[i], a_st, std::move(html));
					}
				}
			}
		}

		// SkyUI's InventoryLists.SetCategoriesList(text, flag, dontHide, ...): item categories and
		// magic schools, as the engine names them.
		void ItemCategories(RE::GFxFunctionHandler::Params&, Args& a_args, Storage& a_st, Post&)
		{
			if (Settings::Get().On(kInterface)) {
				ListNames(a_args, a_st, 3, "category");
			}
		}

		// One effect or description text: whole, or else sentence by sentence (a potion with
		// several effects strings their descriptions together).
		std::optional<std::string> TranslateCardText(std::string_view a_text)
		{
			const auto& tr = Translator::Get();
			if (auto f = tr.LookupAny(a_text); f.second) {
				return Compose(f.game, f.second, Field::kHtmlBoth);
			}
			std::vector<std::string_view> parts;
			std::size_t                   start = 0;
			for (std::size_t i = 0; i + 1 < a_text.size(); ++i) {
				if ((a_text[i] == '.' || a_text[i] == '!' || a_text[i] == '?') && a_text[i + 1] == ' ') {
					parts.push_back(a_text.substr(start, i + 1 - start));
					start = i + 2;
				}
			}
			parts.push_back(a_text.substr(start));
			if (parts.size() < 2) {
				return std::nullopt;
			}
			std::string game, second;
			bool        any = false;
			for (auto p : parts) {
				auto f = tr.LookupAny(p);
				any = any || f.second.has_value();
				game += (game.empty() ? "" : " ") + f.game;
				second += (second.empty() ? "" : " ") + f.second.value_or(std::string(p));
			}
			return any ? std::optional(Compose(game, second, Field::kHtmlBoth)) : std::nullopt;
		}

		// ItemMenu.UpdateItemCardInfo(info): the item card's effects and book description (HTML).
		template <Category C>
		void ItemCard(RE::GFxFunctionHandler::Params&, Args& a_args, Storage& a_st, Post&)
		{
			if (!Settings::Get().On(C) || a_args.empty() || !a_args[0].IsObject()) {
				return;
			}
			for (const char* member : { "effects", "description" }) {
				RE::GFxValue v;
				if (!a_args[0].GetMember(member, &v) || !v.IsString() || !v.GetString() || !*v.GetString()) {
					continue;
				}
				const std::string_view text = v.GetString();
				LogSample(member, text);
				if (auto out = TranslateCardText(text)) {
					a_st.push_back(std::move(*out));
					a_args[0].SetMember(member, RE::GFxValue(a_st.back().c_str()));
				}
			}
		}

		class Wrapper : public RE::GFxFunctionHandler
		{
		public:
			Wrapper(std::string a_orig, Rewrite a_rewrite) :
				orig_(std::move(a_orig)), rewrite_(a_rewrite) {}

			void Call(Params& a_params) override
			{
				Args    args(a_params.args, a_params.args + a_params.argCount);
				Storage storage;
				Post    post;
				try {
					rewrite_(a_params, args, storage, post);
				} catch (const std::exception& e) {
					logger::error("{}: {}", orig_, e.what());
				}
				if (a_params.thisPtr) {
					a_params.thisPtr->Invoke(orig_.c_str(), a_params.retVal, args.data(), args.size());
				}
				if (post) {
					try {
						post(a_params, args);
					} catch (const std::exception& e) {
						logger::error("{} (after): {}", orig_, e.what());
					}
				}
			}

		private:
			std::string orig_;
			Rewrite     rewrite_;
		};

		struct Target
		{
			std::string_view menu;
			const char*      path;
			const char*      fn;
			Rewrite          rewrite;
			Wrapper*         handler{ nullptr };
		};

		std::array g_targets{
			Target{ RE::HUDMenu::MENU_NAME, "_root.HUDMovieBaseInstance", "ShowSubtitle", &HudSubtitle },
			Target{ RE::DialogueMenu::MENU_NAME, "_root.DialogueMenu_mc", "ShowDialogueText", &DialogueText },
			Target{ RE::DialogueMenu::MENU_NAME, "_root.DialogueMenu_mc", "PopulateDialogueLists", &Topics },
			Target{ RE::DialogueMenu::MENU_NAME, "_root.DialogueMenu_mc.TopicList", "SetEntryText", &TopicEntry },
			Target{ RE::BookMenu::MENU_NAME, "_root.BookMenu_mc", "SetBookText", &BookText },
			Target{ RE::LoadingMenu::MENU_NAME, "_root.Menu_mc", "SetLoadingText", &LoadingText },
			Target{ RE::MessageBoxMenu::MENU_NAME, "_root.MessageMenu", "SetMessage", &MessageText },
			Target{ RE::RaceSexMenu::MENU_NAME, "_root.RaceSexMenuBaseInstance.RaceSexPanelsInstance", "SetRaceList", &RaceList },
			Target{ RE::RaceSexMenu::MENU_NAME, "_root.RaceSexMenuBaseInstance.RaceSexPanelsInstance", "SetRaceText", &RaceName },
			Target{ RE::RaceSexMenu::MENU_NAME, "_root.RaceSexMenuBaseInstance.RaceSexPanelsInstance", "SetCategoriesList", &RaceCategories },
			Target{ RE::RaceSexMenu::MENU_NAME, "_root.RaceSexMenuBaseInstance.RaceSexPanelsInstance", "SetSliders", &RaceSliders },
			Target{ RE::RaceSexMenu::MENU_NAME, "_root.RaceSexMenuBaseInstance.RaceSexPanelsInstance.RaceDescriptionInstance.RaceTextInstance",
				"SetText", &DescriptionField<Kind::kDLStrings, kInterface> },
			Target{ RE::JournalMenu::MENU_NAME, "_root.QuestJournalFader.Menu_mc.QuestsFader.Page_mc.DescriptionText",
				"SetText", &DescriptionField<Kind::kDLStrings, kQuests> },
			Target{ RE::MessageBoxMenu::MENU_NAME, "_root.MessageMenu", "setupButtons", &Buttons },
			Target{ RE::InventoryMenu::MENU_NAME, "_root.Menu_mc", "UpdateItemCardInfo", &ItemCard<kItems> },
			Target{ RE::BarterMenu::MENU_NAME, "_root.Menu_mc", "UpdateItemCardInfo", &ItemCard<kItems> },
			Target{ RE::ContainerMenu::MENU_NAME, "_root.Menu_mc", "UpdateItemCardInfo", &ItemCard<kItems> },
			Target{ RE::GiftMenu::MENU_NAME, "_root.Menu_mc", "UpdateItemCardInfo", &ItemCard<kItems> },
			Target{ RE::MagicMenu::MENU_NAME, "_root.Menu_mc", "UpdateItemCardInfo", &ItemCard<kMagic> },
			Target{ RE::InventoryMenu::MENU_NAME, "_root.Menu_mc.inventoryLists", "SetCategoriesList", &ItemCategories },
			Target{ RE::BarterMenu::MENU_NAME, "_root.Menu_mc.inventoryLists", "SetCategoriesList", &ItemCategories },
			Target{ RE::ContainerMenu::MENU_NAME, "_root.Menu_mc.inventoryLists", "SetCategoriesList", &ItemCategories },
			Target{ RE::GiftMenu::MENU_NAME, "_root.Menu_mc.inventoryLists", "SetCategoriesList", &ItemCategories },
			Target{ RE::MagicMenu::MENU_NAME, "_root.Menu_mc.inventoryLists", "SetCategoriesList", &ItemCategories },
		};

		constexpr std::array<std::string_view, 12> kMenus{
			RE::HUDMenu::MENU_NAME, RE::DialogueMenu::MENU_NAME, RE::BookMenu::MENU_NAME,
			RE::LoadingMenu::MENU_NAME, RE::MessageBoxMenu::MENU_NAME, RE::RaceSexMenu::MENU_NAME,
			RE::JournalMenu::MENU_NAME, RE::InventoryMenu::MENU_NAME, RE::BarterMenu::MENU_NAME,
			RE::ContainerMenu::MENU_NAME, RE::GiftMenu::MENU_NAME, RE::MagicMenu::MENU_NAME
		};

		void InstallOn(std::string_view a_menu, RE::GFxMovieView* a_movie)
		{
			if (!a_movie) {
				return;
			}
			for (auto& t : g_targets) {
				if (t.menu != a_menu) {
					continue;
				}
				RE::GFxValue obj;
				if (!a_movie->GetVariable(&obj, t.path) || !obj.IsObject()) {
					continue;  // not built yet; the open event retries
				}
				const std::string orig = std::string("DualSubs_") + t.fn;
				RE::GFxValue      existing;
				if (obj.GetMember(orig.c_str(), &existing) && !existing.IsUndefined()) {
					continue;  // already wrapped
				}
				RE::GFxValue fn;
				if (!obj.GetMember(t.fn, &fn) || fn.IsUndefined()) {
					logger::warn("{}: {}.{} not found", a_menu, t.path, t.fn);
					continue;
				}
				obj.SetMember(orig.c_str(), fn);
				if (!t.handler) {
					t.handler = new Wrapper(orig, t.rewrite);  // kept for the whole session
				}
				RE::GFxValue wrapper;
				a_movie->CreateFunction(&wrapper, t.handler);
				obj.SetMember(t.fn, wrapper);
				logger::info("Hooked {}.{}", t.path, t.fn);
			}
		}

		template <std::size_t I>
		struct Creator
		{
			static inline RE::UI::Create_t* original{ nullptr };

			static RE::IMenu* Create()
			{
				RE::IMenu* menu = original ? original() : nullptr;
				if (menu) {
					InstallOn(kMenus[I], menu->uiMovie.get());
				}
				return menu;
			}

			static void Wrap(RE::UI* a_ui)
			{
				const auto it = a_ui->menuMap.find(RE::BSFixedString(kMenus[I]));
				if (it == a_ui->menuMap.end() || !it->second.create) {
					logger::warn("Menu '{}' is not registered", kMenus[I]);
					return;
				}
				if (it->second.create != &Create) {
					original = it->second.create;
					it->second.create = &Create;
				}
			}
		};

		class MenuSink : public RE::BSTEventSink<RE::MenuOpenCloseEvent>
		{
		public:
			RE::BSEventNotifyControl ProcessEvent(const RE::MenuOpenCloseEvent* a_event, RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override
			{
				if (a_event && a_event->opening) {
					SKSE::GetTaskInterface()->AddTask([]() { iface::Refresh(); });  // mods' menu text loads late
					const std::string_view name = a_event->menuName.c_str();
					for (auto m : kMenus) {
						if (m == name) {
							if (auto menu = RE::UI::GetSingleton()->GetMenu(name)) {
								InstallOn(name, menu->uiMovie.get());
							}
						}
					}
				}
				return RE::BSEventNotifyControl::kContinue;
			}
		};

		template <std::size_t... I>
		void WrapAll(RE::UI* a_ui, std::index_sequence<I...>)
		{
			(Creator<I>::Wrap(a_ui), ...);
		}
	}

	void Install()
	{
		auto ui = RE::UI::GetSingleton();
		if (!ui) {
			logger::error("UI singleton missing");
			return;
		}
		WrapAll(ui, std::make_index_sequence<kMenus.size()>{});
		static MenuSink sink;
		ui->AddEventSink<RE::MenuOpenCloseEvent>(&sink);
		for (auto m : kMenus) {  // menus that already exist (the HUD)
			if (auto menu = ui->GetMenu(m)) {
				InstallOn(m, menu->uiMovie.get());
			}
		}
	}
}
