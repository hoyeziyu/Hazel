#include <gtest/gtest.h>

#include "Hazel/Asset/AssetManager.h"
#include "Hazel/Core/Input.h"
#include "Hazel/Project/Project.h"
#include "Hazel/Scene/Components.h"
#include "Hazel/Scene/GameplayScene.h"
#include "Hazel/Scene/Scene.h"
#include "Hazel/Scene/SceneSerializer.h"

#include <glm/gtc/quaternion.hpp>

#include <cmath>
#include <filesystem>
#include <fstream>

namespace {

	glm::vec3 CameraForward(const glm::vec3& euler)
	{
		return glm::normalize(glm::mat3(glm::quat(euler)) * glm::vec3(0.0f, 0.0f, -1.0f));
	}

}

TEST(GameplayTest, MissileClosesOnItsTarget)
{
	auto scene = Hazel::CreateRef<Hazel::Scene>();
	Hazel::Entity target = scene->CreateEntityWithID(Hazel::UUID(3), "Cube");
	target.GetComponent<Hazel::TransformComponent>().Translation = { 0.0f, 0.5f, 0.0f };

	Hazel::Entity missile = scene->CreateEntityWithID(Hazel::UUID(11), "Missile");
	missile.GetComponent<Hazel::TransformComponent>().Translation = { 4.0f, 0.5f, 0.0f };
	auto& homing = missile.AddComponent<Hazel::HomingMissileComponent>();
	homing.Target = target.GetUUID();
	homing.Speed = 2.0f;

	scene->OnRuntimeStart();
	scene->OnUpdateRuntime(Hazel::Timestep(1.0f));
	const glm::vec3 position = missile.GetComponent<Hazel::TransformComponent>().Translation;
	scene->OnRuntimeStop();

	EXPECT_NEAR(position.x, 2.0f, 0.05f);
	EXPECT_NEAR(position.y, 0.5f, 0.05f);
	EXPECT_NEAR(position.z, 0.0f, 0.05f);
}

TEST(GameplayTest, ThirdPersonCameraLooksAtTheTarget)
{
	auto scene = Hazel::CreateRef<Hazel::Scene>();
	Hazel::Entity target = scene->CreateEntityWithID(Hazel::UUID(3), "Cube");
	target.GetComponent<Hazel::TransformComponent>().Translation = { 0.0f, 0.5f, 0.0f };

	Hazel::Entity camera = scene->CreateEntityWithID(Hazel::UUID(4), "Camera");
	auto& follow = camera.AddComponent<Hazel::ThirdPersonCameraComponent>();
	follow.Target = target.GetUUID();
	follow.Distance = 8.0f;
	follow.Height = 3.0f;

	scene->OnRuntimeStart();
	scene->OnUpdateRuntime(Hazel::Timestep(0.016f));
	const auto& transform = camera.GetComponent<Hazel::TransformComponent>();
	const glm::vec3 position = transform.Translation;
	const glm::vec3 forward = CameraForward(transform.Rotation);
	scene->OnRuntimeStop();

	EXPECT_NEAR(position.x, 0.0f, 0.05f);
	EXPECT_NEAR(position.y, 3.5f, 0.05f);
	EXPECT_NEAR(position.z, 8.0f, 0.05f);

	const glm::vec3 toTarget = glm::normalize(glm::vec3(0.0f, 0.5f, 0.0f) - position);
	EXPECT_GT(glm::dot(forward, toTarget), 0.95f);
}

