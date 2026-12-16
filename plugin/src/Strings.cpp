#include "Strings.h"

#include "Settings.h"

namespace ds
{
	namespace
	{
		// Reads a file through the game's own resource system, so it sees loose files
		// and every loaded archive exactly like the engine does.
		struct GameFile : RE::BSResourceNiBinaryStream
		{
			explicit GameFile(const std::string& a_path) :
				RE::BSResourceNiBinaryStream(a_path) {}

			std::uint32_t ReadSome(void* a_buf, std::uint32_t a_len)
			{
				std::uint32_t component = 1;
				return binary_read(a_buf, a_len, &component, 1);
			}
		};

		std::unique_ptr<std::string> ReadGameFile(const std::string& a_path)
		{
			GameFile file(a_path);
			if (!file.good()) {
				return nullptr;
			}
			auto              out = std::make_unique<std::string>();
			std::vector<char> buf(1 << 16);
			for (;;) {
				const auto n = file.ReadSome(buf.data(), static_cast<std::uint32_t>(buf.size()));
				if (n == 0) {
					break;
				}
				out->append(buf.data(), n);
				if (n < buf.size()) {
					break;
				}
			}
			return out;
		}

		std::uint32_t U32(std::string_view a_data, std::size_t a_pos)
		{
			std::uint32_t v;
			std::memcpy(&v, a_data.data() + a_pos, 4);
			return v;
		}

		// .STRINGS: zero-terminated; .DLSTRINGS/.ILSTRINGS: u32 length prefix.
		std::unordered_map<std::uint32_t, std::string_view> ParseTable(std::string_view a_data, bool a_lengthed)
		{
			std::unordered_map<std::uint32_t, std::string_view> out;
			if (a_data.size() < 8) {
				return out;
			}
			const auto        count = U32(a_data, 0);
			const std::size_t base = 8 + static_cast<std::size_t>(count) * 8;
			if (base > a_data.size()) {
				return out;
			}
			out.reserve(count);
			for (std::uint32_t k = 0; k < count; ++k) {
				const auto  id = U32(a_data, 8 + k * 8);
				std::size_t p = base + U32(a_data, 12 + k * 8);
				if (p >= a_data.size()) {
					continue;
				}
				std::string_view s;
				if (a_lengthed) {
					if (p + 4 > a_data.size()) {
						continue;
					}
					const auto len = U32(a_data, p);
					p += 4;
					if (p + len > a_data.size()) {
						continue;
					}
					s = a_data.substr(p, len);
					while (!s.empty() && s.back() == '\0') {
						s.remove_suffix(1);
					}
				} else {
					const auto e = a_data.find('\0', p);
					s = a_data.substr(p, (e == std::string_view::npos ? a_data.size() : e) - p);
				}
				out.emplace(id, s);
			}
			return out;
		}

		std::string_view TrimView(std::string_view a_s)
		{
			while (!a_s.empty() && std::isspace(static_cast<unsigned char>(a_s.front()))) {
				a_s.remove_prefix(1);
			}
			while (!a_s.empty() && std::isspace(static_cast<unsigned char>(a_s.back()))) {
				a_s.remove_suffix(1);
			}
			return a_s;
		}

