#include <gtest/gtest.h>

#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

#include "Hazel/Core/Core.h"
#include "Hazel/Core/Log.h"
#include "Hazel/Scene/Scene.h"
#include "Hazel/Scene/Entity.h"
#include "Hazel/Scene/Components.h"
#include "Hazel/Scene/SceneSerializer.h"
#include "Hazel/Scene/SceneCamera.h"

#include <glm/gtc/matrix_transform.hpp>

TEST(SceneTest, CreateEntityGetsDefaultComponents)
{
	Hazel::Scene scene;

	Hazel::Entity entity = scene.CreateEntity("Player");
	ASSERT_TRUE(entity);
	EXPECT_TRUE(entity.HasComponent<Hazel::TagComponent>());
	EXPECT_TRUE(entity.HasComponent<Hazel::TransformComponent>());
	EXPECT_EQ(entity.GetComponent<Hazel::TagComponent>().Tag, "Player");
}

TEST(SceneTest, CreateEntityUsesFallbackNameWhenEmpty)
{
	Hazel::Scene scene;

	Hazel::Entity entity = scene.CreateEntity("");
	EXPECT_EQ(entity.GetComponent<Hazel::TagComponent>().Tag, "Entity");
}

TEST(SceneTest, DestroyEntityDoesNotBreakScene)
{
	Hazel::Scene scene;

	Hazel::Entity entity = scene.CreateEntity("Temp");
	ASSERT_TRUE(entity);
	scene.DestroyEntity(entity);

	Hazel::Entity another = scene.CreateEntity("Next");
	EXPECT_TRUE(another);
	EXPECT_EQ(another.GetComponent<Hazel::TagComponent>().Tag, "Next");
}

TEST(SceneTest, AssetListIncludesScriptPrefabAndSkinnedMesh)
{
	auto scene = Hazel::CreateRef<Hazel::Scene>();
	Hazel::Entity entity = scene->CreateEntity("Level");
	auto& mesh = entity.AddComponent<Hazel::SkinnedMeshComponent>();
	mesh.StaticMesh = 18402389245123987326ull;
	mesh.Material = 10284500264619022055ull;
	entity.AddComponent<Hazel::AnimationComponent>().AnimationController = 17402389245123987330ull;

	const Hazel::UUID prefabHandle = 10073871233871827440ull;
	Hazel::Buffer value = Hazel::Buffer::Copy(&prefabHandle, sizeof(prefabHandle));
	scene->GetScriptStorage().SetFieldStorage(entity.GetUUID(), 1, "GrassTile", Hazel::DataType::Prefab, value);
	value.Release();

	const Hazel::UUID bulletPrefab = 12566551909126654396ull;
	entity.AddComponent<Hazel::GunComponent>().BulletPrefab = bulletPrefab;

	const auto assets = scene->GetAssetList();
	EXPECT_NE(assets.find(mesh.StaticMesh), assets.end());
	EXPECT_NE(assets.find(mesh.Material), assets.end());
	EXPECT_NE(assets.find(Hazel::UUID(17402389245123987330ull)), assets.end());
	EXPECT_NE(assets.find(prefabHandle), assets.end());
	EXPECT_NE(assets.find(bulletPrefab), assets.end());
}

TEST(SceneTest, CopyToCopiesPrimaryCamera)
{
	Hazel::Scene editorScene;
	editorScene.OnViewportResize(800, 600);

	Hazel::Entity camera = editorScene.CreateEntity("Camera");
	camera.AddComponent<Hazel::CameraComponent>();

	auto runtimeScene = Hazel::CreateRef<Hazel::Scene>();
	editorScene.CopyTo(runtimeScene);

	ASSERT_TRUE(runtimeScene->GetPrimaryCameraEntity());
	EXPECT_EQ(runtimeScene->GetPrimaryCameraEntity().GetComponent<Hazel::TagComponent>().Tag, "Camera");
}

