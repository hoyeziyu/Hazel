#include "hzpch.h"
#include "ScriptEngine.h"

#include "Hazel/Asset/AssetManager.h"
#include "Hazel/Audio/AudioCommandRegistry.h"
#include "Hazel/Audio/AudioEngine.h"
#include "Hazel/Core/Application.h"
#include "Hazel/Core/Hash.h"
#include "Hazel/Core/Input.h"
#include "Hazel/Core/Log.h"
#include "Hazel/Core/Time.h"
#include "Hazel/Debug/RuntimeHUD.h"
#include "Hazel/Physics/PhysicsScene.h"
#include "Hazel/Physics2D/Physics2DScene.h"
#include "Hazel/Project/Project.h"
#include "Hazel/Scene/Components.h"
#include "Hazel/Scene/Entity.h"
#include "Hazel/Scene/Prefab.h"
#include "Hazel/Scene/Scene.h"

#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>
#include <utility>

#if HZ_SCRIPTING
#ifdef HZ_PLATFORM_WINDOWS
#undef min
#undef max
#endif
#include <quickjs.h>
#endif

namespace Hazel {

	namespace {

		struct JsHandle
		{
			uint64_t EntityID = 0;
#if HZ_SCRIPTING
			JSValue Object = JS_UNDEFINED;
#endif
		};

		uint64_t s_CurrentEntity = 0;

	}

	struct ScriptEngine::Host
	{
#if HZ_SCRIPTING
		JSRuntime* Runtime = nullptr;
		JSContext* Context = nullptr;
		std::unordered_map<UUID, JSValue> Constructors;
#endif
	};

	struct ScriptHostAccess
	{
		static ScriptEngine::Host* Get(ScriptEngine& engine) { return engine.m_Host; }
		static std::unordered_map<UUID, ScriptMetadata>& Metadata(ScriptEngine& engine) { return engine.m_ScriptMetadata; }
	};

#if HZ_SCRIPTING

	static void DumpException(JSContext* context)
	{
		JSValue exception = JS_GetException(context);
		const char* text = JS_ToCString(context, exception);
		HZ_CORE_ERROR("[Scripting] {}", text ? text : "JavaScript exception");
		if (text)
			JS_FreeCString(context, text);
		JS_FreeValue(context, exception);
	}

	static bool EvalSource(JSContext* context, const std::string& filename, const std::string& source)
	{
		JSValue result = JS_Eval(context, source.c_str(), source.size(), filename.c_str(), JS_EVAL_TYPE_GLOBAL);
		if (JS_IsException(result))
		{
			DumpException(context);
			JS_FreeValue(context, result);
			return false;
		}
		JS_FreeValue(context, result);
		return true;
	}

	static JSValue MakeVec3(JSContext* context, const glm::vec3& value)
	{
		JSValue object = JS_NewObject(context);
		JS_SetPropertyStr(context, object, "x", JS_NewFloat64(context, value.x));
		JS_SetPropertyStr(context, object, "y", JS_NewFloat64(context, value.y));
		JS_SetPropertyStr(context, object, "z", JS_NewFloat64(context, value.z));
		return object;
	}

	static bool ReadVec3(JSContext* context, JSValueConst object, glm::vec3& out)
	{
		JSValue x = JS_GetPropertyStr(context, object, "x");
		JSValue y = JS_GetPropertyStr(context, object, "y");
		JSValue z = JS_GetPropertyStr(context, object, "z");
		double dx = 0.0, dy = 0.0, dz = 0.0;
		const bool ok = JS_ToFloat64(context, &dx, x) == 0
			&& JS_ToFloat64(context, &dy, y) == 0
			&& JS_ToFloat64(context, &dz, z) == 0;
		JS_FreeValue(context, x);
		JS_FreeValue(context, y);
		JS_FreeValue(context, z);
		if (!ok)
			return false;
		out = glm::vec3((float)dx, (float)dy, (float)dz);
		return true;
	}

	static Scene* CurrentScene()
	{
		return ScriptEngine::GetMutable().GetCurrentScene().get();
	}

	static UUID ParseUUID(JSContext* context, JSValueConst value)
	{
		if (JS_IsString(value))
		{
			const char* text = JS_ToCString(context, value);
			const uint64_t id = text ? std::strtoull(text, nullptr, 10) : 0;
			if (text)
				JS_FreeCString(context, text);
			return UUID(id);
		}
		double number = 0.0;
		if (JS_ToFloat64(context, &number, value) == 0)
			return UUID((uint64_t)number);
		return UUID(0);
	}

	static JSValue MakeID(JSContext* context, UUID id)
	{
		const std::string text = std::to_string((uint64_t)id);
		return JS_NewString(context, text.c_str());
	}

	static Entity ResolveEntity(JSContext* context, int argc, JSValueConst* argv, int index = 0)
	{
		Scene* scene = CurrentScene();
		if (!scene)
			return {};
		UUID id = s_CurrentEntity;
		if (argc > index && !JS_IsUndefined(argv[index]) && !JS_IsNull(argv[index]))
			id = ParseUUID(context, argv[index]);
		return scene->GetEntityWithUUID(id);
	}

	static JSValue JsId(JSContext* context, JSValueConst, int, JSValueConst*)
	{
		return MakeID(context, UUID(s_CurrentEntity));
	}

	static JSValue JsGetVec(JSContext* context, int component, int argc, JSValueConst* argv)
	{
		Entity entity = ResolveEntity(context, argc, argv);
		if (!entity || !entity.HasComponent<TransformComponent>())
			return MakeVec3(context, glm::vec3(0.0f));
		const auto& transform = entity.GetComponent<TransformComponent>();
		if (component == 0)
			return MakeVec3(context, transform.Translation);
		if (component == 1)
			return MakeVec3(context, transform.Rotation);
		return MakeVec3(context, transform.Scale);
	}

	static JSValue JsSetVec(JSContext* context, JSValueConst value, int component, int argc, JSValueConst* argv)
	{
		Entity entity = ResolveEntity(context, argc, argv, 1);
		glm::vec3 parsed(0.0f);
		if (!entity || !entity.HasComponent<TransformComponent>() || !ReadVec3(context, value, parsed))
			return JS_UNDEFINED;
		auto& transform = entity.GetComponent<TransformComponent>();
		if (component == 0)
			transform.Translation = parsed;
		else if (component == 1)
			transform.Rotation = parsed;
		else
			transform.Scale = parsed;
		return JS_UNDEFINED;
	}

	static JSValue JsGetTranslation(JSContext* context, JSValueConst, int argc, JSValueConst* argv)
	{
		return JsGetVec(context, 0, argc, argv);
	}
	static JSValue JsSetTranslation(JSContext* context, JSValueConst, int argc, JSValueConst* argv)
	{
		return argc > 0 ? JsSetVec(context, argv[0], 0, argc, argv) : JS_UNDEFINED;
	}
	static JSValue JsGetRotation(JSContext* context, JSValueConst, int argc, JSValueConst* argv)
	{
		return JsGetVec(context, 1, argc, argv);
	}
	static JSValue JsSetRotation(JSContext* context, JSValueConst, int argc, JSValueConst* argv)
	{
		return argc > 0 ? JsSetVec(context, argv[0], 1, argc, argv) : JS_UNDEFINED;
	}
	static JSValue JsGetScale(JSContext* context, JSValueConst, int argc, JSValueConst* argv)
	{
		return JsGetVec(context, 2, argc, argv);
	}
	static JSValue JsSetScale(JSContext* context, JSValueConst, int argc, JSValueConst* argv)
	{
		return argc > 0 ? JsSetVec(context, argv[0], 2, argc, argv) : JS_UNDEFINED;
	}

	static JSValue JsLog(JSContext* context, JSValueConst, int argc, JSValueConst* argv)
	{
		if (argc < 1)
			return JS_UNDEFINED;
		const char* text = JS_ToCString(context, argv[0]);
		HZ_INFO("[Script] {}", text ? text : "");
		if (text)
			JS_FreeCString(context, text);
		return JS_UNDEFINED;
	}

