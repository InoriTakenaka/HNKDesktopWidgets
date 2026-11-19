#include "WidgetFrameRenderer.h"

#include <d2d1effects.h>

#include <algorithm>

#pragma comment(lib, "dxguid.lib")

namespace mw::rendering {
	namespace {

		D2D1_COLOR_F Color(DrawColor color, float alpha = 1.0f) {
			return D2D1::ColorF(color.red, color.green, color.blue, alpha);
		}

	}

	void WidgetFrameRenderer::Invalidate() noexcept {
		shadow_.Reset();
		borderGlow_.Reset();
		contentGlow_.Reset();
		mask_.Reset();
		decoration_.Reset();
		attempted_ = false;
		decorationReady_ = false;
	}

	bool WidgetFrameRenderer::PrepareEffects(const SkinDefinition& skin, D2D1_SIZE_U pixels, float dpi) {
		if (skin_ != &skin || pixels_.width != pixels.width || pixels_.height != pixels.height || dpi_ != dpi) {
			Invalidate();
			skin_ = &skin;
			pixels_ = pixels;
			dpi_ = dpi;
		}
		if (attempted_) {
			return contentGlow_ != nullptr;
		}
		attempted_ = true;
		const auto properties = D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET,
		    D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), dpi, dpi);
		const auto createEffect = [&](const SkinEffect& style, Microsoft::WRL::ComPtr<ID2D1Effect>& effect) {
			const auto color = Color(style.color, style.opacity);
			return SUCCEEDED(context_->CreateEffect(CLSID_D2D1Shadow, &effect)) &&
			    SUCCEEDED(effect->SetValue(D2D1_SHADOW_PROP_BLUR_STANDARD_DEVIATION, style.deviation)) &&
			    SUCCEEDED(effect->SetValue(D2D1_SHADOW_PROP_COLOR, D2D1::Vector4F(color.r, color.g, color.b, color.a)));
		};
		if (FAILED(context_->CreateBitmap(pixels, nullptr, 0, properties, &mask_)) ||
		    FAILED(context_->CreateBitmap(pixels, nullptr, 0, properties, &decoration_)) ||
		    !createEffect(skin.shadow, shadow_) || !createEffect(skin.borderGlow, borderGlow_) ||
		    !createEffect(skin.contentGlow, contentGlow_)) {
			Invalidate();
			attempted_ = true;
			return false;
		}
		return true;
	}

	void WidgetFrameRenderer::DrawEffect(ID2D1Effect* effect, float offsetY, D2D1_RECT_F bounds) {
		effect->SetInput(0, mask_.Get());
		context_->DrawImage(effect, D2D1::Point2F(0, offsetY), bounds);
	}

	bool WidgetFrameRenderer::Draw(const SkinDefinition& skin, float inset, bool glass, bool waitingForGlass,
	    DrawColor tint, float tintOpacity, DrawColor fallback, const std::function<void(D2DRenderer&)>& paint) {
		const auto pixels = context_->GetPixelSize();
		float dpi = 96, dpiY = 96;
		context_->GetDpi(&dpi, &dpiY);
		const auto bounds = D2D1::RectF(0, 0, pixels.width * 96.0f / dpi, pixels.height * 96.0f / dpiY);
		const auto card = D2D1::RectF(inset, inset, std::max(inset, bounds.right - inset), std::max(inset, bounds.bottom - inset));
		const auto& palette = (glass || waitingForGlass) ? skin.glass : skin.solid;
		const bool decorated = skin.inset > 0;
		const bool effects = decorated && PrepareEffects(skin, pixels, dpi);

		Microsoft::WRL::ComPtr<ID2D1Image> target;
		context_->GetTarget(&target);
		renderer_.BeginDraw();
		try {
			renderer_.SetPalette(palette.primary, palette.secondary, palette.accent);
			renderer_.SetTrackColor(decorated ? SkinColor(0x86667d) : palette.secondary);
			if (!decorated) {
				if (glass || waitingForGlass) {
					renderer_.Clear(0, 0, 0, 0);
					if (glass) {
						renderer_.FillRectangle(0, 0, bounds.right, bounds.bottom, tint.red, tint.green, tint.blue, tintOpacity);
					}
				} else {
					renderer_.Clear(fallback.red, fallback.green, fallback.blue, 1);
				}
			} else {
				renderer_.Clear(0, 0, 0, 0);
				const auto shape = D2D1::RoundedRect(card, skin.radius, skin.radius);
				if (brush_ == nullptr && FAILED(context_->CreateSolidColorBrush(Color(skin.border), &brush_))) {
					// A plain background keeps the content readable if drawing resources are exhausted.
					renderer_.Clear(skin.background.red, skin.background.green, skin.background.blue, 1);
				}
				const bool rebuild = effects && (!decorationReady_ || decorationGlass_ != glass);
				if (brush_ && (!effects || rebuild)) {
					if (rebuild) {
						context_->SetTarget(mask_.Get());
						renderer_.Clear(0, 0, 0, 0);
						brush_->SetColor(D2D1::ColorF(1, 1, 1, 1));
						context_->FillRoundedRectangle(shape, brush_.Get());
						context_->SetTarget(decoration_.Get());
						renderer_.Clear(0, 0, 0, 0);
						DrawEffect(shadow_.Get(), skin.shadow.offsetY, bounds);
						// Keep the drop shadow outside the card: beneath a translucent fill
						// its opaque silhouette otherwise becomes a dark background layer.
						context_->DrawImage(mask_.Get(), nullptr, nullptr, D2D1_INTERPOLATION_MODE_LINEAR,
						    D2D1_COMPOSITE_MODE_DESTINATION_OUT);
					}
					brush_->SetColor(Color(skin.background, glass ? skin.glassOpacity : 1.0f));
					context_->FillRoundedRectangle(shape, brush_.Get());
					if (rebuild) {
						context_->SetTarget(mask_.Get());
						renderer_.Clear(0, 0, 0, 0);
						brush_->SetColor(D2D1::ColorF(1, 1, 1, 1));
						// A wider light source gives a soft halo around the fine clear border.
						context_->DrawRoundedRectangle(shape, brush_.Get(), skin.borderWidth * 3.0f);
						context_->SetTarget(decoration_.Get());
						DrawEffect(borderGlow_.Get(), 0, bounds);
					}
					brush_->SetColor(Color(skin.border));
					context_->DrawRoundedRectangle(shape, brush_.Get(), skin.borderWidth);
					if (rebuild) {
						context_->SetTarget(target.Get());
						decorationReady_ = true;
						decorationGlass_ = glass;
					}
				}
				if (effects && decorationReady_) {
					context_->DrawImage(decoration_.Get());
				}
				if (effects) {
					context_->SetTarget(mask_.Get());
					renderer_.Clear(0, 0, 0, 0);
					renderer_.SetContentArea(card, true);
					paint(renderer_);
					context_->SetTarget(target.Get());
					context_->SetTransform(D2D1::Matrix3x2F::Identity());
					DrawEffect(contentGlow_.Get(), 0, bounds);
				}
			}
			renderer_.SetContentArea(card);
			paint(renderer_);
		} catch (...) {
			context_->SetTarget(target.Get());
			context_->SetTransform(D2D1::Matrix3x2F::Identity());
			context_->EndDraw();
			Invalidate();
			throw;
		}
		try {
			renderer_.EndDraw();
		} catch (...) {
			if (!effects) {
				throw;
			}
			Invalidate();
			attempted_ = true;
			return Draw(skin, inset, glass, waitingForGlass, tint, tintOpacity, fallback, paint);
		}
		return decorated && (!effects || !brush_);
	}

}
