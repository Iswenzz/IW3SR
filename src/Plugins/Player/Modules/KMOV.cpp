#include "KMOV.hpp"

#include "Game/System/Demo.hpp"
#include "Game/System/ServerDemo.hpp"

#include <random>

// The turn and fall measured are already a frame's worth, so nothing about them scales with the frame time. This is
// the look the powers were tuned for, at 125 fps.
constexpr float SwayScale = 1.0f / 125.0f;

constexpr const char* modes = "Player\0FPS\0Velocity\0Map\0Timer\0Health\0Hook\0";

namespace IW3SR::Addons
{
	KMOV::KMOV() : Module("sr.player.kmov", "Player", "KMOV")
	{
		NodeLT.Element = Text("0", FONT_SPACERANGER, 20, -100, 2, { 1, 1, 1, 1 });
		NodeLT.Element.SetRectAlignment(Horizontal::Left, Vertical::Bottom);
		NodeLT.Element.SetAlignment(Alignment::Left, Alignment::Bottom);
		NodeLT.Element.Skew.y = -0.1f;
		NodeLT.Type = NodeEnum::Player;

		NodeLB.Element = Text("0", FONT_SPACERANGER, 20, -75, 2, { 1, 1, 1, 1 });
		NodeLB.Element.SetRectAlignment(Horizontal::Left, Vertical::Bottom);
		NodeLB.Element.SetAlignment(Alignment::Left, Alignment::Bottom);
		NodeLB.Element.Skew.y = -0.1f;
		NodeLB.Type = NodeEnum::Timer;

		NodeRT.Element = Text("0", FONT_SPACERANGER, -20, -185, 2, { 0, 1, 1, 1 });
		NodeRT.Element.SetRectAlignment(Horizontal::Right, Vertical::Bottom);
		NodeRT.Element.SetAlignment(Alignment::Right, Alignment::Bottom);
		NodeRT.Element.Skew.y = 0.1f;
		NodeRT.Type = NodeEnum::FPS;

		NodeRB.Element = Text("0", FONT_SPACERANGER, -20, -160, 2, { 1, 1, 1, 1 });
		NodeRB.Element.SetRectAlignment(Horizontal::Right, Vertical::Bottom);
		NodeRB.Element.SetAlignment(Alignment::Right, Alignment::Bottom);
		NodeRB.Element.Skew.y = 0.1f;
		NodeRB.Type = NodeEnum::Velocity;
	}

	void KMOV::Initialize()
	{
		CurrentOffset = { 0, 0 };
	}

	void KMOV::Menu()
	{
		if (ImGui::BeginSection("General"))
		{
			ImGui::Property("Jump Power");
			ImGui::DragFloat("##jump", &JumpPower, 0.1f, 0.0f, 100.0f);
			ImGui::Property("Angles Power");
			ImGui::DragFloat("##angles", &AnglesPower, 0.1f, 0.0f, 100.0f);
			ImGui::Property("Fire Power");
			ImGui::DragFloat("##fire", &FirePower, 0.1f, 0.0f, 10.0f);
			ImGui::EndSection();
		}
		MenuNode("LT", NodeLT);
		MenuNode("LB", NodeLB);
		MenuNode("RT", NodeRT);
		MenuNode("RB", NodeRB);
	}

	void KMOV::MenuNode(const std::string& label, Node& node)
	{
		if (!ImGui::BeginSection(label, false))
			return;

		ImGui::Property("Type");
		ImGui::Combo("##type", reinterpret_cast<int*>(&node.Type), modes);
		if (node.Type == NodeEnum::Hook)
		{
			ImGui::Property("Hook HUD");
			if (ImGui::InputInt("##hookhud", &node.Hook))
				node.Hook = std::clamp(node.Hook, 0, HUD_ELEM_MAX);

			ImGui::Property("Hook Value");
			ImGui::InputText("##hookvalue", &node.HookString);
			ImGui::Tooltip("Display the value of a HUD element. Insert '{}' where you want the value to appear.");
			ImGui::Property("Hook Float");
			ImGui::Switch("##hookfloat", &node.HookFloat);
		}
		node.Element.Menu("Text");
		ImGui::EndSection();
	}

