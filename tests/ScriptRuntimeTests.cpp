#include <gtest/gtest.h>

#include "Hazel/Core/Hash.h"
#include "Hazel/Core/Time.h"
#include "Hazel/Debug/RuntimeHUD.h"
#include "Hazel/Project/Project.h"
#include "Hazel/Scene/Components.h"
#include "Hazel/Scene/Scene.h"
#include "Hazel/Scene/SceneSerializer.h"
#include "Hazel/Script/ScriptEngine.h"

#include <filesystem>
#include <fstream>
#include <sstream>

namespace {

	class ScriptRuntimeFixture : public ::testing::Test
	{
	protected:
		void SetUp() override
		{
			Hazel::ScriptEngine::GetMutable().InitializeHost();
		}

		void TearDown() override
		{
			Hazel::Project::ClearActive();
			Hazel::ScriptEngine::GetMutable().ShutdownHost();
		}

		Hazel::ScriptEngine& Scripts() { return Hazel::ScriptEngine::GetMutable(); }

		bool Load(const char* filename, const char* source)
		{
			return Scripts().LoadScriptSource(filename, source);
		}

		Hazel::Entity Attach(const Hazel::Ref<Hazel::Scene>& scene, const std::string& name, uint64_t id, const std::string& scriptName)
		{
			Hazel::Entity entity = scene->CreateEntityWithID(Hazel::UUID(id), name);
			const Hazel::UUID scriptID = Scripts().GetScriptIDByFullName(scriptName);
			entity.AddComponent<Hazel::ScriptComponent>().ScriptID = scriptID;
			scene->GetScriptStorage().InitializeEntityStorage(scriptID, entity.GetUUID());
			return entity;
		}
	};

	const char* kRotator = R"JS(
class Rotator extends Hazel.Entity {
  constructor() { super(); this.Speed = 2; }
  OnUpdate(ts) {
    var rotation = this.Rotation;
    rotation.y += this.Speed * ts;
    this.Rotation = rotation;
  }
}
Hazel.register("Sample.Rotator", Rotator, [{ name: "Speed", type: "Float", default: 2 }]);
)JS";

	const char* kFields = R"JS(
class Probe extends Hazel.Entity {
  OnUpdate(ts) {
    var translation = this.Translation;
    translation.x = this.Count;
    translation.y = this.Enabled ? 1 : 0;
    translation.z = this.Speed;
    this.Translation = translation;
  }
}
Hazel.register("Sample.Probe", Probe, [
  { name: "Count", type: "Int", default: 3 },
  { name: "Enabled", type: "Bool", default: true },
  { name: "Speed", type: "Float", default: 0.5 }
]);
)JS";

}

TEST_F(ScriptRuntimeFixture, TypeScriptRotatorTurnsTheEntity)
{
	ASSERT_TRUE(Load("rotator.js", kRotator));

	auto scene = Hazel::CreateRef<Hazel::Scene>();
	Scripts().SetCurrentScene(scene);
	Hazel::Entity entity = Attach(scene, "Spin", 11, "Sample.Rotator");

	scene->OnRuntimeStart();
	scene->OnUpdateRuntime(Hazel::Timestep(0.5f));
	const float yaw = entity.GetComponent<Hazel::TransformComponent>().Rotation.y;
	scene->OnRuntimeStop();

	EXPECT_NEAR(yaw, 1.0f, 0.05f);
}

TEST_F(ScriptRuntimeFixture, TranslationScaleAndIdRoundTrip)
{
	const char* source = R"JS(
class Xform extends Hazel.Entity {
  OnCreate() {
    var translation = this.Translation;
    translation.x = this.ID;
    this.Translation = translation;
    this.Scale = { x: 2, y: 3, z: 4 };
  }
  OnUpdate(ts) {
    var translation = this.Translation;
    translation.y += 5 * ts;
    this.Translation = translation;
  }
}
Hazel.register("Sample.Xform", Xform, []);
)JS";
	ASSERT_TRUE(Load("xform.js", source));

	auto scene = Hazel::CreateRef<Hazel::Scene>();
	Scripts().SetCurrentScene(scene);
	Hazel::Entity entity = Attach(scene, "Xform", 42, "Sample.Xform");

	scene->OnRuntimeStart();
	scene->OnUpdateRuntime(Hazel::Timestep(0.5f));
	const auto& transform = entity.GetComponent<Hazel::TransformComponent>();
	const glm::vec3 translation = transform.Translation;
	const glm::vec3 scale = transform.Scale;
	scene->OnRuntimeStop();

	EXPECT_NEAR(translation.x, 42.0f, 0.01f);
	EXPECT_NEAR(translation.y, 2.5f, 0.05f);
	EXPECT_NEAR(scale.x, 2.0f, 0.01f);
	EXPECT_NEAR(scale.y, 3.0f, 0.01f);
	EXPECT_NEAR(scale.z, 4.0f, 0.01f);
}

