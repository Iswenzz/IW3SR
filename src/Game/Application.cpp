#include "Base.hpp"

#include "Engine/Core/Network/HTTP.hpp"

#include "Game/Renderer/Modules/Modules.hpp"
#include "Game/System/Console.hpp"
#include "Game/System/Patch.hpp"

void Application::Prepare()
{
	Environment::Binary();
	Patch::Initialize();
}

void Application::Initialize()
{
	Crash::Initialize();
	Browser::Initialize(true);
	ThreadPool::Initialize();
	GConsole::Initialize();
	PluginManager::Start({ .Folders = { Environment::Path(Directory::Plugins) } });

	Listen(UI::Dispatch);
	Listen(Modules::Dispatch);
	Listen(GConsole::Dispatch);
}

void Application::Shutdown()
{
	HTTP::Abort();
	ThreadPool::Shutdown();
	PluginManager::Stop();
	GConsole::Shutdown();
	Crash::Shutdown();
}