TEST(GameplayTest, MissileAndCameraSerializeRoundTrip)
{
	auto scene = Hazel::CreateRef<Hazel::Scene>();
	Hazel::Entity entity = scene->CreateEntity("Fragile");
	auto& missile = entity.AddComponent<Hazel::HomingMissileComponent>();
	missile.Target = Hazel::UUID(3);
	missile.Speed = 4.5f;
	auto& follow = entity.AddComponent<Hazel::ThirdPersonCameraComponent>();
	follow.Target = Hazel::UUID(3);
	follow.Distance = 6.0f;
	follow.Height = 2.0f;

	const auto path = std::filesystem::temp_directory_path() / "hazel-gameplay-roundtrip.hazel";
	Hazel::SceneSerializer(scene).Serialize(path.string());

	auto loadedScene = Hazel::CreateRef<Hazel::Scene>();
	ASSERT_TRUE(Hazel::SceneSerializer(loadedScene).Deserialize(path.string()));
	Hazel::Entity loaded = loadedScene->TryGetEntityWithTag("Fragile");
	std::filesystem::remove(path);

	ASSERT_TRUE(loaded);
	ASSERT_TRUE(loaded.HasComponent<Hazel::HomingMissileComponent>());
	ASSERT_TRUE(loaded.HasComponent<Hazel::ThirdPersonCameraComponent>());
	EXPECT_EQ((uint64_t)loaded.GetComponent<Hazel::HomingMissileComponent>().Target, 3u);
	EXPECT_FLOAT_EQ(loaded.GetComponent<Hazel::HomingMissileComponent>().Speed, 4.5f);
	EXPECT_EQ((uint64_t)loaded.GetComponent<Hazel::ThirdPersonCameraComponent>().Target, 3u);
	EXPECT_FLOAT_EQ(loaded.GetComponent<Hazel::ThirdPersonCameraComponent>().Distance, 6.0f);
	EXPECT_FLOAT_EQ(loaded.GetComponent<Hazel::ThirdPersonCameraComponent>().Height, 2.0f);
}

TEST(GameplayTest, MouseYawOrbitsTheCamera)
{
	auto scene = Hazel::CreateRef<Hazel::Scene>();
	Hazel::Entity target = scene->CreateEntityWithID(Hazel::UUID(3), "Cube");
	target.GetComponent<Hazel::TransformComponent>().Translation = { 0.0f, 0.5f, 0.0f };

	Hazel::Entity camera = scene->CreateEntityWithID(Hazel::UUID(4), "Camera");
	auto& follow = camera.AddComponent<Hazel::ThirdPersonCameraComponent>();
	follow.Target = target.GetUUID();
	follow.Distance = 8.0f;
	follow.Height = 3.0f;
	follow.Sensitivity = 0.01f;
	Hazel::GameplayScene::ApplyMouseLook(follow, 100.0f, 0.0f);

	scene->OnRuntimeStart();
	scene->OnUpdateRuntime(Hazel::Timestep(0.016f));
	const glm::vec3 position = camera.GetComponent<Hazel::TransformComponent>().Translation;
	const glm::vec3 forward = CameraForward(camera.GetComponent<Hazel::TransformComponent>().Rotation);
	scene->OnRuntimeStop();

	EXPECT_NEAR(follow.Yaw, 1.0f, 0.001f);
	EXPECT_NEAR(position.x, std::sin(1.0f) * 8.0f, 0.05f);
	EXPECT_NEAR(position.z, std::cos(1.0f) * 8.0f, 0.05f);
	const glm::vec3 toTarget = glm::normalize(glm::vec3(0.0f, 0.5f, 0.0f) - position);
	EXPECT_GT(glm::dot(forward, toTarget), 0.95f);
}

TEST(GameplayTest, GunInstantiatesOneBulletPerCooldown)
{
	const auto root = std::filesystem::temp_directory_path() / "hazel-gun-prefab";
	std::filesystem::remove_all(root);
	const auto prefabPath = root / "assets" / "Prefabs" / "Bullet.hprefab";
	std::filesystem::create_directories(prefabPath.parent_path());
	{
		std::ofstream stream(prefabPath);
		stream << R"(Prefab:
  - Entity: 1
    TagComponent:
      Tag: Bullet
    Parent: 0
    Children: []
    TransformComponent:
      Translation: [0, 0, 0]
      Rotation: [0, 0, 0]
      Scale: [0.25, 0.25, 0.25]
)";
	}

	auto project = Hazel::CreateRef<Hazel::Project>();
	project->GetConfig().Name = "Gun";
	project->GetConfig().ProjectDirectory = root;
	project->GetConfig().AssetDirectory = "assets";
	Hazel::Project::SetActive(project);
	struct ClearProject
	{
		~ClearProject() { Hazel::Project::ClearActive(); }
	} clearProject;

	const Hazel::AssetHandle prefabHandle = Hazel::AssetManager::ImportAsset(prefabPath);
	ASSERT_NE((uint64_t)prefabHandle, 0u);

	auto scene = Hazel::CreateRef<Hazel::Scene>();
	Hazel::Entity gunner = scene->CreateEntityWithID(Hazel::UUID(3), "Gunner");
	auto& gun = gunner.AddComponent<Hazel::GunComponent>();
	gun.BulletPrefab = prefabHandle;
	gun.Speed = 4.0f;
	gun.Cooldown = 0.5f;
	gun.Trigger = true;

	scene->OnRuntimeStart();
	scene->OnUpdateRuntime(Hazel::Timestep(0.1f));
	gun.Trigger = true;
	scene->OnUpdateRuntime(Hazel::Timestep(0.1f));

	int bullets = 0;
	glm::vec3 bulletPosition(0.0f);
	scene->GetRegistry().view<Hazel::TagComponent, Hazel::TransformComponent>().each(
		[&](auto, Hazel::TagComponent& tag, Hazel::TransformComponent& transform)
		{
			if (tag.Tag != "Bullet")
				return;
			++bullets;
			bulletPosition = transform.Translation;
		});
	scene->OnRuntimeStop();
	std::filesystem::remove_all(root);

	EXPECT_EQ(bullets, 1);
	EXPECT_NEAR(bulletPosition.z, -0.8f - 4.0f * 0.1f, 0.05f);
}