TEST(SceneSerializerTest, SerializeAndDeserializeRoundTrip)
{
	auto scene = Hazel::CreateRef<Hazel::Scene>();
	Hazel::Entity entity = scene->CreateEntity("Hero");
	entity.GetComponent<Hazel::TransformComponent>().Translation = glm::vec3(1.0f, 2.0f, 3.0f);
	entity.AddComponent<Hazel::SpriteRendererComponent>(glm::vec4(0.2f, 0.4f, 0.6f, 1.0f));

	const std::filesystem::path path =
		std::filesystem::temp_directory_path() / "hazel_scene_test.yaml";

	Hazel::SceneSerializer writer(scene);
	writer.Serialize(path.string());

	{
		std::ifstream serialized(path);
		ASSERT_TRUE(serialized.good());
		const std::string content(
			(std::istreambuf_iterator<char>(serialized)),
			std::istreambuf_iterator<char>());
		EXPECT_NE(content.find("Hero"), std::string::npos);
		EXPECT_NE(content.find("Translation"), std::string::npos);
	}

	auto loadedScene = Hazel::CreateRef<Hazel::Scene>();
	Hazel::SceneSerializer reader(loadedScene);
	EXPECT_TRUE(reader.Deserialize(path.string()));

	std::error_code ec;
	std::filesystem::remove(path, ec);
}

TEST(SceneSerializerTest, TextComponentSerializeRoundTrip)
{
	auto scene = Hazel::CreateRef<Hazel::Scene>();
	Hazel::Entity entity = scene->CreateEntity("Label");
	auto& text = entity.AddComponent<Hazel::TextComponent>();
	text.Text = "GOAL";
	text.Color = glm::vec4(1.0f, 0.9f, 0.2f, 1.0f);
	text.OffsetY = 0.8f;

	const std::filesystem::path path =
		std::filesystem::temp_directory_path() / "hazel_text_component_test.yaml";

	Hazel::SceneSerializer writer(scene);
	writer.Serialize(path.string());

	auto loadedScene = Hazel::CreateRef<Hazel::Scene>();
	Hazel::SceneSerializer reader(loadedScene);
	ASSERT_TRUE(reader.Deserialize(path.string()));

	Hazel::Entity loaded = loadedScene->TryGetEntityWithTag("Label");
	ASSERT_TRUE(loaded);
	ASSERT_TRUE(loaded.HasComponent<Hazel::TextComponent>());

	const auto& loadedText = loaded.GetComponent<Hazel::TextComponent>();
	EXPECT_EQ(loadedText.Text, "GOAL");
	EXPECT_FLOAT_EQ(loadedText.Color.r, 1.0f);
	EXPECT_FLOAT_EQ(loadedText.OffsetY, 0.8f);

	std::error_code ec;
	std::filesystem::remove(path, ec);
}

TEST(SceneSerializerTest, OverflowingHandleReadsAsZero)
{
	const std::filesystem::path path =
		std::filesystem::temp_directory_path() / "hazel_overflow_handle_test.yaml";
	{
		std::ofstream out(path);
		out << R"(Scene: Overflow
Entities:
  - Entity: 42
    TagComponent:
      Tag: Quad
    Parent: 0
    Children: []
    TransformComponent:
      Translation: [0, 0, 0]
      Rotation: [0, 0, 0]
      Scale: [1, 1, 1]
    StaticMeshComponent:
      StaticMesh: 18402389245123987102
      Material: 19402389245123987103
      Color: [1, 1, 1, 1]
      Visible: true
)";
	}

	auto scene = Hazel::CreateRef<Hazel::Scene>();
	Hazel::SceneSerializer reader(scene);
	ASSERT_TRUE(reader.Deserialize(path.string()));

	Hazel::Entity entity = scene->TryGetEntityWithTag("Quad");
	ASSERT_TRUE(entity);
	ASSERT_TRUE(entity.HasComponent<Hazel::StaticMeshComponent>());
	EXPECT_EQ((uint64_t)entity.GetComponent<Hazel::StaticMeshComponent>().StaticMesh, 18402389245123987102ull);
	EXPECT_EQ((uint64_t)entity.GetComponent<Hazel::StaticMeshComponent>().Material, 0ull);

	std::error_code ec;
	std::filesystem::remove(path, ec);
}

