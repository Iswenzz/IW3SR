#include "Timestep.hpp"

#include "Engine/Core/Utils/StringUtils.hpp"

#include "Game/System/Dvar.hpp"
#include "Game/System/System.hpp"

namespace IW3SR
{
	// The frame limiter reads com_maxfps through this pointer instead of the dvar table, so
	// pointing it at a copy of the dvar caps frames without touching what com_maxfps reads as.
	constexpr uintptr_t ComMaxFpsRef = 0x1476EF8;

	// A packet carries at most 32 commands and one goes out per rendered frame, so this is a hard
	// ceiling rather than a tuning choice: past it the packet writer would drop commands the server
	// never sees, which desyncs it from us.
	constexpr int MaxSteps = 32;

	// One clamped frame is a hitch. This many in a row is a configuration that cannot carry the rate.
	constexpr int StarvedLimit = 30;

	// Length of the self test.
	constexpr int TestLength = 3000;
	// Gap between the three keys going down, so the hop starts the way a player starts one.
	constexpr int TestStagger = 200;

	// Past this the movement clock is stale, from a map change or a server time correction.
	constexpr int MaxDrift = 500;

	void Timestep::Initialize()
	{
		ComMaxFps = Dvar::Find("com_maxfps");

		Enabled = Dvar::RegisterBool("sr_timestep", DVAR_SAVED,
			"Run movement on a fixed timestep taken from com_maxfps, whatever the frame rate is", false);
		MaxFps =
			Dvar::RegisterInt("sr_maxfps", DVAR_SAVED, "Frame rate cap, 0 to follow com_maxfps", DisplayFps(), 0, 1000);
		Log = Dvar::RegisterBool("sr_timestep_log", DVAR_TEMP,
			"Write every movement command to iw3sr/Logs/timestep.csv", false);
		Apex = Dvar::RegisterBool("sr_timestep_apex", DVAR_SAVED,
			"Print how high every jump peaks next to what a standing jump at com_maxfps reaches", false);

		const auto limiter = reinterpret_cast<dvar_s**>(ComMaxFpsRef);

		// Leave the limiter alone rather than guess if the engine no longer keeps it here.
		if (!ComMaxFps || *limiter != ComMaxFps)
		{
			Com_PrintMessage(CON_CHANNEL_ERROR, "^1Frame limiter not found, sr_maxfps will do nothing.\n", 0);
			return;
		}

		Limit = *ComMaxFps;
		Limiter = limiter;
		*Limiter = &Limit;
	}

	void Timestep::Frame()
	{
		if (!Limiter)
			return;
		Limit.current.integer = RenderFps();
	}

	void Timestep::Reset()
	{
		Vanilla = {};
		Server = {};
		Arrivals.clear();
		HasOffset = false;
		Stepped = 0;
		Emitted = 0;
		First = 0;
		Sent = 0;
		Dropping = false;
		Grounded = true;
		Jumping = false;
	}

	bool Timestep::Command(const std::string& command)
	{
		if (!Enabled)
			return false;

		std::istringstream stream(command);
		std::string verb;
		stream >> verb;
		verb = StringUtils::ToLower(verb);

		if (verb == "sr_timestep_test")
		{
			StartTest();
			return true;
		}
		if (verb == "sr_timestep_status")
		{
			Status();
			return true;
		}
		return false;
	}

	void Timestep::Status()
	{
		const int movement = MovementFps();

		if (!Active())
		{
			Com_PrintMessage(CON_CHANNEL_CONSOLEONLY, "Timestep is off, movement follows the frame rate.\n", 0);
		}
		else
		{
			// Measured on the step clock rather than from com_maxfps, so a frame that could not carry the
			// rate shows up here as the rate falling short.
			const int span = Last - First;
			const int reached = span > 0 ? static_cast<int>(1000LL * Emitted / span) : 0;

			Com_PrintMessage(CON_CHANNEL_CONSOLEONLY,
				std::format("Timestep: com_maxfps {} is a {} ms step, drawing at {} fps, reaching {} steps a second.\n",
					movement, 1000 / movement, RenderFps(), reached)
					.c_str(),
				0);
		}
		if (LastIdeal > 0)
		{
			Com_PrintMessage(CON_CHANNEL_CONSOLEONLY,
				std::format("Last jump peaked {:.2f} above takeoff. A standing jump at com_maxfps {} peaks {:.2f}.\n",
					LastApex, movement, LastIdeal)
					.c_str(),
				0);
		}
	}

