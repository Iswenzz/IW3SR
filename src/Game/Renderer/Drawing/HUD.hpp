#pragma once
#include "Game/Base.hpp"

namespace IW3SR
{
	class API GHUD : public Element2D
	{
	public:
		std::string MaterialName;

		GHUD() = default;
		GHUD(const std::string& material, float x, float y, float w, float h, const vec4& color);

		void SetMaterial(const std::string& material);
		void Draw() override;

	private:
		Material* Material = nullptr;

		SERIALIZE_POLY(GHUD, Element2D, MaterialName)
	};
}