TEST(GameplayTest, GunRecoilPushesTheOwnerAndKicksTheCamera)
{
	const auto root = std::filesystem::temp_directory_path() / "hazel-gun-recoil";
	std::filesystem::remove_all(root);
	const auto prefabPath = root / "assets" / "Prefabs" / "Bullet.hprefab";
	std::filesystem::create_directories(prefabPath.parent_path());
	{
		std::ofstream stream(prefabPath);
		stream << R"(Prefab:
  - Entity: 1
    TagComponent:
      Tag: Bullet
    Parent: 0
    Children: []
    TransformComponent:
      Translation: [0, 0, 0]
      Rotation: [0, 0, 0]
      Scale: [0.25, 0.25, 0.25]
)";
	}

	auto project = Hazel::CreateRef<Hazel::Project>();
	project->GetConfig().Name = "GunRecoil";
	project->GetConfig().ProjectDirectory = root;
	project->GetConfig().AssetDirectory = "assets";
	Hazel::Project::SetActive(project);
	struct ClearProject
	{
		~ClearProject() { Hazel::Project::ClearActive(); }
	} clearProject;

	const Hazel::AssetHandle prefabHandle = Hazel::AssetManager::ImportAsset(prefabPath);
	ASSERT_NE((uint64_t)prefabHandle, 0u);

	auto scene = Hazel::CreateRef<Hazel::Scene>();
	Hazel::Entity gunner = scene->CreateEntityWithID(Hazel::UUID(3), "Gunner");
	auto& body = gunner.AddComponent<Hazel::RigidBodyComponent>();
	body.BodyType = Hazel::RigidBodyComponent::Type::Dynamic;
	body.DisableGravity = true;
	body.LinearDamping = 0.0f;
	gunner.AddComponent<Hazel::BoxColliderComponent>();
	auto& gun = gunner.AddComponent<Hazel::GunComponent>();
	gun.BulletPrefab = prefabHandle;
	gun.Speed = 4.0f;
	gun.Cooldown = 1.0f;
	gun.RecoilImpulse = 5.0f;
	gun.RecoilPitch = 0.2f;
	gun.Trigger = true;

	Hazel::Entity camera = scene->CreateEntityWithID(Hazel::UUID(4), "Camera");
	auto& follow = camera.AddComponent<Hazel::ThirdPersonCameraComponent>();
	follow.Target = gunner.GetUUID();
	follow.Pitch = 0.0f;

	scene->OnRuntimeStart();
	scene->OnUpdateRuntime(Hazel::Timestep(0.05f));
	scene->OnUpdateRuntime(Hazel::Timestep(0.2f));
	const glm::vec3 position = gunner.GetComponent<Hazel::TransformComponent>().Translation;
	const float pitch = follow.Pitch;
	scene->OnRuntimeStop();
	std::filesystem::remove_all(root);

	EXPECT_NEAR(pitch, 0.2f, 0.001f);
	EXPECT_GT(position.z, 0.4f);
	EXPECT_NEAR(position.x, 0.0f, 0.05f);
}