	// Taken at CL_FinishMove, which is the last thing the engine does to a command and the first
	// chance a module gets at it, so the log can tell the two apart.
	void Timestep::Sample(const usercmd_s& cmd)
	{
		Raw = cmd;
	}

	// Opens the per pmove step log on demand and closes it when logging stops, so the two files
	// share one dvar. Returns false while there is nothing to write to.
	static bool OpenTrace(std::ofstream& trace, bool logging, bool timestep)
	{
		if (!logging)
		{
			if (trace.is_open())
				trace.close();
			return false;
		}
		if (trace.is_open())
			return true;

		const std::filesystem::path path = Environment::Path(Directory::App) / "Logs";

		std::error_code ec;
		std::filesystem::create_directories(path, ec);

		trace.open(path / (timestep ? "timestep_steps_on.csv" : "timestep_steps_off.csv"), std::ios::trunc);
		if (!trace.is_open())
			return false;

		trace << "kind,commandTime,msec,originZ,speed,velZ,ground,pmFlags,jumpTime,jumpOriginZ,normalZ,walkable,"
				 "delta,active,snap,oldSnap,realtime,newSnaps\n";
		return true;
	}

	// One row per pmove step, taken at the ground trace, which runs first in a step and so reports
	// the state the move is about to be run from.
	void Timestep::Step(const pmove_t* pm, const pml_t* pml)
	{
		// Only the local player's prediction, and each command only the first time: prediction replays
		// the same commands every frame, and a listen server runs every client's moves through here too.
		if (!Enabled || pm->ps != &cgs->predictedPlayerState || pm->cmd.serverTime <= Stepped)
			return;
		Stepped = pm->cmd.serverTime;

		const playerState_s& ps = *pm->ps;
		TrackJump(ps);

		if (!Log || !OpenTrace(Trace, Log->current.enabled, Enabled->current.enabled))
			return;

		// pml->msec is the width pmove really stepped, which is not the spacing of the commands
		// whenever the command clock has drifted from what the playerState was last predicted to.
		Trace << "step," << pm->cmd.serverTime << ',' << pml->msec << ',' << ps.origin[2] << ','
			  << glm::length(vec2(ps.velocity)) << ',' << ps.velocity[2] << ','
			  << (ps.groundEntityNum != ENTITYNUM_NONE ? 1 : 0) << ',' << ps.pm_flags << ',' << ps.jumpTime << ','
			  << ps.jumpOriginZ << ",,," << clients->serverTimeDelta << ',' << (Active() ? 1 : 0) << ','
			  << clients->snap.serverTime << ',' << clients->oldSnapServerTime << ',' << cls->realtime << ','
			  << clients->newSnapshots << '\n';
	}

	// The CoD4 bounce, which turns the speed of a fall into speed along the ground. Written with the
	// surface it fired against, because on flat walkable ground it should never fire at all.
	void Timestep::Bounce(const pmove_t* pm, const pml_t* pml, const trace_t& trace, float before)
	{
		if (!Log || !Trace.is_open())
			return;

		const playerState_s& ps = *pm->ps;

		Trace << "bounce," << pm->cmd.serverTime << ',' << pml->msec << ',' << ps.origin[2] << ',' << before << ','
			  << ps.velocity[2] << ',' << (ps.groundEntityNum != ENTITYNUM_NONE ? 1 : 0) << ',' << ps.pm_flags << ','
			  << ps.jumpTime << ',' << ps.jumpOriginZ << ',' << trace.normal[2] << ',' << (trace.walkable ? 1 : 0)
			  << '\n';
	}

	// Jump height is the plainest readout of the step width there is: Sys_SnapVector rounds the
	// velocity every step, so 333 peaks near 46.4 and 250 near 41.6 where the true height is 39. The
	// state seen here is the one a step starts from, so the highest of them is the peak pmove reached.
	void Timestep::TrackJump(const playerState_s& ps)
	{
		const bool grounded = ps.groundEntityNum != ENTITYNUM_NONE;

		// Rising off the ground with the jump flag up. Walking off a ledge or a ramp does not rise, and
		// the flag outlives a landing in CoD4, so it alone would take either for a jump.
		const bool takeoff = Grounded && !grounded && (ps.pm_flags & PMF_JUMPING) && ps.velocity[2] > 0;
		Grounded = grounded;

		if (takeoff)
		{
			Jumping = true;
			JumpBase = ps.jumpOriginZ;
			JumpTop = ps.origin[2];
			return;
		}
		if (!Jumping)
			return;

		JumpTop = std::max(JumpTop, ps.origin[2]);
		if (!grounded && ps.velocity[2] > 0)
			return;

		Jumping = false;
		LastApex = JumpTop - JumpBase;
		LastIdeal = IdealApex(ps);

		if (Apex && Apex->current.enabled)
		{
			Com_PrintMessage(CON_CHANNEL_CONSOLEONLY,
				std::format("Jump peaked {:.2f}, a standing jump at com_maxfps {} peaks {:.2f}\n", LastApex,
					MovementFps(), LastIdeal)
					.c_str(),
				0);
		}
	}

