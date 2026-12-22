#pragma once
#include "Game/Base.hpp"

namespace IW3SR
{
	class Client
	{
	public:
		static void Initialize(int localClientNum);
		static void Connect();
		static void Join(const std::string& address);
		static void Disconnect(int localClientNum);
		static void Shutdown(int localClientNum);
		static void Respawn(int localClientNum);
		static void Predict(int localClientNum);

	private:
		static inline bool Disconnected = false;

		static void InterpolateViewForMover();
	};
}
