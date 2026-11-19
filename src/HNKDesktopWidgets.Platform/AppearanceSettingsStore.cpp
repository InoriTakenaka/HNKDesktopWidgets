#include "AppearanceSettingsStore.h"

#include <windows.h>

#pragma comment(lib, "advapi32.lib")

namespace mw::platform {
	std::wstring AppearanceSettingsStore::LoadSkin() const {
		wchar_t skin[64]{};
		DWORD bytes = sizeof(skin);
		if (RegGetValueW(HKEY_CURRENT_USER, key_.c_str(), L"SkinId", RRF_RT_REG_SZ, nullptr, skin, &bytes) != ERROR_SUCCESS) {
			return {};
		}
		return skin;
	}

	bool AppearanceSettingsStore::SaveSkin(std::wstring_view id) const {
		const std::wstring value(id);
		return RegSetKeyValueW(HKEY_CURRENT_USER, key_.c_str(), L"SkinId", REG_SZ, value.c_str(),
		    static_cast<DWORD>((value.size() + 1) * sizeof(wchar_t))) == ERROR_SUCCESS;
	}
}
