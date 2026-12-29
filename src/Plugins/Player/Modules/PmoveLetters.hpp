#pragma once
#include "Player/Base.hpp"

namespace IW3SR::Addons
{
	// The state of the movement in letters: the pmove flags, the pmove timer, and Defrag's overbounce detector.
	class PmoveLetters : public Module
	{
	public:
		Text FlagsText;
		Text TimeText;
		Text OverbounceText;

		int Flags;
		bool ShowTime;
		bool ShowStepOff;
		bool ShowJump;
		bool ShowFall;
		float MinSpeed;

		PmoveLetters();
		virtual ~PmoveLetters() = default;

		void Menu() override;
		void OnRender() override;

	private:
		std::string Overbounces(const playerState_s& ps) const;
		static std::optional<float> FindFloor(const playerState_s& ps, const vec3& from, const vec3& to);
		static std::optional<float> AimedFloor(const playerState_s& ps);

		SERIALIZE_POLY(PmoveLetters, Module, FlagsText, TimeText, OverbounceText, Flags, ShowTime, ShowStepOff, ShowJump,
			ShowFall, MinSpeed)
	};
}
