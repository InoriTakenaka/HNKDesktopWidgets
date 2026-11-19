#pragma once

#include <string>
#include <string_view>

namespace mw::platform {
	class AppearanceSettingsStore {
	public:
		explicit AppearanceSettingsStore(const wchar_t* key = L"Software\\HNKDesktopWidgets") : key_(key) {}
		std::wstring LoadSkin() const;
		bool SaveSkin(std::wstring_view id) const;

	private:
		std::wstring key_;
	};
}