	static JSValue JsWarn(JSContext* context, JSValueConst, int argc, JSValueConst* argv)
	{
		if (argc < 1)
			return JS_UNDEFINED;
		const char* text = JS_ToCString(context, argv[0]);
		HZ_CORE_WARN("[Script] {}", text ? text : "");
		if (text)
			JS_FreeCString(context, text);
		return JS_UNDEFINED;
	}

	static JSValue JsKey(JSContext* context, JSValueConst, int argc, JSValueConst* argv)
	{
		int32_t key = 0;
		if (argc > 0)
			JS_ToInt32(context, &key, argv[0]);
		const bool pressed = Application::HasInstance() && Input::IsKeyPressed(key);
		return JS_NewBool(context, pressed);
	}

	static JSValue JsMouse(JSContext* context, JSValueConst, int argc, JSValueConst* argv)
	{
		int32_t button = 0;
		if (argc > 0)
			JS_ToInt32(context, &button, argv[0]);
		const bool pressed = Application::HasInstance() && Input::IsMouseButtonPressed(button);
		return JS_NewBool(context, pressed);
	}

	static JSValue JsMousePos(JSContext* context, JSValueConst, int, JSValueConst*)
	{
		JSValue object = JS_NewObject(context);
		float x = 0.0f, y = 0.0f;
		if (Application::HasInstance())
		{
			const auto position = Input::GetMousePosition();
			x = position.first;
			y = position.second;
		}
		JS_SetPropertyStr(context, object, "x", JS_NewFloat64(context, x));
		JS_SetPropertyStr(context, object, "y", JS_NewFloat64(context, y));
		return object;
	}

	static JSValue JsFindEntityByTag(JSContext* context, JSValueConst, int argc, JSValueConst* argv)
	{
		Scene* scene = CurrentScene();
		if (!scene || argc < 1)
			return JS_NULL;
		const char* tag = JS_ToCString(context, argv[0]);
		Entity entity = tag ? scene->TryGetEntityWithTag(tag) : Entity{};
		if (tag)
			JS_FreeCString(context, tag);
		return entity ? MakeID(context, entity.GetUUID()) : JS_NULL;
	}

	static JSValue JsCreateEntity(JSContext* context, JSValueConst, int argc, JSValueConst* argv)
	{
		Scene* scene = CurrentScene();
		if (!scene)
			return JS_NULL;
		std::string tag = "Entity";
		if (argc > 0)
		{
			const char* text = JS_ToCString(context, argv[0]);
			if (text)
			{
				tag = text;
				JS_FreeCString(context, text);
			}
		}
		Entity entity = scene->CreateEntity(tag);
		return MakeID(context, entity.GetUUID());
	}

	static JSValue JsDestroyEntity(JSContext* context, JSValueConst, int argc, JSValueConst* argv)
	{
		Scene* scene = CurrentScene();
		Entity entity = ResolveEntity(context, argc, argv);
		if (scene && entity)
			scene->DestroyEntity(entity);
		return JS_UNDEFINED;
	}

	static JSValue JsGetEntities(JSContext* context, JSValueConst, int, JSValueConst*)
	{
		JSValue array = JS_NewArray(context);
		Scene* scene = CurrentScene();
		if (!scene)
			return array;
		uint32_t index = 0;
		for (UUID id : scene->GetAllEntityUUIDs())
			JS_SetPropertyUint32(context, array, index++, MakeID(context, id));
		return array;
	}

	static JSValue JsIsEntityValid(JSContext* context, JSValueConst, int argc, JSValueConst* argv)
	{
		Entity entity = ResolveEntity(context, argc, argv);
		return JS_NewBool(context, (bool)entity);
	}

	static JSValue JsGetTag(JSContext* context, JSValueConst, int argc, JSValueConst* argv)
	{
		Entity entity = ResolveEntity(context, argc, argv);
		const char* tag = (entity && entity.HasComponent<TagComponent>())
			? entity.GetComponent<TagComponent>().Tag.c_str() : "";
		return JS_NewString(context, tag);
	}

	static JSValue JsSetTag(JSContext* context, JSValueConst, int argc, JSValueConst* argv)
	{
		if (argc < 1)
			return JS_UNDEFINED;
		Entity entity = ResolveEntity(context, argc, argv, 1);
		const char* tag = JS_ToCString(context, argv[0]);
		if (entity && entity.HasComponent<TagComponent>() && tag)
			entity.GetComponent<TagComponent>().Tag = tag;
		if (tag)
			JS_FreeCString(context, tag);
		return JS_UNDEFINED;
	}

	static JSValue JsHasComponent(JSContext* context, JSValueConst, int argc, JSValueConst* argv)
	{
		Entity entity = ResolveEntity(context, argc, argv);
		if (!entity || argc < 2)
			return JS_FALSE;
		const char* name = JS_ToCString(context, argv[1]);
		bool has = false;
		if (name)
		{
			const std::string type = name;
			has = (type == "Transform" && entity.HasComponent<TransformComponent>())
				|| (type == "Tag" && entity.HasComponent<TagComponent>())
				|| (type == "RigidBody2D" && entity.HasComponent<RigidBody2DComponent>())
				|| (type == "RigidBody" && entity.HasComponent<RigidBodyComponent>())
				|| (type == "Animation" && entity.HasComponent<AnimationComponent>())
				|| (type == "Audio" && entity.HasComponent<AudioComponent>())
				|| (type == "Camera" && entity.HasComponent<CameraComponent>())
				|| (type == "Text" && entity.HasComponent<TextComponent>())
				|| (type == "Script" && entity.HasComponent<ScriptComponent>());
			JS_FreeCString(context, name);
		}
		return JS_NewBool(context, has);
	}

	static JSValue JsGetParent(JSContext* context, JSValueConst, int argc, JSValueConst* argv)
	{
		Entity entity = ResolveEntity(context, argc, argv);
		if (!entity || !entity.HasComponent<HierarchyComponent>())
			return JS_NULL;
		const UUID parent = entity.GetComponent<HierarchyComponent>().Parent;
		return (uint64_t)parent == 0 ? JS_NULL : MakeID(context, parent);
	}

	static JSValue JsSetParent(JSContext* context, JSValueConst, int argc, JSValueConst* argv)
	{
		Scene* scene = CurrentScene();
		Entity child = ResolveEntity(context, argc, argv);
		if (!scene || !child)
			return JS_UNDEFINED;
		Entity parent{};
		if (argc > 1 && !JS_IsNull(argv[1]) && !JS_IsUndefined(argv[1]))
			parent = scene->GetEntityWithUUID(ParseUUID(context, argv[1]));
		scene->SetParent(child, parent);
		return JS_UNDEFINED;
	}

	static JSValue JsGetChildren(JSContext* context, JSValueConst, int argc, JSValueConst* argv)
	{
		JSValue array = JS_NewArray(context);
		Entity entity = ResolveEntity(context, argc, argv);
		if (!entity || !entity.HasComponent<HierarchyComponent>())
			return array;
		uint32_t index = 0;
		for (UUID id : entity.GetComponent<HierarchyComponent>().Children)
			JS_SetPropertyUint32(context, array, index++, MakeID(context, id));
		return array;
	}

	static bool ReadVec2(JSContext* context, JSValueConst object, glm::vec2& out)
	{
		JSValue x = JS_GetPropertyStr(context, object, "x");
		JSValue y = JS_GetPropertyStr(context, object, "y");
		double dx = 0.0, dy = 0.0;
		const bool ok = JS_ToFloat64(context, &dx, x) == 0 && JS_ToFloat64(context, &dy, y) == 0;
		JS_FreeValue(context, x);
		JS_FreeValue(context, y);
		if (!ok)
			return false;
		out = { (float)dx, (float)dy };
		return true;
	}

