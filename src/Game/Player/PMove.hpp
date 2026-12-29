#pragma once
#include "Game/Base.hpp"

namespace IW3SR
{
	struct Q3WeaponState;

	enum class MovementMode
	{
		COD4,
		Q3,
		Q3CPM,
		CS,
		SMB,
		MKW,
	};

	class API PMove
	{
	public:
		// Holds the patch a prediction runs under for as long as it lives, so a run of any length
		// pays for it once instead of once a step. Nesting one inside another is safe.
		class API Prediction
		{
		public:
			Prediction();
			~Prediction();
		};

		static void FinishMove(usercmd_s* cmd);
		static void WalkMove(pmove_t* pm, pml_t* pml);
		static void AirMove(pmove_t* pm, pml_t* pml);
		static void GroundTrace(pmove_t* pm, pml_t* pml);
		static void TraceGround(pmove_t* pm, pml_t* pml);
		static void CrashLand(playerState_s* ps, pml_t* pml);
		static void PmoveSingle(pmove_t* pm);
		static void Weapon(pmove_t* pm, pml_t* pml);

		static void SetYaw(usercmd_s* cmd, const vec3& target);
		static void SetPitch(usercmd_s* cmd, const vec3& target);
		static void SetRoll(usercmd_s* cmd, const vec3& target);
		static void SetAngles(usercmd_s* cmd, const vec3& target);

		static pmove_t CreatePmove(playerState_s* ps, usercmd_s* cmd);
		static void PredictPmoveSingle(pmove_t* pm, int amount = 1);
		static usercmd_s* GetUserCommand(int cmdNumber);
		static MovementMode GetMovementMode();
		static void SceneModel(const DObj_s* obj, cpose_t* pose, int entnum);
		static void RiderPose(cpose_t* pose, int rider);
		static bool Predicted(std::string_view model, cpose_t* pose);
		static bool HasQ3Weapons();
		static bool IsQ3Cpm();
		static bool HasOverbounce();
		static const Q3WeaponState* FindWeapons(int commandTime);
		static vec3 GetEyePos();
		static vec3 GetVelocity();

		static bool OnGround();
	};
}
