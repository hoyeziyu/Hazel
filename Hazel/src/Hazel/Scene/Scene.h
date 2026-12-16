#pragma once

#include <entt/entt.hpp>
#include "Hazel/Core/Timestep.h"
#include "Hazel/Core/Core.h"
#include "Hazel/Core/UUID.h"
#include "Hazel/Asset/Asset.h"
#include "Hazel/Script/ScriptEntityStorage.hpp"
#include <glm/glm.hpp>
#include <vector>
#include <string>
#include <unordered_set>

namespace Hazel {

	class Entity;
	class EditorCamera;
	class Prefab;
	class SceneRenderer;
	struct SceneEnvironmentData;
	struct PhysicsWorld;

	class Scene
	{
	public:
		Scene();
		~Scene();

		Entity CreateEntity(const std::string& name = std::string());
		Entity CreateEntityWithID(UUID uuid, const std::string& name = std::string());
		Entity GetEntityWithUUID(UUID uuid);
		Entity TryGetEntityWithTag(const std::string& tag);
		std::vector<UUID> GetAllEntityUUIDs() const;
		void DestroyEntity(Entity entity);

		Entity DuplicateEntity(Entity entity);
		Entity Instantiate(const Ref<Prefab>& prefab, const glm::vec3* translation = nullptr, const glm::vec3* rotation = nullptr, const glm::vec3* scale = nullptr);
		Entity InstantiateChild(const Ref<Prefab>& prefab, Entity parent, const glm::vec3* translation = nullptr, const glm::vec3* rotation = nullptr, const glm::vec3* scale = nullptr);
		void SetParent(Entity child, Entity parent);

		std::unordered_set<AssetHandle> GetAssetList() const;

		static Ref<Scene> CreateEmpty();

		void OnUpdate(Timestep ts);
		void OnUpdateEditor(Timestep ts);
		void OnUpdateRuntime(Timestep ts);
		void OnRenderEditor(SceneRenderer& renderer, const EditorCamera& camera, bool showGrid);
		void OnRenderRuntime(SceneRenderer& renderer, bool showGrid);

		void OnRuntimeStart();
		void OnRuntimeStop();

		void CopyTo(const Ref<Scene>& target);

		ScriptStorage& GetScriptStorage() { return m_ScriptStorage; }
		const ScriptStorage& GetScriptStorage() const { return m_ScriptStorage; }

		entt::registry& GetRegistry() { return m_Registry; }
		const entt::registry& GetRegistry() const { return m_Registry; }

		void OnViewportResize(uint32_t width, uint32_t height);
		Entity GetPrimaryCameraEntity();

	private:
		void RenderScene();
		void RenderSprites();
		void RenderMeshes(SceneRenderer& renderer);
		void RenderScene3D(SceneRenderer& renderer, const glm::mat4& viewProjection, const glm::vec3& cameraPosition, bool showGrid);
		void SyncTextComponentWorldLabels();
		SceneEnvironmentData BuildSceneEnvironment();
		Entity CreatePrefabEntity(Entity entity, const glm::vec3* translation, const glm::vec3* rotation, const glm::vec3* scale);

		template<typename T>
		void CopyComponentIfExists(Entity dst, Entity src);

		template<typename T>
		void OnComponentAdded(Entity entity, T& component);

	private:
		entt::registry m_Registry;
		uint32_t m_ViewportWidth = 0, m_ViewportHeight = 0;
		uint64_t m_PhysicsWorldHandle = 0;
		bool m_Physics2DActive = false;
		PhysicsWorld* m_PhysicsWorld = nullptr;
		bool m_Physics3DActive = false;
		ScriptStorage m_ScriptStorage;

		friend class Entity;
		friend class SceneHierarchyPanel;
		friend class SceneSerializer;
		friend class Prefab;
		friend class PrefabSerializer;
		friend class Physics2DScene;
		friend class PhysicsScene;
		friend class NativeScriptFactory;
		friend class ScriptEngine;
	};

}
