#pragma once

#include "Hazel/Core/Timestep.h"

#include <glm/glm.hpp>

namespace Hazel {

	class Entity;
	class Scene;

	class PhysicsScene
	{
	public:
		static void Init(Scene& scene);
		static void Shutdown(Scene& scene);
		static void Step(Scene& scene, Timestep ts);
		static bool IsActive(const Scene& scene);
		static void AddImpulse(Scene& scene, Entity entity, const glm::vec3& impulse);
		static void AddForce(Scene& scene, Entity entity, const glm::vec3& force);
		static glm::vec3 GetLinearVelocity(Scene& scene, Entity entity);
		static void SetLinearVelocity(Scene& scene, Entity entity, const glm::vec3& velocity);

	private:
		static void ApplyPlanetGravity(Scene& scene);
		static void ApplyPlayerMove(Scene& scene);
		static void AlignPlayers(Scene& scene);
	};

}