TEST_F(ScriptRuntimeFixture, TranslationWorksWithLargeEntityId)
{
	const char* source = R"JS(
class Spawn extends Hazel.Entity {
  OnCreate() {
    var translation = this.Translation;
    translation.z = translation.z - 1;
    this.Translation = translation;
  }
}
Hazel.register("Sample.Spawn", Spawn, []);
)JS";
	ASSERT_TRUE(Load("spawn.js", source));

	auto scene = Hazel::CreateRef<Hazel::Scene>();
	Scripts().SetCurrentScene(scene);
	Hazel::Entity entity = Attach(scene, "Player", 16876354252294603920ull, "Sample.Spawn");
	entity.GetComponent<Hazel::TransformComponent>().Translation = { 0.0f, 0.0f, -5.0f };

	scene->OnRuntimeStart();
	const glm::vec3 translation = entity.GetComponent<Hazel::TransformComponent>().Translation;
	scene->OnRuntimeStop();

	EXPECT_NEAR(translation.x, 0.0f, 0.01f);
	EXPECT_NEAR(translation.y, 0.0f, 0.01f);
	EXPECT_NEAR(translation.z, -6.0f, 0.01f);
}

TEST_F(ScriptRuntimeFixture, InspectorFieldsOverrideDefaults)
{
	ASSERT_TRUE(Load("fields.js", kFields));
	const Hazel::UUID scriptID = Scripts().GetScriptIDByFullName("Sample.Probe");
	const auto* metadata = Scripts().GetScriptMetadata(scriptID);
	ASSERT_NE(metadata, nullptr);
	ASSERT_EQ(metadata->Fields.size(), 3u);

	auto scene = Hazel::CreateRef<Hazel::Scene>();
	Scripts().SetCurrentScene(scene);
	Hazel::Entity entity = Attach(scene, "Probe", 15, "Sample.Probe");
	for (auto& [fieldID, field] : scene->GetScriptStorage().EntityStorage.at(entity.GetUUID()).Fields)
	{
		if (field.GetName() == "Count")
			field.SetValue<int32_t>(7);
		else if (field.GetName() == "Enabled")
			field.SetValue<uint32_t>(0);
		else if (field.GetName() == "Speed")
			field.SetValue<float>(8.0f);
	}

	scene->OnRuntimeStart();
	scene->OnUpdateRuntime(Hazel::Timestep(0.016f));
	const glm::vec3 translation = entity.GetComponent<Hazel::TransformComponent>().Translation;
	scene->OnRuntimeStop();

	EXPECT_NEAR(translation.x, 7.0f, 0.01f);
	EXPECT_NEAR(translation.y, 0.0f, 0.01f);
	EXPECT_NEAR(translation.z, 8.0f, 0.01f);
}

TEST_F(ScriptRuntimeFixture, OnCreateAndOnDestroyRun)
{
	const char* source = R"JS(
class Life extends Hazel.Entity {
  OnCreate() { this.Translation = { x: 5, y: 0, z: 0 }; }
  OnDestroy() { this.Translation = { x: 5, y: 7, z: 0 }; }
}
Hazel.register("Sample.Life", Life, []);
)JS";
	ASSERT_TRUE(Load("life.js", source));

	auto scene = Hazel::CreateRef<Hazel::Scene>();
	Scripts().SetCurrentScene(scene);
	Hazel::Entity entity = Attach(scene, "Life", 16, "Sample.Life");

	scene->OnRuntimeStart();
	EXPECT_NEAR(entity.GetComponent<Hazel::TransformComponent>().Translation.x, 5.0f, 0.01f);
	scene->OnRuntimeStop();
	EXPECT_NEAR(entity.GetComponent<Hazel::TransformComponent>().Translation.y, 7.0f, 0.01f);
	EXPECT_FALSE(entity.GetComponent<Hazel::ScriptComponent>().Instance.IsValid());
}