	void KMOV::Compute()
	{
		static vec3 prevOrigin;
		static float prevLandingOrigin;
		static vec3 prevViewAngles;

		auto& ps = cgs->predictedPlayerState;

		// Angles
		for (int i = 0; i < 3; i++)
		{
			AnglesDelta[i] = 0;
			if (ps.viewangles[i] != prevViewAngles[i])
				AnglesDelta[i] = Math::AngleNormalize180(prevViewAngles[i] - ps.viewangles[i]);
		}
		// Jump
		if (ps.groundEntityNum != 1023)
		{
			JumpOrigin = 0;
			LandingOrigin = ps.origin[2];
			IsBouncing = false;
		}
		else
		{
			LandingOrigin = prevLandingOrigin;
			JumpOrigin = ps.origin[2] - prevOrigin[2];
			IsBouncing = !ps.jumpOriginZ;
		}
		// Fire
		const auto rpg = BG_FindWeaponIndexForName("rpg_mp");
		const auto q3rl = BG_FindWeaponIndexForName("gl_ak47_mp");
		const auto q3pg = BG_FindWeaponIndexForName("gl_g3_mp");
		const auto portal = BG_FindWeaponIndexForName("portalgun_mp");
		const auto demo = ServerDemo::Get();
		const int buttons = demo ? demo->Buttons : Demo::IsPlaying() ? Demo::Keys().buttons : pmove->cmd.buttons;
		const bool isFire = buttons & KEY_MASK_FIRE;
		const bool isAds = buttons & KEY_MASK_ADS;

		// Q3
		if (isFire && (ps.weapon == q3rl || ps.weapon == q3pg))
		{
			if (ps.weapon == q3rl)
				FireDuration = 0.5f;
			if (ps.weapon == q3pg)
				FireDuration = 0.1f;

			IsShaking = true;
		}
		// Portal
		else if ((isFire || isAds) && ps.weapon == portal)
		{
			FireDuration = 0.2f;
			IsShaking = true;
		}
		// RPG
		else if (ps.weapon == rpg && ps.weaponstate == 5 && !ps.weaponTime)
		{
			FireDuration = 0.5f;
			IsShaking = true;
		}
		// Weapons
		else if (ps.weaponstate == 5)
		{
			FireDuration = std::max(ps.weaponTime / 1000.0f, MIN_FIRE_DURATION);
			IsShaking = true;
		}
		// States
		prevOrigin = ps.origin;
		prevLandingOrigin = LandingOrigin;
		prevViewAngles = ps.viewangles;
	}

	vec2 KMOV::Angles()
	{
		float x = (AnglesDelta[1] * AnglesPower) * SwayScale;
		float y = (AnglesDelta[0] * AnglesPower) * SwayScale;
		x = std::clamp(x, -0.5f, 0.5f);
		y = std::clamp(y, -0.5f, 0.5f);
		return { x, y };
	}

	float KMOV::Jump()
	{
		const float jumpMax = 40;
		float jumpOrigin = std::clamp(JumpOrigin, -jumpMax, jumpMax);
		float multiplier = IsBouncing ? 0.5f : 1.0f;
		float jumpValue = ((jumpOrigin * multiplier) * JumpPower) * SwayScale;
		return std::clamp(-jumpValue, -0.5f, 0.5f);
	}

	vec2 KMOV::Fire()
	{
		static float elapsed = 0;
		static std::mt19937 rand(std::random_device{}());
		static float phaseX = 0;
		static float phaseY = 0;
		static float freqX = 0;
		static float freqY = 0;

		if (!IsShaking || FireDuration <= 0.0f)
		{
			elapsed = 0;
			IsShaking = false;
			return { 0, 0 };
		}
		if (elapsed == 0)
		{
			std::uniform_real_distribution<float> phaseDist(0.0f, 6.28318f);
			std::uniform_real_distribution<float> freqDist(20.0f, 30.0f);

			phaseX = phaseDist(rand);
			phaseY = phaseDist(rand);
			freqX = freqDist(rand);
			freqY = freqDist(rand);
		}
		elapsed += UI::DeltaTime();
		float percentComplete = elapsed / FireDuration;
		float fadeIn = std::min(elapsed * 20.0f, 1.0f);
		float damper = std::pow(1.0f - percentComplete, 2.0f);
		float time = elapsed;

		float x = std::sin(phaseX + time * freqX) * 0.6f;
		x += std::sin(phaseX * 1.5f + time * freqX * 2.3f) * 0.3f;
		x += std::sin(phaseX * 0.7f + time * freqX * 0.5f) * 0.1f;

		float y = std::sin(phaseY + time * freqY) * 0.6f;
		y += std::sin(phaseY * 1.3f + time * freqY * 1.8f) * 0.3f;
		y += std::sin(phaseY * 0.9f + time * freqY * 0.7f) * 0.1f;

		x *= FirePower * damper * fadeIn;
		y *= FirePower * damper * fadeIn;

		x = std::clamp(x, -0.1f, 0.1f);
		y = std::clamp(y, -0.1f, 0.1f);

		if (elapsed >= FireDuration)
		{
			elapsed = 0;
			IsShaking = false;
		}
		return { x, y };
	}

