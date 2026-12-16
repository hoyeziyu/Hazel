#pragma once

#include "CSharpObject.h"
#include "ScriptEntityStorage.hpp"

#include "Hazel/Core/Buffer.h"
#include "Hazel/Core/Core.h"
#include "Hazel/Core/UUID.h"

#include <filesystem>
#include <string>
#include <unordered_map>

namespace Hazel {

	class Scene;
	class Project;

	struct FieldMetadata
	{
		std::string Name;
		DataType Type{};
		Buffer DefaultValue;
	};

	struct ScriptMetadata
	{
		std::string FullName;
		std::unordered_map<uint32_t, FieldMetadata> Fields;
	};

	class ScriptEngine
	{
	public:
		static ScriptEngine& GetMutable();
		static const ScriptEngine& GetInstance() { return GetMutable(); }

		void InitializeHost();
		void ShutdownHost();

		void Initialize(const Ref<Project>& project);
		void Shutdown();
		void LoadProjectAssembly();
		bool LoadScriptSource(const std::string& filename, const std::string& source);

		void SetCurrentScene(const Ref<Scene>& scene) { m_CurrentScene = scene; }
		Ref<Scene> GetCurrentScene() const { return m_CurrentScene; }

		bool IsValidScript(UUID scriptID) const;
		UUID GetScriptIDByFullName(const std::string& fullName) const;
		const ScriptMetadata* GetScriptMetadata(UUID scriptID) const;
		const std::unordered_map<UUID, ScriptMetadata>& GetAllScripts() const { return m_ScriptMetadata; }

		CSharpObject Instantiate(UUID entityUUID, ScriptStorage& storage, uint64_t scriptEntityID);
		void DestroyInstance(UUID entityUUID, ScriptStorage& storage);

	private:
		void ClearScripts();
		void ReleaseHandle(void* handle);

		struct Host;
		Host* m_Host = nullptr;

		friend struct ScriptHostAccess;
		std::unordered_map<UUID, ScriptMetadata> m_ScriptMetadata;
		Ref<Scene> m_CurrentScene;

		friend class Application;
		friend class Project;
		friend class Scene;
		friend class SceneHierarchyPanel;
		friend class SceneSerializer;
	};

}
