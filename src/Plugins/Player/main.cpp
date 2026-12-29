#include "Base.hpp"

#include "Player/Modules/CEF.hpp"
#include "Player/Modules/CGAZ.hpp"
#include "Player/Modules/Discord.hpp"
#include "Player/Modules/FPS.hpp"
#include "Player/Modules/Ghost.hpp"
#include "Player/Modules/KMOV.hpp"
#include "Player/Modules/Lagometer.hpp"
#include "Player/Modules/Movements.hpp"
#include "Player/Modules/PmoveLetters.hpp"
#include "Player/Modules/Snap.hpp"
#include "Player/Modules/Velocity.hpp"

class PlayerModule : public PluginModule
{
public:
	bool Load(PluginContext&, std::string&) override
	{
		Modules::Load<CEF>();
		Modules::Load<CGAZ>();
		Modules::Load<Discord>();
		Modules::Load<FPS>();
		Modules::Load<Ghost>();
		Modules::Load<KMOV>();
		Modules::Load<Lagometer>();
		Modules::Load<Movements>();
		Modules::Load<PmoveLetters>();
		Modules::Load<Snap>();
		Modules::Load<Velocity>();
		return true;
	}

	void Unload() override
	{
		Modules::Remove("sr.player.cef");
		Modules::Remove("sr.player.cgaz");
		Modules::Remove("sr.player.discord");
		Modules::Remove("sr.player.fps");
		Modules::Remove("sr.player.ghost");
		Modules::Remove("sr.player.kmov");
		Modules::Remove("sr.player.lagometer");
		Modules::Remove("sr.player.movements");
		Modules::Remove("sr.player.pmove");
		Modules::Remove("sr.player.snap");
		Modules::Remove("sr.player.velocity");
	}
};

IZ_PLUGIN(PlayerModule)