	// Every mode takes off at sqrt(2 g jump_height) and falls under the same averaged gravity, so one
	// formula covers them all.
	float Timestep::IdealApex(const playerState_s& ps)
	{
		static const auto height = Dvar::Find("jump_height");

		const int movement = MovementFps();
		if (!height || movement <= 0 || ps.gravity <= 0)
			return 0;

		const float gravity = static_cast<float>(ps.gravity);
		const float velocity = std::sqrt(2.0f * gravity * height->current.value);

		return JumpApex(velocity, gravity, 1000 / movement);
	}

	// Height a standing jump peaks at when every pmove step is msec wide. Sys_SnapVector rounds the
	// velocity to a whole unit after every step, so gravity is lost in whole units and the height is
	// a property of the step width rather than of the jump.
	float Timestep::JumpApex(float velocity, float gravity, int msec)
	{
		const float frametime = static_cast<float>(std::max(msec, 1)) * 0.001f;

		float height = 0;
		float peak = 0;

		// PM_SlideMove moves on the mean of the velocity either side of the step's gravity.
		for (int i = 0; i < 100000 && (velocity > 0 || height >= peak); i++)
		{
			const float end = velocity - gravity * frametime;

			height += (velocity + end) * 0.5f * frametime;
			velocity = std::nearbyint(end);
			peak = std::max(peak, height);
		}
		return peak;
	}

	// Writes the commands as they leave for the server, so a run with the timestep on and one with it
	// off can be compared on what pmove was actually handed rather than on how the two felt.
	void Timestep::Record(const usercmd_s& cmd)
	{
		if (!Log)
			return;

		if (!Log->current.enabled)
		{
			if (!Journal.is_open())
				return;

			Journal.close();
			Com_PrintMessage(CON_CHANNEL_CONSOLEONLY,
				std::format("Wrote {} movement commands to iw3sr/Logs\n", Logged).c_str(), 0);
			return;
		}

		if (!Journal.is_open())
		{
			const char* name = Enabled && Enabled->current.enabled ? "timestep_on.csv" : "timestep_off.csv";
			const std::filesystem::path path = Environment::Path(Directory::App) / "Logs";

			std::error_code ec;
			std::filesystem::create_directories(path, ec);

			Journal.open(path / name, std::ios::trunc);
			if (!Journal.is_open())
				return;

			Journal << "serverTime,msec,forwardmove,rightmove,buttons,rawForward,rawRight,rawButtons,cmdNumber,"
					   "psCommandTime,yaw,frameTime,sysMsgTime,speed,ground\n";
			Logged = 0;
			Previous = cmd.serverTime;
		}
		Journal << cmd.serverTime << ',' << cmd.serverTime - Previous << ',' << int(cmd.forwardmove) << ','
				<< int(cmd.rightmove) << ',' << cmd.buttons << ',' << int(Raw.forwardmove) << ',' << int(Raw.rightmove)
				<< ',' << Raw.buttons << ',' << clients->cmdNumber << ','
				<< cgs->predictedPlayerState.commandTime << ',' << cmd.angles[1] << ',' << com_frameTime << ','
				<< (g_wv ? g_wv->sysMsgTime : 0) << ','
				<< static_cast<int>(glm::length(vec2(cgs->predictedPlayerState.velocity))) << ','
				<< (cgs->predictedPlayerState.groundEntityNum != ENTITYNUM_NONE ? 1 : 0) << '\n';

		Previous = cmd.serverTime;
		Logged++;
	}

	// Plays a fixed key pattern to the client so a run with the timestep on and one with it off see
	// the exact same input. Hands cannot repeat an A/D spam closely enough to compare the two.
	void Timestep::StartTest()
	{
		if (!Log || Test)
			return;

		// Scheduled on the clock the steps are placed on. com_frameTime drifts from it, because
		// realtime gains the padding the limiter adds to a frame that finished early.
		Test = cls->realtime;
		Beat = 0;
		Peak = 0;
		LastIdeal = 0;
		Log->current.enabled = true;

		Com_PrintMessage(CON_CHANNEL_CONSOLEONLY, "Timestep test running for 3 seconds, keep off the keyboard.\n", 0);
	}