TEST_F(ScriptRuntimeFixture, MissingMethodAndExceptionDoNotKillTheHost)
{
	const char* source = R"JS(
class Quiet extends Hazel.Entity {}
class Boom extends Hazel.Entity {
  OnUpdate(ts) { throw new Error("boom"); }
}
class Steady extends Hazel.Entity {
  OnUpdate(ts) {
    var rotation = this.Rotation;
    rotation.y += ts;
    this.Rotation = rotation;
  }
}
Hazel.register("Sample.Quiet", Quiet, []);
Hazel.register("Sample.Boom", Boom, []);
Hazel.register("Sample.Steady", Steady, []);
)JS";
	ASSERT_TRUE(Load("faults.js", source));

	auto scene = Hazel::CreateRef<Hazel::Scene>();
	Scripts().SetCurrentScene(scene);
	Hazel::Entity quiet = Attach(scene, "Quiet", 21, "Sample.Quiet");
	Hazel::Entity boom = Attach(scene, "Boom", 22, "Sample.Boom");
	Hazel::Entity steady = Attach(scene, "Steady", 23, "Sample.Steady");

	scene->OnRuntimeStart();
	scene->OnUpdateRuntime(Hazel::Timestep(0.25f));
	scene->OnUpdateRuntime(Hazel::Timestep(0.25f));
	const float quietYaw = quiet.GetComponent<Hazel::TransformComponent>().Rotation.y;
	const float boomYaw = boom.GetComponent<Hazel::TransformComponent>().Rotation.y;
	const float steadyYaw = steady.GetComponent<Hazel::TransformComponent>().Rotation.y;
	scene->OnRuntimeStop();

	EXPECT_NEAR(quietYaw, 0.0f, 0.01f);
	EXPECT_NEAR(boomYaw, 0.0f, 0.01f);
	EXPECT_NEAR(steadyYaw, 0.5f, 0.05f);
}

TEST_F(ScriptRuntimeFixture, ManyEntitiesShareOneScript)
{
	ASSERT_TRUE(Load("rotator.js", kRotator));

	auto scene = Hazel::CreateRef<Hazel::Scene>();
	Scripts().SetCurrentScene(scene);
	std::vector<Hazel::Entity> entities;
	for (uint64_t i = 0; i < 32; ++i)
		entities.push_back(Attach(scene, "Spin", 1000 + i, "Sample.Rotator"));

	scene->OnRuntimeStart();
	scene->OnUpdateRuntime(Hazel::Timestep(0.5f));
	float yawSum = 0.0f;
	for (Hazel::Entity entity : entities)
		yawSum += entity.GetComponent<Hazel::TransformComponent>().Rotation.y;
	scene->OnRuntimeStop();

	EXPECT_NEAR(yawSum / 32.0f, 1.0f, 0.05f);
}

TEST_F(ScriptRuntimeFixture, ReloadingTheSameScriptDoesNotRedeclare)
{
	const auto root = std::filesystem::temp_directory_path() / "hazel-script-reload";
	std::filesystem::remove_all(root);
	const auto binaries = root / "assets" / "Scripts" / "Binaries";
	std::filesystem::create_directories(binaries);
	{
		std::ofstream stream(binaries / "reloader.js");
		stream << R"JS(
class Reloader extends Hazel.Entity {
  OnUpdate(ts) {
    var rotation = this.Rotation;
    rotation.y += ts;
    this.Rotation = rotation;
  }
}
Hazel.register("Sample.Reloader", Reloader, []);
)JS";
	}

	auto project = Hazel::CreateRef<Hazel::Project>();
	project->GetConfig().Name = "Reload";
	project->GetConfig().ProjectDirectory = root;
	project->GetConfig().AssetDirectory = "assets";
	project->GetConfig().ScriptModulePath = "assets/Scripts/Binaries";
	Hazel::Project::SetActive(project);

	Scripts().LoadProjectScripts();
	const Hazel::UUID scriptID = Scripts().GetScriptIDByFullName("Sample.Reloader");
	ASSERT_TRUE(Scripts().IsValidScript(scriptID));
	Scripts().LoadProjectScripts();
	ASSERT_TRUE(Scripts().IsValidScript(scriptID));

	auto scene = Hazel::CreateRef<Hazel::Scene>();
	Scripts().SetCurrentScene(scene);
	Hazel::Entity entity = Attach(scene, "Reload", 31, "Sample.Reloader");
	scene->OnRuntimeStart();
	scene->OnUpdateRuntime(Hazel::Timestep(0.4f));
	const float yaw = entity.GetComponent<Hazel::TransformComponent>().Rotation.y;
	scene->OnRuntimeStop();

	Hazel::Project::ClearActive();
	std::filesystem::remove_all(root);
	EXPECT_NEAR(yaw, 0.4f, 0.05f);
}

