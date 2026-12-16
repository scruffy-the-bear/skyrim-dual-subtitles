#pragma once

namespace ds
{
	// Finds the entry whose key is almost the same as a text: a line another mod lightly edited
	// (the Unofficial Patch fixes a typo or a comma), so the official translation still applies.
	// Only long lines (6+ words) are considered, and they must be 90% identical.
	class NearIndex
	{
	public:
		using Map = std::unordered_map<std::string_view, std::string_view>;

		void Build(const Map& a_map);
		void Clear();

		// The value of the closest key, or nullopt. Thread-safe once built (lookups are cached).
		[[nodiscard]] std::optional<std::string_view> Find(std::string_view a_text) const;

	private:
		std::vector<std::pair<std::string_view, std::string_view>> entries_;
		std::unordered_map<std::string, std::vector<std::uint32_t>> postings_;  // word -> entries containing it

		mutable std::mutex                                                     cacheLock_;
		mutable std::unordered_map<std::string, std::optional<std::string_view>> cache_;
	};
}
