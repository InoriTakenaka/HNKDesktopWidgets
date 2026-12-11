#pragma once

#include "CommodityQuotes.h"
#include "Configuration.h"
#include "Widget.h"

#include <array>
#include <mutex>
#include <thread>

namespace mw::widgets {

	class CommodityWidget final : public core::Widget {
	public:
		explicit CommodityWidget(const core::WidgetConfiguration& configuration);
		~CommodityWidget() override;

		std::wstring_view Type() const override;
		std::wstring_view DisplayText() const override;
		void Attach(HWND window) override;
		void Detach() override;
		void OnTimer() override;
		UINT NextTimerDelayMs() const override;
		void OnAsyncUpdate() override;
		void MenuItems(std::vector<core::WidgetMenuItem>& items) const override;
		void OnMenuItem(int id) override;
		void Paint(rendering::D2DRenderer& renderer, rendering::DirectWriteRenderer& text) override;

	private:
		void StartFetch();
		void UpdateDisplayText();
		std::wstring QuoteDetail(size_t index) const;
		std::wstring QuotePrice(size_t index) const;

		UINT refreshIntervalMs_;
		HWND window_ = nullptr;
		bool attemptedFetch_ = false;
		CommodityQuotes quotes_;
		std::array<bool, static_cast<size_t>(Commodity::Count)> failed_{};
		std::wstring displayText_;
		std::mutex pendingMutex_;
		std::optional<CommodityQuotes> pending_;
		std::jthread worker_;
	};

}
