#include <benchmark/benchmark.h>

#include "Hazel/Core/Log.h"
#include "Hazel/Scene/Components.h"
#include "Hazel/Scene/Scene.h"
#include "Hazel/Script/ScriptEngine.h"

namespace {

	void EnsureLog()
	{
		static bool ready = false;
		if (!ready)
		{
			Hazel::Log::Init();
			ready = true;
		}
	}

	const char* kRotator = R"JS(
class Rotator extends Hazel.Entity {
  OnUpdate(ts) {
    var rotation = this.Rotation;
    rotation.y += ts;
    this.Rotation = rotation;
  }
}
Hazel.register("Bench.Rotator", Rotator, []);
)JS";

}

static void BM_ScriptRotatorUpdate(benchmark::State& state)
{
	EnsureLog();
	const int count = static_cast<int>(state.range(0));

	auto& scripts = Hazel::ScriptEngine::GetMutable();
	scripts.InitializeHost();
	scripts.LoadScriptSource("bench.js", kRotator);

	auto scene = Hazel::CreateRef<Hazel::Scene>();
	scripts.SetCurrentScene(scene);
	const Hazel::UUID scriptID = scripts.GetScriptIDByFullName("Bench.Rotator");
	for (int i = 0; i < count; ++i)
	{
		Hazel::Entity entity = scene->CreateEntityWithID(Hazel::UUID(static_cast<uint64_t>(i + 1)), "Spin");
		entity.AddComponent<Hazel::ScriptComponent>().ScriptID = scriptID;
		scene->GetScriptStorage().InitializeEntityStorage(scriptID, entity.GetUUID());
	}
	scene->OnRuntimeStart();

	for (auto _ : state)
	{
		scene->OnUpdateRuntime(Hazel::Timestep(1.0f / 60.0f));
		benchmark::DoNotOptimize(scene);
	}
	state.SetItemsProcessed(state.iterations() * count);

	scene->OnRuntimeStop();
	scripts.SetCurrentScene(nullptr);
	scripts.ShutdownHost();
}

BENCHMARK(BM_ScriptRotatorUpdate)->Arg(1)->Arg(32)->Arg(256)->Unit(benchmark::kMicrosecond);
