#include "Client.hpp"

#include "Game/Player/Q3Missiles.hpp"
#include "Game/Renderer/Renderer.hpp"
#include "Game/Renderer/Shadows.hpp"
#include "Game/System/CdKey.hpp"
#include "Game/System/Channel.hpp"
#include "Game/System/Console.hpp"
#include "Game/System/Demo.hpp"
#include "Game/System/Download.hpp"
#include "Game/System/Dvar.hpp"
#include "Game/System/Net.hpp"
#include "Game/System/Patch.hpp"
#include "Game/System/Protocol.hpp"
#include "Game/System/QoS.hpp"
#include "Game/System/ServerFilter.hpp"
#include "Game/System/System.hpp"
#include "Game/System/Timestep.hpp"

namespace IW3SR
{
	constexpr std::array ConsoleCommands = { "replayDemo", "sr_assets", "sr_assets_usage", "sr_demo",
		"sr_download_cancel", "sr_download_status", "sr_openurl", "sr_serverfilter_list", "sr_serverfilter_refresh",
		"sr_serverinfo", "sr_serverlist", "sr_shell_register", "sr_shell_unregister", "snd_pause", "snd_stopambient",
		"snd_unpause" };

	// The timestep's test commands are only offered in a debug build.
	constexpr std::array DebugCommands = { "sr_timestep_status", "sr_timestep_test" };

	void Client::Initialize(int localClientNum)
	{
		CL_InitCGame_h(localClientNum);
		Q3Missiles::Reset();

		Dvar::InitializeGame();
		GRenderer::UpdateMaterials();
		GShadows::LoadMap();

		Player::Initialize();

		Console::Commands.clear();
		for (int i = 0; i <= dvarCount - 1; i++)
			Console::AddCommand(dvars[i]->name);

		Console::AddCommand("unset");
		for (const char* name : ConsoleCommands)
		{
			Console::AddCommand(name);
			GConsole::Register(name);
		}
		for (const char* name : DebugCommands)
		{
			if (!System::IsDebug())
				break;
			Console::AddCommand(name);
			GConsole::Register(name);
		}
	}

	void Client::Connect()
	{
		GCdKey::Protect();

		// Retail refuses a connect without an address, or while connected, and the session has to survive that.
		// One it accepts always disconnects first.
		Disconnected = false;
		CL_Connect_h();
		if (!Patch::UseCoD4X && !Disconnected)
			return;

		if (ServerFilter::Check(clc.serverAddress, FilterConnect))
		{
			Com_PrintMessage(CON_CHANNEL_ERROR,
				std::format("^1{} is on the server filter list.\n", Net::ToString(clc.serverAddress)).c_str(), 0);
			if (client_ui)
				client_ui->connectionState = CA_DISCONNECTED;
			return;
		}
		GProtocol::Connect();
		GChannel::Connect();
		GQoS::Connected();
		Timestep::Reset();
		Q3Missiles::Reset();

		EventClientConnect event;
		Application::Dispatch(event);
	}

	// Joins from wherever the player is: retail takes a connect while connected only with the word "reconnect",
	// and CoD4X takes it as it is.
	void Client::Join(const std::string& address)
	{
		Cbuf_AddText(0, std::format("connect \"{}\"{}\n", address, Patch::UseCoD4X ? "" : " reconnect").c_str());
	}

	void Client::Disconnect(int localClientNum)
	{
		CL_Disconnect_h(localClientNum);
		Disconnected = true;
		Demo::Closed();
		Timestep::Reset();
		Q3Missiles::Reset();
		GQoS::Disconnected();
		GDownload::Disconnected();
		GChannel::Disconnect();

		// The page is the server's, and would go on playing in the menu and on the next one.
		Dvar_SetFromStringByNameFromSource("cef_url", "about:blank", 0);
		if (const auto browser = Browser::Get("browser"))
			Browser::SetURL(browser, "about:blank");

		EventClientDisconnect event;
		Application::Dispatch(event);
	}

	// Runs ahead of CL_Shutdown. Its own CL_Disconnect would send "disconnect" after GSystem::Shutdown has
	// put the stock packet header back, which an extended server cannot read, so the player would stay
	// on it until the connection timed out.
	void Client::Shutdown(int localClientNum)
	{
		if (!Patch::UseCoD4X)
			Disconnect(localClientNum);

		GSystem::Shutdown(localClientNum);
	}

	void Client::Respawn(int localClientNum)
	{
		EventClientSpawn event;
		Application::Dispatch(event);
	}

	void Client::Predict(int localClientNum)
	{
		CG_PredictPlayerState_Internal_h(localClientNum);

		InterpolateViewForMover();
		Q3Missiles::Frame();

		EventClientPredict event;
		Application::Dispatch(event);
	}

	void Client::InterpolateViewForMover()
	{
		// Demos and followed players are interpolated from snapshots that already carry the mover's turn.
		if (!cgs->snap || clc.demoplaying || (cgs->predictedPlayerState.otherFlags & 2))
			return;

		const int groundEntityNum = cgs->predictedPlayerState.groundEntityNum;
		if (groundEntityNum < 0 || groundEntityNum >= ENTITYNUM_NONE)
			return;

		const centity_s* cent = &cg_entities[groundEntityNum];
		const entityType_t eType = cent->nextState.eType;

		auto& viewAngles = cgs->predictedPlayerState.viewangles;
		auto& deltaAngles = cgs->predictedPlayerState.delta_angles;
		const int fromTime = cgs->snap->serverTime;
		const int toTime = cgs->time;

		if (eType == ET_SCRIPTMOVER || eType == ET_PLANE)
		{
			vec3 angles, oldAngles;
			BG_EvaluateTrajectory(&cent->currentState.apos, fromTime, oldAngles);
			BG_EvaluateTrajectory(&cent->currentState.apos, toTime, angles);
			vec3 delta = angles - oldAngles;

			viewAngles[0] += delta.x;
			viewAngles[1] += delta.y;
			viewAngles[2] += delta.z;

			deltaAngles[0] += delta.x;
			deltaAngles[1] += delta.y;
			deltaAngles[2] += delta.z;
		}
	}
}
