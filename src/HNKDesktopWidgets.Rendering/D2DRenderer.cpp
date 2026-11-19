#include "D2DRenderer.h"

#include <d2d1.h>
#include <wrl/client.h>

#include <cmath>
#include <numbers>
#include <stdexcept>

#pragma comment(lib, "d2d1.lib")

namespace mw::rendering {
	namespace {

		void ThrowIfFailed(HRESULT result, const char* message) {
			if (FAILED(result)) {
				char text[160]{};
				sprintf_s(text, "%s (0x%08X)", message, static_cast<unsigned>(result));
				throw std::runtime_error(text);
			}
		}

		D2D1_COLOR_F Opaque(DrawColor color) {
			return D2D1::ColorF(color.red, color.green, color.blue, 1.0f);
		}

	}

	D2DRenderer::D2DRenderer(ID2D1DeviceContext* context)
	    : context_(context) {
	}

	void D2DRenderer::EnsureBrush() {
		if (brush_ == nullptr) {
			ThrowIfFailed(context_->CreateSolidColorBrush(Opaque(primary_), &brush_), "CreateSolidColorBrush");
		}
	}

	void D2DRenderer::UseTone(TextTone tone) {
		EnsureBrush();
		const DrawColor color = tone == TextTone::Accent ? accent_ : tone == TextTone::Secondary ? secondary_ : primary_;
		if (mask_) {
			brush_->SetColor(D2D1::ColorF(1, 1, 1,
			    tone == TextTone::Accent ? 1.0f : tone == TextTone::Secondary ? 0.20f : 0.35f));
		} else {
			brush_->SetColor(Opaque(color));
		}
	}

	void D2DRenderer::BeginDraw() {
		context_->BeginDraw();
		contentAreaSet_ = false;
		mask_ = false;
		context_->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
		EnsureBrush();
	}

	void D2DRenderer::Clear(float red, float green, float blue, float alpha) {
		context_->Clear(D2D1::ColorF(red, green, blue, alpha));
	}

	void D2DRenderer::SetPalette(DrawColor primary, DrawColor secondary, DrawColor accent) {
		primary_ = primary;
		secondary_ = secondary;
		accent_ = accent;
		UseTone(TextTone::Primary);
	}

	void D2DRenderer::SetBrushColor(float red, float green, float blue, float alpha) {
		EnsureBrush();
		brush_->SetColor(mask_ ? D2D1::ColorF(1, 1, 1, alpha) : D2D1::ColorF(red, green, blue, alpha));
	}

	void D2DRenderer::SetContentArea(D2D1_RECT_F area, bool mask) {
		contentAreaSet_ = true;
		contentSize_ = { area.right - area.left, area.bottom - area.top };
		mask_ = mask;
		context_->SetTransform(D2D1::Matrix3x2F::Translation(area.left, area.top));
	}

	void D2DRenderer::FillRectangle(float x, float y, float width, float height, float red, float green, float blue, float alpha) {
		SetBrushColor(red, green, blue, alpha);
		context_->FillRectangle(D2D1::RectF(x, y, x + width, y + height), brush_.Get());
		UseTone(TextTone::Primary);
	}

	void D2DRenderer::FillEllipse(float centerX, float centerY, float radiusX, float radiusY, float red, float green, float blue, float alpha) {
		SetBrushColor(red, green, blue, alpha);
		context_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(centerX, centerY), radiusX, radiusY), brush_.Get());
		UseTone(TextTone::Primary);
	}

	void D2DRenderer::DrawLine(float x1, float y1, float x2, float y2, float strokeWidth, float red, float green, float blue, float alpha) {
		SetBrushColor(red, green, blue, alpha);
		context_->DrawLine(D2D1::Point2F(x1, y1), D2D1::Point2F(x2, y2), brush_.Get(), strokeWidth);
		UseTone(TextTone::Primary);
	}

	void D2DRenderer::DrawArc(float centerX, float centerY, float radius, float startDegrees, float sweepDegrees, float strokeWidth, DrawColor color, float alpha, bool glow) {
		if (mask_ && !glow) {
			return;
		}
		const auto pointAt = [=](float degrees) {
			const float radians = degrees * std::numbers::pi_v<float> / 180.0f;
			return D2D1::Point2F(centerX + radius * std::cos(radians), centerY + radius * std::sin(radians));
		};
		Microsoft::WRL::ComPtr<ID2D1Factory> factory;
		context_->GetFactory(&factory);
		Microsoft::WRL::ComPtr<ID2D1PathGeometry> geometry;
		ThrowIfFailed(factory->CreatePathGeometry(&geometry), "CreatePathGeometry");
		Microsoft::WRL::ComPtr<ID2D1GeometrySink> sink;
		ThrowIfFailed(geometry->Open(&sink), "Open arc geometry");
		sink->BeginFigure(pointAt(startDegrees), D2D1_FIGURE_BEGIN_HOLLOW);
		sink->AddArc(D2D1::ArcSegment(pointAt(startDegrees + sweepDegrees), D2D1::SizeF(radius, radius), 0.0f,
		    D2D1_SWEEP_DIRECTION_CLOCKWISE, sweepDegrees > 180.0f ? D2D1_ARC_SIZE_LARGE : D2D1_ARC_SIZE_SMALL));
		sink->EndFigure(D2D1_FIGURE_END_OPEN);
		ThrowIfFailed(sink->Close(), "Close arc geometry");
		SetBrushColor(color.red, color.green, color.blue, alpha);
		context_->DrawGeometry(geometry.Get(), brush_.Get(), strokeWidth);
		UseTone(TextTone::Primary);
	}

	void D2DRenderer::DrawString(std::wstring_view text, float x, float y, float width, float height, IDWriteTextFormat* format, TextTone tone) {
		UseTone(tone);
		const D2D1_RECT_F layout = D2D1::RectF(x, y, x + width, y + height);
		context_->DrawText(text.data(), static_cast<UINT32>(text.size()), format, layout, brush_.Get());
	}

	void D2DRenderer::EndDraw() {
		context_->SetTransform(D2D1::Matrix3x2F::Identity());
		ThrowIfFailed(context_->EndDraw(), "EndDraw");
	}

	float D2DRenderer::Width() const {
		return contentAreaSet_ ? contentSize_.width : context_->GetSize().width;
	}

	float D2DRenderer::Height() const {
		return contentAreaSet_ ? contentSize_.height : context_->GetSize().height;
	}

}