	static JSValue MakeVec2(JSContext* context, const glm::vec2& value)
	{
		JSValue object = JS_NewObject(context);
		JS_SetPropertyStr(context, object, "x", JS_NewFloat64(context, value.x));
		JS_SetPropertyStr(context, object, "y", JS_NewFloat64(context, value.y));
		return object;
	}

	static JSValue JsGetVelocity2D(JSContext* context, JSValueConst, int argc, JSValueConst* argv)
	{
		Entity entity = ResolveEntity(context, argc, argv);
		if (!entity || !entity.HasComponent<RigidBody2DComponent>())
			return MakeVec2(context, {});
		return MakeVec2(context, Physics2DScene::GetLinearVelocity(entity.GetComponent<RigidBody2DComponent>()));
	}

	static JSValue JsSetVelocity2D(JSContext* context, JSValueConst, int argc, JSValueConst* argv)
	{
		Entity entity = ResolveEntity(context, argc, argv, 1);
		glm::vec2 velocity{};
		if (entity && entity.HasComponent<RigidBody2DComponent>() && argc > 0 && ReadVec2(context, argv[0], velocity))
			Physics2DScene::SetLinearVelocity(entity.GetComponent<RigidBody2DComponent>(), velocity);
		return JS_UNDEFINED;
	}

	static JSValue JsApplyImpulse2D(JSContext* context, JSValueConst, int argc, JSValueConst* argv)
	{
		Entity entity = ResolveEntity(context, argc, argv, 1);
		glm::vec2 impulse{};
		if (entity && entity.HasComponent<RigidBody2DComponent>() && argc > 0 && ReadVec2(context, argv[0], impulse))
			Physics2DScene::ApplyLinearImpulse(entity.GetComponent<RigidBody2DComponent>(), impulse);
		return JS_UNDEFINED;
	}

	static JSValue JsGetGravityScale(JSContext* context, JSValueConst, int argc, JSValueConst* argv)
	{
		Entity entity = ResolveEntity(context, argc, argv);
		const float scale = (entity && entity.HasComponent<RigidBody2DComponent>())
			? entity.GetComponent<RigidBody2DComponent>().GravityScale : 1.0f;
		return JS_NewFloat64(context, scale);
	}

	static JSValue JsSetGravityScale(JSContext* context, JSValueConst, int argc, JSValueConst* argv)
	{
		Entity entity = ResolveEntity(context, argc, argv, 1);
		double scale = 1.0;
		if (entity && entity.HasComponent<RigidBody2DComponent>() && argc > 0 && JS_ToFloat64(context, &scale, argv[0]) == 0)
			Physics2DScene::SetGravityScale(entity.GetComponent<RigidBody2DComponent>(), (float)scale);
		return JS_UNDEFINED;
	}

	static JSValue JsAddForce3D(JSContext* context, JSValueConst, int argc, JSValueConst* argv)
	{
		Scene* scene = CurrentScene();
		Entity entity = ResolveEntity(context, argc, argv, 1);
		glm::vec3 force{};
		if (scene && entity && argc > 0 && ReadVec3(context, argv[0], force))
			PhysicsScene::AddForce(*scene, entity, force);
		return JS_UNDEFINED;
	}

	static JSValue JsAddImpulse3D(JSContext* context, JSValueConst, int argc, JSValueConst* argv)
	{
		Scene* scene = CurrentScene();
		Entity entity = ResolveEntity(context, argc, argv, 1);
		glm::vec3 impulse{};
		if (scene && entity && argc > 0 && ReadVec3(context, argv[0], impulse))
			PhysicsScene::AddImpulse(*scene, entity, impulse);
		return JS_UNDEFINED;
	}

	static JSValue JsGetVelocity3D(JSContext* context, JSValueConst, int argc, JSValueConst* argv)
	{
		Scene* scene = CurrentScene();
		Entity entity = ResolveEntity(context, argc, argv);
		if (!scene || !entity)
			return MakeVec3(context, {});
		return MakeVec3(context, PhysicsScene::GetLinearVelocity(*scene, entity));
	}

	static JSValue JsSetVelocity3D(JSContext* context, JSValueConst, int argc, JSValueConst* argv)
	{
		Scene* scene = CurrentScene();
		Entity entity = ResolveEntity(context, argc, argv, 1);
		glm::vec3 velocity{};
		if (scene && entity && argc > 0 && ReadVec3(context, argv[0], velocity))
			PhysicsScene::SetLinearVelocity(*scene, entity, velocity);
		return JS_UNDEFINED;
	}

	static JSValue JsGetAnimState(JSContext* context, JSValueConst, int argc, JSValueConst* argv)
	{
		Entity entity = ResolveEntity(context, argc, argv);
		const uint32_t state = (entity && entity.HasComponent<AnimationComponent>())
			? entity.GetComponent<AnimationComponent>().StateIndex : 0;
		return JS_NewUint32(context, state);
	}

	static JSValue JsSetAnimState(JSContext* context, JSValueConst, int argc, JSValueConst* argv)
	{
		Entity entity = ResolveEntity(context, argc, argv, 1);
		uint32_t state = 0;
		if (entity && entity.HasComponent<AnimationComponent>() && argc > 0 && JS_ToUint32(context, &state, argv[0]) == 0)
			entity.GetComponent<AnimationComponent>().StateIndex = state;
		return JS_UNDEFINED;
	}

	static JSValue JsGetAnimTime(JSContext* context, JSValueConst, int argc, JSValueConst* argv)
	{
		Entity entity = ResolveEntity(context, argc, argv);
		const float time = (entity && entity.HasComponent<AnimationComponent>())
			? entity.GetComponent<AnimationComponent>().AnimationTime : 0.0f;
		return JS_NewFloat64(context, time);
	}

	static JSValue JsSetAnimTime(JSContext* context, JSValueConst, int argc, JSValueConst* argv)
	{
		Entity entity = ResolveEntity(context, argc, argv, 1);
		double time = 0.0;
		if (entity && entity.HasComponent<AnimationComponent>() && argc > 0 && JS_ToFloat64(context, &time, argv[0]) == 0)
			entity.GetComponent<AnimationComponent>().AnimationTime = (float)time;
		return JS_UNDEFINED;
	}

	static JSValue JsGetAnimPlaying(JSContext* context, JSValueConst, int argc, JSValueConst* argv)
	{
		Entity entity = ResolveEntity(context, argc, argv);
		const bool playing = entity && entity.HasComponent<AnimationComponent>()
			&& entity.GetComponent<AnimationComponent>().IsAnimationPlaying;
		return JS_NewBool(context, playing);
	}

	static JSValue JsSetAnimPlaying(JSContext* context, JSValueConst, int argc, JSValueConst* argv)
	{
		Entity entity = ResolveEntity(context, argc, argv, 1);
		if (entity && entity.HasComponent<AnimationComponent>() && argc > 0)
			entity.GetComponent<AnimationComponent>().IsAnimationPlaying = JS_ToBool(context, argv[0]);
		return JS_UNDEFINED;
	}

	static JSValue JsGetAudioPlayOnAwake(JSContext* context, JSValueConst, int argc, JSValueConst* argv)
	{
		Entity entity = ResolveEntity(context, argc, argv);
		const bool play = entity && entity.HasComponent<AudioComponent>()
			&& entity.GetComponent<AudioComponent>().PlayOnAwake;
		return JS_NewBool(context, play);
	}

	static JSValue JsSetAudioPlayOnAwake(JSContext* context, JSValueConst, int argc, JSValueConst* argv)
	{
		Entity entity = ResolveEntity(context, argc, argv, 1);
		if (entity && entity.HasComponent<AudioComponent>() && argc > 0)
			entity.GetComponent<AudioComponent>().PlayOnAwake = JS_ToBool(context, argv[0]);
		return JS_UNDEFINED;
	}