TEST_F(ScriptRuntimeFixture, SampleScriptsRotateAndIgnoreKeysWithoutAWindow)
{
	const auto path = std::filesystem::path(HAZEL_REPO_ROOT)
		/ "Hazelnut" / "SampleProject" / "assets" / "Scripts" / "Binaries" / "Sample.js";
	ASSERT_TRUE(std::filesystem::exists(path)) << path.string();

	std::ifstream stream(path);
	std::stringstream buffer;
	buffer << stream.rdbuf();
	ASSERT_TRUE(Load("Sample.js", buffer.str().c_str()));

	const char* keys = R"JS(
class KeyProbe extends Hazel.Entity {
  OnUpdate(ts) {
    this.Translation = {
      x: Hazel.KeyCode.W,
      y: Hazel.KeyCode.A,
      z: Hazel.Input.IsKeyPressed(Hazel.KeyCode.D) ? 1 : 0
    };
  }
}
Hazel.register("Sample.KeyProbe", KeyProbe, []);
)JS";
	ASSERT_TRUE(Load("keys.js", keys));

	const Hazel::UUID rotatorID = Scripts().GetScriptIDByFullName("Sample.Rotator");
	const auto* rotator = Scripts().GetScriptMetadata(rotatorID);
	ASSERT_NE(rotator, nullptr);
	ASSERT_EQ(rotator->Fields.size(), 1u);
	EXPECT_EQ(rotator->Fields.begin()->second.Name, "Speed");
	EXPECT_EQ(rotator->Fields.begin()->second.Type, Hazel::DataType::Float);
	EXPECT_NEAR(rotator->Fields.begin()->second.DefaultValue.Read<float>(), 1.5f, 0.01f);
	ASSERT_TRUE(Scripts().IsValidScript(Scripts().GetScriptIDByFullName("Sample.Mover")));

	auto scene = Hazel::CreateRef<Hazel::Scene>();
	Scripts().SetCurrentScene(scene);
	Hazel::Entity spinning = Attach(scene, "Spin", 3, "Sample.Rotator");
	Hazel::Entity moving = Attach(scene, "Move", 4, "Sample.Mover");
	Hazel::Entity keysEntity = Attach(scene, "Keys", 5, "Sample.KeyProbe");

	scene->OnRuntimeStart();
	scene->OnUpdateRuntime(Hazel::Timestep(1.0f));
	const float yaw = spinning.GetComponent<Hazel::TransformComponent>().Rotation.y;
	const glm::vec3 moved = moving.GetComponent<Hazel::TransformComponent>().Translation;
	const glm::vec3 probed = keysEntity.GetComponent<Hazel::TransformComponent>().Translation;
	scene->OnRuntimeStop();

	EXPECT_NEAR(yaw, 1.5f, 0.05f);
	EXPECT_NEAR(moved.x, 0.0f, 0.01f);
	EXPECT_NEAR(moved.y, 0.0f, 0.01f);
	EXPECT_NEAR(probed.x, 87.0f, 0.01f);
	EXPECT_NEAR(probed.y, 65.0f, 0.01f);
	EXPECT_NEAR(probed.z, 0.0f, 0.01f);
}

