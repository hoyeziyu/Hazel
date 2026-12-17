#pragma once

#include "Hazel/Core/Timestep.h"
#include "Hazel/Scene/Components.h"

namespace Hazel {

	class Scene;

	class GameplayScene
	{
	public:
		static void ApplyMouseLook(ThirdPersonCameraComponent& camera, float deltaX, float deltaY);
		static void Update(Scene& scene, Timestep ts);
	};

}