	static JSValue JsGetAudioVolume(JSContext* context, JSValueConst, int argc, JSValueConst* argv)
	{
		Entity entity = ResolveEntity(context, argc, argv);
		const float volume = (entity && entity.HasComponent<AudioComponent>())
			? entity.GetComponent<AudioComponent>().Volume : 1.0f;
		return JS_NewFloat64(context, volume);
	}

	static JSValue JsSetAudioVolume(JSContext* context, JSValueConst, int argc, JSValueConst* argv)
	{
		Entity entity = ResolveEntity(context, argc, argv, 1);
		double volume = 1.0;
		if (entity && entity.HasComponent<AudioComponent>() && argc > 0 && JS_ToFloat64(context, &volume, argv[0]) == 0)
			entity.GetComponent<AudioComponent>().Volume = (float)volume;
		return JS_UNDEFINED;
	}

	static JSValue JsPlaySoundConfig(JSContext* context, JSValueConst, int argc, JSValueConst* argv)
	{
		if (argc < 1)
			return JS_NewUint32(context, 0);
		const AssetHandle handle = (uint64_t)ParseUUID(context, argv[0]);
		return JS_NewUint32(context, AudioEngine::Get().PlaySoundConfig(handle));
	}

	static JSValue JsPostEvent(JSContext* context, JSValueConst, int argc, JSValueConst* argv)
	{
		if (argc < 1)
			return JS_NewUint32(context, 0);
		const char* name = JS_ToCString(context, argv[0]);
		AssetHandle sound = 0;
		uint32_t playing = 0;
		if (name && AudioCommandRegistry::Get().TryGetSoundConfig(name, sound))
			playing = AudioEngine::Get().PlaySoundConfig(sound);
		if (name)
			JS_FreeCString(context, name);
		return JS_NewUint32(context, playing);
	}

	static JSValue JsInstantiatePrefab(JSContext* context, JSValueConst, int argc, JSValueConst* argv)
	{
		Scene* scene = CurrentScene();
		if (!scene || argc < 1)
			return JS_NULL;
		const AssetHandle handle = (uint64_t)ParseUUID(context, argv[0]);
		Ref<Prefab> prefab = AssetManager::GetAsset<Prefab>(handle);
		if (!prefab)
			return JS_NULL;

		glm::vec3 translation{}, rotation{}, scale{ 1.0f };
		const glm::vec3* translationPtr = nullptr;
		const glm::vec3* rotationPtr = nullptr;
		const glm::vec3* scalePtr = nullptr;
		if (argc > 1 && ReadVec3(context, argv[1], translation))
			translationPtr = &translation;
		if (argc > 2 && ReadVec3(context, argv[2], rotation))
			rotationPtr = &rotation;
		if (argc > 3 && ReadVec3(context, argv[3], scale))
			scalePtr = &scale;

		Entity instance{};
		if (argc > 4 && !JS_IsNull(argv[4]) && !JS_IsUndefined(argv[4]))
		{
			Entity parent = scene->GetEntityWithUUID(ParseUUID(context, argv[4]));
			instance = scene->InstantiateChild(prefab, parent, translationPtr, rotationPtr, scalePtr);
		}
		else
		{
			instance = scene->Instantiate(prefab, translationPtr, rotationPtr, scalePtr);
		}
		return instance ? MakeID(context, instance.GetUUID()) : JS_NULL;
	}

	static JSValue JsGetFov(JSContext* context, JSValueConst, int argc, JSValueConst* argv)
	{
		Entity entity = ResolveEntity(context, argc, argv);
		const float fov = (entity && entity.HasComponent<CameraComponent>())
			? entity.GetComponent<CameraComponent>().Camera.GetPerspectiveVerticalFOV() : 0.0f;
		return JS_NewFloat64(context, fov);
	}

	static JSValue JsSetFov(JSContext* context, JSValueConst, int argc, JSValueConst* argv)
	{
		Entity entity = ResolveEntity(context, argc, argv, 1);
		double fov = 0.0;
		if (entity && entity.HasComponent<CameraComponent>() && argc > 0 && JS_ToFloat64(context, &fov, argv[0]) == 0)
			entity.GetComponent<CameraComponent>().Camera.SetPerspectiveVerticalFOV((float)fov);
		return JS_UNDEFINED;
	}

	static JSValue JsGetText(JSContext* context, JSValueConst, int argc, JSValueConst* argv)
	{
		Entity entity = ResolveEntity(context, argc, argv);
		const char* text = (entity && entity.HasComponent<TextComponent>())
			? entity.GetComponent<TextComponent>().Text.c_str() : "";
		return JS_NewString(context, text);
	}

	static JSValue JsSetText(JSContext* context, JSValueConst, int argc, JSValueConst* argv)
	{
		if (argc < 1)
			return JS_UNDEFINED;
		Entity entity = ResolveEntity(context, argc, argv, 1);
		const char* text = JS_ToCString(context, argv[0]);
		if (entity && entity.HasComponent<TextComponent>() && text)
			entity.GetComponent<TextComponent>().Text = text;
		if (text)
			JS_FreeCString(context, text);
		return JS_UNDEFINED;
	}

	static JSValue JsGetTextColor(JSContext* context, JSValueConst, int argc, JSValueConst* argv)
	{
		Entity entity = ResolveEntity(context, argc, argv);
		glm::vec4 color{ 1.0f };
		if (entity && entity.HasComponent<TextComponent>())
			color = entity.GetComponent<TextComponent>().Color;
		JSValue object = JS_NewObject(context);
		JS_SetPropertyStr(context, object, "x", JS_NewFloat64(context, color.x));
		JS_SetPropertyStr(context, object, "y", JS_NewFloat64(context, color.y));
		JS_SetPropertyStr(context, object, "z", JS_NewFloat64(context, color.z));
		JS_SetPropertyStr(context, object, "w", JS_NewFloat64(context, color.w));
		return object;
	}

	static JSValue JsSetTextColor(JSContext* context, JSValueConst, int argc, JSValueConst* argv)
	{
		Entity entity = ResolveEntity(context, argc, argv, 1);
		if (!entity || !entity.HasComponent<TextComponent>() || argc < 1)
			return JS_UNDEFINED;
		JSValue x = JS_GetPropertyStr(context, argv[0], "x");
		JSValue y = JS_GetPropertyStr(context, argv[0], "y");
		JSValue z = JS_GetPropertyStr(context, argv[0], "z");
		JSValue w = JS_GetPropertyStr(context, argv[0], "w");
		double dx = 1, dy = 1, dz = 1, dw = 1;
		JS_ToFloat64(context, &dx, x);
		JS_ToFloat64(context, &dy, y);
		JS_ToFloat64(context, &dz, z);
		JS_ToFloat64(context, &dw, w);
		JS_FreeValue(context, x);
		JS_FreeValue(context, y);
		JS_FreeValue(context, z);
		JS_FreeValue(context, w);
		entity.GetComponent<TextComponent>().Color = { (float)dx, (float)dy, (float)dz, (float)dw };
		return JS_UNDEFINED;
	}

	static JSValue JsGetTextOffset(JSContext* context, JSValueConst, int argc, JSValueConst* argv)
	{
		Entity entity = ResolveEntity(context, argc, argv);
		const float offset = (entity && entity.HasComponent<TextComponent>())
			? entity.GetComponent<TextComponent>().OffsetY : 0.0f;
		return JS_NewFloat64(context, offset);
	}

	static JSValue JsSetTextOffset(JSContext* context, JSValueConst, int argc, JSValueConst* argv)
	{
		Entity entity = ResolveEntity(context, argc, argv, 1);
		double offset = 0.0;
		if (entity && entity.HasComponent<TextComponent>() && argc > 0 && JS_ToFloat64(context, &offset, argv[0]) == 0)
			entity.GetComponent<TextComponent>().OffsetY = (float)offset;
		return JS_UNDEFINED;
	}