		bool IEquals(std::string_view a, std::string_view b)
		{
			return a.size() == b.size() &&
			       std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) {
					   return std::tolower(static_cast<unsigned char>(x)) == std::tolower(static_cast<unsigned char>(y));
				   });
		}

		// Splits "a <b> c <d>" into literals {"a ", " c ", ""} and tags {"b", "d"}.
		// Length of a printf conversion at a_text[a_i] == '%' ("%s", "%d", "%.0f"), or 0.
		std::size_t PrintfLen(std::string_view a_text, std::size_t a_i)
		{
			const auto  digit = [&](std::size_t j) { return j < a_text.size() && std::isdigit(static_cast<unsigned char>(a_text[j])); };
			std::size_t j = a_i + 1;
			while (j < a_text.size() && "-+0#"sv.find(a_text[j]) != std::string_view::npos) {
				++j;
			}
			while (digit(j)) {
				++j;
			}
			if (j < a_text.size() && a_text[j] == '.') {
				if (!digit(++j)) {
					return 0;
				}
				while (digit(j)) {
					++j;
				}
			}
			return j < a_text.size() && "sdiufxX"sv.find(a_text[j]) != std::string_view::npos ? j + 1 - a_i : 0;
		}

		// Splits text at its tags: <...> (tag body without the brackets) and printf conversions
		// such as %s (kept with the %, which marks them as positional).
		bool SplitTags(std::string_view a_text, std::vector<std::string_view>& a_lits, std::vector<std::string_view>& a_tags)
		{
			std::size_t pos = 0;
			for (std::size_t i = 0; i < a_text.size();) {
				if (a_text[i] == '<') {
					const auto gt = a_text.find('>', i + 1);
					if (gt != std::string_view::npos && a_text.find('<', i + 1) > gt) {
						a_lits.push_back(a_text.substr(pos, i - pos));
						a_tags.push_back(a_text.substr(i + 1, gt - i - 1));
						pos = i = gt + 1;
						continue;
					}
				} else if (a_text[i] == '%') {
					if (i + 1 < a_text.size() && a_text[i + 1] == '%') {
						i += 2;
						continue;
					}
					if (const auto n = PrintfLen(a_text, i)) {
						a_lits.push_back(a_text.substr(pos, i - pos));
						a_tags.push_back(a_text.substr(i, n));
						pos = i = i + n;
						continue;
					}
				}
				++i;
			}
			a_lits.push_back(a_text.substr(pos));
			return !a_tags.empty();
		}

		// Text-replacement tags the engine fills in at runtime (<Alias=Player>, <BaseName>, <mag>...).
		// Anything else in angle brackets (<Laughter>, <NOT BOUND>, <font ...>) is ordinary text.
		bool IsPlaceholder(std::string_view a_tag)
		{
			if (!a_tag.empty() && a_tag.front() == '%') {
				return true;  // printf conversion
			}
			constexpr std::array<std::string_view, 8> kPrefixes{ "alias", "global=", "basename", "mag", "dur", "area", "token", "relationshiprank" };
			for (auto p : kPrefixes) {
				if (a_tag.size() >= p.size() && IEquals(a_tag.substr(0, p.size()), p)) {
					return true;
				}
			}
			return !a_tag.empty() && std::ranges::all_of(a_tag, [](char c) { return std::isdigit(static_cast<unsigned char>(c)) || c == '%'; });
		}

		// Turns non-placeholder tags back into literal text and checks that enough real text is
		// left to identify the line. False when the line can't be used as a pattern.
		bool MakePattern(std::vector<std::string_view>& a_lits, std::vector<std::string_view>& a_tags)
		{
			std::vector<std::string_view> lits{ a_lits[0] };
			std::vector<std::string_view> tags;
			for (std::size_t i = 0; i < a_tags.size(); ++i) {
				if (IsPlaceholder(a_tags[i])) {
					tags.push_back(a_tags[i]);
					lits.push_back(a_lits[i + 1]);
				} else {  // the literal before, "<tag>" and the literal after are contiguous in the source
					auto&       prev = lits.back();
					const char* end = a_lits[i + 1].data() + a_lits[i + 1].size();
					prev = std::string_view(prev.data(), static_cast<std::size_t>(end - prev.data()));
				}
			}
			std::size_t letters = 0;
			for (auto l : lits) {
				letters += static_cast<std::size_t>(std::ranges::count_if(l, [](char c) {
					return std::isalpha(static_cast<unsigned char>(c)) || static_cast<unsigned char>(c) >= 0x80;
				}));
			}
			if (tags.empty() || letters < 8) {  // Cyrillic letters are 2 bytes, so 8 bytes = 4+ letters
				return false;
			}
			a_lits = std::move(lits);
			a_tags = std::move(tags);
			return true;
		}

		// Appends the unescaped field (\\t \\n \\\\) to a_buf and returns a view of it. a_buf must
		// have been reserved large enough that it never reallocates.
		std::string_view Unescape(std::string_view a_field, std::string& a_buf)
		{
			const std::size_t start = a_buf.size();
			for (std::size_t i = 0; i < a_field.size(); ++i) {
				if (a_field[i] == '\\' && i + 1 < a_field.size()) {
					const char n = a_field[++i];
					a_buf += n == 'n' ? '\n' : n == 't' ? '\t' : n;
				} else {
					a_buf += a_field[i];
				}
			}
			return std::string_view(a_buf.data() + start, a_buf.size() - start);
		}

		constexpr std::array<std::string_view, 3> kExt{ "strings", "dlstrings", "ilstrings" };
	}

	std::unique_ptr<std::string> ReadDataFile(const std::string& a_path)
	{
		return ReadGameFile(a_path);
	}

	Translator& Translator::Get()
	{
		static Translator t;
		return t;
	}

	std::size_t Translator::Count() const
	{
		std::shared_lock l(lock_);
		std::size_t      n = 0;
		for (auto& t : tables_) {
			n += t.exact.size();
		}
		return n;
	}

	void Translator::Load(int a_gameLang, int a_secondLang)
	{
		std::unique_lock l(lock_);
		buffers_.clear();
		for (auto& t : tables_) {
			t.exact.clear();
			t.tagged.clear();
			t.fix.clear();
			t.fixTagged.clear();
			t.similar.Clear();
			t.similarFix.Clear();
		}
		gameLang_ = a_gameLang;
		secondLang_ = a_secondLang;
		ready_ = false;
		if (a_secondLang < 0 || a_secondLang == a_gameLang) {
			logger::info("Second language is the game language; nothing to translate");
			return;
		}

		auto dh = RE::TESDataHandler::GetSingleton();
		if (!dh) {
			return;
		}
		std::size_t files = 0;
		for (auto file : dh->files) {
			if (!file || !file->IsLocalized()) {
				continue;
			}
			std::string stem(file->GetFilename());
			if (const auto dot = stem.rfind('.'); dot != std::string::npos) {
				stem.resize(dot);
			}
			for (int k = 0; k < static_cast<int>(Kind::kCount); ++k) {
				const auto gamePath = std::format("Strings/{}_{}.{}", stem, kLangFiles[a_gameLang], kExt[k]);
				const auto secondPath = std::format("Strings/{}_{}.{}", stem, kLangFiles[a_secondLang], kExt[k]);
				auto       gameBuf = ReadGameFile(gamePath);
				auto       secondBuf = ReadGameFile(secondPath);
				if (!gameBuf || !secondBuf) {
					if (k == 0) {
						logger::info("  {}: no {} tables ({} / {})", stem, kExt[k], gameBuf ? "ok" : "missing", secondBuf ? "ok" : "missing");
					}
					continue;
				}
				const bool lengthed = k != 0;
				const auto game = ParseTable(*gameBuf, lengthed);
				const auto second = ParseTable(*secondBuf, lengthed);
				auto&      table = tables_[k];
				std::size_t added = 0;
				for (const auto& [id, g] : game) {
					const auto it = second.find(id);
					if (it == second.end()) {
						continue;
					}
					const auto gv = TrimView(g);
					const auto xv = TrimView(it->second);
					if (gv.empty() || xv.empty() || gv == xv) {
						continue;
					}
					if (table.exact.emplace(gv, xv).second) {
						++added;
						Tagged t;
						if (SplitTags(gv, t.lits, t.tags) && MakePattern(t.lits, t.tags)) {
							t.target = xv;
							table.tagged.push_back(std::move(t));
						}
					}
					AddFix(table, xv, gv);
				}
				// Vanilla spoken lines never contain line breaks; v1 of this mod added them.
				const auto withBreaks = std::ranges::count_if(game, [](const auto& e) { return e.second.find('\n') != std::string_view::npos; });
				if (k == 2 && withBreaks > 100) {
					logger::warn("  {}: the game-language dialogue table already contains two languages."
								 " Remove the old loose Strings files from Dual Subtitles v1.", stem);
				}
				buffers_.push_back(std::move(gameBuf));
				buffers_.push_back(std::move(secondBuf));
				logger::info("  {}.{}: {} lines", stem, kExt[k], added);
			}
			++files;
		}
		const auto fromMods = LoadModTables();
		for (auto& t : tables_) {
			t.similar.Build(t.exact);
			t.similarFix.Build(t.fix);
		}
		ready_ = true;
		std::size_t total = 0;
		for (auto& t : tables_) {
			total += t.exact.size();
		}
		logger::info("Loaded {} localized plugins and {} lines for English-only mods, {} {}->{} lines",
			files, fromMods, total, kLangFiles[a_gameLang], kLangFiles[a_secondLang]);
	}

	// Data/SKSE/Plugins/DualSubs/mods/<plugin>.<game>_<second>.tsv, made by the modtables tool for mods
	// whose text is English only: "kind<TAB>english<TAB>translation[<TAB>source]", kind s/d/i.
	std::size_t Translator::LoadModTables()
	{
		const std::filesystem::path dir{ "Data/SKSE/Plugins/DualSubs/mods" };
		std::error_code             ec;
		if (!std::filesystem::is_directory(dir, ec)) {
			return 0;
		}
		// <plugin>.<game>_<second>.tsv translates the mod's text; <plugin>.<second>_<game>.tsv is the
		// other way round: the mod's text is in the second language and the file gives the game's.
		const auto  forward = std::format(".{}_{}.tsv", kLangFiles[gameLang_], kLangFiles[secondLang_]);
		const auto  backward = std::format(".{}_{}.tsv", kLangFiles[secondLang_], kLangFiles[gameLang_]);
		std::size_t added = 0;
		for (const auto& entry : std::filesystem::directory_iterator(dir, ec)) {
			auto name = entry.path().filename().string();
			std::ranges::transform(name, name.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
			const bool isForward = name.ends_with(forward);
			if (!isForward && !name.ends_with(backward)) {
				continue;
			}
			std::ifstream     in(entry.path(), std::ios::binary);
			const std::string raw((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
			auto              buf = std::make_unique<std::string>();
			buf->reserve(raw.size() + 1);
			std::size_t      n = 0;
			std::string_view rest(raw);
			while (!rest.empty()) {
				const auto nl = rest.find('\n');
				auto       line = rest.substr(0, nl);
				rest = nl == std::string_view::npos ? std::string_view{} : rest.substr(nl + 1);
				if (!line.empty() && line.back() == '\r') {
					line.remove_suffix(1);
				}
				if (line.size() < 3 || line[0] == '#' || line[1] != '\t') {
					continue;
				}
				const int k = line[0] == 's' ? 0 : line[0] == 'd' ? 1 : line[0] == 'i' ? 2 : -1;
				const auto t2 = line.find('\t', 2);
				if (k < 0 || t2 == std::string_view::npos) {
					continue;
				}
				const auto t3 = line.find('\t', t2 + 1);
				const auto en = TrimView(Unescape(line.substr(2, t2 - 2), *buf));
				const auto xl = TrimView(Unescape(line.substr(t2 + 1, (t3 == std::string_view::npos ? line.size() : t3) - t2 - 1), *buf));
				if (en.empty() || xl.empty() || en == xl) {
					continue;
				}
				auto& table = tables_[k];
				if (!isForward) {
					if (!table.exact.contains(en) && AddFix(table, en, xl)) {
						++n;
					}
				} else if (table.exact.emplace(en, xl).second) {  // the game's own tables win
					++n;
					Tagged t;
					if (SplitTags(en, t.lits, t.tags) && MakePattern(t.lits, t.tags)) {
						t.target = xl;
						table.tagged.push_back(std::move(t));
					}
				}
			}
			buffers_.push_back(std::move(buf));
			logger::info("  mods/{}: {} lines{}", name, n, isForward ? "" : " (shown in the game language)");
			added += n;
		}
		return added;
	}

	std::optional<std::string> Translator::MatchTagged(const std::vector<Tagged>& a_patterns, std::string_view a_text, const NameMap* a_names) const
	{
		for (const auto& t : a_patterns) {
			const auto& first = t.lits.front();
			const auto& last = t.lits.back();
			if (a_text.size() < first.size() + last.size() || !a_text.starts_with(first) || !a_text.ends_with(last)) {
				continue;
			}
			// Walk the literals in order and capture what replaced each tag.
			std::vector<std::string_view> caps;
			caps.reserve(t.tags.size());
			std::size_t pos = first.size();
			const std::size_t end = a_text.size() - last.size();
			bool          ok = true;
			for (std::size_t i = 0; i < t.tags.size(); ++i) {
				const auto& next = t.lits[i + 1];
				if (i + 1 == t.tags.size()) {
					if (end < pos) {
						ok = false;
						break;
					}
					caps.push_back(a_text.substr(pos, end - pos));
					pos = end;
				} else if (next.empty()) {
					caps.push_back({});
				} else {
					const auto f = a_text.find(next, pos);
					if (f == std::string_view::npos || f > end) {
						ok = false;
						break;
					}
					caps.push_back(a_text.substr(pos, f - pos));
					pos = f + next.size();
				}
			}
			if (!ok) {
				continue;
			}
			// Put the captured values into the translation's tags with the same name.
			std::vector<std::string_view> xl, xt;
			SplitTags(t.target, xl, xt);
			std::string out(xl[0]);
			std::size_t printfSeen = 0;
			for (std::size_t i = 0; i < xt.size(); ++i) {
				bool replaced = false;
				if (xt[i].starts_with('%')) {
					// printf conversions go by position; a captured name (%s = "Health") is translated too
					std::size_t k = 0;
					for (std::size_t j = 0; j < t.tags.size() && !replaced; ++j) {
						if (t.tags[j].starts_with('%') && k++ == printfSeen) {
							const auto cap = TrimView(caps[j]);
							const auto name = a_names ? a_names->find(cap) : NameMap::const_iterator{};
							out += a_names && name != a_names->end() ? name->second : caps[j];
							replaced = true;
						}
					}
					++printfSeen;
					if (!replaced) {
						out += xt[i];
					}
				} else {
					for (std::size_t j = 0; j < t.tags.size(); ++j) {
						if (IEquals(t.tags[j], xt[i])) {
							out += caps[j];
							replaced = true;
							break;
						}
					}
					if (!replaced) {
						out += '<';
						out += xt[i];
						out += '>';
					}
				}
				out += xl[i + 1];
			}
			return out;
		}
		return std::nullopt;
	}

	std::optional<std::string> Translator::Translate(Kind a_kind, std::string_view a_text) const
	{
		std::shared_lock l(lock_);
		if (!ready_) {
			return std::nullopt;
		}
		const auto& table = tables_[static_cast<int>(a_kind)];
		const auto  key = TrimView(a_text);
		if (key.empty()) {
			return std::nullopt;
		}
		if (const auto it = table.exact.find(key); it != table.exact.end()) {
			return std::string(it->second);
		}
		if (auto tagged = MatchTagged(table.tagged, key, &tables_[0].exact)) {
			return tagged;
		}
		if (auto close = table.similar.Find(key)) {  // edited by a mod (the Unofficial Patch's typo fixes)
			return std::string(*close);
		}
		return std::nullopt;
	}

	std::optional<std::string> Translator::TranslateAny(std::string_view a_text) const
	{
		for (auto k : { Kind::kStrings, Kind::kDLStrings, Kind::kILStrings }) {
			if (auto r = Translate(k, a_text)) {
				return r;
			}
		}
		return std::nullopt;
	}

	bool Translator::AddFix(Table& a_table, std::string_view a_second, std::string_view a_game)
	{
		if (!a_table.fix.emplace(a_second, a_game).second) {
			return false;
		}
		Tagged t;
		if (SplitTags(a_second, t.lits, t.tags) && MakePattern(t.lits, t.tags)) {
			t.target = a_game;
			a_table.fixTagged.push_back(std::move(t));
		}
		return true;
	}

	std::optional<std::string> Translator::Fix(Kind a_kind, std::string_view a_text) const
	{
		std::shared_lock l(lock_);
		if (!ready_) {
			return std::nullopt;
		}
		const auto& table = tables_[static_cast<int>(a_kind)];
		const auto  key = TrimView(a_text);
		if (key.empty()) {
			return std::nullopt;
		}
		if (const auto it = table.fix.find(key); it != table.fix.end()) {
			return std::string(it->second);
		}
		if (auto tagged = MatchTagged(table.fixTagged, key, &tables_[0].fix)) {
			return tagged;
		}
		if (auto close = table.similarFix.Find(key)) {
			return std::string(*close);
		}
		return std::nullopt;
	}

	Found Translator::Lookup(Kind a_kind, std::string_view a_text) const
	{
		if (auto x = Translate(a_kind, a_text)) {
			return { std::string(a_text), std::move(x) };
		}
		if (auto g = Fix(a_kind, a_text)) {
			return { std::move(*g), std::string(TrimView(a_text)) };
		}
		return { std::string(a_text), std::nullopt };
	}

	Found Translator::LookupAny(std::string_view a_text) const
	{
		if (auto x = TranslateAny(a_text)) {
			return { std::string(a_text), std::move(x) };
		}
		for (auto k : { Kind::kStrings, Kind::kDLStrings, Kind::kILStrings }) {
			if (auto g = Fix(k, a_text)) {
				return { std::move(*g), std::string(TrimView(a_text)) };
			}
		}
		return { std::string(a_text), std::nullopt };
	}
}
