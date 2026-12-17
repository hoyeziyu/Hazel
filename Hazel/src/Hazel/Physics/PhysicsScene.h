#pragma once

#include "Hazel/Core/Timestep.h"

namespace Hazel {

	class Scene;

	class PhysicsScene
	{
	public:
		static void Init(Scene& scene);
		static void Shutdown(Scene& scene);
		static void Step(Scene& scene, Timestep ts);
		static bool IsActive(const Scene& scene);

	private:
		static void ApplyPlanetGravity(Scene& scene);
		static void ApplyPlayerMove(Scene& scene);
		static void AlignPlayers(Scene& scene);
	};

}