	static JSValue JsHudSetLine(JSContext* context, JSValueConst, int argc, JSValueConst* argv)
	{
		if (argc < 2)
			return JS_UNDEFINED;
		int32_t index = 0;
		JS_ToInt32(context, &index, argv[0]);
		const char* text = JS_ToCString(context, argv[1]);
		if (index >= 0)
			RuntimeHUD::SetLine((size_t)index, text ? text : "");
		if (text)
			JS_FreeCString(context, text);
		return JS_UNDEFINED;
	}

	static JSValue JsHudClear(JSContext*, JSValueConst, int, JSValueConst*)
	{
		RuntimeHUD::Clear();
		return JS_UNDEFINED;
	}

	static JSValue JsWorldLabelSet(JSContext* context, JSValueConst, int argc, JSValueConst* argv)
	{
		if (argc < 3)
			return JS_UNDEFINED;
		int32_t index = 0;
		JS_ToInt32(context, &index, argv[0]);
		glm::vec3 position{};
		ReadVec3(context, argv[1], position);
		const char* text = JS_ToCString(context, argv[2]);
		if (index >= 0)
			RuntimeHUD::SetWorldLabel((size_t)index, position, text ? text : "");
		if (text)
			JS_FreeCString(context, text);
		return JS_UNDEFINED;
	}

	static JSValue JsWorldLabelClear(JSContext*, JSValueConst, int, JSValueConst*)
	{
		RuntimeHUD::ClearWorldLabels();
		return JS_UNDEFINED;
	}

	static JSValue JsGetTimeScale(JSContext* context, JSValueConst, int, JSValueConst*)
	{
		return JS_NewFloat64(context, Time::GetTimeScale());
	}

	static JSValue JsSetTimeScale(JSContext* context, JSValueConst, int argc, JSValueConst* argv)
	{
		double scale = 1.0;
		if (argc > 0 && JS_ToFloat64(context, &scale, argv[0]) == 0)
			Time::SetTimeScale((float)scale);
		return JS_UNDEFINED;
	}

	static void ReadFieldDefault(JSContext* context, JSValueConst value, DataType type, Buffer& out)
	{
		out.Allocate(DataTypeSize(type));
		out.ZeroInitialize();
		double number = 0.0;
		if (type == DataType::Float && JS_ToFloat64(context, &number, value) == 0)
		{
			const float stored = (float)number;
			out.Write(&stored, sizeof(float));
		}
		else if (type == DataType::Int && JS_ToFloat64(context, &number, value) == 0)
		{
			const int32_t stored = (int32_t)number;
			out.Write(&stored, sizeof(int32_t));
		}
		else if (type == DataType::Bool)
		{
			const uint32_t stored = JS_ToBool(context, value) ? 1u : 0u;
			out.Write(&stored, sizeof(uint32_t));
		}
		else if (type == DataType::Entity || type == DataType::Prefab)
		{
			const UUID stored = ParseUUID(context, value);
			out.Write(&stored, sizeof(UUID));
		}
	}

	static JSValue JsRegister(JSContext* context, JSValueConst, int argc, JSValueConst* argv)
	{
		if (argc < 2)
			return JS_UNDEFINED;

		auto* engine = static_cast<ScriptEngine*>(JS_GetContextOpaque(context));
		if (!engine || !ScriptHostAccess::Get(*engine))
			return JS_UNDEFINED;

		const char* nameText = JS_ToCString(context, argv[0]);
		if (!nameText)
			return JS_UNDEFINED;
		const std::string fullName = nameText;
		JS_FreeCString(context, nameText);

		if (!JS_IsConstructor(context, argv[1]))
		{
			HZ_CORE_ERROR("[Scripting] {} is not a constructor", fullName);
			return JS_UNDEFINED;
		}

		const UUID scriptID = engine->GetScriptIDByFullName(fullName);
		auto& metadata = ScriptHostAccess::Metadata(*engine)[scriptID];
		metadata.FullName = fullName;
		metadata.Fields.clear();

		if (argc > 2 && JS_IsArray(argv[2]))
		{
			JSValue lengthValue = JS_GetPropertyStr(context, argv[2], "length");
			int32_t length = 0;
			JS_ToInt32(context, &length, lengthValue);
			JS_FreeValue(context, lengthValue);

			for (int32_t i = 0; i < length; ++i)
			{
				JSValue item = JS_GetPropertyUint32(context, argv[2], (uint32_t)i);
				JSValue name = JS_GetPropertyStr(context, item, "name");
				JSValue type = JS_GetPropertyStr(context, item, "type");
				JSValue defaultValue = JS_GetPropertyStr(context, item, "default");
				const char* fieldNameText = JS_ToCString(context, name);
				const char* typeText = JS_ToCString(context, type);
				if (fieldNameText && typeText)
				{
					const std::string fieldName = fieldNameText;
					const uint32_t fieldID = Hash::GenerateFNVHash(fullName + "." + fieldName);
					FieldMetadata& field = metadata.Fields[fieldID];
					field.Name = fieldName;
					field.Type = DataTypeFromString(typeText);
					ReadFieldDefault(context, defaultValue, field.Type, field.DefaultValue);
				}
				if (fieldNameText)
					JS_FreeCString(context, fieldNameText);
				if (typeText)
					JS_FreeCString(context, typeText);
				JS_FreeValue(context, name);
				JS_FreeValue(context, type);
				JS_FreeValue(context, defaultValue);
				JS_FreeValue(context, item);
			}
		}

		auto* host = ScriptHostAccess::Get(*engine);
		auto existing = host->Constructors.find(scriptID);
		if (existing != host->Constructors.end())
			JS_FreeValue(context, existing->second);
		host->Constructors[scriptID] = JS_DupValue(context, argv[1]);
		HZ_CORE_INFO("[Scripting] Registered {}", fullName);
		return JS_UNDEFINED;
	}

