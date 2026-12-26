#include "Discord.hpp"

namespace IW3SR::Addons
{
	constexpr float HeaderHeight = 25.0f;

	Discord::Discord() : Module("sr.player.discord", "Player", "Discord")
	{
		BarPosition = { -250, 40 };
		BarSize = { 500, 75 };

		ColorHeader = { 0.45, 0.54, 0.85, 0.6 };
		ColorBackground = { 0, 0, 0, 0.6 };

		TitleText = Text("DISCORD", FONT_SPACERANGER, -240, 43, 1.1, { 1, 1, 1, 1 });
		TitleText.SetAnchor(Anchors::Top, Anchors::TopLeft);

		RequestText = Text("", FONT_SPACERANGER, -235, 72, 0.9, { 1, 1, 1, 1 });
		RequestText.SetAnchor(Anchors::Top, Anchors::TopLeft);

		AcceptText = Text("", FONT_SPACERANGER, -110, 95, 0.8, { 0.6, 1, 0.6, 1 });
		AcceptText.SetAnchor(Anchors::Top, Anchors::TopLeft);

		DenyText = Text("", FONT_SPACERANGER, 110, 95, 0.8, { 1, 0.6, 0.6, 1 });
		DenyText.SetAnchor(Anchors::Top, Anchors::TopRight);

		KeyAccept = Bind(Key_F1);
		KeyDeny = Bind(Key_F2);

		ShowOverlay = true;
	}

	void Discord::Menu()
	{
		if (!GDiscord::Available())
			ImGui::TextDisabled("Rich presence is off, or CoD4X is already providing it.");
		else if (!GDiscord::Connected())
			ImGui::TextDisabled("Waiting for Discord.");

		if (ImGui::BeginSection("General"))
		{
			ImGui::Property("Show Overlay");
			ImGui::Switch("##overlay", &ShowOverlay);
			ImGui::Tooltip("Draw the bar when a friend asks to join. The keys answer either way.");

			ImGui::Property("Accept");
			ImGui::Keybind("##accept", &KeyAccept.Input, true, vec2(-FLT_MIN, 0));
			ImGui::Property("Decline");
			ImGui::Keybind("##decline", &KeyDeny.Input, true, vec2(-FLT_MIN, 0));
			ImGui::EndSection();
		}
		if (ImGui::BeginSection("Bar"))
		{
			ImGui::Property("Position");
			ImGui::DragFloat2("##position", &BarPosition.x);
			ImGui::Property("Size");
			ImGui::DragFloat2("##size", &BarSize.x);
			ImGui::Property("Header");
			ImGui::ColorEdit4("##header", &ColorHeader.x, ImGuiColorEditFlags_Float);
			ImGui::Property("Background");
			ImGui::ColorEdit4("##background", &ColorBackground.x, ImGuiColorEditFlags_Float);
			ImGui::EndSection();
		}
		TitleText.Menu("Title Options");
		RequestText.Menu("Request Options");
		AcceptText.Menu("Accept Options");
		DenyText.Menu("Decline Options");
	}

	void Discord::OnRender()
	{
		const DiscordJoinRequest* request = GDiscord::Active();
		if (!request)
			return;

		// Answering ends the request, so the frame that does it draws nothing.
		if (KeyAccept.IsPressed() && !IsTyping())
		{
			GDiscord::Respond(true);
			return;
		}
		if (KeyDeny.IsPressed() && !IsTyping())
		{
			GDiscord::Respond(false);
			return;
		}
		if (ShowOverlay)
			Draw(*request);
	}

	void Discord::Draw(const DiscordJoinRequest& request)
	{
		const int remaining = std::max(request.Expires - (cls ? cls->realtime : 0), 0) / 1000;
		const int waiting = GDiscord::Count() - 1;

		RequestText.Value = std::format("{} wants to join your game! ({})", request.Username, remaining);
		if (waiting > 0)
			RequestText.Value += std::format("   +{} waiting", waiting);

		AcceptText.Value = std::format("{} to accept", Input::GetName(KeyAccept.Input));
		DenyText.Value = std::format("{} to decline", Input::GetName(KeyDeny.Input));

		DrawBar();

		TitleText.Render();
		RequestText.Render();
		AcceptText.Render();
		DenyText.Render();
	}

	void Discord::DrawBar()
	{
		HUD header("", BarPosition.x, BarPosition.y, BarSize.x, HeaderHeight, ColorHeader);
		header.SetAnchor(Anchors::Top, Anchors::TopLeft);
		header.Render();

		HUD body("", BarPosition.x, BarPosition.y + HeaderHeight, BarSize.x, std::max(BarSize.y - HeaderHeight, 0.0f),
			ColorBackground);
		body.SetAnchor(Anchors::Top, Anchors::TopLeft);
		body.Render();
	}
}
