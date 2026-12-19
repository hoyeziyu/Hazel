#include "hzpch.h"
#include "GameplayScene.h"

#include "Entity.h"
#include "Prefab.h"
#include "Scene.h"

#include "Hazel/Asset/AssetManager.h"
#include "Hazel/Core/Application.h"
#include "Hazel/Physics/PhysicsScene.h"
#include "Hazel/Core/Input.h"
#include "Hazel/Core/KeyCodes.h"
#include "Hazel/Core/MouseCodes.h"

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <cmath>
#include <unordered_map>
#include <vector>

namespace Hazel {

	namespace {

		glm::vec3 CameraForward(const glm::vec3& euler)
		{
			return glm::normalize(glm::mat3(glm::quat(euler)) * glm::vec3(0.0f, 0.0f, -1.0f));
		}

		glm::vec3 EulerLookingAt(const glm::vec3& eye, const glm::vec3& target)
		{
			const glm::vec3 dir = target - eye;
			if (glm::length(dir) < 0.0001f)
				return {};

			const glm::vec3 up = std::abs(glm::normalize(dir).y) > 0.99f
				? glm::vec3(0.0f, 0.0f, 1.0f)
				: glm::vec3(0.0f, 1.0f, 0.0f);
			const glm::mat4 world = glm::inverse(glm::lookAt(eye, target, up));
			return glm::eulerAngles(glm::quat_cast(world));
		}

		void PlaceThirdPersonCamera(ThirdPersonCameraComponent& follow, TransformComponent& transform, const glm::vec3& focus)
		{
			const float cosPitch = std::cos(follow.Pitch);
			const glm::vec3 offset(
				std::sin(follow.Yaw) * cosPitch * follow.Distance,
				std::sin(follow.Pitch) * follow.Distance + follow.Height,
				std::cos(follow.Yaw) * cosPitch * follow.Distance);
			const glm::vec3 eye = focus + offset;
			transform.Translation = eye;
			transform.Rotation = EulerLookingAt(eye, focus);
		}

	}

	void GameplayScene::ApplyMouseLook(ThirdPersonCameraComponent& camera, float deltaX, float deltaY)
	{
		camera.Yaw += deltaX * camera.Sensitivity;
		camera.Pitch = glm::clamp(
			camera.Pitch + deltaY * camera.Sensitivity,
			glm::radians(-80.0f),
			glm::radians(80.0f));
	}

