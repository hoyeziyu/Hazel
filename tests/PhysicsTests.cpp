#include <gtest/gtest.h>

#include <filesystem>

#include "Hazel/Core/Timestep.h"
#include "Hazel/Physics/PhysicsScene.h"
#include "Hazel/Scene/Components.h"
#include "Hazel/Scene/Scene.h"
#include "Hazel/Scene/SceneSerializer.h"

TEST(PhysicsTest, DynamicBoxFallsAndLands)
{
	auto scene = Hazel::CreateRef<Hazel::Scene>();

	Hazel::Entity ground = scene->CreateEntity("Ground");
	ground.GetComponent<Hazel::TransformComponent>().Translation = { 0.0f, -2.0f, 0.0f };
	ground.GetComponent<Hazel::TransformComponent>().Scale = { 8.0f, 1.0f, 8.0f };
	ground.AddComponent<Hazel::RigidBodyComponent>().BodyType = Hazel::RigidBodyComponent::Type::Static;
	ground.AddComponent<Hazel::BoxColliderComponent>();

	Hazel::Entity box = scene->CreateEntity("Box");
	box.GetComponent<Hazel::TransformComponent>().Translation = { 0.0f, 4.0f, 0.0f };
	auto& boxBody = box.AddComponent<Hazel::RigidBodyComponent>();
	boxBody.BodyType = Hazel::RigidBodyComponent::Type::Dynamic;
	box.AddComponent<Hazel::BoxColliderComponent>();

	scene->OnRuntimeStart();
	ASSERT_TRUE(Hazel::PhysicsScene::IsActive(*scene));

	const float startY = box.GetComponent<Hazel::TransformComponent>().Translation.y;
	scene->OnUpdateRuntime(Hazel::Timestep(0.4f));
	const float midY = box.GetComponent<Hazel::TransformComponent>().Translation.y;
	EXPECT_LT(midY, startY);

	for (int i = 0; i < 20; ++i)
		scene->OnUpdateRuntime(Hazel::Timestep(0.1f));

	const float landedY = box.GetComponent<Hazel::TransformComponent>().Translation.y;
	scene->OnRuntimeStop();
	EXPECT_FALSE(Hazel::PhysicsScene::IsActive(*scene));

	// Ground top is -1.5, box half-height is 0.5, so the center rests near -1.
	EXPECT_NEAR(landedY, -1.0f, 0.25f);
}

TEST(PhysicsTest, DynamicBoxDoesNotTunnelThroughThinFloor)
{
	auto scene = Hazel::CreateRef<Hazel::Scene>();

	Hazel::Entity ground = scene->CreateEntity("Ground");
	ground.GetComponent<Hazel::TransformComponent>().Translation = { 0.0f, -1.0f, 0.0f };
	ground.GetComponent<Hazel::TransformComponent>().Scale = { 4.0f, 0.2f, 4.0f };
	ground.AddComponent<Hazel::RigidBodyComponent>().BodyType = Hazel::RigidBodyComponent::Type::Static;
	ground.AddComponent<Hazel::BoxColliderComponent>();

	Hazel::Entity box = scene->CreateEntity("Box");
	box.GetComponent<Hazel::TransformComponent>().Translation = { 0.0f, 4.0f, 0.0f };
	box.AddComponent<Hazel::RigidBodyComponent>().BodyType = Hazel::RigidBodyComponent::Type::Dynamic;
	box.AddComponent<Hazel::BoxColliderComponent>();

	scene->OnRuntimeStart();
	for (int i = 0; i < 30; ++i)
		scene->OnUpdateRuntime(Hazel::Timestep(0.1f));

	const float landedY = box.GetComponent<Hazel::TransformComponent>().Translation.y;
	scene->OnRuntimeStop();

	// Floor top is -0.9 and the box is 1 unit tall, so the center rests near -0.4.
	EXPECT_NEAR(landedY, -0.4f, 0.25f);
}