TEST(GameplayTest, PlayerWalksAroundThePlanetNotAwayFromIt)
{
	auto scene = Hazel::CreateRef<Hazel::Scene>();
	Hazel::Entity planet = scene->CreateEntityWithID(Hazel::UUID(9), "Planet");
	planet.GetComponent<Hazel::TransformComponent>().Translation = { 0.0f, 0.0f, 0.0f };

	Hazel::Entity player = scene->CreateEntityWithID(Hazel::UUID(3), "Player");
	player.GetComponent<Hazel::TransformComponent>().Translation = { 4.0f, 0.0f, 0.0f };
	auto& body = player.AddComponent<Hazel::RigidBodyComponent>();
	body.BodyType = Hazel::RigidBodyComponent::Type::Dynamic;
	body.DisableGravity = true;
	body.LinearDamping = 0.0f;
	player.AddComponent<Hazel::BoxColliderComponent>();
	auto& gravity = player.AddComponent<Hazel::PlanetGravityComponent>();
	gravity.Target = planet.GetUUID();
	gravity.Acceleration = 0.0f;
	auto& move = player.AddComponent<Hazel::PlayerMoveComponent>();
	move.Acceleration = 30.0f;
	move.WishDirection = { 1.0f, 0.0f, 0.0f };

	scene->OnRuntimeStart();
	scene->OnUpdateRuntime(Hazel::Timestep(0.2f));
	const float radialX = player.GetComponent<Hazel::TransformComponent>().Translation.x;

	move.WishDirection = { 0.0f, 0.0f, 1.0f };
	scene->OnUpdateRuntime(Hazel::Timestep(0.2f));
	const glm::vec3 position = player.GetComponent<Hazel::TransformComponent>().Translation;
	scene->OnRuntimeStop();

	EXPECT_NEAR(radialX, 4.0f, 0.15f);
	EXPECT_NEAR(position.x, 4.0f, 0.35f);
	EXPECT_GT(position.z, 0.2f);
}

TEST(GameplayTest, PlayerUpPointsAwayFromThePlanet)
{
	auto scene = Hazel::CreateRef<Hazel::Scene>();
	Hazel::Entity planet = scene->CreateEntityWithID(Hazel::UUID(9), "Planet");
	planet.GetComponent<Hazel::TransformComponent>().Translation = { 0.0f, 0.0f, 0.0f };

	Hazel::Entity player = scene->CreateEntityWithID(Hazel::UUID(3), "Player");
	player.GetComponent<Hazel::TransformComponent>().Translation = { 4.0f, 0.0f, 0.0f };
	player.GetComponent<Hazel::TransformComponent>().Rotation = { 0.4f, 0.8f, 0.3f };
	auto& body = player.AddComponent<Hazel::RigidBodyComponent>();
	body.BodyType = Hazel::RigidBodyComponent::Type::Dynamic;
	body.DisableGravity = true;
	body.LinearDamping = 0.0f;
	player.AddComponent<Hazel::BoxColliderComponent>();
	auto& gravity = player.AddComponent<Hazel::PlanetGravityComponent>();
	gravity.Target = planet.GetUUID();
	gravity.Acceleration = 0.0f;
	player.AddComponent<Hazel::PlayerMoveComponent>();

	scene->OnRuntimeStart();
	scene->OnUpdateRuntime(Hazel::Timestep(0.05f));
	const auto& transform = player.GetComponent<Hazel::TransformComponent>();
	const glm::vec3 up = glm::normalize(glm::mat3(glm::quat(transform.Rotation)) * glm::vec3(0.0f, 1.0f, 0.0f));
	scene->OnRuntimeStop();

	EXPECT_GT(glm::dot(up, glm::vec3(1.0f, 0.0f, 0.0f)), 0.95f);
	EXPECT_NEAR(transform.Translation.x, 4.0f, 0.2f);
}

TEST(GameplayTest, CursorModeCanBeSetWithoutAWindow)
{
	EXPECT_EQ(Hazel::Input::GetCursorMode(), Hazel::CursorMode::Normal);
	Hazel::Input::SetCursorMode(Hazel::CursorMode::Locked);
	EXPECT_EQ(Hazel::Input::GetCursorMode(), Hazel::CursorMode::Locked);
	Hazel::Input::SetCursorMode(Hazel::CursorMode::Normal);
}
