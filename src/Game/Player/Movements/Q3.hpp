#pragma once
// https://github.com/xoxor4d/iw3xo-dev/blob/master/src/components/modules/movement.cpp
#include "CoD4.hpp"

#define FALL_GROUNDED 1e9f // In place of the last step of a fall, for a player who stands
#define FALL_WORTH_SPEED 400.0f // A jump lands on its own floor with 250

namespace IW3SR
{
	// The height and the vertical speed a fall starts with, all that decides where it overbounces.
	struct Q3Fall
	{
		float Height = 0;
		float Velocity = 0;

		bool operator==(const Q3Fall&) const = default;
	};

	class API Q3
	{
	public:
		static void WalkMove(pmove_t* pm, pml_t* pml, bool cpm = false);
		static void AirMove(pmove_t* pm, pml_t* pml, bool cpm = false);
		static void GroundTrace(pmove_t* pm, pml_t* pml);
		static void StartFall(pmove_t* pm, pml_t* pml);
		static void KeepFall(pmove_t* pm);
		static void Land(pmove_t* pm, pml_t* pml);
		static float LandingSpeed(const playerState_s* ps, float floor, float speed);
		static float FallSpeed(double height, double velocity, double gravity);
		static std::optional<Q3Fall> NextFall(const playerState_s* ps, bool jump = false);
		static bool Overbounces(const Q3Fall& fall, float floor, int gravity, float minSpeed = FALL_WORTH_SPEED);
		static void AirControl(pmove_t* pm, pml_t* pml, const vec3& wishdir, float wishspeed);
		static void Accelerate(playerState_s* ps, pml_t* pml, const vec3& wishdir, float wishspeed, float accel);
		static void AccelerateWalk(const vec3& wishdir, pml_t* pml, playerState_s* ps, float wishspeed, float accel);
		static bool JumpCheck(pmove_t* pm, pml_t* pml, bool cpm = false);
		static void Friction(pmove_t* pm, pml_t* pml, float friction = 6.0f);
		static void ClipVelocity(const vec3& in, const vec3& normal, vec3& out, float overbounce);
		static float PermuteRestrictiveClipPlanes(const vec3& velocity, int planeCount, vec3* planes, int* permutation);
		static bool SlideMove(pmove_t* pm, pml_t* pml, bool gravity);
		static void StepSlideMove(pmove_t* pm, pml_t* pml, bool gravity, bool cpm = false);
		static void SetMovementDir(pmove_t* pm);
	};
}
