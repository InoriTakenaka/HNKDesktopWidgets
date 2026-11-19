#include "pch.h"

#include "MainWindow.xaml.h"
#if __has_include("MainWindow.g.cpp")
#include "MainWindow.g.cpp"
#endif

#include "Application.h"
#include "SettingsPage.xaml.h"
#include "WidgetEditor.xaml.h"

#include <chrono>

namespace winrt::HNKDesktopWidgets::implementation {
	MainWindow::MainWindow() {
		InitializeComponent();
		Title(L"NYX Desktop Widgets");
		AppWindow().Resize({ 1080, 760 });

		Closed([this](auto&&, auto&&) {
			if (timer_ != nullptr) {
				timer_.Stop();
			}
			if (host_ != nullptr) {
				host_->Stop();
				host_ = nullptr;
			}
		});
	}

	void MainWindow::SetHost(mw::core::Application* host) {
		int selected = -1;
		for (const auto& [id, name] : mw::core::Application::AvailableSkins()) {
			Microsoft::UI::Xaml::Controls::ComboBoxItem item;
			item.Tag(winrt::box_value(winrt::hstring(id)));
			item.Content(winrt::box_value(winrt::hstring(name)));
			if (host != nullptr && host->SkinId() == id) {
				selected = static_cast<int>(SkinSelector().Items().Size());
			}
			SkinSelector().Items().Append(item);
		}
		SkinSelector().SelectedIndex(selected);
		host_ = host;
		RefreshStatus();

		timer_ = Microsoft::UI::Xaml::DispatcherTimer();
		timer_.Interval(std::chrono::milliseconds(500));
		timer_.Tick([this](auto&&, auto&&) {
			RefreshStatus();
		});
		timer_.Start();
	}

	void MainWindow::OnSkinChanged(Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::Controls::SelectionChangedEventArgs const&) {
		if (host_ == nullptr || !host_->Started()) {
			return;
		}
		const auto item = SkinSelector().SelectedItem().try_as<Microsoft::UI::Xaml::Controls::ComboBoxItem>();
		if (item) {
			const auto id = winrt::unbox_value<winrt::hstring>(item.Tag());
			SkinSaveStatus().Text(host_->SetSkin(id) ? L"" : L"Could not save the skin. It remains active for this session.");
			RefreshStatus();
		}
	}

	void MainWindow::RefreshStatus() {
		if (host_ == nullptr) {
			StatusText().Text(L"Widget host is not running.");
			return;
		}
		StatusText().Text(host_->StatusText());
		const bool running = host_->Started();
		SkinSelector().IsEnabled(running);
		const bool hasClock = running && host_->HasWidget(L"clock");
		const bool hasWeather = running && host_->HasWidget(L"weather");
		const bool hasSystemMonitor = running && host_->HasWidget(L"system-monitor");
		const bool hasCpuMonitor = running && host_->HasWidget(L"cpu-monitor");
		const bool hasGpuMonitor = running && host_->HasWidget(L"gpu-monitor");
		ToggleButton().IsEnabled(hasClock);
		WeatherButton().IsEnabled(hasWeather);
		SystemMonitorButton().IsEnabled(hasSystemMonitor);
		CpuMonitorButton().IsEnabled(hasCpuMonitor);
		GpuMonitorButton().IsEnabled(hasGpuMonitor);
		ClockClickThroughButton().IsEnabled(hasClock);
		WeatherClickThroughButton().IsEnabled(hasWeather);
		AcrylicButton().IsEnabled(running);
		if (hasClock) {
			const bool visible = host_->WidgetVisible(L"clock");
			ToggleButton().Content(winrt::box_value(visible ? L"Hide clock" : L"Show clock"));
			const bool clickThrough = host_->WidgetClickThrough(L"clock");
			ClockClickThroughButton().Content(winrt::box_value(clickThrough ? L"Disable clock click-through" : L"Enable clock click-through"));
		}
		if (hasWeather) {
			const bool visible = host_->WidgetVisible(L"weather");
			WeatherButton().Content(winrt::box_value(visible ? L"Hide weather" : L"Show weather"));
			const bool clickThrough = host_->WidgetClickThrough(L"weather");
			WeatherClickThroughButton().Content(winrt::box_value(clickThrough ? L"Disable weather click-through" : L"Enable weather click-through"));
		}
		if (hasSystemMonitor) {
			const bool visible = host_->WidgetVisible(L"system-monitor");
			SystemMonitorButton().Content(winrt::box_value(visible ? L"Hide memory monitor" : L"Show memory monitor"));
		}
		if (hasCpuMonitor) {
			const bool visible = host_->WidgetVisible(L"cpu-monitor");
			CpuMonitorButton().Content(winrt::box_value(visible ? L"Hide CPU monitor" : L"Show CPU monitor"));
		}
		if (hasGpuMonitor) {
			const bool visible = host_->WidgetVisible(L"gpu-monitor");
			GpuMonitorButton().Content(winrt::box_value(visible ? L"Hide GPU monitor" : L"Show GPU monitor"));
		}
		if (running) {
			AcrylicButton().Content(winrt::box_value(host_->AcrylicEnabled() ? L"Use solid background" : L"Use acrylic background"));
		}
	}

