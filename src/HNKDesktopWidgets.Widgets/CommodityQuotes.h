#pragma once

#include <array>
#include <chrono>
#include <optional>
#include <stop_token>
#include <string_view>

namespace mw::widgets {

	struct CommodityQuote {
		double price;
		std::chrono::sys_seconds time;
		bool delayed = false;
	};

	enum class Commodity { Gold, Brent, Wti, Count };
	using CommodityQuotes = std::array<std::optional<CommodityQuote>, static_cast<size_t>(Commodity::Count)>;

	std::optional<CommodityQuote> ParseSpotGold(std::wstring_view body);
	void ParseCrudeFutures(std::wstring_view body, CommodityQuotes& quotes);
	CommodityQuotes FetchCommodityQuotes(std::stop_token stop);

}
