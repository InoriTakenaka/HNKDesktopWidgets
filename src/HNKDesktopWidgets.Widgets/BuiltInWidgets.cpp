#include "BuiltInWidgets.h"

#include "ClockWidget.h"
#include "CommodityWidget.h"
#include "SystemMonitorWidget.h"
#include "WeatherWidget.h"
#include "WidgetRegistry.h"

#include <memory>

namespace mw::widgets {

	void RegisterBuiltInWidgets(core::WidgetRegistry& registry) {
		registry.Register(L"clock", [](const core::WidgetConfiguration& configuration) {
			return std::make_unique<ClockWidget>(configuration);
		});
		registry.Register(L"weather", [](const core::WidgetConfiguration& configuration) {
			return std::make_unique<WeatherWidget>(configuration);
		});
		registry.Register(L"commodities", [](const core::WidgetConfiguration& configuration) {
			return std::make_unique<CommodityWidget>(configuration);
		});
		const auto createSystemMonitor = [](const core::WidgetConfiguration& configuration) {
			return std::make_unique<SystemMonitorWidget>(configuration);
		};
		registry.Register(L"system-monitor", createSystemMonitor);
		registry.Register(L"cpu-monitor", createSystemMonitor);
		registry.Register(L"gpu-monitor", createSystemMonitor);
	}

}