TEST(SceneTest, NarrowPlayCameraFramesBoardCenter)
{
	// HazelEngine scene files store this FOV as 12 degrees. Memory keeps radians.
	// The old play camera used 45 degrees from (0, 18, 16), inside the 18-unit tile stalks.
	Hazel::TransformComponent transform;
	transform.Translation = { 30.166f, 50.0f, 31.612f };
	transform.Rotation = { -0.852593303f, 0.762010753f, 0.0f };

	const glm::vec3 forward = glm::normalize(glm::vec3(transform.GetTransform() * glm::vec4(0.0f, 0.0f, -1.0f, 0.0f)));
	ASSERT_LT(forward.y, 0.0f);

	const float distance = -transform.Translation.y / forward.y;
	const glm::vec3 lookPoint = transform.Translation + forward * distance;
	EXPECT_NEAR(lookPoint.x, 0.0f, 0.05f);
	EXPECT_NEAR(lookPoint.z, 0.0f, 0.05f);

	auto angleTo = [&](const glm::vec3& point)
	{
		const glm::vec3 to = glm::normalize(point - transform.Translation);
		return glm::degrees(std::acos(glm::clamp(glm::dot(forward, to), -1.0f, 1.0f)));
	};

	// Half of the 12 degree vertical FOV. Player stands on the sandbox; the first axe (level G) is on the replicator row.
	EXPECT_LT(angleTo({ 0.0f, 0.4f, -5.0f }), 6.0f);
	EXPECT_LT(angleTo({ 0.0f, 0.85f, 5.0f }), 6.0f);

	Hazel::SceneCamera camera;
	camera.SetPerspective(glm::radians(12.0f), 0.1f, 1000.0f);
	camera.SetViewportSize(1280, 720);
	EXPECT_NEAR(glm::degrees(camera.GetPerspectiveVerticalFOV()), 12.0f, 0.02f);
	EXPECT_GT(glm::radians(45.0f), camera.GetPerspectiveVerticalFOV() * 3.0f);
}

TEST(SceneSerializerTest, PerspectiveFovRoundTripsAsDegrees)
{
	auto scene = Hazel::CreateRef<Hazel::Scene>();
	Hazel::Entity camera = scene->CreateEntity("Camera");
	auto& component = camera.AddComponent<Hazel::CameraComponent>();
	component.Primary = true;
	component.Camera.SetPerspectiveVerticalFOV(glm::radians(12.0f));

	const auto path = std::filesystem::temp_directory_path() / "hazel-fov-roundtrip.hazel";
	Hazel::SceneSerializer writer(scene);
	writer.Serialize(path.string());
	ASSERT_TRUE(std::filesystem::exists(path));

	std::ifstream in(path);
	std::string yaml((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
	in.close();
	const auto fovPos = yaml.find("PerspectiveFOV:");
	ASSERT_NE(fovPos, std::string::npos);
	const float written = std::strtof(yaml.c_str() + fovPos + sizeof("PerspectiveFOV:") - 1, nullptr);
	EXPECT_NEAR(written, 12.0f, 0.02f);

	auto loaded = Hazel::CreateRef<Hazel::Scene>();
	Hazel::SceneSerializer reader(loaded);
	ASSERT_TRUE(reader.Deserialize(path.string()));
	Hazel::Entity loadedCamera = loaded->GetPrimaryCameraEntity();
	ASSERT_TRUE(loadedCamera);
	EXPECT_NEAR(glm::degrees(loadedCamera.GetComponent<Hazel::CameraComponent>().Camera.GetPerspectiveVerticalFOV()), 12.0f, 0.02f);

	std::error_code ec;
	std::filesystem::remove(path, ec);
}

TEST(SceneSerializerTest, LegacyRadianFovAndHazelEngineDegreeFovBothLoad)
{
	auto loadFov = [](const char* fovLiteral)
	{
		const auto path = std::filesystem::temp_directory_path() / "hazel-fov-legacy.hazel";
		{
			std::ofstream out(path);
			out << "Scene: Fov\nEntities:\n  - Entity: 7\n    TagComponent:\n      Tag: Camera\n    TransformComponent:\n      Translation: [0, 0, 0]\n      Rotation: [0, 0, 0]\n      Scale: [1, 1, 1]\n    CameraComponent:\n      Camera:\n        ProjectionType: 0\n        PerspectiveFOV: " << fovLiteral << "\n        PerspectiveNear: 0.1\n        PerspectiveFar: 1000\n        OrthographicSize: 10\n        OrthographicNear: -1\n        OrthographicFar: 1\n      Primary: true\n      FixedAspectRatio: false\n";
		}
		auto scene = Hazel::CreateRef<Hazel::Scene>();
		Hazel::SceneSerializer reader(scene);
		EXPECT_TRUE(reader.Deserialize(path.string()));
		Hazel::Entity camera = scene->GetPrimaryCameraEntity();
		const float degrees = camera ? glm::degrees(camera.GetComponent<Hazel::CameraComponent>().Camera.GetPerspectiveVerticalFOV()) : -1.0f;
		std::error_code ec;
		std::filesystem::remove(path, ec);
		return degrees;
	};

	EXPECT_NEAR(loadFov("0.785398185"), 45.0f, 0.05f);
	EXPECT_NEAR(loadFov("12"), 12.0f, 0.02f);
}
