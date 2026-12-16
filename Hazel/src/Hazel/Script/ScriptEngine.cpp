#include "hzpch.h"
#include "ScriptEngine.h"

#include "Hazel/Core/Application.h"
#include "Hazel/Core/Hash.h"
#include "Hazel/Core/Input.h"
#include "Hazel/Core/Log.h"
#include "Hazel/Project/Project.h"
#include "Hazel/Scene/Components.h"
#include "Hazel/Scene/Entity.h"
#include "Hazel/Scene/Scene.h"

#include <fstream>
#include <sstream>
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

	static Entity CurrentEntity()
	{
		Scene* scene = ScriptEngine::GetMutable().GetCurrentScene().get();
		if (!scene)
			return {};
		return scene->GetEntityWithUUID(s_CurrentEntity);
	}

	static JSValue JsId(JSContext* context, JSValueConst, int, JSValueConst*)
	{
		return JS_NewFloat64(context, (double)s_CurrentEntity);
	}

	static JSValue JsGetVec(JSContext* context, int component)
	{
		Entity entity = CurrentEntity();
		if (!entity || !entity.HasComponent<TransformComponent>())
			return MakeVec3(context, glm::vec3(0.0f));
		const auto& transform = entity.GetComponent<TransformComponent>();
		if (component == 0)
			return MakeVec3(context, transform.Translation);
		if (component == 1)
			return MakeVec3(context, transform.Rotation);
		return MakeVec3(context, transform.Scale);
	}

	static JSValue JsSetVec(JSContext* context, JSValueConst value, int component)
	{
		Entity entity = CurrentEntity();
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

	static JSValue JsGetTranslation(JSContext* context, JSValueConst, int, JSValueConst*)
	{
		return JsGetVec(context, 0);
	}
	static JSValue JsSetTranslation(JSContext* context, JSValueConst, int argc, JSValueConst* argv)
	{
		return argc > 0 ? JsSetVec(context, argv[0], 0) : JS_UNDEFINED;
	}
	static JSValue JsGetRotation(JSContext* context, JSValueConst, int, JSValueConst*)
	{
		return JsGetVec(context, 1);
	}
	static JSValue JsSetRotation(JSContext* context, JSValueConst, int argc, JSValueConst* argv)
	{
		return argc > 0 ? JsSetVec(context, argv[0], 1) : JS_UNDEFINED;
	}
	static JSValue JsGetScale(JSContext* context, JSValueConst, int, JSValueConst*)
	{
		return JsGetVec(context, 2);
	}
	static JSValue JsSetScale(JSContext* context, JSValueConst, int argc, JSValueConst* argv)
	{
		return argc > 0 ? JsSetVec(context, argv[0], 2) : JS_UNDEFINED;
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

	static JSValue JsKey(JSContext* context, JSValueConst, int argc, JSValueConst* argv)
	{
		int32_t key = 0;
		if (argc > 0)
			JS_ToInt32(context, &key, argv[0]);
		const bool pressed = Application::HasInstance() && Input::IsKeyPressed(key);
		return JS_NewBool(context, pressed);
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
  Log: { Info: function(message) { Hazel._log(String(message)); } },
  Input: { IsKeyPressed: function(key) { return Hazel._key(key); } },
  KeyCode: { A: 65, D: 68, S: 83, W: 87 },
  register: function(name, ctor, fields) { Hazel._register(name, ctor, fields || []); }
};
Object.defineProperty(Hazel.Entity.prototype, "ID", { get: function() { return Hazel._id(); } });
Object.defineProperty(Hazel.Entity.prototype, "Translation", {
  get: function() { return Hazel._getTranslation(); },
  set: function(value) { Hazel._setTranslation(value); }
});
Object.defineProperty(Hazel.Entity.prototype, "Rotation", {
  get: function() { return Hazel._getRotation(); },
  set: function(value) { Hazel._setRotation(value); }
});
Object.defineProperty(Hazel.Entity.prototype, "Scale", {
  get: function() { return Hazel._getScale(); },
  set: function(value) { Hazel._setScale(value); }
});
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
		JS_SetPropertyStr(context, hazel, "_getTranslation", JS_NewCFunction(context, JsGetTranslation, "_getTranslation", 0));
		JS_SetPropertyStr(context, hazel, "_setTranslation", JS_NewCFunction(context, JsSetTranslation, "_setTranslation", 1));
		JS_SetPropertyStr(context, hazel, "_getRotation", JS_NewCFunction(context, JsGetRotation, "_getRotation", 0));
		JS_SetPropertyStr(context, hazel, "_setRotation", JS_NewCFunction(context, JsSetRotation, "_setRotation", 1));
		JS_SetPropertyStr(context, hazel, "_getScale", JS_NewCFunction(context, JsGetScale, "_getScale", 0));
		JS_SetPropertyStr(context, hazel, "_setScale", JS_NewCFunction(context, JsSetScale, "_setScale", 1));
		JS_SetPropertyStr(context, hazel, "_log", JS_NewCFunction(context, JsLog, "_log", 1));
		JS_SetPropertyStr(context, hazel, "_key", JS_NewCFunction(context, JsKey, "_key", 1));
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

	void CSharpObject::Invoke(std::string_view methodName)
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

	void CSharpObject::Invoke(std::string_view methodName, float argument)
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
				JS_FreeRuntime(m_Host->Runtime);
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

	void ScriptEngine::LoadProjectAssembly()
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

	CSharpObject ScriptEngine::Instantiate(UUID entityUUID, ScriptStorage& storage, uint64_t scriptEntityID)
	{
		CSharpObject object;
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