TEST(PhysicsTest, BoxIsPulledTowardPlanetInsteadOfDown)
{
	auto scene = Hazel::CreateRef<Hazel::Scene>();

	Hazel::Entity planet = scene->CreateEntity("Planet");
	planet.GetComponent<Hazel::TransformComponent>().Translation = { 5.0f, 0.0f, 0.0f };
	planet.AddComponent<Hazel::RigidBodyComponent>().BodyType = Hazel::RigidBodyComponent::Type::Static;
	planet.AddComponent<Hazel::BoxColliderComponent>();

	Hazel::Entity box = scene->CreateEntity("Box");
	box.GetComponent<Hazel::TransformComponent>().Translation = { 0.0f, 0.0f, 0.0f };
	auto& boxBody = box.AddComponent<Hazel::RigidBodyComponent>();
	boxBody.BodyType = Hazel::RigidBodyComponent::Type::Dynamic;
	boxBody.DisableGravity = true;
	box.AddComponent<Hazel::BoxColliderComponent>();
	auto& gravity = box.AddComponent<Hazel::PlanetGravityComponent>();
	gravity.Target = planet.GetUUID();
	gravity.Acceleration = 20.0f;

	scene->OnRuntimeStart();
	for (int i = 0; i < 20; ++i)
		scene->OnUpdateRuntime(Hazel::Timestep(0.1f));

	const auto& translation = box.GetComponent<Hazel::TransformComponent>().Translation;
	scene->OnRuntimeStop();

	EXPECT_GT(translation.x, 2.0f);
	EXPECT_NEAR(translation.y, 0.0f, 0.35f);
}

TEST(PhysicsTest, SerializeAndDeserializeRoundTrip)
{
	auto scene = Hazel::CreateRef<Hazel::Scene>();
	Hazel::Entity entity = scene->CreateEntity("PhysicsEntity");
	auto& rigidBody = entity.AddComponent<Hazel::RigidBodyComponent>();
	rigidBody.BodyType = Hazel::RigidBodyComponent::Type::Dynamic;
	rigidBody.Mass = 2.5f;
	rigidBody.DisableGravity = true;
	auto& box = entity.AddComponent<Hazel::BoxColliderComponent>();
	box.HalfSize = { 1.0f, 0.5f, 0.25f };
	auto& gravity = entity.AddComponent<Hazel::PlanetGravityComponent>();
	gravity.Target = 42;
	gravity.Acceleration = 12.0f;

	const std::filesystem::path path =
		std::filesystem::temp_directory_path() / "hazel_physics3d_test.yaml";

	Hazel::SceneSerializer writer(scene);
	writer.Serialize(path.string());

	auto loadedScene = Hazel::CreateRef<Hazel::Scene>();
	Hazel::SceneSerializer loader(loadedScene);
	ASSERT_TRUE(loader.Deserialize(path.string()));

	Hazel::Entity loaded = loadedScene->GetEntityWithUUID(entity.GetUUID());
	ASSERT_TRUE(loaded);
	EXPECT_EQ(loaded.GetComponent<Hazel::RigidBodyComponent>().BodyType, Hazel::RigidBodyComponent::Type::Dynamic);
	EXPECT_FLOAT_EQ(loaded.GetComponent<Hazel::RigidBodyComponent>().Mass, 2.5f);
	EXPECT_TRUE(loaded.GetComponent<Hazel::RigidBodyComponent>().DisableGravity);
	EXPECT_FLOAT_EQ(loaded.GetComponent<Hazel::BoxColliderComponent>().HalfSize.z, 0.25f);
	EXPECT_EQ((uint64_t)loaded.GetComponent<Hazel::PlanetGravityComponent>().Target, 42u);
	EXPECT_FLOAT_EQ(loaded.GetComponent<Hazel::PlanetGravityComponent>().Acceleration, 12.0f);

	std::error_code ec;
	std::filesystem::remove(path, ec);
}