	void KMOV::RenderNode(Node& node)
	{
		static const auto name = Dvar::Find("name");
		static const auto com_maxfps = Dvar::Find("com_maxfps");
		static const auto mapname = Dvar::Find("mapname");

		const auto demo = ServerDemo::Get();
		const bool local = !demo && Demo::IsPlaying();
		node.Element.Value = "";

		switch (node.Type)
		{
		case NodeEnum::Player:
			node.Element.Value = demo ? demo->Name : local ? Demo::PlayerName() : name->current.string;
			break;
		case NodeEnum::FPS:
		{
			const int fps = demo ? demo->FPS : local ? Demo::FPS() : com_maxfps->current.integer;
			node.Element.Value = std::format("{} FPS", fps);
			break;
		}
		case NodeEnum::Velocity:
		{
			const vec3& own = local ? cgs->predictedPlayerState.velocity : pmove->ps->velocity;
			const int velocity = demo ? demo->Velocity : static_cast<int>(glm::length(vec2(own)));
			node.Element.Value = std::format("{} UPS", velocity);
			break;
		}
		case NodeEnum::Map:
			node.Element.Value = mapname->current.string;
			break;
		case NodeEnum::Timer:
		{
			float seconds = UI::Time() - StartTime;
			if (demo)
				seconds = ServerDemo::RunTime() / 1000.0f;
			else if (local)
				seconds = Demo::RunTime() / 1000.0f;
			int minutes = static_cast<int>(seconds) / 60;
			float secs = fmod(seconds, 60.0f);
			char buffer[16];
			snprintf(buffer, sizeof(buffer), "%d:%06.3f", minutes, secs);
			node.Element.Value = std::string(buffer);
			break;
		}
		case NodeEnum::Health:
		{
			const auto& self = Player::Self();
			if (self && self->info)
				node.Element.Value = std::format("{} HP", self->info->health);
			break;
		}
		case NodeEnum::Hook:
		{
			const auto& ps = cgs->predictedPlayerState;
			const int hook = std::clamp(node.Hook, 0, HUD_ELEM_MAX);
			const hudelem_s* huds = hook < HUD_ELEM_COUNT ? ps.hud.current : ps.hud.archival;
			const int index = hook < HUD_ELEM_COUNT ? hook : hook - HUD_ELEM_COUNT;
			std::string value = "";
			switch (huds[index].type)
			{
			case HE_TYPE_TEXT:
				value = ""; // GetHudElemInfo
				break;
			case HE_TYPE_VALUE:
				value = node.HookFloat ? std::to_string(huds[index].value)
									   : std::to_string(static_cast<int>(huds[index].value));
				break;
			}
			try
			{
				node.Element.Value = std::vformat(node.HookString, std::make_format_args(value));
			}
			catch (const std::format_error& e)
			{
				node.Element.Value = node.HookString;
			}
			break;
		}
		}
		// The shake is only lent to the position for the draw, so a drag in the menu or on screen sticks
		// and the saved position never carries it.
		const vec2 base = node.Element.Position;
		const vec2 shaken = base + CurrentOffset;

		node.Element.Position = shaken;
		node.Element.Render();
		node.Element.Position = base + (node.Element.Position - shaken);
	}

	void KMOV::OnSpawn(EventClientSpawn& event)
	{
		StartTime = UI::Time();
		Initialize();
	}

	void KMOV::OnRender()
	{
		// Active can come before the first prediction has pointed pmove at a player state, and a demo runs none:
		// it reads the interpolated state instead.
		if (!Demo::IsPlaying() && (!pmove || !pmove->ps))
			return;

		Compute();

		const auto fire = Fire();
		const auto jump = Jump();
		const auto angles = Angles();

		CurrentOffset.x += fire.x;
		CurrentOffset.y += fire.y;
		CurrentOffset.y += jump;
		CurrentOffset.x += angles.x;

		const float maxOffset = 10.0f;
		CurrentOffset.x = std::clamp(CurrentOffset.x, -maxOffset, maxOffset);
		CurrentOffset.y = std::clamp(CurrentOffset.y, -maxOffset, maxOffset);

		const float lerpSpeed = 3.0f;
		float deltaTime = std::clamp(UI::DeltaTime(), 0.0f, 0.1f);
		float t = 1.0f - std::exp(-lerpSpeed * deltaTime);
		CurrentOffset.x *= (1.0f - t);
		CurrentOffset.y *= (1.0f - t);

		RenderNode(NodeLT);
		RenderNode(NodeLB);
		RenderNode(NodeRT);
		RenderNode(NodeRB);
	}
}
