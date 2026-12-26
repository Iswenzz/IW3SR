#pragma once
#include "Game/Base.hpp"

namespace IW3SR
{
	class API GText : public Element2D
	{
	public:
		std::string Value;
		std::string FontName;
		float FontSize = 1.4f;
		int FontIndex = 0;
		bool FontResponsive = true;

		GText();
		GText(const std::string& text, const std::string& font, float x, float y, float size, const vec4& color);

		void SetFont(const std::string& font);
		void SetResponsiveFont();

		vec2 Measure(const vec2& room) override;
		void Draw() override;

	private:
		Font_s* Font = nullptr;

		void Properties() override;

		SERIALIZE_POLY(GText, Element2D, Value, FontName, FontSize, FontResponsive)
	};
}
