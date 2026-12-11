#include "CommodityQuotes.h"

#include "Https.h"

#include <winrt/Windows.Data.Json.h>
#include <winrt/Windows.Foundation.Collections.h>

#include <algorithm>
#include <charconv>
#include <cmath>
#include <limits>

#pragma comment(lib, "windowsapp.lib")

namespace mw::widgets {
	namespace {
		using namespace std::chrono;
		using namespace winrt::Windows::Data::Json;

		std::optional<sys_seconds> ParseQuoteTime(std::wstring_view value) {
			// Gold API uses UTC. CNBC includes a numeric offset and may include milliseconds.
			if (value.size() < 20 || value[4] != L'-' || value[7] != L'-' ||
			    value[10] != L'T' || value[13] != L':' || value[16] != L':') {
				return std::nullopt;
			}

			const auto number = [](std::wstring_view digits) {
				int result = 0;
				for (wchar_t digit : digits) {
					if (digit < L'0' || digit > L'9') {
						return -1;
					}
					result = result * 10 + (digit - L'0');
				}
				return result;
			};
			const year_month_day date = year(number(value.substr(0, 4))) /
			    number(value.substr(5, 2)) / number(value.substr(8, 2));
			const int hour = number(value.substr(11, 2));
			const int minute = number(value.substr(14, 2));
			const int second = number(value.substr(17, 2));
			if (!date.ok() || int(date.year()) < 2000 || hour < 0 || hour > 23 ||
			    minute < 0 || minute > 59 || second < 0 || second > 59) {
				return std::nullopt;
			}

			auto zone = value.substr(19);
			if (zone.starts_with(L".")) {
				const size_t end = zone.find_first_not_of(L"0123456789", 1);
				if (end == 1 || end == std::wstring_view::npos) {
					return std::nullopt;
				}
				zone.remove_prefix(end);
			}
			auto offset = minutes::zero();
			if (zone != L"Z") {
				if ((zone.size() != 5 && (zone.size() != 6 || zone[3] != L':')) ||
				    (zone.front() != L'+' && zone.front() != L'-')) {
					return std::nullopt;
				}
				const int offsetHour = number(zone.substr(1, 2));
				const int offsetMinute = number(zone.substr(zone.size() - 2));
				if (offsetHour < 0 || offsetHour > 23 || offsetMinute < 0 || offsetMinute > 59) {
					return std::nullopt;
				}
				offset = (hours(offsetHour) + minutes(offsetMinute)) * (zone.front() == L'-' ? -1 : 1);
			}
			return sys_days(date) + hours(hour) + minutes(minute) + seconds(second) - offset;
		}

		std::optional<double> ParsePrice(const winrt::hstring& lastPrice) {
			auto value = winrt::to_string(lastPrice);
			value.erase(std::remove(value.begin(), value.end(), ','), value.end());
			double price = 0.0;
			const auto result = std::from_chars(value.data(), value.data() + value.size(), price);
			if (result.ec != std::errc{} || result.ptr != value.data() + value.size() || !std::isfinite(price)) {
				return std::nullopt;
			}
			return price;
		}

		void ReadFuturesRow(const JsonObject& row, CommodityQuotes& quotes) {
			const auto symbol = row.GetNamedString(L"symbol", L"");
			if (symbol != L"@LCO.1" && symbol != L"@CL.1") {
				return;
			}
			if (row.GetNamedNumber(L"code", -1) != 0 || row.GetNamedString(L"currencyCode", L"") != L"USD" ||
			    row.GetNamedString(L"subType", L"") != L"Future") {
				return;
			}
			const auto price = ParsePrice(row.GetNamedString(L"last", L""));
			const auto time = ParseQuoteTime(row.GetNamedString(L"last_time", L""));
			if (price && time) {
				const auto index = static_cast<size_t>(symbol == L"@LCO.1" ? Commodity::Brent : Commodity::Wti);
				const bool delayed = row.GetNamedString(L"realTime", L"") != L"true";
				quotes[index] = CommodityQuote{ *price, *time, delayed };
			}
		}
	}

	std::optional<CommodityQuote> ParseSpotGold(std::wstring_view body) {
		JsonObject quote{ nullptr };
		if (!JsonObject::TryParse(winrt::hstring(body), quote) ||
		    quote.GetNamedString(L"symbol", L"") != L"XAU" ||
		    quote.GetNamedString(L"currency", L"") != L"USD") {
			return std::nullopt;
		}
		const auto price = quote.GetNamedNumber(L"price", std::numeric_limits<double>::quiet_NaN());
		const auto time = ParseQuoteTime(quote.GetNamedString(L"updatedAt", L""));
		if (!std::isfinite(price) || price <= 0.0 || !time) {
			return std::nullopt;
		}
		return CommodityQuote{ price, *time };
	}

	void ParseCrudeFutures(std::wstring_view body, CommodityQuotes& quotes) {
		JsonObject root{ nullptr };
		if (!JsonObject::TryParse(winrt::hstring(body), root)) {
			return;
		}
		const auto result = root.GetNamedObject(L"FormattedQuoteResult", nullptr);
		if (!result) {
			return;
		}
		const auto rows = result.GetNamedValue(L"FormattedQuote", nullptr);
		if (!rows) {
			return;
		}
		if (rows.ValueType() == JsonValueType::Object) {
			ReadFuturesRow(rows.GetObject(), quotes);
		} else if (rows.ValueType() == JsonValueType::Array) {
			const auto array = rows.GetArray();
			for (uint32_t index = 0; index < array.Size(); ++index) {
				const auto row = array.GetAt(index);
				if (row.ValueType() == JsonValueType::Object) {
					ReadFuturesRow(row.GetObject(), quotes);
				}
			}
		}
	}

	CommodityQuotes FetchCommodityQuotes(std::stop_token stop) {
		CommodityQuotes quotes;
		const InternetHandle session(WinHttpOpen(L"HNKDesktopWidgets/1.0",
		    WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0));
		if (!session) {
			return quotes;
		}
		WinHttpSetTimeouts(session.get(), 3000, 3000, 4000, 4000);
		DWORD connectRetries = 2;
		WinHttpSetOption(session.get(), WINHTTP_OPTION_CONNECT_RETRIES, &connectRetries, sizeof(connectRetries));

		try {
			const auto response = HttpGet(session.get(), L"api.gold-api.com", L"/price/XAU");
			if (response.status == 200) {
				quotes[static_cast<size_t>(Commodity::Gold)] = ParseSpotGold(winrt::to_hstring(response.body));
			}
		} catch (const winrt::hresult_error&) {
			// A malformed or unavailable feed must not erase the other feed's quotes.
		} catch (const std::runtime_error&) {
		}

		if (!stop.stop_requested()) {
			try {
				const auto response = HttpGet(session.get(), L"quote.cnbc.com",
				    L"/quote-html-webservice/restQuote/symbolType/symbol?symbols=%40LCO.1%7C%40CL.1"
				    L"&requestMethod=itv&noform=1&partnerId=2&fund=1&exthrs=1&output=json");
				if (response.status == 200) {
					ParseCrudeFutures(winrt::to_hstring(response.body), quotes);
				}
			} catch (const winrt::hresult_error&) {
			} catch (const std::runtime_error&) {
			}
		}
		return quotes;
	}

}
