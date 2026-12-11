#include "CommodityWidget.h"

#include "D2DRenderer.h"
#include "DirectWriteRenderer.h"

#include <winrt/base.h>

#include <algorithm>
#include <format>
#include <system_error>
#include <utility>

namespace mw::widgets {
	namespace {
		using namespace std::chrono;
		using namespace std::chrono_literals;
		using rendering::TextTone;

		constexpr int RefreshCommand = 1;
		constexpr int MinimumIntervalMs = 30000;
		constexpr std::wstring_view Labels[] = {
			L"London gold spot", L"Brent crude futures", L"WTI crude futures"
		};
		constexpr std::wstring_view Units[] = { L"USD/troy oz", L"USD/bbl", L"USD/bbl" };
		constexpr std::wstring_view Symbols[] = { L"XAU/USD", L"ICE", L"NYMEX" };
	}

	CommodityWidget::CommodityWidget(const core::WidgetConfiguration& configuration)
	    : Widget(configuration.id),
	      refreshIntervalMs_(static_cast<UINT>(std::max(MinimumIntervalMs, configuration.refreshIntervalMs))) {
		UpdateDisplayText();
	}

	CommodityWidget::~CommodityWidget() {
		Detach();
	}

	std::wstring_view CommodityWidget::Type() const {
		return L"commodities";
	}

	std::wstring_view CommodityWidget::DisplayText() const {
		return displayText_;
	}

	void CommodityWidget::Attach(HWND window) {
		window_ = window;
		StartFetch();
	}

	void CommodityWidget::Detach() {
		window_ = nullptr;
		if (worker_.joinable()) {
			worker_.request_stop();
			worker_.join();
		}
		pending_.reset();
	}

	void CommodityWidget::OnTimer() {
		OnAsyncUpdate();
		StartFetch();
	}

	UINT CommodityWidget::NextTimerDelayMs() const {
		return refreshIntervalMs_;
	}

	void CommodityWidget::MenuItems(std::vector<core::WidgetMenuItem>& items) const {
		items.push_back({ RefreshCommand, L"Refresh quotes" });
	}

	void CommodityWidget::OnMenuItem(int id) {
		if (id == RefreshCommand) {
			OnAsyncUpdate();
			StartFetch();
			RequestTimerReschedule();
		}
	}

	void CommodityWidget::StartFetch() {
		if (window_ == nullptr || worker_.joinable()) {
			return;
		}
		try {
			worker_ = std::jthread([this, window = window_](std::stop_token stop) {
				CommodityQuotes result;
				try {
					winrt::init_apartment();
					result = FetchCommodityQuotes(stop);
					winrt::uninit_apartment();
				} catch (const winrt::hresult_error&) {
				}
				if (!stop.stop_requested()) {
					{
						const std::lock_guard lock(pendingMutex_);
						pending_ = std::move(result);
					}
					PostMessageW(window, AsyncUpdateMessage, 0, 0);
				}
			});
		} catch (const std::system_error&) {
			attemptedFetch_ = true;
			failed_.fill(true);
			UpdateDisplayText();
			RequestRedraw();
		}
	}

	void CommodityWidget::OnAsyncUpdate() {
		std::optional<CommodityQuotes> result;
		{
			const std::lock_guard lock(pendingMutex_);
			result = std::exchange(pending_, std::nullopt);
		}
		if (!result) {
			return;
		}
		worker_.join();
		attemptedFetch_ = true;
		for (size_t index = 0; index < quotes_.size(); ++index) {
			const auto& quote = (*result)[index];
			failed_[index] = !quote || (quotes_[index] && quote->time < quotes_[index]->time);
			if (!failed_[index]) {
				quotes_[index] = quote;
			}
		}
		UpdateDisplayText();
		RequestRedraw();
	}

	std::wstring CommodityWidget::QuotePrice(size_t index) const {
		return quotes_[index] ? std::format(L"{:.2f}", quotes_[index]->price) : L"—";
	}

	std::wstring CommodityWidget::QuoteDetail(size_t index) const {
		const auto& quote = quotes_[index];
		if (!quote) {
			return attemptedFetch_ ? L"Unavailable" : L"Loading quote…";
		}
		const bool gold = index == static_cast<size_t>(Commodity::Gold);
		const auto age = system_clock::now() - quote->time;
		const bool old = gold ? age > 2min : age > 30min;
		const std::wstring_view status = failed_[index] ? L" · Refresh failed" : old ? L" · Last quote" : L"";
		return std::format(L"{:%m-%d %H:%M:%S} UTC{}{}", quote->time, quote->delayed ? L" · Delayed" : L"", status);
	}

	void CommodityWidget::UpdateDisplayText() {
		displayText_ = L"Commodities";
		for (size_t index = 0; index < quotes_.size(); ++index) {
			displayText_ += std::format(L" | {} {} {} ({})", Labels[index], QuotePrice(index),
			    Units[index], QuoteDetail(index));
		}
	}

	void CommodityWidget::Paint(rendering::D2DRenderer& renderer, rendering::DirectWriteRenderer& text) {
		const float padding = 16.0f;
		const float width = renderer.Width() - 2.0f * padding;
		if (width <= 0.0f) {
			return;
		}
		renderer.DrawString(L"Commodities", padding, 10.0f, width, 25.0f, text.TitleFormat());
		renderer.DrawString(L"Gold API · CNBC", padding, 36.0f, width, 19.0f, text.DetailFormat(), TextTone::Secondary);

		const float leftWidth = width * 0.57f;
		for (size_t index = 0; index < quotes_.size(); ++index) {
			const float y = 60.0f + 50.0f * static_cast<float>(index);
			const auto track = renderer.TrackColor();
			renderer.DrawLine(padding, y, padding + width, y, 1.0f, track.red, track.green, track.blue, 0.3f);
			const auto label = std::format(L"{} · {}", Labels[index], Symbols[index]);
			renderer.DrawString(label, padding, y + 4.0f, leftWidth, 22.0f, text.CaptionFormat());
			const auto price = std::format(L"{} {}", QuotePrice(index), Units[index]);
			renderer.DrawString(price, padding + leftWidth + 4.0f, y + 4.0f, width - leftWidth - 4.0f, 22.0f,
			    text.CaptionFormat(), quotes_[index] ? TextTone::Accent : TextTone::Secondary);
			renderer.DrawString(QuoteDetail(index), padding, y + 26.0f, width, 19.0f,
			    text.DetailFormat(), TextTone::Secondary);
		}
	}

}
