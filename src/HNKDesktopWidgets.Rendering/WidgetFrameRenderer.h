#pragma once

#include "SkinDefinition.h"

#include <functional>

namespace mw::rendering {

	class WidgetFrameRenderer {
	public:
		explicit WidgetFrameRenderer(ID2D1DeviceContext* context) : context_(context), renderer_(context) {}

		// Returns true when the skin's effects could not be drawn.
		bool Draw(const SkinDefinition& skin, float inset, bool glass, bool waitingForGlass,
		    DrawColor tint, float tintOpacity, DrawColor fallback, const std::function<void(D2DRenderer&)>& paint);
		void Invalidate() noexcept;

	private:
		bool PrepareEffects(const SkinDefinition& skin, D2D1_SIZE_U pixels, float dpi);
		void DrawEffect(ID2D1Effect* effect, float offsetY, D2D1_RECT_F bounds);

		ID2D1DeviceContext* context_;
		D2DRenderer renderer_;
		Microsoft::WRL::ComPtr<ID2D1Bitmap1> mask_, decoration_;
		Microsoft::WRL::ComPtr<ID2D1Effect> shadow_, borderGlow_, contentGlow_;
		Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush_;
		D2D1_SIZE_U pixels_{};
		float dpi_ = 0;
		const SkinDefinition* skin_ = nullptr;
		bool attempted_ = false;
		bool decorationReady_ = false;
		bool decorationGlass_ = false;
	};

}
