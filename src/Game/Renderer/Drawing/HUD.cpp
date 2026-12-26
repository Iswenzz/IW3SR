#include "HUD.hpp"
#include "Draw2D.hpp"

namespace IW3SR
{
	GHUD::GHUD(const std::string& material, float x, float y, float w, float h, const vec4& color)
		: Element2D({ x, y }, { w, h }, color), MaterialName(material)
	{
	}

	void GHUD::SetMaterial(const std::string& material)
	{
		Material = Material_RegisterHandle(material.c_str(), 3);
		MaterialName = material;
	}

	void GHUD::Draw()
	{
		if (!Material)
			SetMaterial(MaterialName);

		GDraw2D::Rect(Material, RenderPosition, RenderSize, Color);
	}
}
