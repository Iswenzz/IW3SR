#include "CEF.hpp"

#include "Game/System/System.hpp"

namespace IW3SR::Addons
{
	CEF::CEF() : Module("sr.player.cef", "Player", "Browser") { }

	// The server picks the page, so nothing that could open a file or run a script of its own.
	std::string CEF::PageURL(std::string url)
	{
		std::string lower = url;
		std::ranges::transform(lower, lower.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });

		if (lower.starts_with("https://") || lower.starts_with("http://"))
			return url;
		if (url.empty() || lower.starts_with("about:") || lower.contains("://"))
			return "about:blank";
		return "http://" + url;
	}

	void CEF::Initialize()
	{
		GSystem::StartBrowser();
		Instance = Browser::Add("browser", PageURL(Dvar::Get<char*>("cef_url")), { 20, 20 }, { 500, 300 });
		Instance->Window->Name = "Browser";
		Instance->Window->Open = Interactive;
	}

	void CEF::Release()
	{
		Browser::Remove("browser");
		Instance = nullptr;
		Shown = nullptr;
		GRenderer::UpdateMaterials();
	}

	void CEF::Menu()
	{
		if (!ImGui::BeginSection("General"))
			return;

		ImGui::Property("Interactive");
		ImGui::Switch("##interactive", &Interactive);
		ImGui::Tooltip("Send the mouse and keyboard to the page while the menu is open");
		ImGui::EndSection();
	}

	void CEF::OnRender()
	{
		static std::string prevUrl = "";

		static const auto cef_url = Dvar::Find("cef_url");

		if (Instance)
		{
			if (Browser::Active && !Instance->Open)
				Browser::Start(Instance);

			// The page window closes itself from its title bar, which is the same as unticking it.
			// Only a window that was on screen last frame can have been closed; before that it is
			// simply one that was never opened.
			if (Instance->Show && !Instance->Window->Open)
				Interactive = false;

			Instance->Window->Open = Interactive;
			Instance->Show = UI::Open && Interactive;

			if (Instance->Open)
			{
				if (cef_url->current.string != prevUrl)
					Browser::SetURL(Instance, PageURL(cef_url->current.string));
				if (Instance->Texture != Shown)
				{
					Shown = Instance->Texture;
					GRenderer::UpdateMaterials();
				}
				prevUrl = cef_url->current.string;
			}
		}
		Browser::Frame();
	}
}
