#include "Text.hpp"
#include "Draw2D.hpp"

namespace IW3SR
{
	GText::GText()
	{
		SetSizing(Sizing::Fit, Sizing::Fit);
	}

	GText::GText(const std::string& text, const std::string& font, float x, float y, float size, const vec4& color)
		: Element2D({ x, y }, vec2(0.0f), color), Value(text), FontName(font), FontSize(size)
	{
		SetSizing(Sizing::Fit, Sizing::Fit);
	}

	void GText::SetFont(const std::string& font)
	{
		Font = R_RegisterFont(font.c_str(), FONT_IMAGE_TRACK);
		FontName = font;

		const auto it = std::ranges::find(GDraw2D::FontNames, FontName);
		FontIndex =
			it != GDraw2D::FontNames.end() ? static_cast<int>(std::distance(GDraw2D::FontNames.begin(), it)) : 0;
	}

	void GText::SetResponsiveFont()
	{
		const float scale = Draw2D::Screen.PixelsPerUnit();

		if (scale >= 4)
			SetFont(FONT_EXTRA_BIG);
		else if (scale >= 3)
			SetFont(FONT_BIG);
		else if (scale >= 2)
			SetFont(FONT_NORMAL);
		else
			SetFont(FONT_SMALL);
	}

	vec2 GText::Measure(const vec2& room)
	{
		if (!Font)
			SetFont(FontName);

		if (FontResponsive)
			SetResponsiveFont();

		return GDraw2D::TextSize(Value, Font) * FontSize / Draw2D::Screen.PixelsPerUnit();
	}

	void GText::Draw()
	{
		if (!Font)
			SetFont(FontName);

		GDraw2D::Text(Value, Font, RenderPosition, FontSize, Color);
	}

	void GText::Properties()
	{
		ImGui::Property("Font Size");
		if (ImGui::InputFloat("##fontsize", &FontSize, 0.1))
			SetFont(FontName);

		ImGui::Property("Responsive Font");
		ImGui::Switch("##responsive", &FontResponsive);

		const auto& fonts = GDraw2D::FontNames;
		ImGui::Property("Font");
		if (ImGui::Combo("##font", &FontIndex, fonts))
		{
			FontResponsive = false;
			SetFont(fonts[FontIndex]);
		}
	}
}
