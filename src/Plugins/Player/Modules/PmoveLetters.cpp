#include "PmoveLetters.hpp"

#include "Game/Player/Movements/Q3.hpp"

#define TRACE_DISTANCE 16384.0f

namespace IW3SR::Addons
{
	struct FlagLetter
	{
		int Flag;
		char Letter;
		const char* Name;
	};

	constexpr FlagLetter FlagLetters[] = {
		{ PMF_PRONE, 'P', "P - Prone" },
		{ PMF_DUCKED, 'D', "D - Ducked" },
		{ PMF_MANTLE, 'M', "M - Mantle" },
		{ PMF_LADDER, 'L', "L - Ladder" },
		{ PMF_BACKWARDS_RUN, 'B', "B - Backwards" },
		{ PMF_WALKING, 'W', "W - Walking" },
		{ PMF_TIME_HARDLANDING, 'H', "H - Hard Landing" },
		{ PMF_TIME_KNOCKBACK, 'K', "K - Knockback" },
		{ PMF_FROZEN, 'F', "F - Frozen" },
		{ PMF_JUMPING, 'J', "J - Jumping" },
		{ PMF_SPRINTING, 'S', "S - Sprinting" },
	};

	PmoveLetters::PmoveLetters() : Module("sr.player.pmove", "Player", "PMove")
	{
		FlagsText = Text("", FONT_OPENSANS, 150, 20, 1.4, { 1, 1, 1, 1 });
		FlagsText.SetAnchor(Anchors::Center);

		TimeText = Text("0", FONT_OPENSANS, 200, 20, 1.4, { 1, 1, 1, 1 });
		TimeText.SetAnchor(Anchors::Center);

		OverbounceText = Text("", FONT_OPENSANS, -60, 0, 1.4, { 0, 1, 1, 1 });
		OverbounceText.SetAnchor(Anchors::Center);

		Flags = 0;
		for (const auto& flag : FlagLetters)
			Flags |= flag.Flag;

		ShowTime = true;
		ShowStepOff = true;
		ShowJump = true;
		ShowFall = true;
		MinSpeed = FALL_WORTH_SPEED;
	}

	void PmoveLetters::Menu()
	{
		if (ImGui::BeginSection("Overbounce"))
		{
			ImGui::Property("G - Step Off");
			ImGui::Switch("##stepoff", &ShowStepOff);
			ImGui::Tooltip("Stepping off onto the floor under the crosshair overbounces.");
			ImGui::Property("J - Jump");
			ImGui::Switch("##jump", &ShowJump);
			ImGui::Tooltip("Jumping onto the floor under the crosshair overbounces.");
			ImGui::Property("B - Fall");
			ImGui::Switch("##fall", &ShowFall);
			ImGui::Tooltip("The current fall overbounces on the floor below.");
			ImGui::Property("Minimum Speed");
			ImGui::SliderFloat("##minspeed", &MinSpeed, 80, 1000, "%.0f");
			ImGui::Tooltip("Only show overbounces that land at least this fast. A jump lands with 250.");
			ImGui::EndSection();
		}
		if (ImGui::BeginSection("Flags"))
		{
			for (const auto& flag : FlagLetters)
			{
				bool shown = Flags & flag.Flag;
				ImGui::Property(flag.Name);
				ImGui::Switch(std::format("##flag{}", flag.Letter), &shown);
				Flags = shown ? Flags | flag.Flag : Flags & ~flag.Flag;
			}
			ImGui::Property("Time");
			ImGui::Switch("##time", &ShowTime);
			ImGui::EndSection();
		}
		OverbounceText.Menu("Overbounce Options");
		FlagsText.Menu("Flags Options");
		TimeText.Menu("Time Options");
	}

	// The height a player lands at, nothing when there is no floor or it never overbounces.
	std::optional<float> PmoveLetters::FindFloor(const playerState_s& ps, const vec3& from, const vec3& to)
	{
		const vec3 mins = { -15.0f, -15.0f, 0.0f };
		const vec3 maxs = { 15.0f, 15.0f, 30.0f };

		trace_t trace = {};
		CG_Trace(&trace, from, mins, maxs, to, ps.clientNum, MASK_PLAYERSOLID);
		if (trace.startsolid || trace.fraction == 1.0f || trace.normal[2] < 0.7f || trace.surfaceFlags & SURF_NOOB)
			return std::nullopt;
		return from.z + (to.z - from.z) * trace.fraction;
	}

	std::optional<float> PmoveLetters::AimedFloor(const playerState_s& ps)
	{
		vec3 forward, right, up;
		Math::AngleVectors(ps.viewangles, forward, right, up);

		const vec3 eye = PMove::GetEyePos();
		const vec3 end = eye + forward * TRACE_DISTANCE;

		trace_t trace = {};
		CG_Trace(&trace, eye, vec3(0.0f), vec3(0.0f), end, ps.clientNum, MASK_PLAYERSOLID);
		if (trace.fraction == 1.0f || trace.normal[2] < 0.7f)
			return std::nullopt;

		const vec3 hit = glm::mix(eye, end, trace.fraction);
		return FindFloor(ps, hit + vec3(0.0f, 0.0f, 1.0f), hit - vec3(0.0f, 0.0f, 1.0f));
	}

	std::string PmoveLetters::Overbounces(const playerState_s& ps) const
	{
		std::string letters;
		const auto fall = Q3::NextFall(&ps);
		if (!fall)
			return letters;

		if (ps.groundEntityNum == ENTITYNUM_NONE)
		{
			if (!ShowFall)
				return letters;
			const auto floor = FindFloor(ps, ps.origin, ps.origin - vec3(0.0f, 0.0f, TRACE_DISTANCE));
			if (floor && Q3::Overbounces(*fall, *floor, ps.gravity, MinSpeed))
				letters += 'B';
		}
		else if (ShowStepOff || ShowJump)
		{
			const auto floor = AimedFloor(ps);
			if (floor && ShowStepOff && Q3::Overbounces(*fall, *floor, ps.gravity, MinSpeed))
				letters += 'G';
			if (floor && ShowJump && Q3::Overbounces(*Q3::NextFall(&ps, true), *floor, ps.gravity, MinSpeed))
				letters += 'J';
		}
		return letters;
	}

	void PmoveLetters::OnRender()
	{
		if (!cgs)
			return;

		const playerState_s& ps = cgs->predictedPlayerState;

		FlagsText.Value.clear();
		for (const auto& flag : FlagLetters)
		{
			if (Flags & ps.pm_flags & flag.Flag)
				FlagsText.Value += flag.Letter;
		}
		if (!FlagsText.Value.empty())
			FlagsText.Render();

		if (ShowTime && ps.pm_time)
		{
			TimeText.Value = std::to_string(ps.pm_time);
			TimeText.Render();
		}
		OverbounceText.Value = Overbounces(ps);
		if (!OverbounceText.Value.empty())
			OverbounceText.Render();
	}
}