	static const char* kPrelude = R"JS(
var Hazel = {
  Entity: class Entity {},
  Log: {
    Info: function(message) { Hazel._log(String(message)); },
    Warn: function(message) { Hazel._warn(String(message)); }
  },
  Input: {
    IsKeyPressed: function(key) { return Hazel._key(key); },
    IsMouseButtonPressed: function(button) { return Hazel._mouse(button); },
    GetMousePosition: function() { return Hazel._mousePos(); }
  },
  KeyCode: { A: 65, D: 68, S: 83, W: 87, F: 70, N: 78, Space: 32, Escape: 256, Left: 263, Right: 262, Up: 265, Down: 264, Shift: 340 },
  MouseButton: { Left: 0, Right: 1, Middle: 2 },
  Time: {
    GetTimeScale: function() { return Hazel._getTimeScale(); },
    SetTimeScale: function(scale) { Hazel._setTimeScale(scale); }
  },
  Audio: {
    PlaySoundConfig: function(handle) { return Hazel._playSoundConfig(String(handle)); },
    PostEvent: function(name) { return Hazel._postEvent(String(name)); }
  },
  RuntimeHUD: {
    SetLine: function(index, text) { Hazel._hudSetLine(index, String(text)); },
    Clear: function() { Hazel._hudClear(); }
  },
  RuntimeWorldLabel: {
    Set: function(index, position, text) { Hazel._worldLabelSet(index, position, String(text)); },
    Clear: function() { Hazel._worldLabelClear(); }
  },
  Scene: {
    FindEntityByTag: function(tag) { return Hazel.wrap(Hazel._findEntityByTag(String(tag))); },
    CreateEntity: function(tag) { return Hazel.wrap(Hazel._createEntity(tag === undefined ? "Entity" : String(tag))); },
    DestroyEntity: function(entity) { if (entity) Hazel._destroyEntity(entity._id || entity.ID); },
    GetEntities: function() { return Hazel._getEntities().map(Hazel.wrap); },
    InstantiatePrefab: function(handle, translation, rotation, scale, parent) {
      var parentID = parent ? (parent._id || parent.ID) : null;
      return Hazel.wrap(Hazel._instantiatePrefab(String(handle), translation, rotation, scale, parentID));
    }
  },
  wrap: function(id) {
    if (id === undefined || id === null || id === 0 || id === "0") return null;
    var entity = Object.create(Hazel.Entity.prototype);
    entity._id = String(id);
    return entity;
  },
  register: function(name, ctor, fields) { Hazel._register(name, ctor, fields || []); }
};
function hazelID(entity) { return entity._id !== undefined ? entity._id : Hazel._id(); }
Object.defineProperty(Hazel.Entity.prototype, "ID", { get: function() { return this._id !== undefined ? this._id : Hazel._id(); } });
Object.defineProperty(Hazel.Entity.prototype, "Tag", {
  get: function() { return Hazel._getTag(hazelID(this)); },
  set: function(value) { Hazel._setTag(String(value), hazelID(this)); }
});
Object.defineProperty(Hazel.Entity.prototype, "Translation", {
  get: function() { return Hazel._getTranslation(hazelID(this)); },
  set: function(value) { Hazel._setTranslation(value, hazelID(this)); }
});
Object.defineProperty(Hazel.Entity.prototype, "Rotation", {
  get: function() { return Hazel._getRotation(hazelID(this)); },
  set: function(value) { Hazel._setRotation(value, hazelID(this)); }
});
Object.defineProperty(Hazel.Entity.prototype, "Scale", {
  get: function() { return Hazel._getScale(hazelID(this)); },
  set: function(value) { Hazel._setScale(value, hazelID(this)); }
});
Object.defineProperty(Hazel.Entity.prototype, "Parent", {
  get: function() { return Hazel.wrap(Hazel._getParent(hazelID(this))); },
  set: function(value) { Hazel._setParent(hazelID(this), value ? (value._id || value.ID) : null); }
});
Object.defineProperty(Hazel.Entity.prototype, "Children", {
  get: function() { return Hazel._getChildren(hazelID(this)).map(Hazel.wrap); }
});
Hazel.Entity.prototype.HasComponent = function(name) { return Hazel._hasComponent(hazelID(this), String(name)); };
Hazel.Entity.prototype.FindEntityByTag = function(tag) { return Hazel.Scene.FindEntityByTag(tag); };
Hazel.Entity.prototype.Destroy = function() { Hazel._destroyEntity(hazelID(this)); };
Hazel.Entity.prototype.GetRigidBody2D = function() {
  if (!this.HasComponent("RigidBody2D")) return null;
  var id = hazelID(this);
  return {
    GetLinearVelocity: function() { return Hazel._getVelocity2D(id); },
    SetLinearVelocity: function(value) { Hazel._setVelocity2D(value, id); },
    ApplyLinearImpulse: function(impulse) { Hazel._applyImpulse2D(impulse, id); },
    GetGravityScale: function() { return Hazel._getGravityScale(id); },
    SetGravityScale: function(scale) { Hazel._setGravityScale(scale, id); }
  };
};
Hazel.Entity.prototype.GetRigidBody = function() {
  if (!this.HasComponent("RigidBody")) return null;
  var id = hazelID(this);
  return {
    AddForce: function(force) { Hazel._addForce3D(force, id); },
    AddImpulse: function(impulse) { Hazel._addImpulse3D(impulse, id); },
    GetLinearVelocity: function() { return Hazel._getVelocity3D(id); },
    SetLinearVelocity: function(value) { Hazel._setVelocity3D(value, id); }
  };
};
Hazel.Entity.prototype.GetAnimation = function() {
  if (!this.HasComponent("Animation")) return null;
  var id = hazelID(this);
  return {
    GetStateIndex: function() { return Hazel._getAnimState(id); },
    SetStateIndex: function(value) { Hazel._setAnimState(value, id); },
    GetAnimationTime: function() { return Hazel._getAnimTime(id); },
    SetAnimationTime: function(value) { Hazel._setAnimTime(value, id); },
    GetIsAnimationPlaying: function() { return Hazel._getAnimPlaying(id); },
    SetIsAnimationPlaying: function(value) { Hazel._setAnimPlaying(value, id); }
  };
};
Hazel.Entity.prototype.GetAudio = function() {
  if (!this.HasComponent("Audio")) return null;
  var id = hazelID(this);
  return {
    GetPlayOnAwake: function() { return Hazel._getAudioPlayOnAwake(id); },
    SetPlayOnAwake: function(value) { Hazel._setAudioPlayOnAwake(value, id); },
    GetVolume: function() { return Hazel._getAudioVolume(id); },
    SetVolume: function(value) { Hazel._setAudioVolume(value, id); }
  };
};
Hazel.Entity.prototype.GetCamera = function() {
  if (!this.HasComponent("Camera")) return null;
  var id = hazelID(this);
  return {
    GetVerticalFOV: function() { return Hazel._getFov(id); },
    SetVerticalFOV: function(value) { Hazel._setFov(value, id); }
  };
};
Hazel.Entity.prototype.GetText = function() {
  if (!this.HasComponent("Text")) return null;
  var id = hazelID(this);
  return {
    GetText: function() { return Hazel._getText(id); },
    SetText: function(value) { Hazel._setText(String(value), id); },
    GetColor: function() { return Hazel._getTextColor(id); },
    SetColor: function(value) { Hazel._setTextColor(value, id); },
    GetOffsetY: function() { return Hazel._getTextOffset(id); },
    SetOffsetY: function(value) { Hazel._setTextOffset(value, id); }
  };
};
)JS";

	static void InstallBindings(ScriptEngine& engine)
	{
		JSContext* context = ScriptHostAccess::Get(engine)->Context;
		JS_SetContextOpaque(context, &engine);
		JSValue global = JS_GetGlobalObject(context);
		auto bind = [&](const char* name, JSCFunction* function, int args) {
			JS_SetPropertyStr(context, global, name, JS_NewCFunction(context, function, name, args));
		};
		bind("Hazel_register_pending", JsRegister, 3);
		JS_FreeValue(context, global);

		if (!EvalSource(context, "hazel-prelude.js", kPrelude))
			return;

		global = JS_GetGlobalObject(context);
		JSValue hazel = JS_GetPropertyStr(context, global, "Hazel");
		JS_SetPropertyStr(context, hazel, "_id", JS_NewCFunction(context, JsId, "_id", 0));
		JS_SetPropertyStr(context, hazel, "_getTranslation", JS_NewCFunction(context, JsGetTranslation, "_getTranslation", 1));
		JS_SetPropertyStr(context, hazel, "_setTranslation", JS_NewCFunction(context, JsSetTranslation, "_setTranslation", 2));
		JS_SetPropertyStr(context, hazel, "_getRotation", JS_NewCFunction(context, JsGetRotation, "_getRotation", 1));
		JS_SetPropertyStr(context, hazel, "_setRotation", JS_NewCFunction(context, JsSetRotation, "_setRotation", 2));
		JS_SetPropertyStr(context, hazel, "_getScale", JS_NewCFunction(context, JsGetScale, "_getScale", 1));
		JS_SetPropertyStr(context, hazel, "_setScale", JS_NewCFunction(context, JsSetScale, "_setScale", 2));
		JS_SetPropertyStr(context, hazel, "_log", JS_NewCFunction(context, JsLog, "_log", 1));
		JS_SetPropertyStr(context, hazel, "_warn", JS_NewCFunction(context, JsWarn, "_warn", 1));
		JS_SetPropertyStr(context, hazel, "_key", JS_NewCFunction(context, JsKey, "_key", 1));
		JS_SetPropertyStr(context, hazel, "_mouse", JS_NewCFunction(context, JsMouse, "_mouse", 1));
		JS_SetPropertyStr(context, hazel, "_mousePos", JS_NewCFunction(context, JsMousePos, "_mousePos", 0));
		JS_SetPropertyStr(context, hazel, "_findEntityByTag", JS_NewCFunction(context, JsFindEntityByTag, "_findEntityByTag", 1));
		JS_SetPropertyStr(context, hazel, "_createEntity", JS_NewCFunction(context, JsCreateEntity, "_createEntity", 1));
		JS_SetPropertyStr(context, hazel, "_destroyEntity", JS_NewCFunction(context, JsDestroyEntity, "_destroyEntity", 1));
		JS_SetPropertyStr(context, hazel, "_getEntities", JS_NewCFunction(context, JsGetEntities, "_getEntities", 0));
		JS_SetPropertyStr(context, hazel, "_isEntityValid", JS_NewCFunction(context, JsIsEntityValid, "_isEntityValid", 1));
		JS_SetPropertyStr(context, hazel, "_getTag", JS_NewCFunction(context, JsGetTag, "_getTag", 1));
		JS_SetPropertyStr(context, hazel, "_setTag", JS_NewCFunction(context, JsSetTag, "_setTag", 2));
		JS_SetPropertyStr(context, hazel, "_hasComponent", JS_NewCFunction(context, JsHasComponent, "_hasComponent", 2));
		JS_SetPropertyStr(context, hazel, "_getParent", JS_NewCFunction(context, JsGetParent, "_getParent", 1));
		JS_SetPropertyStr(context, hazel, "_setParent", JS_NewCFunction(context, JsSetParent, "_setParent", 2));
		JS_SetPropertyStr(context, hazel, "_getChildren", JS_NewCFunction(context, JsGetChildren, "_getChildren", 1));
		JS_SetPropertyStr(context, hazel, "_getVelocity2D", JS_NewCFunction(context, JsGetVelocity2D, "_getVelocity2D", 1));
		JS_SetPropertyStr(context, hazel, "_setVelocity2D", JS_NewCFunction(context, JsSetVelocity2D, "_setVelocity2D", 2));
		JS_SetPropertyStr(context, hazel, "_applyImpulse2D", JS_NewCFunction(context, JsApplyImpulse2D, "_applyImpulse2D", 2));
		JS_SetPropertyStr(context, hazel, "_getGravityScale", JS_NewCFunction(context, JsGetGravityScale, "_getGravityScale", 1));
		JS_SetPropertyStr(context, hazel, "_setGravityScale", JS_NewCFunction(context, JsSetGravityScale, "_setGravityScale", 2));
		JS_SetPropertyStr(context, hazel, "_addForce3D", JS_NewCFunction(context, JsAddForce3D, "_addForce3D", 2));
		JS_SetPropertyStr(context, hazel, "_addImpulse3D", JS_NewCFunction(context, JsAddImpulse3D, "_addImpulse3D", 2));
		JS_SetPropertyStr(context, hazel, "_getVelocity3D", JS_NewCFunction(context, JsGetVelocity3D, "_getVelocity3D", 1));
		JS_SetPropertyStr(context, hazel, "_setVelocity3D", JS_NewCFunction(context, JsSetVelocity3D, "_setVelocity3D", 2));
		JS_SetPropertyStr(context, hazel, "_getAnimState", JS_NewCFunction(context, JsGetAnimState, "_getAnimState", 1));
		JS_SetPropertyStr(context, hazel, "_setAnimState", JS_NewCFunction(context, JsSetAnimState, "_setAnimState", 2));
		JS_SetPropertyStr(context, hazel, "_getAnimTime", JS_NewCFunction(context, JsGetAnimTime, "_getAnimTime", 1));
		JS_SetPropertyStr(context, hazel, "_setAnimTime", JS_NewCFunction(context, JsSetAnimTime, "_setAnimTime", 2));
		JS_SetPropertyStr(context, hazel, "_getAnimPlaying", JS_NewCFunction(context, JsGetAnimPlaying, "_getAnimPlaying", 1));
		JS_SetPropertyStr(context, hazel, "_setAnimPlaying", JS_NewCFunction(context, JsSetAnimPlaying, "_setAnimPlaying", 2));
		JS_SetPropertyStr(context, hazel, "_getAudioPlayOnAwake", JS_NewCFunction(context, JsGetAudioPlayOnAwake, "_getAudioPlayOnAwake", 1));
		JS_SetPropertyStr(context, hazel, "_setAudioPlayOnAwake", JS_NewCFunction(context, JsSetAudioPlayOnAwake, "_setAudioPlayOnAwake", 2));
		JS_SetPropertyStr(context, hazel, "_getAudioVolume", JS_NewCFunction(context, JsGetAudioVolume, "_getAudioVolume", 1));
		JS_SetPropertyStr(context, hazel, "_setAudioVolume", JS_NewCFunction(context, JsSetAudioVolume, "_setAudioVolume", 2));
		JS_SetPropertyStr(context, hazel, "_playSoundConfig", JS_NewCFunction(context, JsPlaySoundConfig, "_playSoundConfig", 1));
		JS_SetPropertyStr(context, hazel, "_postEvent", JS_NewCFunction(context, JsPostEvent, "_postEvent", 1));
		JS_SetPropertyStr(context, hazel, "_instantiatePrefab", JS_NewCFunction(context, JsInstantiatePrefab, "_instantiatePrefab", 5));
		JS_SetPropertyStr(context, hazel, "_getFov", JS_NewCFunction(context, JsGetFov, "_getFov", 1));
		JS_SetPropertyStr(context, hazel, "_setFov", JS_NewCFunction(context, JsSetFov, "_setFov", 2));
		JS_SetPropertyStr(context, hazel, "_getText", JS_NewCFunction(context, JsGetText, "_getText", 1));
		JS_SetPropertyStr(context, hazel, "_setText", JS_NewCFunction(context, JsSetText, "_setText", 2));
		JS_SetPropertyStr(context, hazel, "_getTextColor", JS_NewCFunction(context, JsGetTextColor, "_getTextColor", 1));
		JS_SetPropertyStr(context, hazel, "_setTextColor", JS_NewCFunction(context, JsSetTextColor, "_setTextColor", 2));
		JS_SetPropertyStr(context, hazel, "_getTextOffset", JS_NewCFunction(context, JsGetTextOffset, "_getTextOffset", 1));
		JS_SetPropertyStr(context, hazel, "_setTextOffset", JS_NewCFunction(context, JsSetTextOffset, "_setTextOffset", 2));
		JS_SetPropertyStr(context, hazel, "_hudSetLine", JS_NewCFunction(context, JsHudSetLine, "_hudSetLine", 2));
		JS_SetPropertyStr(context, hazel, "_hudClear", JS_NewCFunction(context, JsHudClear, "_hudClear", 0));
		JS_SetPropertyStr(context, hazel, "_worldLabelSet", JS_NewCFunction(context, JsWorldLabelSet, "_worldLabelSet", 3));
		JS_SetPropertyStr(context, hazel, "_worldLabelClear", JS_NewCFunction(context, JsWorldLabelClear, "_worldLabelClear", 0));
		JS_SetPropertyStr(context, hazel, "_getTimeScale", JS_NewCFunction(context, JsGetTimeScale, "_getTimeScale", 0));
		JS_SetPropertyStr(context, hazel, "_setTimeScale", JS_NewCFunction(context, JsSetTimeScale, "_setTimeScale", 1));
		JS_SetPropertyStr(context, hazel, "_register", JS_NewCFunction(context, JsRegister, "_register", 3));
		JS_FreeValue(context, hazel);
		JS_FreeValue(context, global);
	}

	static void ApplyFields(JSContext* context, JSValue object, ScriptStorage& storage, UUID entityID)
	{
		if (!storage.EntityStorage.contains(entityID))
			return;
		for (auto& [fieldID, field] : storage.EntityStorage.at(entityID).Fields)
		{
			JSValue value = JS_UNDEFINED;
			switch (field.GetType())
			{
			case DataType::Float:
				value = JS_NewFloat64(context, field.GetValue<float>());
				break;
			case DataType::Int:
				value = JS_NewInt32(context, field.GetValue<int32_t>());
				break;
			case DataType::Bool:
				value = JS_NewBool(context, field.GetValue<uint32_t>() != 0);
				break;
			case DataType::Entity:
			case DataType::Prefab:
				value = MakeID(context, field.GetValue<UUID>());
				break;
			default:
				continue;
			}
			JS_SetPropertyStr(context, object, std::string(field.GetName()).c_str(), value);
		}
	}

	static void CallMethod(JSContext* context, JsHandle* handle, const char* method, int argc, JSValueConst* argv)
	{
		if (!handle)
			return;
		s_CurrentEntity = handle->EntityID;
		JSValue function = JS_GetPropertyStr(context, handle->Object, method);
		if (JS_IsUndefined(function) || JS_IsException(function) || !JS_IsFunction(context, function))
		{
			JS_FreeValue(context, function);
			return;
		}
		JSValue result = JS_Call(context, function, handle->Object, argc, argv);
		JS_FreeValue(context, function);
		if (JS_IsException(result))
			DumpException(context);
		JS_FreeValue(context, result);
	}