	void Timestep::TestFrame()
	{
		if (!Test)
			return;

		const int now = cls->realtime - Test;

		// Speed is what a difference in stepping shows up as, so the test reports it rather than
		// leaving it to how the landing felt.
		const int speed = static_cast<int>(glm::length(vec2(cgs->predictedPlayerState.velocity)));
		Peak = speed > Peak ? speed : Peak;

		if (now > TestLength)
		{
			Send("-forward", 200, Test + TestLength);
			Send("-gostand", 203, Test + TestLength);
			Send("-moveright", 202, Test + TestLength);

			Test = 0;
			Log->current.enabled = false;

			Com_PrintMessage(CON_CHANNEL_CONSOLEONLY, std::format("Timestep test done, peak speed {}.\n", Peak).c_str(),
				0);
			Status();
			return;
		}
		// Forward, then jump, then strafe, each held for the rest of the run and staggered the way a
		// player starts a hop. Nothing is released, so nothing here depends on a key reversal.
		if (!Beat)
		{
			Send("+forward", 200, Test);
			Beat = 1;
		}
		while (Beat < 3 && Beat * TestStagger <= now)
		{
			const int time = Test + Beat * TestStagger;

			Beat == 1 ? Send("+gostand", 203, time) : Send("+moveright", 202, time);
			Beat++;
		}
	}

	void Timestep::Send(const char* command, int key, int time)
	{
		// Stamped on the window message clock the way the engine stamps a real key event, so the
		// test goes down the same path with the same degenerate key timing as a real press.
		const int offset = static_cast<int>(GetTickCount()) - cls->realtime;
		std::string text = std::format("{} {} {}", command, key, time + offset);
		GSystem::ExecuteSingleCommand(0, 0, text.data());
	}

	// Key binds have already run by the time this is called, in the event pump at the top of the
	// frame, so a key latches at the start of the frame it arrived in, which is where vanilla
	// latches it. Placing events inside the frame by their timestamps was tried and reverted: the
	// window message clock they carry ticks at 15.6ms on modern Windows, wider than a whole frame,
	// and the placement jitter it caused was worse than latching up to a frame early.
	void Timestep::CreateNewCommands(int localClientNum)
	{
		TestFrame();

		if (!Active())
		{
			// Picked up again a frame behind wherever the clock is then, rather than owing the gap.
			Vanilla.Started = false;
			Server.Started = false;
			Emitted = 0;
			First = 0;
			Sent = 0;

			const int slot = clients->cmdNumber;
			CL_CreateNewCommands_h(localClientNum);

			if (clients->cmdNumber != slot)
				Record(clients->cmds[clients->cmdNumber & 0x7F]);
			return;
		}
		Split(localClientNum);
	}

	// Com_Frame runs the command buffer twice a frame, each pass stopping at a wait, so a client at
	// com_maxfps gives a bind two passes per command. A frame that makes no command would still run its
	// two, letting a crouch bind's crouch catch up with its jump on one command, where pmove ducks instead
	// of jumping. So both passes run once the frame's time is credited, and only if it makes a command.
	void Timestep::ExecuteCommands(int localClientNum, int controllerIndex)
	{
		// The movement clock stands still while nothing draws the view (a fullscreen menu, the wait for the next
		// map), and its answer would then hold every command back.
		if (!Active() || !Vanilla.Started || std::abs(cls->realtime - Vanilla.Time) > MaxDrift)
		{
			Deferred = false;
			Cbuf_ExecuteInternal_h(localClientNum, controllerIndex);
			return;
		}
		// The first pass comes before CL_RunOncePerClientFrame credits the frame.
		if (cls->realtime == Credited)
		{
			Deferred = true;
			return;
		}
		Credited = cls->realtime;

		const int passes = !MakesCommand() ? 0 : Deferred ? 2 : 1;
		Deferred = false;

		for (int i = 0; i < passes; i++)
			Cbuf_ExecuteInternal_h(localClientNum, controllerIndex);
	}