	void MainWindow::OnToggleClock(Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&) {
		if (host_ == nullptr || !host_->Started() || !host_->HasWidget(L"clock")) {
			return;
		}

		host_->SetWidgetVisible(L"clock", !host_->WidgetVisible(L"clock"));
		RefreshStatus();
	}

	void MainWindow::OnToggleWeather(Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&) {
		if (host_ == nullptr || !host_->Started() || !host_->HasWidget(L"weather")) {
			return;
		}

		host_->SetWidgetVisible(L"weather", !host_->WidgetVisible(L"weather"));
		RefreshStatus();
	}

	void MainWindow::OnToggleSystemMonitor(Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&) {
		if (host_ == nullptr || !host_->Started() || !host_->HasWidget(L"system-monitor")) {
			return;
		}

		host_->SetWidgetVisible(L"system-monitor", !host_->WidgetVisible(L"system-monitor"));
		RefreshStatus();
	}

	void MainWindow::OnToggleCpuMonitor(Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&) {
		if (host_ == nullptr || !host_->Started() || !host_->HasWidget(L"cpu-monitor")) {
			return;
		}

		host_->SetWidgetVisible(L"cpu-monitor", !host_->WidgetVisible(L"cpu-monitor"));
		RefreshStatus();
	}

	void MainWindow::OnToggleGpuMonitor(Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&) {
		if (host_ == nullptr || !host_->Started() || !host_->HasWidget(L"gpu-monitor")) {
			return;
		}

		host_->SetWidgetVisible(L"gpu-monitor", !host_->WidgetVisible(L"gpu-monitor"));
		RefreshStatus();
	}

	void MainWindow::OnToggleClockClickThrough(Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&) {
		if (host_ == nullptr || !host_->Started() || !host_->HasWidget(L"clock")) {
			return;
		}

		host_->SetWidgetClickThrough(L"clock", !host_->WidgetClickThrough(L"clock"));
		RefreshStatus();
	}

	void MainWindow::OnToggleWeatherClickThrough(Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&) {
		if (host_ == nullptr || !host_->Started() || !host_->HasWidget(L"weather")) {
			return;
		}

		host_->SetWidgetClickThrough(L"weather", !host_->WidgetClickThrough(L"weather"));
		RefreshStatus();
	}

	void MainWindow::OnToggleAcrylic(Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&) {
		if (host_ == nullptr || !host_->Started()) {
			return;
		}

		const bool enable = !host_->AcrylicEnabled();
		host_->SetAcrylicEnabled(enable);
		AcrylicButton().Content(winrt::box_value(enable ? L"Use solid background" : L"Use acrylic background"));
		RefreshStatus();
	}

	void MainWindow::OnOpenSettings(Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&) {
		ContentFrame().Navigate(winrt::xaml_typename<winrt::HNKDesktopWidgets::SettingsPage>());
	}

	void MainWindow::OnOpenEditor(Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&) {
		ContentFrame().Navigate(winrt::xaml_typename<winrt::HNKDesktopWidgets::WidgetEditor>());
	}

}
