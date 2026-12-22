#include "Module.hpp"

namespace IW3SR
{
	Module::Module(const std::string& id, const std::string& group, const std::string& name)
	{
		ID = id;
		Name = name;
		Group = group;
	}

	void Module::Initialize() { }
	void Module::Release() { }
	void Module::Menu() { }

	// Raw input reports every key, whatever the player is typing into.
	bool Module::IsTyping()
	{
		constexpr int KeyCatchConsole = 0x1;
		constexpr int KeyCatchMessage = 0x20;

		return (client_ui->keyCatchers & (KeyCatchConsole | KeyCatchMessage))
			|| (UI::Open && ImGui::GetIO().WantTextInput);
	}

	void Module::OnConnect(EventClientConnect& event) { }
	void Module::OnDisconnect(EventClientDisconnect& event) { }
	void Module::OnSpawn(EventClientSpawn& event) { }
	void Module::OnPredict(EventClientPredict& event) { }

	void Module::OnWalkMove(EventPMoveWalk& event) { }
	void Module::OnAirMove(EventPMoveAir& event) { }
	void Module::OnGroundTrace(EventPMoveGroundTrace& event) { }
	void Module::OnCrashLand(EventPMoveCrashLand& event) { }
	void Module::OnFinishMove(EventPMoveFinish& event) { }
	void Module::OnLoadPosition() { }

	void Module::OnExecuteCommand(EventClientCommand& event) { }
	void Module::OnChatKey(EventClientChatKey& event) { }
	void Module::OnMenuResponse(EventScriptMenuResponse& event) { }

	void Module::OnDraw3D(EventRenderer3D& event) { }
	void Module::OnDraw2D(EventRenderer2D& event) { }
	void Module::OnDrawText(EventRendererText& event) { }
	void Module::OnRender() { }

	void Module::OnEvent(Event& event)
	{
		if (!IsEnabled || client_ui->connectionState != CA_ACTIVE)
			return;

		EventDispatcher dispatcher(event);

		dispatcher.Dispatch<EventClientConnect>(EVENT_BIND(OnConnect));
		dispatcher.Dispatch<EventClientDisconnect>(EVENT_BIND(OnDisconnect));
		dispatcher.Dispatch<EventClientSpawn>(EVENT_BIND(OnSpawn));
		dispatcher.Dispatch<EventClientPredict>(EVENT_BIND(OnPredict));
		dispatcher.Dispatch<EventClientLoadPosition>(EVENT_BIND_VOID(OnLoadPosition));

		dispatcher.Dispatch<EventPMoveWalk>(EVENT_BIND(OnWalkMove));
		dispatcher.Dispatch<EventPMoveAir>(EVENT_BIND(OnAirMove));
		dispatcher.Dispatch<EventPMoveGroundTrace>(EVENT_BIND(OnGroundTrace));
		dispatcher.Dispatch<EventPMoveCrashLand>(EVENT_BIND(OnCrashLand));
		dispatcher.Dispatch<EventPMoveFinish>(EVENT_BIND(OnFinishMove));

		dispatcher.Dispatch<EventClientCommand>(EVENT_BIND(OnExecuteCommand));
		dispatcher.Dispatch<EventClientChatKey>(EVENT_BIND(OnChatKey));
		dispatcher.Dispatch<EventScriptMenuResponse>(EVENT_BIND(OnMenuResponse));

		dispatcher.Dispatch<EventRenderer3D>(EVENT_BIND(OnDraw3D));
		dispatcher.Dispatch<EventRenderer2D>(EVENT_BIND(OnDraw2D));
		dispatcher.Dispatch<EventRendererText>(EVENT_BIND(OnDrawText));
		dispatcher.Dispatch<EventRendererRender>(EVENT_BIND_VOID(OnRender));
	}
}