	// The last movement step sits up to a step short of the frame being drawn, by a gap that
	// changes frame to frame, which reads as judder no client stepping at its frame rate shows.
	// Carrying the view along the velocity for the remainder draws it at the frame time. The gun
	// was anchored to the view before the carry, so it moves by the same amount, or it would
	// judder against the camera instead of against the world. The refdef is rebuilt every frame
	// and movement never reads it; of the engine, only the sound listener and the melee assist
	// see the carried eye, each by under a step of travel.
	void Timestep::CalcViewValues(int localClientNum)
	{
		CG_CalcViewValues_h(localClientNum);

		if (!Active())
			return;

		const playerState_s& ps = cgs->predictedPlayerState;

		// Only a state predicted up to the newest command may be carried further. One that was
		// interpolated instead, following another player or after death, sits a snapshot behind,
		// and carrying it would throw the view around rather than settle it.
		if (ps.commandTime != clients->cmds[clients->cmdNumber & 0x7F].serverTime)
			return;
		if (ps.pm_type != PM_NORMAL && ps.pm_type != PM_NOCLIP && ps.pm_type != PM_UFO && ps.pm_type != PM_SPECTATOR)
			return;

		// Off the step clock rather than serverTime, whose delta can sit a walk apart from the one the
		// last command was stamped with.
		const int lag = cls->realtime - Last;
		if (!Emitted || lag <= 0 || lag > 1000 / MovementFps() + 1)
			return;

		const vec3 carry = ps.velocity * (static_cast<float>(lag) * 0.001f);

		cgs->refdef.vieworg += carry;
		for (int i = 0; i < 3; i++)
			cgs->viewModelAxis[3][i] += carry[i];
	}

	// A packet holds the newest 32 commands, so any more made between two packets never reach the
	// server, which then steps the whole gap as one wide move. A client at com_maxfps loses them too
	// when cl_maxpackets is low, but here packets only leave on rendered frames, so a low frame rate
	// loses them where the client being imitated would not. Read off the packets already sent, so it
	// is only ever reported once it has happened.
	void Timestep::CheckPackets()
	{
		int sent = 0;
		for (const outPacket_t& packet : clients->outPackets)
			sent = std::max(sent, packet.p_cmdNumber);

		// At most one packet leaves a frame, and this runs every frame, so the gap is one packet's worth.
		const int between = Sent ? sent - Sent : 0;
		Sent = sent;

		if (Dropping || between <= MaxSteps)
			return;

		Dropping = true;

		static const auto maxPackets = Dvar::Find("cl_maxpackets");
		Com_PrintMessage(CON_CHANNEL_ERROR,
			std::format("^1Timestep: {} commands were made between two packets at com_maxfps {} and {} fps, and a "
						"packet carries 32, so the server stepped {} of them as one. Raise cl_maxpackets{} or "
						"sr_maxfps.\n",
				between, MovementFps(), RenderFps(), between - MaxSteps + 1,
				maxPackets ? std::format(" (now {})", maxPackets->current.integer) : "")
				.c_str(),
			0);
	}

	// Com_Frame's client branch (0x500037, and CoD4X's rewrite of it) only waits for the millisecond to
	// tick over, credits the frame max(elapsed, 1000/com_maxfps), and R_WaitEndTime then holds it until
	// wall time catches up. So a client that keeps up steps an exact grid however long its wait takes,
	// and one that cannot sends a single wide command for the frame it lost.
	Steps Timestep::PlanSteps(int* widths, int step, int target, int frametime)
	{
		if (step < 1)
			step = 1;

		Vanilla.Time = StepClock(step, target, frametime);
		Vanilla.Started = true;

		Steps plan;
		plan.Clock = Vanilla.Time;

		while (plan.Count < MaxSteps && target - Vanilla.Time >= step)
		{
			widths[plan.Count++] = step;
			Vanilla.Time += step;
		}

		// More than a packet can carry. The last command takes the rest, which is the one wide command a
		// client that hitched for this long would have sent, and keeps the clock from falling behind.
		if (plan.Count == MaxSteps && target - Vanilla.Time >= step)
		{
			const int owed = target - Vanilla.Time;
			const int spent = owed - owed % step;

			widths[MaxSteps - 1] += spent;
			Vanilla.Time += spent;
			plan.Starved = true;
		}
		return plan;
	}

	// The virtual client's clock for a frame ending at target. It starts over a frame behind the real one
	// when it has not run yet or has drifted off, or it would owe nothing on the frame it is seeded and
	// stay a step short for the whole run.
	int Timestep::StepClock(int step, int target, int frametime)
	{
		if (Vanilla.Started && std::abs(target - Vanilla.Time) <= MaxDrift)
			return Vanilla.Time;
		return target - (frametime > 0 ? frametime : step);
	}

