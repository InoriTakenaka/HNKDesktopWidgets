#pragma once

#include "MainWindow.g.h"
#include "MainWindow.xaml.g.h"

namespace mw::core {
	class Application;
}

namespace winrt::HNKDesktopWidgets::implementation {

	struct MainWindow : MainWindowT<MainWindow> {
		MainWindow();

		void SetHost(mw::core::Application* host);
		void OnSkinChanged(Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::Controls::SelectionChangedEventArgs const&);
		void OnToggleClock(Windows::Foundation::IInspectable const& sender, Microsoft::UI::Xaml::RoutedEventArgs const& args);
		void OnToggleCommodities(Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
		void OnToggleWeather(Windows::Foundation::IInspectable const& sender, Microsoft::UI::Xaml::RoutedEventArgs const& args);
		void OnToggleSystemMonitor(Windows::Foundation::IInspectable const& sender, Microsoft::UI::Xaml::RoutedEventArgs const& args);
		void OnToggleCpuMonitor(Windows::Foundation::IInspectable const& sender, Microsoft::UI::Xaml::RoutedEventArgs const& args);
		void OnToggleGpuMonitor(Windows::Foundation::IInspectable const& sender, Microsoft::UI::Xaml::RoutedEventArgs const& args);
		void OnToggleClockClickThrough(Windows::Foundation::IInspectable const& sender, Microsoft::UI::Xaml::RoutedEventArgs const& args);
		void OnToggleWeatherClickThrough(Windows::Foundation::IInspectable const& sender, Microsoft::UI::Xaml::RoutedEventArgs const& args);
		void OnToggleAcrylic(Windows::Foundation::IInspectable const& sender, Microsoft::UI::Xaml::RoutedEventArgs const& args);
		void OnOpenSettings(Windows::Foundation::IInspectable const& sender, Microsoft::UI::Xaml::RoutedEventArgs const& args);
		void OnOpenEditor(Windows::Foundation::IInspectable const& sender, Microsoft::UI::Xaml::RoutedEventArgs const& args);

	private:
		static LRESULT CALLBACK TraySubclassProc(HWND window, UINT message, WPARAM wparam, LPARAM lparam, UINT_PTR subclassId, DWORD_PTR reference);
		void RestoreFromTray(HWND window);
		void ShowTrayMenu(HWND window);
		void RefreshStatus();

		mw::core::Application* host_ = nullptr;
		Microsoft::UI::Xaml::DispatcherTimer timer_{ nullptr };
		UINT taskbarCreatedMessage_ = 0;
		bool inTray_ = false;
	};

}

namespace winrt::HNKDesktopWidgets::factory_implementation {

	struct MainWindow : MainWindowT<MainWindow, implementation::MainWindow> {
	};

}