#endif

	void ScriptObject::Invoke(std::string_view methodName)
	{
#if HZ_SCRIPTING
		auto* handle = static_cast<JsHandle*>(m_Handle);
		auto* host = ScriptHostAccess::Get(ScriptEngine::GetMutable());
		if (!handle || !host || !host->Context)
			return;
		const std::string name(methodName);
		CallMethod(host->Context, handle, name.c_str(), 0, nullptr);
#else
		(void)methodName;
#endif
	}

	void ScriptObject::Invoke(std::string_view methodName, float argument)
	{
#if HZ_SCRIPTING
		auto* handle = static_cast<JsHandle*>(m_Handle);
		auto* host = ScriptHostAccess::Get(ScriptEngine::GetMutable());
		if (!handle || !host || !host->Context)
			return;
		JSValue arg = JS_NewFloat64(host->Context, argument);
		const std::string name(methodName);
		CallMethod(host->Context, handle, name.c_str(), 1, &arg);
		JS_FreeValue(host->Context, arg);
#else
		(void)methodName;
		(void)argument;
#endif
	}

	ScriptEngine& ScriptEngine::GetMutable()
	{
		static ScriptEngine engine;
		return engine;
	}

	void ScriptEngine::InitializeHost()
	{
#if HZ_SCRIPTING
		if (m_Host && m_Host->Runtime)
			return;
		m_Host = new Host();
		m_Host->Runtime = JS_NewRuntime();
		m_Host->Context = JS_NewContext(m_Host->Runtime);
		InstallBindings(*this);
		HZ_CORE_INFO("[Scripting] QuickJS host initialized");
#endif
	}

	void ScriptEngine::ShutdownHost()
	{
		Shutdown();
#if HZ_SCRIPTING
		if (m_Host)
		{
			if (m_Host->Context)
				JS_FreeContext(m_Host->Context);
			if (m_Host->Runtime)
			{
				JS_RunGC(m_Host->Runtime);
				JS_FreeRuntime(m_Host->Runtime);
			}
			delete m_Host;
			m_Host = nullptr;
		}
#endif
	}

	void ScriptEngine::Initialize(const Ref<Project>&)
	{
		InitializeHost();
	}

	void ScriptEngine::ReleaseHandle(void* handle)
	{
#if HZ_SCRIPTING
		auto* jsHandle = static_cast<JsHandle*>(handle);
		if (jsHandle && m_Host && m_Host->Context)
			JS_FreeValue(m_Host->Context, jsHandle->Object);
		delete jsHandle;
#else
		(void)handle;
#endif
	}

	void ScriptEngine::ClearScripts()
	{
#if HZ_SCRIPTING
		if (m_Host && m_Host->Context)
		{
			for (auto& [id, constructor] : m_Host->Constructors)
				JS_FreeValue(m_Host->Context, constructor);
			m_Host->Constructors.clear();
		}
#endif
		m_ScriptMetadata.clear();
	}

	void ScriptEngine::Shutdown()
	{
		ClearScripts();
		m_CurrentScene = nullptr;
	}

	bool ScriptEngine::LoadScriptSource(const std::string& filename, const std::string& source)
	{
#if HZ_SCRIPTING
		InitializeHost();
		if (!m_Host || !m_Host->Context)
			return false;
		return EvalSource(m_Host->Context, filename, source);
#else
		(void)filename;
		(void)source;
		return false;
#endif
	}

	void ScriptEngine::LoadProjectScripts()
	{
#if HZ_SCRIPTING
		InitializeHost();
		if (m_Host && m_Host->Runtime)
		{
			ClearScripts();
			if (m_Host->Context)
				JS_FreeContext(m_Host->Context);
			m_Host->Context = JS_NewContext(m_Host->Runtime);
			InstallBindings(*this);
		}
		if (!Project::GetActive())
			return;

		const auto directory = Project::GetActive()->GetScriptModulePath();
		std::error_code ec;
		if (!std::filesystem::exists(directory, ec))
		{
			HZ_CORE_WARN("[Scripting] Script directory not found: {}", directory.string());
			return;
		}

		for (const auto& entry : std::filesystem::directory_iterator(directory, ec))
		{
			if (ec || !entry.is_regular_file() || entry.path().extension() != ".js")
				continue;
			std::ifstream stream(entry.path());
			std::stringstream buffer;
			buffer << stream.rdbuf();
			HZ_CORE_INFO("[Scripting] Loading {}", entry.path().filename().string());
			LoadScriptSource(entry.path().filename().string(), buffer.str());
		}
#endif
	}

	bool ScriptEngine::IsValidScript(UUID scriptID) const
	{
		return m_ScriptMetadata.contains(scriptID);
	}

	UUID ScriptEngine::GetScriptIDByFullName(const std::string& fullName) const
	{
		return UUID(static_cast<uint64_t>(Hash::GenerateFNVHash(fullName)));
	}

	const ScriptMetadata* ScriptEngine::GetScriptMetadata(UUID scriptID) const
	{
		auto it = m_ScriptMetadata.find(scriptID);
		return it == m_ScriptMetadata.end() ? nullptr : &it->second;
	}

	ScriptObject ScriptEngine::Instantiate(UUID entityUUID, ScriptStorage& storage, uint64_t scriptEntityID)
	{
		ScriptObject object;
#if HZ_SCRIPTING
		if (!m_Host || !m_Host->Context || !storage.EntityStorage.contains(entityUUID))
			return object;
		const UUID scriptID = storage.EntityStorage.at(entityUUID).ScriptID;
		auto constructor = m_Host->Constructors.find(scriptID);
		if (constructor == m_Host->Constructors.end())
			return object;

		s_CurrentEntity = scriptEntityID;
		JSValue instance = JS_CallConstructor(m_Host->Context, constructor->second, 0, nullptr);
		if (JS_IsException(instance))
		{
			DumpException(m_Host->Context);
			JS_FreeValue(m_Host->Context, instance);
			return object;
		}

		JS_SetPropertyStr(m_Host->Context, instance, "_id", MakeID(m_Host->Context, UUID(scriptEntityID)));
		ApplyFields(m_Host->Context, instance, storage, entityUUID);
		auto* handle = new JsHandle();
		handle->EntityID = scriptEntityID;
		handle->Object = instance;
		object.m_Handle = handle;
#else
		(void)entityUUID;
		(void)storage;
		(void)scriptEntityID;
#endif
		return object;
	}

	void ScriptEngine::DestroyInstance(UUID entityUUID, ScriptStorage&)
	{
		if (!m_CurrentScene)
			return;
		Entity entity = m_CurrentScene->GetEntityWithUUID(entityUUID);
		if (!entity || !entity.HasComponent<ScriptComponent>())
			return;
		auto& instance = entity.GetComponent<ScriptComponent>().Instance;
		ReleaseHandle(instance.m_Handle);
		instance.m_Handle = nullptr;
	}

}