TEST_F(ScriptRuntimeFixture, ScriptFieldsSurviveSceneRoundTrip)
{
	ASSERT_TRUE(Load("fields.js", kFields));

	auto scene = Hazel::CreateRef<Hazel::Scene>();
	Scripts().SetCurrentScene(scene);
	Hazel::Entity entity = Attach(scene, "Probe", 18, "Sample.Probe");
	for (auto& [fieldID, field] : scene->GetScriptStorage().EntityStorage.at(entity.GetUUID()).Fields)
	{
		if (field.GetName() == "Speed")
			field.SetValue<float>(3.25f);
		else if (field.GetName() == "Enabled")
			field.SetValue<uint32_t>(0);
	}

	const auto path = std::filesystem::temp_directory_path() / "hazel-script-roundtrip.hazel";
	Hazel::SceneSerializer(scene).Serialize(path.string());

	auto loaded = Hazel::CreateRef<Hazel::Scene>();
	ASSERT_TRUE(Hazel::SceneSerializer(loaded).Deserialize(path.string()));
	Hazel::Entity found = loaded->TryGetEntityWithTag("Probe");
	ASSERT_TRUE(found);
	ASSERT_TRUE(found.HasComponent<Hazel::ScriptComponent>());

	float speed = 0.0f;
	uint32_t enabled = 1;
	for (auto& [fieldID, field] : loaded->GetScriptStorage().EntityStorage.at(found.GetUUID()).Fields)
	{
		if (field.GetName() == "Speed")
			speed = field.GetValue<float>();
		else if (field.GetName() == "Enabled")
			enabled = field.GetValue<uint32_t>();
	}
	std::filesystem::remove(path);

	EXPECT_EQ((uint64_t)found.GetComponent<Hazel::ScriptComponent>().ScriptID, (uint64_t)Scripts().GetScriptIDByFullName("Sample.Probe"));
	EXPECT_NEAR(speed, 3.25f, 0.01f);
	EXPECT_EQ(enabled, 0u);
}

TEST_F(ScriptRuntimeFixture, UnknownScriptIsSkippedOnDeserialize)
{
	auto scene = Hazel::CreateRef<Hazel::Scene>();
	Hazel::Entity entity = scene->CreateEntity("Ghost");
	entity.AddComponent<Hazel::ScriptComponent>().ScriptID = Hazel::UUID(99);

	const auto path = std::filesystem::temp_directory_path() / "hazel-script-unknown.hazel";
	Hazel::SceneSerializer(scene).Serialize(path.string());

	auto loaded = Hazel::CreateRef<Hazel::Scene>();
	ASSERT_TRUE(Hazel::SceneSerializer(loaded).Deserialize(path.string()));
	Hazel::Entity found = loaded->TryGetEntityWithTag("Ghost");
	std::filesystem::remove(path);

	ASSERT_TRUE(found);
	EXPECT_FALSE(found.HasComponent<Hazel::ScriptComponent>());
}

TEST_F(ScriptRuntimeFixture, LaterScriptStillUpdatesAfterEntityMutation)
{
	const char* source = R"JS(
class Mutator extends Hazel.Entity {
  OnUpdate(ts) {
    var spawned = Hazel.Scene.CreateEntity("tmp");
    if (spawned) Hazel.Scene.DestroyEntity(spawned);
  }
}
class Survivor extends Hazel.Entity {
  OnUpdate(ts) {
    var translation = this.Translation;
    translation.x = 9;
    this.Translation = translation;
  }
}
Hazel.register("Sample.Mutator", Mutator, []);
Hazel.register("Sample.Survivor", Survivor, []);
)JS";
	ASSERT_TRUE(Load("mutate.js", source));

	auto scene = Hazel::CreateRef<Hazel::Scene>();
	Scripts().SetCurrentScene(scene);
	Attach(scene, "Mutator", 31, "Sample.Mutator");
	Hazel::Entity survivor = Attach(scene, "Survivor", 32, "Sample.Survivor");

	scene->OnRuntimeStart();
	scene->OnUpdateRuntime(Hazel::Timestep(0.016f));
	const glm::vec3 translation = survivor.GetComponent<Hazel::TransformComponent>().Translation;
	scene->OnRuntimeStop();

	EXPECT_NEAR(translation.x, 9.0f, 0.01f);
}

