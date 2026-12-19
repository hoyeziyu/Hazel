#pragma once

#include <string>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/quaternion.hpp>

#include "Hazel/Core/UUID.h"
#include "Hazel/Asset/Asset.h"
#include "SceneCamera.h"
#include "ScriptableEntity.h"
#include "Hazel/Script/ScriptObject.h"
#include "Hazel/Animation/AnimationClip.h"

namespace Hazel {

	struct IDComponent
	{
		UUID ID = 0;
	};

	struct PrefabComponent
	{
		UUID PrefabID = 0;
		UUID EntityID = 0;

		PrefabComponent() = default;
		PrefabComponent(UUID prefabID, UUID entityID)
			: PrefabID(prefabID), EntityID(entityID) {}
	};

	struct HierarchyComponent
	{
		UUID Parent = 0;
		std::vector<UUID> Children;

		HierarchyComponent() = default;
		HierarchyComponent(const HierarchyComponent&) = default;
	};

	struct TagComponent
	{
		std::string Tag;
		TagComponent() = default;
		TagComponent(const TagComponent&) = default;
		TagComponent(const std::string& tag) : Tag(tag) {}
	};


	struct TransformComponent
	{
		glm::mat4 Transform = { 1.0f };
		glm::vec3 Translation = { 0.0f, 0.0f, 0.0f };
		glm::vec3 Rotation = { 0.0f, 0.0f, 0.0f };
		glm::vec3 Scale = { 1.0f, 1.0f, 1.0f };
		TransformComponent() = default;
		TransformComponent(const TransformComponent& transform) = default;
		TransformComponent(const glm::vec3& translation)
			: Translation(translation) {}

		//operator glm::mat4& () { return Transform; }
		//operator const glm::mat4& () const { return Transform; }		// 隐式的强制转换运算符 重载
		glm::mat4 GetTransform() const
		{
			glm::mat4 rotation = glm::toMat4(glm::quat(Rotation));
			return glm::translate(glm::mat4(1.0f), Translation)
				* rotation
				* glm::scale(glm::mat4(1.0f), Scale);
		}
	};


	struct SpriteRendererComponent
	{
		AssetHandle Texture = 0;
		glm::vec4 Color{ 1.0f,1.0f,1.0f,1.0f };
		SpriteRendererComponent() = default;
		SpriteRendererComponent(const SpriteRendererComponent&) = default;
		SpriteRendererComponent(const glm::vec4 & color)
			: Color(color) {}
	};

	struct MeshRendererComponent
	{
		glm::vec4 Color{ 0.8f, 0.3f, 0.2f, 1.0f };
		bool Visible = true;

		MeshRendererComponent() = default;
		MeshRendererComponent(const MeshRendererComponent&) = default;
		MeshRendererComponent(const glm::vec4& color)
			: Color(color) {}
	};

	struct StaticMeshComponent
	{
		AssetHandle StaticMesh = 0;
		AssetHandle Material = 0;
		glm::vec4 Color{ 0.8f, 0.3f, 0.2f, 1.0f };
		bool Visible = true;

		StaticMeshComponent() = default;
		StaticMeshComponent(const StaticMeshComponent&) = default;
		StaticMeshComponent(AssetHandle staticMesh)
			: StaticMesh(staticMesh) {}
	};

	struct DirectionalLightComponent
	{
		glm::vec3 Radiance{ 1.0f, 1.0f, 1.0f };
		float Intensity = 1.0f;

		DirectionalLightComponent() = default;
		DirectionalLightComponent(const DirectionalLightComponent&) = default;
		DirectionalLightComponent(const glm::vec3& radiance, float intensity = 1.0f)
			: Radiance(radiance), Intensity(intensity) {}
	};

	struct TextComponent
	{
		std::string Text;
		glm::vec4 Color{ 1.0f, 1.0f, 1.0f, 1.0f };
		float OffsetY = 0.5f;

		TextComponent() = default;
		TextComponent(const TextComponent&) = default;
		TextComponent(const std::string& text)
			: Text(text) {}
	};

	struct RigidBody2DComponent
	{
		enum class Type { Static = 0, Dynamic, Kinematic };

		Type BodyType = Type::Static;
		bool FixedRotation = false;
		float GravityScale = 1.0f;
		float LinearDamping = 0.01f;
		float AngularDamping = 0.05f;

		// Runtime only (Box2D 3 body id bit pattern)
		uint64_t RuntimeBodyHandle = 0;

		RigidBody2DComponent() = default;
		RigidBody2DComponent(const RigidBody2DComponent& other) = default;
	};

	struct BoxCollider2DComponent
	{
		glm::vec2 Offset{ 0.0f, 0.0f };
		glm::vec2 Size{ 0.5f, 0.5f };
		float Density = 1.0f;
		float Friction = 0.5f;

		uint64_t RuntimeShapeHandle = 0;

		BoxCollider2DComponent() = default;
		BoxCollider2DComponent(const BoxCollider2DComponent& other) = default;
	};

	struct RigidBodyComponent
	{
		enum class Type { Static = 0, Dynamic, Kinematic };

		Type BodyType = Type::Static;
		float Mass = 1.0f;
		bool DisableGravity = false;
		float LinearDamping = 0.05f;