	// Whether the frame just credited makes a command, reckoned the way PlanSteps will.
	bool Timestep::MakesCommand()
	{
		const int step = std::max(1000 / MovementFps(), 1);
		return cls->realtime - StepClock(step, cls->realtime, cls->frametime) >= step;
	}

	// Takes the clock over from wherever the engine has it, counting the current snapshot as seen.
	// From its delta, not from the time it gave the frame, which predates a correction made this frame.
	void Timestep::SeedClock()
	{
		Server.Delta = clients->serverTimeDelta;
		Server.OldServerTime = clients->cmds[clients->cmdNumber & 0x7F].serverTime;
		Server.Snap = clients->snap.serverTime;
		Server.OldSnap = clients->oldSnapServerTime;
		Server.Extrapolated = false;
		Server.Started = true;

		Arrivals.clear();
		Seen = clients->snap.serverTime;
		HasOffset = false;
	}

	// A snapshot is parsed at the top of the frame after it came in, so all that is known of its
	// arrival is that it fell inside the last frame. The server sends on a steady beat, so the
	// arrival is placed on that beat, at an offset learnt from the frames they turned up in, and held
	// inside the frame. Taking the frame's own time instead is what the engine does, and it makes the
	// delta walk a function of the render rate: one that divides the snapshot interval never walks.
	void Timestep::Receive(int target, int frametime)
	{
		const int snap = clients->snap.serverTime;
		if (snap == Seen)
			return;

		// Time ran backwards, from a map restart.
		if (snap < Seen)
		{
			SeedClock();
			return;
		}
		Seen = snap;

		const int from = target - frametime + 1;
		const double middle = (from + target) * 0.5;

		Offset = HasOffset ? Offset + (middle - snap - Offset) / 32.0 : middle - snap;
		HasOffset = true;

		const int time = static_cast<int>(std::lround(snap + Offset));
		Arrivals.push_back({ snap, std::clamp(time, from, target) });
	}

	// CL_SetCGameTime for one step: the command's time, the extrapolation check, and the walk for any
	// snapshot that has arrived by now. The command takes the delta from before the walk, as vanilla's
	// does, so a walk lands on the next step.
	int Timestep::Tick(int time)
	{
		bool fresh = false;
		while (!Arrivals.empty() && Arrivals.front().Time <= time)
		{
			const int snap = Arrivals.front().Snap;
			Arrivals.erase(Arrivals.begin());

			if (snap > Server.Snap)
			{
				Server.OldSnap = Server.Snap;
				Server.Snap = snap;
				fresh = true;
			}
		}

		const int serverTime = std::max(time + Server.Delta, Server.OldServerTime);
		Server.OldServerTime = serverTime;

		if (time + Server.Delta >= Server.Snap - 5)
			Server.Extrapolated = true;
		if (fresh)
			AdjustDelta(time);

		return serverTime;
	}

	// CL_AdjustTimeDelta, run against the step's time instead of the frame's.
	void Timestep::AdjustDelta(int time)
	{
		const int interval = Server.Snap - Server.OldSnap;
		const int ideal = Server.Snap - time - interval - 5;

		int correction = std::abs(ideal - Server.Delta);
		if (ideal > Server.Delta && interval <= 500)
			correction = std::max(0, correction - interval);

		if (correction > 500)
		{
			Server.Delta = Server.Snap - time - 5;
			Server.OldServerTime = Server.Snap;
			return;
		}
		if (correction > 100)
		{
			Server.Delta = (ideal + Server.Delta) >> 1;
			return;
		}
		if (Server.Extrapolated)
		{
			Server.Extrapolated = false;
			Server.Delta -= 2;
		}
		else if (ideal > Server.Delta)
		{
			Server.Delta++;
		}
		else if (ideal < Server.Delta)
		{
			Server.Delta--;
		}
	}

	// The state was predicted last frame, against movers the traces now find where they are this frame.
	// The engine's replay places the player on the mover's new position, so the steps start from there.
	static void FollowMover(playerState_s& ps)
	{
		const int ground = ps.groundEntityNum;
		if (ground < 0 || ground >= ENTITYNUM_NONE)
			return;

		const centity_s& cent = cg_entities[ground];
		if (cent.nextState.eType != ET_SCRIPTMOVER && cent.nextState.eType != ET_PLANE)
			return;

		vec3 from, to;
		BG_EvaluateTrajectory(&cent.currentState.pos, cgs->oldTime, from);
		BG_EvaluateTrajectory(&cent.currentState.pos, cgs->time, to);
		ps.origin += to - from;
	}

