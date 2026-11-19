#pragma once

#include "Configuration.h"
#include "Widget.h"

#include <pdh.h>

#include <memory>
#include <optional>
#include <string>

namespace mw::widgets {

	class SystemMonitorWidget final : public core::Widget {
	public:
		explicit SystemMonitorWidget(core::WidgetConfiguration configuration);

		std::wstring_view Type() const override;
		std::wstring_view DisplayText() const override;
		int SamplingIntervalMs() const noexcept { return configuration_.samplingIntervalMs; }
		void Attach(HWND window) override;
		void Detach() override;
		void OnTimer() override;
		UINT NextTimerDelayMs() const override;
		void Paint(rendering::D2DRenderer& renderer, rendering::DirectWriteRenderer& text) override;

	private:
		std::wstring_view Label() const noexcept;
		std::optional<DWORD> SampleProcessorUsage();

		core::WidgetConfiguration configuration_;
		std::unique_ptr<void, decltype(&PdhCloseQuery)> query_{ nullptr, &PdhCloseQuery };
		PDH_HCOUNTER counter_ = nullptr;
		std::optional<DWORD> load_;
		std::wstring percentageText_ = L"--";
		std::wstring displayText_;
	};

}