		uint32_t RuntimeBodyID = 0xFFFFFFFFu;

		RigidBodyComponent() = default;
		RigidBodyComponent(const RigidBodyComponent& other) = default;
	};

	struct BoxColliderComponent
	{
		glm::vec3 HalfSize{ 0.5f, 0.5f, 0.5f };
		glm::vec3 Offset{ 0.0f, 0.0f, 0.0f };
		float Friction = 0.5f;

		BoxColliderComponent() = default;
		BoxColliderComponent(const BoxColliderComponent& other) = default;
	};

	struct PlanetGravityComponent
	{
		UUID Target = 0;
		float Acceleration = 9.81f;

		PlanetGravityComponent() = default;
		PlanetGravityComponent(const PlanetGravityComponent& other) = default;
	};

	// Fragile missile: fly straight at a target. Motion is kinematic, not a physics force.
	struct HomingMissileComponent
	{
		UUID Target = 0;
		float Speed = 6.0f;

		HomingMissileComponent() = default;
		HomingMissileComponent(const HomingMissileComponent& other) = default;
	};

	// Fragile third-person camera: orbit the target and look at it.
	// Yaw and Pitch are radians. Mouse movement adds to them while a window exists.
	struct ThirdPersonCameraComponent
	{
		UUID Target = 0;
		float Distance = 8.0f;
		float Height = 3.0f;
		float Yaw = 0.0f;
		float Pitch = 0.0f;
		float Sensitivity = 0.003f;

		float LastMouseX = 0.0f;
		float LastMouseY = 0.0f;
		bool HasLastMouse = false;

		ThirdPersonCameraComponent() = default;
		ThirdPersonCameraComponent(const ThirdPersonCameraComponent& other) = default;
	};

	// Straight-line motion for a spawned bullet. Not a physics force.
	struct ProjectileComponent
	{
		glm::vec3 Velocity{ 0.0f };

		ProjectileComponent() = default;
		ProjectileComponent(const ProjectileComponent& other) = default;
	};

	// Fragile shot: instantiate BulletPrefab from the owner, along the owner's forward.
	struct GunComponent
	{
		AssetHandle BulletPrefab = 0;
		UUID Owner = 0;
		float Speed = 12.0f;
		float Cooldown = 0.4f;
		float RecoilImpulse = 5.0f;
		float RecoilPitch = 0.2f;

		float RuntimeCooldown = 0.0f;
		bool Trigger = false;

		GunComponent() = default;
		GunComponent(const GunComponent& other) = default;
	};

	// Fragile walk: WASD pushes a dynamic body along the ground around a planet.
	// WishDirection is world space and is flattened against the planet's up each step.
	struct PlayerMoveComponent
	{
		float Acceleration = 20.0f;
		glm::vec3 WishDirection{ 0.0f };

		PlayerMoveComponent() = default;
		PlayerMoveComponent(const PlayerMoveComponent& other) = default;
	};


	struct CameraComponent
	{
		SceneCamera Camera;
		bool Primary = true;	// 是否是主相机，todo: 考虑移动到场景
		bool FixedAspectRatio = false;

		CameraComponent() = default;
		CameraComponent(const CameraComponent&) = default;
		
	};


	struct NativeScriptComponent
	{
		std::string ClassName;
		ScriptableEntity* Instance = nullptr;
		ScriptableEntity* (*InstantiateScript)();
		void (*DestroyScript)(NativeScriptComponent*);

		template<typename T>
		void Bind() {
			InstantiateScript = []() { return static_cast<ScriptableEntity*>(new T()); };
			DestroyScript = [](NativeScriptComponent* nsc) { delete nsc->Instance; nsc->Instance = nullptr; };
		}
	};

	struct ScriptComponent
	{
		UUID ScriptID = 0;
		ScriptObject Instance;
	};

	struct AudioComponent
	{
		AssetHandle SoundConfig = 0;
		std::string FilePath;
		float Volume = 1.0f;
		bool PlayOnAwake = true;
		bool Loop = false;

		uint32_t RuntimeHandle = 0;

		AudioComponent() = default;
		AudioComponent(const AudioComponent& other) = default;
	};

	struct AnimationComponent
	{
		AssetHandle AnimationController = 0;
		std::vector<UUID> BoneEntities;
		bool EnableAnimation = true;
		float PlaybackSpeed = 1.0f;
		uint32_t StateIndex = 0;
		float AnimationTime = 0.0f;
		bool IsAnimationPlaying = false;
		bool EnableRootMotion = false;
		AssetHandle RootMotionTarget = 0;

		// Sampled this frame. Not serialized. Used when the mesh has no bone entities.
		AnimationPose RuntimePose;
		bool HasRuntimePose = false;

		AnimationComponent() = default;
		AnimationComponent(const AnimationComponent& other) = default;
	};

	struct SkinnedMeshComponent
	{
		AssetHandle StaticMesh = 0;
		AssetHandle Material = 0;
		glm::vec4 Color{ 0.8f, 0.3f, 0.2f, 1.0f };
		bool Visible = true;
		std::vector<UUID> BoneEntities;

		SkinnedMeshComponent() = default;
		SkinnedMeshComponent(const SkinnedMeshComponent& other) = default;
	};
}