TEST_F(ScriptRuntimeFixture, FindEntityByTagReadsTheOtherTransform)
{
	const char* source = R"JS(
class Seeker extends Hazel.Entity {
  OnUpdate(ts) {
    var target = Hazel.Scene.FindEntityByTag("Target");
    if (!target) return;
    this.Translation = target.Translation;
  }
}
Hazel.register("Sample.Seeker", Seeker, []);
)JS";
	ASSERT_TRUE(Load("seeker.js", source));

	auto scene = Hazel::CreateRef<Hazel::Scene>();
	Scripts().SetCurrentScene(scene);
	Hazel::Entity target = scene->CreateEntityWithID(Hazel::UUID(7), "Target");
	target.GetComponent<Hazel::TransformComponent>().Translation = { 3.0f, 4.0f, 5.0f };
	Hazel::Entity seeker = Attach(scene, "Seeker", 8, "Sample.Seeker");

	scene->OnRuntimeStart();
	scene->OnUpdateRuntime(Hazel::Timestep(0.016f));
	const glm::vec3 translation = seeker.GetComponent<Hazel::TransformComponent>().Translation;
	scene->OnRuntimeStop();

	EXPECT_NEAR(translation.x, 3.0f, 0.01f);
	EXPECT_NEAR(translation.y, 4.0f, 0.01f);
	EXPECT_NEAR(translation.z, 5.0f, 0.01f);
}

TEST_F(ScriptRuntimeFixture, EntityFieldAndTextHudTimeAreBound)
{
	const char* source = R"JS(
class Binder extends Hazel.Entity {
  OnCreate() {
    var target = Hazel.wrap(this.Target);
    if (target) this.Translation = target.Translation;
    var text = this.GetText();
    if (text) text.SetText("ready");
    Hazel.RuntimeHUD.SetLine(0, "hud");
    Hazel.Time.SetTimeScale(0.5);
  }
}
Hazel.register("Sample.Binder", Binder, [
  { name: "Target", type: "Entity", default: "0" }
]);
)JS";
	ASSERT_TRUE(Load("binder.js", source));

	auto scene = Hazel::CreateRef<Hazel::Scene>();
	Scripts().SetCurrentScene(scene);
	Hazel::Entity target = scene->CreateEntityWithID(Hazel::UUID(21), "Goal");
	target.GetComponent<Hazel::TransformComponent>().Translation = { 9.0f, 1.0f, 2.0f };
	Hazel::Entity binder = Attach(scene, "Binder", 22, "Sample.Binder");
	binder.AddComponent<Hazel::TextComponent>().Text = "old";
	const Hazel::UUID scriptID = Scripts().GetScriptIDByFullName("Sample.Binder");
	for (auto& [fieldID, field] : scene->GetScriptStorage().EntityStorage.at(binder.GetUUID()).Fields)
	{
		if (field.GetName() == "Target")
			field.SetValue(target.GetUUID());
	}

	Hazel::Time::Reset();
	Hazel::RuntimeHUD::Clear();
	scene->OnRuntimeStart();
	const glm::vec3 translation = binder.GetComponent<Hazel::TransformComponent>().Translation;
	const std::string text = binder.GetComponent<Hazel::TextComponent>().Text;
	const std::string hud = Hazel::RuntimeHUD::GetLines()[0];
	const float timeScale = Hazel::Time::GetTimeScale();
	scene->OnRuntimeStop();
	Hazel::Time::Reset();
	Hazel::RuntimeHUD::Clear();

	EXPECT_NEAR(translation.x, 9.0f, 0.01f);
	EXPECT_EQ(text, "ready");
	EXPECT_EQ(hud, "hud");
	EXPECT_NEAR(timeScale, 0.5f, 0.001f);
	(void)scriptID;
}

TEST_F(ScriptRuntimeFixture, ShutdownHostAfterRuntimeStopReleasesScriptObjects)
{
	ASSERT_TRUE(Load("rotator.js", kRotator));

	auto scene = Hazel::CreateRef<Hazel::Scene>();
	Scripts().SetCurrentScene(scene);
	Attach(scene, "Spin", 11, "Sample.Rotator");

	scene->OnRuntimeStart();
	scene->OnRuntimeStop();
	Scripts().SetCurrentScene(nullptr);
	Scripts().ShutdownHost();
	Scripts().InitializeHost();
}
