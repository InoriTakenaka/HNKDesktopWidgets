#include "Configuration.h"

#include "DesktopIntegration.h"
#include "MonitorManager.h"

#include <algorithm>
#include <utility>

namespace mw::core {

	Configuration::Configuration(std::vector<WidgetConfiguration> widgets, AcrylicSettings acrylic)
	    : widgets_(std::move(widgets)), acrylic_(acrylic) {
	}

	Configuration Configuration::LoadDefault() {
		WidgetConfiguration clock;
		clock.id = L"clock-1";
		clock.type = L"clock";
		clock.width = 320;
		clock.height = 188;
		clock.samplingIntervalMs = 1000;
		clock.hour24 = true;
		clock.showSeconds = true;
		platform::PlaceOnPrimaryWorkArea(clock.x, clock.y, clock.width, clock.height, 24);

		WidgetConfiguration weather;
		weather.id = L"weather-1";
		weather.type = L"weather";
		weather.width = 340;
		weather.height = 236;
		weather.samplingIntervalMs = 600000;
		weather.refreshIntervalMs = 600000;
		weather.location = L"Hong Kong";
		weather.sampleWeather = false;
		int placedX = 0;
		int placedY = 0;
		platform::PlaceOnPrimaryWorkArea(placedX, placedY, weather.width, weather.height, 24);
		const int gap = std::max(16, clock.width / 16);
		weather.x = clock.x - gap - weather.width;
		weather.y = clock.y + clock.height - weather.height;

		RECT work{};
		bool foundWorkArea = false;
		for (const platform::MonitorInfo& monitor : platform::EnumerateMonitors()) {
			if (monitor.primary) {
				work = monitor.workArea;
				foundWorkArea = true;
				break;
			}
		}
		if (foundWorkArea) {
			if (weather.x < work.left) {
				weather.x = clock.x;
				weather.y = clock.y - gap - weather.height;
			}
			if (weather.y < work.top) {
				weather.y = work.top + gap;
			}
			if (weather.x < work.left) {
				weather.x = work.left + gap;
			}
		}

		WidgetConfiguration monitor;
		monitor.id = L"system-1";
		monitor.type = L"system-monitor";
		monitor.width = clock.width;
		monitor.height = clock.height;
		monitor.samplingIntervalMs = 1000;
		monitor.x = clock.x;
		int upperEdge = clock.y;
		if (weather.x < monitor.x + monitor.width && monitor.x < weather.x + weather.width) {
			upperEdge = std::min(upperEdge, weather.y);
		}
		monitor.y = upperEdge - gap - monitor.height;
		if (foundWorkArea) {
			monitor.y = std::max(monitor.y, static_cast<int>(work.top));
		}

		WidgetConfiguration cpuMonitor = monitor;
		cpuMonitor.id = L"cpu-1";
		cpuMonitor.type = L"cpu-monitor";
		cpuMonitor.x = monitor.x - gap - cpuMonitor.width;
		if (foundWorkArea && cpuMonitor.x < work.left) {
			cpuMonitor.x = monitor.x;
		cpuMonitor.y = monitor.y - gap - cpuMonitor.height;
	}
	if (weather.x < cpuMonitor.x + cpuMonitor.width && cpuMonitor.x < weather.x + weather.width) {
		cpuMonitor.y = std::min(cpuMonitor.y, weather.y - gap - cpuMonitor.height);
	}
	if (foundWorkArea) {
		cpuMonitor.y = std::max(cpuMonitor.y, static_cast<int>(work.top));
		}

		WidgetConfiguration gpuMonitor = cpuMonitor;
		gpuMonitor.id = L"gpu-1";
		gpuMonitor.type = L"gpu-monitor";
		gpuMonitor.x = cpuMonitor.x - gap - gpuMonitor.width;
		if (foundWorkArea && gpuMonitor.x < work.left) {
			gpuMonitor.x = monitor.x;
			const int upperMonitorEdge = cpuMonitor.x == monitor.x ? cpuMonitor.y : monitor.y;
			gpuMonitor.y = std::max(upperMonitorEdge - gap - gpuMonitor.height, static_cast<int>(work.top));
		}

		WidgetConfiguration commodities;
		commodities.id = L"commodities-1";
		commodities.type = L"commodities";
		commodities.width = 414;
		commodities.height = 256;
		commodities.refreshIntervalMs = 30000;
		platform::PlaceOnPrimaryWorkArea(commodities.x, commodities.y, commodities.width, commodities.height, 24);
		if (foundWorkArea) {
			const int margin = std::max(0, static_cast<int>(work.right) - commodities.x - commodities.width);
			commodities.x = work.left + margin;
			commodities.y = work.top + margin;
		}

		return Configuration({ std::move(clock), std::move(weather), std::move(monitor), std::move(cpuMonitor),
		    std::move(gpuMonitor), std::move(commodities) });
	}

}
