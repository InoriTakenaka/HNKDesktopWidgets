#include "SystemMonitorWidget.h"

#include "D2DRenderer.h"
#include "DirectWriteRenderer.h"

#include <pdhmsg.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <unordered_map>
#include <utility>
#include <vector>

#pragma comment(lib, "pdh.lib")

namespace mw::widgets {
	namespace {

		std::optional<DWORD> SampleMemoryUsage() {
			MEMORYSTATUSEX status{};
			status.dwLength = sizeof(status);
			if (GlobalMemoryStatusEx(&status)) {
				return status.dwMemoryLoad;
			}
			return std::nullopt;
		}

		bool HasValidUsage(const PDH_FMT_COUNTERVALUE& value) {
			return (value.CStatus == PDH_CSTATUS_VALID_DATA || value.CStatus == PDH_CSTATUS_NEW_DATA) && std::isfinite(value.doubleValue);
		}

		DWORD UsagePercent(double usage) {
			return static_cast<DWORD>(std::round(std::clamp(usage, 0.0, 100.0)));
		}

		std::optional<DWORD> ReadGpuUsage(PDH_HCOUNTER counter) {
			DWORD bytes = 0;
			DWORD count = 0;
			if (PdhGetFormattedCounterArrayW(counter, PDH_FMT_DOUBLE, &bytes, &count, nullptr) != PDH_MORE_DATA || bytes == 0) {
				return std::nullopt;
			}
			std::vector<std::byte> buffer(bytes);
			const auto values = reinterpret_cast<PDH_FMT_COUNTERVALUE_ITEM_W*>(buffer.data());
			if (PdhGetFormattedCounterArrayW(counter, PDH_FMT_DOUBLE, &bytes, &count, values) != ERROR_SUCCESS) {
				return std::nullopt;
			}

			// Each instance represents a process on one engine. Combine processes on
			// the same engine, then use the busiest engine across all adapters.
			std::unordered_map<std::wstring_view, double> engineUsage;
			double busiest = 0.0;
			for (DWORD index = 0; index < count; ++index) {
				const auto& item = values[index];
				if (item.szName == nullptr || !HasValidUsage(item.FmtValue)) {
					continue;
				}
				const std::wstring_view instance(item.szName);
				const auto adapter = instance.find(L"_luid_");
				const auto engineType = instance.find(L"_engtype_", adapter);
				if (adapter == std::wstring_view::npos || engineType == std::wstring_view::npos) {
					continue;
				}
				const auto engine = instance.substr(adapter, engineType - adapter);
				auto& usage = engineUsage[engine];
				usage += std::clamp(item.FmtValue.doubleValue, 0.0, 100.0);
				busiest = std::max(busiest, usage);
			}
			if (engineUsage.empty()) {
				return std::nullopt;
			}
			return UsagePercent(busiest);
		}

	}

	SystemMonitorWidget::SystemMonitorWidget(core::WidgetConfiguration configuration)
	    : Widget(configuration.id), configuration_(std::move(configuration)) {
		displayText_ = std::wstring(Label()) + L" unavailable";
	}

	std::wstring_view SystemMonitorWidget::Type() const {
		if (configuration_.type == L"cpu-monitor" || configuration_.type == L"gpu-monitor") {
			return configuration_.type;
		}
		return L"system-monitor";
	}

	std::wstring_view SystemMonitorWidget::Label() const noexcept {
		if (Type() == L"gpu-monitor") {
			return L"GPU usage";
		}
		return Type() == L"cpu-monitor" ? L"CPU usage" : L"Physical memory";
	}

	std::wstring_view SystemMonitorWidget::DisplayText() const {
		return displayText_;
	}

	void SystemMonitorWidget::Attach(HWND) {
		OnTimer();
	}

	void SystemMonitorWidget::Detach() {
		query_.reset();
		counter_ = nullptr;
	}

	UINT SystemMonitorWidget::NextTimerDelayMs() const {
		const int minimum = Type() == L"system-monitor" ? 1 : 1000;
		return static_cast<UINT>(std::max(minimum, configuration_.samplingIntervalMs));
	}

	void SystemMonitorWidget::OnTimer() {
		const auto load = Type() == L"system-monitor" ? SampleMemoryUsage() : SampleProcessorUsage();
		if (load == load_) {
			return;
		}
		load_ = load;
		percentageText_ = load ? std::to_wstring(*load) + L"%" : L"--";
		displayText_ = std::wstring(Label()) + (load ? L": " + percentageText_ : L" unavailable");
		RequestRedraw();
	}

	std::optional<DWORD> SystemMonitorWidget::SampleProcessorUsage() {
		const bool gpu = Type() == L"gpu-monitor";
		if (!query_) {
			PDH_HQUERY query = nullptr;
			if (PdhOpenQueryW(nullptr, 0, &query) != ERROR_SUCCESS) {
				return std::nullopt;
			}
			query_.reset(query);
			const auto path = gpu ? LR"(\GPU Engine(*)\Utilization Percentage)" : LR"(\Processor Information(_Total)\% Processor Time)";
			if (PdhAddEnglishCounterW(query, path, 0, &counter_) != ERROR_SUCCESS ||
			    PdhCollectQueryData(query) != ERROR_SUCCESS) {
				Detach();
			}
			// A rate counter needs two samples before it can display a value.
			return std::nullopt;
		}
		if (PdhCollectQueryData(query_.get()) != ERROR_SUCCESS) {
			Detach();
			return std::nullopt;
		}
		if (gpu) {
			return ReadGpuUsage(counter_);
		}
		PDH_FMT_COUNTERVALUE value{};
		if (PdhGetFormattedCounterValue(counter_, PDH_FMT_DOUBLE, nullptr, &value) != ERROR_SUCCESS || !HasValidUsage(value)) {
			return std::nullopt;
		}
		return UsagePercent(value.doubleValue);
	}

	void SystemMonitorWidget::Paint(rendering::D2DRenderer& renderer, rendering::DirectWriteRenderer& text) {
		constexpr float padding = 16.0f;
		constexpr float gap = 16.0f;
		constexpr float textWidth = 128.0f;
		constexpr float startAngle = 135.0f;
		constexpr float sweepAngle = 270.0f;
		const float width = renderer.Width();
		const float height = renderer.Height();
		const float radius = std::min({ 56.0f, (width - textWidth - gap - 2.0f * padding) * 0.5f, height * 0.5f - padding });
		const float centerY = height * 0.5f;
		float textX = padding;
		if (radius > 4.0f) {
			const float left = (width - (2.0f * radius + gap + textWidth)) * 0.5f;
			const float centerX = left + radius;
			const float stroke = std::min(10.0f, radius * 0.24f);
			renderer.DrawArc(centerX, centerY, radius, startAngle, sweepAngle, stroke, renderer.TrackColor(), 0.25f, false);
			if (load_ && *load_ > 0) {
				const float sweep = sweepAngle * static_cast<float>(*load_) / 100.0f;
				renderer.DrawArc(centerX, centerY, radius, startAngle, sweep, stroke, renderer.AccentColor(), 1.0f);
			}
			textX = left + 2.0f * radius + gap;
		}
		const float availableTextWidth = std::max(1.0f, width - textX - padding);
		renderer.DrawString(Label(), textX, centerY - 41.0f, availableTextWidth, 24.0f, text.CaptionFormat(), rendering::TextTone::Secondary);
		renderer.DrawString(percentageText_, textX, centerY - 17.0f, availableTextWidth, 58.0f, text.DisplayFormat());
	}

}