	// Builds one command per movement step by running the engine's own builder that many times, each
	// with the clocks it reads pointed at that step. Sampling input per step rather than per frame is
	// what a client really running at com_maxfps does, and it has to be done this way round rather
	// than by copying one command: CL_KeyState divides a key's held time by frame_msec, so a long
	// frame yields a weaker forwardmove and rightmove than the same keys held at com_maxfps would.
	void Timestep::Split(int localClientNum)
	{
		const int step = 1000 / MovementFps();

		// Steps are laid on realtime, which is what serverTime is built from. Stepping com_frameTime
		// instead would add a millisecond of our own whenever 1000/fps is not whole.
		const int target = cls->realtime;

		// A big jump between the engine's delta and ours is a correction the engine made on its own,
		// a map change or a lag spike, which starts the clock over from where the engine put it.
		if (!Server.Started || std::abs(clients->serverTimeDelta - Server.Delta) > 100)
			SeedClock();
		Receive(target, cls->frametime);

		// The engine walked its delta once this frame, at the frame's time. Ours walks at the step the
		// snapshot reached, the way a client at com_maxfps does, so the engine's walk is discarded.
		clients->serverTimeDelta = Server.Delta;

		CheckPackets();

		int widths[MaxSteps] = {};
		const Steps plan = PlanSteps(widths, step, target, cls->frametime);
		const int count = plan.Count;

		if (plan.Starved)
		{
			// Silently running slow is the one failure that would follow a run onto the server.
			if (++Starved == StarvedLimit)
			{
				Com_PrintMessage(CON_CHANNEL_ERROR,
					std::format("^1com_maxfps {} needs more than 32 commands per frame at {} fps and cannot "
								"be delivered. Raise sr_maxfps above {} or lower com_maxfps.\n",
						MovementFps(), RenderFps(), (MovementFps() + 31) / 32)
						.c_str(),
					0);
			}
		}
		else
		{
			Starved = 0;
		}
		// Frames are outrunning the movement rate, so this one owes no command at all.
		if (!count)
			return;

		const int serverTime = clients->serverTime;
		const int frameTime = com_frameTime;
		const int frametime = cls->frametime;
		const int msec = frame_msec;

		const int dx = clients->mouseDx[clients->mouseIndex];
		const int dy = clients->mouseDy[clients->mouseIndex];

		if (!Emitted)
		{
			First = plan.Clock;
			Stamp = frameTime - msec;
		}

		// Only a state predicted up to the newest command can be carried to the next one. One that was
		// interpolated instead, following another player or with cg_nopredict, is not ours to move.
		playerState_s& ps = cgs->predictedPlayerState;
		const bool advance = count > 1 && ps.pm_type == PM_NORMAL
			&& ps.commandTime == clients->cmds[clients->cmdNumber & 0x7F].serverTime;
		if (advance)
		{
			Predicted = ps;
			FollowMover(ps);
		}

		int time = plan.Clock;
		for (int i = 1; i <= count; i++)
		{
			const int width = widths[i - 1];
			time += width;

			// Placed on the wall clock the binds stamp, not on realtime's, which falls behind at every
			// clamped hitch and would throw the stance hold's timer off. Kept moving forward: the wall
			// clock sits back against realtime on the frame after a slow one, and a held key reads as
			// released on a stamp that has not advanced, which ends a sprint for good.
			const int stamp = std::max(frameTime - (target - time), Stamp + 1);

			// Both halves of CL_KeyState's ratio come off this one clock, as in CL_Frame, so a held key
			// reads whole even on the step after a hitch or a change of com_maxfps.
			com_frameTime = stamp;
			frame_msec = std::clamp(stamp - Stamp, 1, 200);
			Stamp = stamp;

			clients->serverTime = Tick(time);
			cls->frametime = width;

			// The frame's mouse travel belongs to the frame, so hand each step its own share of it.
			clients->mouseDx[clients->mouseIndex] = dx * i / count - dx * (i - 1) / count;
			clients->mouseDy[clients->mouseIndex] = dy * i / count - dy * (i - 1) / count;

			CL_CreateNewCommands_h(localClientNum);
			Record(clients->cmds[clients->cmdNumber & 0x7F]);

			// A client really running at this rate predicts between one command and the next, so
			// anything that reads the predicted state while a command is being built - the bhop
			// deciding whether it is standing on something, the strafe helpers - sees it advance.
			// Left to the engine's one call a frame, every command in a frame is built against the
			// state the frame started in, and a landing lands on the wrong command. The last step
			// is skipped because the engine predicts right after this returns.
			if (advance && i < count)
				Advance();
		}
		Emitted += count;
		Last = time;

		// The engine has to predict from the state it left. From one advanced here, the events of the
		// frame's steps would count as played already, and on a mover its miss check would take the
		// mover's travel since the last frame for an error.
		if (advance)
			cgs->predictedPlayerState = Predicted;

		clients->serverTimeDelta = Server.Delta;
		clients->serverTime = serverTime;
		com_frameTime = frameTime;
		cls->frametime = frametime;
		frame_msec = msec;
	}