	void GameplayScene::Update(Scene& scene, Timestep ts)
	{
		const float dt = ts;
		if (dt < 0.0f)
			return;

		scene.GetRegistry().view<HomingMissileComponent, TransformComponent>().each(
			[&](auto, HomingMissileComponent& missile, TransformComponent& transform)
			{
				if ((uint64_t)missile.Target == 0 || missile.Speed <= 0.0f)
					return;
				Entity target = scene.GetEntityWithUUID(missile.Target);
				if (!target || !target.HasComponent<TransformComponent>())
					return;

				const glm::vec3 toTarget = target.GetComponent<TransformComponent>().Translation - transform.Translation;
				const float distance = glm::length(toTarget);
				if (distance < 0.05f)
					return;

				const glm::vec3 dir = toTarget / distance;
				const float step = std::min(missile.Speed * dt, distance);
				transform.Translation += dir * step;
				transform.Rotation.y = std::atan2(dir.x, -dir.z);
			});

		if (Application::HasInstance())
		{
			const CursorMode modeBefore = Input::GetCursorMode();
			if (Input::IsKeyPressed(HZ_KEY_ESCAPE) && modeBefore == CursorMode::Locked)
				Input::SetCursorMode(CursorMode::Normal);
			else if (Input::IsMouseButtonPressed(HZ_MOUSE_BUTTON_LEFT) && modeBefore == CursorMode::Normal)
				Input::SetCursorMode(CursorMode::Locked);

			const bool cursorLocked = Input::GetCursorMode() == CursorMode::Locked;
			const auto [mouseX, mouseY] = Input::GetMousePosition();
			scene.GetRegistry().view<ThirdPersonCameraComponent>().each(
				[&](auto, ThirdPersonCameraComponent& follow)
				{
					if (cursorLocked && modeBefore == CursorMode::Locked && follow.HasLastMouse)
						ApplyMouseLook(follow, mouseX - follow.LastMouseX, mouseY - follow.LastMouseY);
					follow.LastMouseX = mouseX;
					follow.LastMouseY = mouseY;
					follow.HasLastMouse = cursorLocked;
				});

			std::unordered_map<uint64_t, glm::vec3> lookDirection;
			scene.GetRegistry().view<ThirdPersonCameraComponent, TransformComponent>().each(
				[&](auto, ThirdPersonCameraComponent& follow, TransformComponent& cameraTransform)
				{
					if ((uint64_t)follow.Target != 0)
						lookDirection[(uint64_t)follow.Target] = CameraForward(cameraTransform.Rotation);
				});

			scene.GetRegistry().view<PlayerMoveComponent, TransformComponent, IDComponent>().each(
				[&](auto, PlayerMoveComponent& move, TransformComponent& transform, IDComponent& id)
				{
					glm::vec3 forward = CameraForward(transform.Rotation);
					if (auto found = lookDirection.find((uint64_t)id.ID); found != lookDirection.end())
						forward = found->second;

					glm::vec3 right = glm::cross(forward, glm::vec3(0.0f, 1.0f, 0.0f));
					if (glm::length(right) < 0.001f)
						right = glm::cross(forward, glm::vec3(1.0f, 0.0f, 0.0f));
					right = glm::normalize(right);

					glm::vec3 wish(0.0f);
					if (Input::IsKeyPressed(HZ_KEY_W))
						wish += forward;
					if (Input::IsKeyPressed(HZ_KEY_S))
						wish -= forward;
					if (Input::IsKeyPressed(HZ_KEY_D))
						wish += right;
					if (Input::IsKeyPressed(HZ_KEY_A))
						wish -= right;
					move.WishDirection = wish;
				});
		}

		scene.GetRegistry().view<ThirdPersonCameraComponent, TransformComponent>().each(
			[&](auto, ThirdPersonCameraComponent& follow, TransformComponent& transform)
			{
				if ((uint64_t)follow.Target == 0)
					return;
				Entity target = scene.GetEntityWithUUID(follow.Target);
				if (!target || !target.HasComponent<TransformComponent>())
					return;

				PlaceThirdPersonCamera(follow, transform, target.GetComponent<TransformComponent>().Translation);
			});

		scene.GetRegistry().view<ProjectileComponent, TransformComponent>().each(
			[&](auto, ProjectileComponent& projectile, TransformComponent& transform)
			{
				transform.Translation += projectile.Velocity * dt;
			});

		struct Shot
		{
			Entity Owner;
			AssetHandle Prefab = 0;
			float Speed = 0.0f;
			float RecoilImpulse = 0.0f;
			float RecoilPitch = 0.0f;
		};
		std::vector<Shot> shots;

		const bool mouseFire = Application::HasInstance() && Input::IsMouseButtonPressed(HZ_MOUSE_BUTTON_LEFT);
		scene.GetRegistry().view<GunComponent, TransformComponent>().each(
			[&](auto entityHandle, GunComponent& gun, TransformComponent&)
			{
				if (gun.RuntimeCooldown > 0.0f)
					gun.RuntimeCooldown = std::max(0.0f, gun.RuntimeCooldown - dt);

				const bool fire = gun.Trigger || mouseFire;
				gun.Trigger = false;
				if (!fire || gun.RuntimeCooldown > 0.0f || (uint64_t)gun.BulletPrefab == 0)
					return;

				Entity owner{ entityHandle, &scene };
				if ((uint64_t)gun.Owner != 0)
				{
					Entity other = scene.GetEntityWithUUID(gun.Owner);
					if (other)
						owner = other;
				}
				shots.push_back({ owner, gun.BulletPrefab, gun.Speed, gun.RecoilImpulse, gun.RecoilPitch });
				gun.RuntimeCooldown = gun.Cooldown;
			});

		for (const Shot& shot : shots)
		{
			if (!shot.Owner || !shot.Owner.HasComponent<TransformComponent>())
				continue;
			Ref<Prefab> prefab = AssetManager::GetAsset<Prefab>(shot.Prefab);
			if (!prefab)
			{
				HZ_CORE_WARN("[Gameplay] Bullet prefab {} is not loaded", (uint64_t)shot.Prefab);
				continue;
			}

			const auto& ownerTransform = shot.Owner.GetComponent<TransformComponent>();
			const glm::vec3 forward = CameraForward(ownerTransform.Rotation);
			const glm::vec3 position = ownerTransform.Translation + forward * 0.8f;
			Entity bullet = scene.Instantiate(prefab, &position, &ownerTransform.Rotation, nullptr);
			if (!bullet)
				continue;
			auto& projectile = bullet.HasComponent<ProjectileComponent>()
				? bullet.GetComponent<ProjectileComponent>()
				: bullet.AddComponent<ProjectileComponent>();
			projectile.Velocity = forward * shot.Speed;

			if (shot.RecoilImpulse != 0.0f)
				PhysicsScene::AddImpulse(scene, shot.Owner, -forward * shot.RecoilImpulse);

			if (shot.RecoilPitch == 0.0f)
				continue;
			const UUID ownerId = shot.Owner.GetUUID();
			const float pitchLimit = glm::radians(80.0f);
			scene.GetRegistry().view<ThirdPersonCameraComponent>().each(
				[&](auto, ThirdPersonCameraComponent& camera)
				{
					if (camera.Target != ownerId)
						return;
					camera.Pitch = glm::clamp(camera.Pitch + shot.RecoilPitch, -pitchLimit, pitchLimit);
				});
		}
	}

}
