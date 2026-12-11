#include "pch.h"

#include "MainWindow.xaml.h"
#if __has_include("MainWindow.g.cpp")
#include "MainWindow.g.cpp"
#endif

#include "Application.h"
#include "SettingsPage.xaml.h"
#include "WidgetEditor.xaml.h"

#include <commctrl.h>
#include <microsoft.ui.xaml.window.h>
#include <shellapi.h>

#include <chrono>

namespace winrt::HNKDesktopWidgets::implementation {
	namespace {

		constexpr UINT kTrayMessage = WM_APP + 1;
		constexpr UINT kTrayIconId = 1;
		constexpr UINT_PTR kTraySubclassId = 1;
		constexpr UINT kOpenCommand = 1;
		constexpr UINT kExitCommand = 2;

		NOTIFYICONDATAW TrayIconData(HWND window) {
			NOTIFYICONDATAW icon{};
			icon.cbSize = sizeof(icon);
			icon.hWnd = window;
			icon.uID = kTrayIconId;
			return icon;
		}

		bool AddTrayIcon(HWND window) {
			auto icon = TrayIconData(window);
			icon.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP | NIF_SHOWTIP;
			icon.uCallbackMessage = kTrayMessage;
			icon.hIcon = reinterpret_cast<HICON>(GetClassLongPtrW(window, GCLP_HICONSM));
			if (icon.hIcon == nullptr) {
				icon.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
			}
			wcscpy_s(icon.szTip, L"NYX Desktop Widgets");
			if (!Shell_NotifyIconW(NIM_ADD, &icon)) {
				return false;
			}
			icon.uVersion = NOTIFYICON_VERSION_4;
			if (Shell_NotifyIconW(NIM_SETVERSION, &icon)) {
				return true;
			}
			Shell_NotifyIconW(NIM_DELETE, &icon);
			return false;
		}

	}

	MainWindow::MainWindow() {
		InitializeComponent();
		Title(L"NYX Desktop Widgets");
		AppWindow().Resize({ 1080, 760 });

		HWND window = nullptr;
		const auto nativeWindow = m_inner.try_as<::IWindowNative>();
		if (nativeWindow && SUCCEEDED(nativeWindow->get_WindowHandle(&window)) && window != nullptr) {
			taskbarCreatedMessage_ = RegisterWindowMessageW(L"TaskbarCreated");
			SetWindowSubclass(window, TraySubclassProc, kTraySubclassId, reinterpret_cast<DWORD_PTR>(this));
		}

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

	LRESULT CALLBACK MainWindow::TraySubclassProc(HWND window, UINT message, WPARAM wparam, LPARAM lparam, UINT_PTR subclassId, DWORD_PTR reference) {
		auto& self = *reinterpret_cast<MainWindow*>(reference);
		if (message == WM_SYSCOMMAND && (wparam & 0xFFF0) == SC_MINIMIZE) {
			if (!self.inTray_ && AddTrayIcon(window)) {
				self.inTray_ = true;
				ShowWindow(window, SW_HIDE);
				return 0;
			}
		} else if (message == kTrayMessage && self.inTray_ && HIWORD(lparam) == kTrayIconId) {
			switch (LOWORD(lparam)) {
			case WM_LBUTTONDBLCLK:
			case NIN_KEYSELECT:
				self.RestoreFromTray(window);
				break;
			case WM_CONTEXTMENU:
				self.ShowTrayMenu(window);
				break;
			}
			return 0;
		} else if (message == WM_NCDESTROY) {
			if (self.inTray_) {
				auto icon = TrayIconData(window);
				Shell_NotifyIconW(NIM_DELETE, &icon);
			}
			RemoveWindowSubclass(window, TraySubclassProc, subclassId);
		} else if (self.taskbarCreatedMessage_ != 0 && message == self.taskbarCreatedMessage_ && self.inTray_) {
			if (!AddTrayIcon(window)) {
				self.RestoreFromTray(window);
			}
		}
		return DefSubclassProc(window, message, wparam, lparam);
	}

	void MainWindow::RestoreFromTray(HWND window) {
		inTray_ = false;
		auto icon = TrayIconData(window);
		Shell_NotifyIconW(NIM_DELETE, &icon);
		ShowWindow(window, SW_SHOW);
		SetForegroundWindow(window);
	}

	void MainWindow::ShowTrayMenu(HWND window) {
		const HMENU menu = CreatePopupMenu();
		if (menu == nullptr) {
			return;
		}
		AppendMenuW(menu, MF_STRING, kOpenCommand, L"Open NYX Desktop Widgets");
		AppendMenuW(menu, MF_STRING, kExitCommand, L"Exit");
		SetMenuDefaultItem(menu, kOpenCommand, FALSE);

		POINT anchor{};
		NOTIFYICONIDENTIFIER icon{ sizeof(icon), window, kTrayIconId, {} };
		RECT bounds{};
		if (SUCCEEDED(Shell_NotifyIconGetRect(&icon, &bounds))) {
			anchor = { bounds.left, bounds.top };
		} else {
			GetCursorPos(&anchor);
		}
		SetForegroundWindow(window);
		const UINT command = TrackPopupMenuEx(menu, TPM_RETURNCMD | TPM_NONOTIFY | TPM_RIGHTBUTTON,
		    anchor.x, anchor.y, window, nullptr);
		DestroyMenu(menu);
		PostMessageW(window, WM_NULL, 0, 0);
		if (command == kOpenCommand) {
			RestoreFromTray(window);
		} else if (command == kExitCommand) {
			PostMessageW(window, WM_CLOSE, 0, 0);
		} else {
			auto data = TrayIconData(window);
			Shell_NotifyIconW(NIM_SETFOCUS, &data);
		}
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
		const bool hasCommodities = running && host_->HasWidget(L"commodities");
		CommoditiesButton().IsEnabled(hasCommodities);
		if (hasCommodities) {
			const bool visible = host_->WidgetVisible(L"commodities");
			CommoditiesButton().Content(winrt::box_value(visible ? L"Hide commodities" : L"Show commodities"));
		}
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

	void MainWindow::OnToggleCommodities(Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&) {
		if (host_ == nullptr || !host_->Started() || !host_->HasWidget(L"commodities")) {
			return;
		}

		host_->SetWidgetVisible(L"commodities", !host_->WidgetVisible(L"commodities"));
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