	// One pmove of the newest command, the step the engine's replay takes for it. The replay itself
	// starts over from the snapshot and reruns every command the server has not acknowledged, so
	// running it per step made each step cost that many pmoves, a long frame owe more steps, and the
	// next frame come out longer still, until the frame rate collapsed.
	void Timestep::Advance()
	{
		pmove_t pm = *pmove;
		pm.ps = &cgs->predictedPlayerState;
		pm.cmd = clients->cmds[clients->cmdNumber & 0x7F];
		pm.oldcmd = clients->cmds[(clients->cmdNumber - 1) & 0x7F];
		pm.tracemask = MASK_PLAYERSOLID;
		pm.handler = 0;

		const int sequence = pm.ps->eventSequence;
		Pmove(&pm);
		ForceStance(*pm.ps, sequence);
	}

	// Pmove forces a stance, standing up to sprint or crouching under a ledge, through an event the
	// cgame answers with CL_SetStance when the frame is predicted. The steps left in the frame would
	// still send the old stance until then, and a crouch on the step after a sprint starts ends it
	// for good: sprint has to be released before it can start again.
	void Timestep::ForceStance(const playerState_s& ps, int sequence)
	{
		// CL_SetStance leaves the stance alone while a hold to crouch or hold to prone key is down.
		if (playersKb[11].active || playersKb[24].active)
			return;

		// The sequence is a byte, and only the last 4 events are kept.
		const int count = std::min((ps.eventSequence - sequence) & 0xFF, 4);
		for (int i = ps.eventSequence - count; i < ps.eventSequence; i++)
		{
			switch (ps.events[i & 3])
			{
			case EV_STANCE_FORCE_STAND:
				clients->stance = CL_STANCE_STAND;
				break;
			case EV_STANCE_FORCE_CROUCH:
				clients->stance = CL_STANCE_CROUCH;
				break;
			case EV_STANCE_FORCE_PRONE:
				clients->stance = CL_STANCE_PRONE;
				break;
			}
		}
	}

	bool Timestep::Active()
	{
		return Enabled && Enabled->current.enabled && MovementFps() > 0 && !clc.demoplaying
			&& client_ui->connectionState == CA_ACTIVE;
	}

	int Timestep::MovementFps()
	{
		return ComMaxFps ? ComMaxFps->current.integer : 0;
	}

	// With the timestep off com_maxfps has to cap frames again, otherwise turning it off leaves the
	// game running at sr_maxfps with movement following it, which is no different from leaving it on.
	int Timestep::RenderFps()
	{
		const int cap = MaxFps ? MaxFps->current.integer : 0;
		if (cap <= 0 || !MovementFps() || !Enabled || !Enabled->current.enabled)
			return MovementFps();
		return cap;
	}

	// Refresh rate of the monitor the game sits on, so a slow second display cannot decide the cap.
	int Timestep::DisplayFps()
	{
		MONITORINFOEX monitor = {};
		monitor.cbSize = sizeof(monitor);

		DEVMODE mode = {};
		mode.dmSize = sizeof(mode);

		const HMONITOR handle = MonitorFromWindow(g_wv ? g_wv->hWnd : nullptr, MONITOR_DEFAULTTOPRIMARY);
		const char* device = GetMonitorInfo(handle, &monitor) ? monitor.szDevice : nullptr;

		// A frequency of 0 or 1 means the default rate of the hardware, which is anyones guess.
		if (!EnumDisplaySettings(device, ENUM_CURRENT_SETTINGS, &mode) || mode.dmDisplayFrequency < 2)
			return 60;
		return static_cast<int>(mode.dmDisplayFrequency);
	}
}
