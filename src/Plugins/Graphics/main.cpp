#include "Base.hpp"

#include "Graphics/Modules/General.hpp"
#include "Graphics/Modules/Tweaks.hpp"

class GraphicsModule : public PluginModule
{
public:
	bool Load(PluginContext&, std::string&) override
	{
		Modules::Load<General>();
		Modules::Load<Tweaks>();
		return true;
	}

	void Unload() override
	{
		Modules::Remove("sr.graphics.general");
		Modules::Remove("sr.graphics.tweaks");
	}
};

IZ_PLUGIN(GraphicsModule)
