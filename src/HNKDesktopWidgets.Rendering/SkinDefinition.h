#pragma once

#include "D2DRenderer.h"

#include <array>
#include <string_view>

namespace mw::rendering {

	struct SkinPalette {
		DrawColor primary, secondary, accent;
	};

	struct SkinEffect {
		DrawColor color;
		float deviation = 0;
		float opacity = 0;
		float offsetY = 0;
	};

	struct SkinDefinition {
		std::wstring_view id, name;
		SkinPalette glass, solid;
		float inset = 0;
		float radius = 0;
		DrawColor background;
		float glassOpacity = 0;
		DrawColor border;
		float borderWidth = 0;
		SkinEffect shadow, borderGlow, contentGlow;
	};

	constexpr DrawColor SkinColor(unsigned rgb) {
		return { ((rgb >> 16) & 0xff) / 255.0f, ((rgb >> 8) & 0xff) / 255.0f, (rgb & 0xff) / 255.0f };
	}

	inline constexpr SkinPalette NeonPalette{ SkinColor(0x44313f), SkinColor(0x634f60), SkinColor(0xffbfdf) };
	inline constexpr std::array<SkinDefinition, 2> BuiltInSkins{{
		{ L"default", L"Default", {{0.10f, 0.12f, 0.16f}, {0.28f, 0.32f, 0.38f}, {0.00f, 0.45f, 0.84f}},
		    {{0.96f, 0.97f, 0.98f}, {0.76f, 0.80f, 0.86f}, {0.55f, 0.80f, 1.0f}}, 0, 0, {}, 0, {}, 0, {}, {}, {} },
		{ L"neon-pink", L"Neon Pink", NeonPalette, NeonPalette, 32, 14, SkinColor(0xffe8f3), 0.12f, SkinColor(0xffbddd), 1,
		    { SkinColor(0), 8, 0.16f, 4 }, { SkinColor(0xffb8df), 4.5f, 0.65f }, { SkinColor(0xffbfdf), 4.0f, 0.55f } },
	}};

	inline const SkinDefinition* FindSkin(std::wstring_view id) {
		for (const auto& skin : BuiltInSkins) {
			if (skin.id == id) {
				return &skin;
			}
		}
		return nullptr;
	}

}
