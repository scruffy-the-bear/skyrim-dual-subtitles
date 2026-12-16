#include "Near.h"

namespace ds
{
	namespace
	{
		constexpr std::size_t kMinBytes = 30;
		constexpr std::size_t kMinWords = 6;
		constexpr double      kMinRatio = 0.90;

		bool WordByte(unsigned char c) { return std::isalnum(c) || c >= 0x80; }

		// Lower-cased words; the long ones (4+ bytes) are the ones indexed.
		std::vector<std::string> Words(std::string_view a_text, std::size_t& a_count)
		{
			std::vector<std::string> out;
			a_count = 0;
			std::size_t i = 0;
			while (i < a_text.size()) {
				while (i < a_text.size() && !WordByte(static_cast<unsigned char>(a_text[i]))) {
					++i;
				}
				const auto start = i;
				while (i < a_text.size() && WordByte(static_cast<unsigned char>(a_text[i]))) {
					++i;
				}
				if (i > start) {
					++a_count;
					if (i - start >= 4) {
						std::string w(a_text.substr(start, i - start));
						for (auto& c : w) {
							c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
						}
						out.push_back(std::move(w));
					}
				}
			}
			std::ranges::sort(out);
			out.erase(std::unique(out.begin(), out.end()), out.end());
			return out;
		}

		// Edit distance, or a_max + 1 once it is certain to exceed a_max (banded).
		std::size_t Distance(std::string_view a, std::string_view b, std::size_t a_max)
		{
			if (a.size() > b.size()) {
				std::swap(a, b);
			}
			if (b.size() - a.size() > a_max) {
				return a_max + 1;
			}
			const std::size_t       inf = a_max + 1;
			std::vector<std::size_t> prev(a.size() + 1), cur(a.size() + 1);
			for (std::size_t j = 0; j <= a.size(); ++j) {
				prev[j] = j;
			}
			for (std::size_t i = 1; i <= b.size(); ++i) {
				const std::size_t lo = i > a_max ? i - a_max : 1;
				const std::size_t hi = (std::min)(a.size(), i + a_max);
				cur[0] = i <= a_max ? i : inf;
				if (lo > 1) {
					cur[lo - 1] = inf;
				}
				std::size_t best = cur[0];
				for (std::size_t j = lo; j <= hi; ++j) {
					const std::size_t sub = prev[j - 1] + (a[j - 1] == b[i - 1] ? 0 : 1);
					const std::size_t del = prev[j] + 1;
					const std::size_t ins = cur[j - 1] + 1;
					cur[j] = (std::min)({ sub, del, ins, inf });
					best = (std::min)(best, cur[j]);
				}
				if (hi < a.size()) {
					cur[hi + 1] = inf;
				}
				if (best > a_max) {
					return inf;
				}
				std::swap(prev, cur);
			}
			return (std::min)(prev[a.size()], inf);
		}
	}

	void NearIndex::Clear()
	{
		entries_.clear();
		postings_.clear();
		std::scoped_lock l(cacheLock_);
		cache_.clear();
	}

	void NearIndex::Build(const Map& a_map)
	{
		Clear();
		for (const auto& [key, value] : a_map) {
			std::size_t count = 0;
			if (key.size() < kMinBytes) {
				continue;
			}
			auto words = Words(key, count);
			if (count < kMinWords) {
				continue;
			}
			const auto id = static_cast<std::uint32_t>(entries_.size());
			entries_.emplace_back(key, value);
			for (auto& w : words) {
				postings_[std::move(w)].push_back(id);
			}
		}
	}

	std::optional<std::string_view> NearIndex::Find(std::string_view a_text) const
	{
		if (entries_.empty() || a_text.size() < kMinBytes) {
			return std::nullopt;
		}
		std::size_t count = 0;
		const auto  words = Words(a_text, count);
		if (count < kMinWords) {
			return std::nullopt;
		}
		const std::string cacheKey(a_text);
		{
			std::scoped_lock l(cacheLock_);
			if (const auto it = cache_.find(cacheKey); it != cache_.end()) {
				return it->second;
			}
		}

		// The rarest words of the text pick the candidates.
		std::vector<const std::vector<std::uint32_t>*> lists;
		for (const auto& w : words) {
			if (const auto it = postings_.find(w); it != postings_.end() && it->second.size() <= 4000) {
				lists.push_back(&it->second);
			}
		}
		std::ranges::sort(lists, {}, [](auto* l) { return l->size(); });
		if (lists.size() > 4) {
			lists.resize(4);
		}
		std::unordered_map<std::uint32_t, int> hits;
		for (auto* l : lists) {
			for (auto id : *l) {
				++hits[id];
			}
		}
		const int need = lists.size() >= 2 ? 2 : 1;
		std::vector<std::pair<int, std::uint32_t>> cands;
		for (const auto& [id, n] : hits) {
			const auto len = entries_[id].first.size();
			const auto longer = (std::max)(len, a_text.size());
			const auto diff = len > a_text.size() ? len - a_text.size() : a_text.size() - len;
			if (n >= need && static_cast<double>(diff) <= longer * (1.0 - kMinRatio)) {
				cands.emplace_back(-n, id);
			}
		}
		std::ranges::sort(cands);
		if (cands.size() > 40) {
			cands.resize(40);
		}
		std::optional<std::string_view> best;
		double                          bestRatio = kMinRatio;
		for (const auto& [neg, id] : cands) {
			const auto& key = entries_[id].first;
			const auto  longer = (std::max)(key.size(), a_text.size());
			const auto  maxDist = static_cast<std::size_t>(longer * (1.0 - kMinRatio));
			const auto  d = Distance(key, a_text, maxDist);
			if (d > maxDist) {
				continue;
			}
			const double ratio = 1.0 - static_cast<double>(d) / static_cast<double>(longer);
			if (ratio >= bestRatio) {
				bestRatio = ratio;
				best = entries_[id].second;
			}
		}
		std::scoped_lock l(cacheLock_);
		if (cache_.size() > 8192) {
			cache_.clear();
		}
		cache_.emplace(cacheKey, best);
		return best;
	}
}
