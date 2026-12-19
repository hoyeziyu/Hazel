#include "hzpch.h"
#include "PhysicsScene.h"

#include "Hazel/Scene/Components.h"
#include "Hazel/Scene/Entity.h"
#include "Hazel/Scene/Scene.h"

#include <cstdarg>
#include <thread>

#ifdef HZ_PLATFORM_WINDOWS
#undef min
#undef max
#endif

#include <Jolt/Jolt.h>
#include <Jolt/RegisterTypes.h>
#include <Jolt/Core/Factory.h>
#include <Jolt/Core/JobSystemThreadPool.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/PhysicsSettings.h>
#include <Jolt/Physics/PhysicsSystem.h>

#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>

namespace Hazel {

	namespace {

		namespace Layers {
			static constexpr JPH::ObjectLayer NON_MOVING = 0;
			static constexpr JPH::ObjectLayer MOVING = 1;
			static constexpr JPH::ObjectLayer NUM_LAYERS = 2;
		}

		namespace BroadPhaseLayers {
			static constexpr JPH::BroadPhaseLayer NON_MOVING(0);
			static constexpr JPH::BroadPhaseLayer MOVING(1);
			static constexpr uint32_t NUM_LAYERS = 2;
		}

		class BPLayerInterfaceImpl final : public JPH::BroadPhaseLayerInterface
		{
		public:
			BPLayerInterfaceImpl()
			{
				m_ObjectToBroadPhase[Layers::NON_MOVING] = BroadPhaseLayers::NON_MOVING;
				m_ObjectToBroadPhase[Layers::MOVING] = BroadPhaseLayers::MOVING;
			}

			uint32_t GetNumBroadPhaseLayers() const override { return BroadPhaseLayers::NUM_LAYERS; }

			JPH::BroadPhaseLayer GetBroadPhaseLayer(JPH::ObjectLayer layer) const override
			{
				JPH_ASSERT(layer < Layers::NUM_LAYERS);
				return m_ObjectToBroadPhase[layer];
			}

#if defined(JPH_EXTERNAL_PROFILE) || defined(JPH_PROFILE_ENABLED)
			const char* GetBroadPhaseLayerName(JPH::BroadPhaseLayer) const override { return "Layer"; }
#endif

		private:
			JPH::BroadPhaseLayer m_ObjectToBroadPhase[Layers::NUM_LAYERS];
		};

		class ObjectVsBroadPhaseLayerFilterImpl : public JPH::ObjectVsBroadPhaseLayerFilter
		{
		public:
			bool ShouldCollide(JPH::ObjectLayer layer1, JPH::BroadPhaseLayer layer2) const override
			{
				switch (layer1)
				{
				case Layers::NON_MOVING:
					return layer2 == BroadPhaseLayers::MOVING;
				case Layers::MOVING:
					return true;
				default:
					return false;
				}
			}
		};

		class ObjectLayerPairFilterImpl : public JPH::ObjectLayerPairFilter
		{
		public:
			bool ShouldCollide(JPH::ObjectLayer object1, JPH::ObjectLayer object2) const override
			{
				switch (object1)
				{
				case Layers::NON_MOVING:
					return object2 == Layers::MOVING;
				case Layers::MOVING:
					return true;
				default:
					return false;
				}
			}
		};

		static void TraceImpl(const char* fmt, ...)
		{
			va_list args;
			va_start(args, fmt);
			char buffer[1024];
			vsnprintf(buffer, sizeof(buffer), fmt, args);
			va_end(args);
			HZ_CORE_TRACE("[Jolt] {}", buffer);
		}

#ifdef JPH_ENABLE_ASSERTS
		static bool AssertFailedImpl(const char* expression, const char* message, const char* file, uint32_t line)
		{
			HZ_CORE_ERROR("[Jolt] {} ({}:{}) {}", expression, file, line, message ? message : "");
			return false;
		}
#endif

		static void EnsureJoltInitialized()
		{
			static bool initialized = false;
			if (initialized)
				return;

			JPH::RegisterDefaultAllocator();
			JPH::Trace = TraceImpl;
#ifdef JPH_ENABLE_ASSERTS
			JPH::AssertFailed = AssertFailedImpl;
#endif
			JPH::Factory::sInstance = new JPH::Factory();
			JPH::RegisterTypes();
			initialized = true;
		}

		static JPH::EMotionType ToMotionType(RigidBodyComponent::Type type)
		{
			switch (type)
			{
			case RigidBodyComponent::Type::Static: return JPH::EMotionType::Static;
			case RigidBodyComponent::Type::Dynamic: return JPH::EMotionType::Dynamic;
			case RigidBodyComponent::Type::Kinematic: return JPH::EMotionType::Kinematic;
			}
			return JPH::EMotionType::Static;
		}

		static JPH::Quat ToJoltQuat(const glm::quat& rotation)
		{
			return JPH::Quat(rotation.x, rotation.y, rotation.z, rotation.w);
		}

		static glm::quat ToGlmQuat(JPH::QuatArg rotation)
		{
			return glm::quat(rotation.GetW(), rotation.GetX(), rotation.GetY(), rotation.GetZ());
		}

	}

	struct PhysicsWorld
	{
		BPLayerInterfaceImpl BroadPhaseLayer;
		ObjectVsBroadPhaseLayerFilterImpl ObjectVsBroadPhase;
		ObjectLayerPairFilterImpl ObjectVsObject;
		JPH::TempAllocatorImpl TempAllocator;
		JPH::JobSystemThreadPool JobSystem;
		JPH::PhysicsSystem System;

		PhysicsWorld()
			: TempAllocator(10 * 1024 * 1024)
			, JobSystem(JPH::cMaxPhysicsJobs, JPH::cMaxPhysicsBarriers, (int)std::max(1u, std::thread::hardware_concurrency() - 1))
		{
		}
	};

	bool PhysicsScene::IsActive(const Scene& scene)
	{
		return scene.m_Physics3DActive;
	}

	void PhysicsScene::Init(Scene& scene)
	{
		if (scene.m_Physics3DActive)
			return;

		auto bodyView = scene.m_Registry.view<RigidBodyComponent>();
		if (bodyView.begin() == bodyView.end())
			return;

		EnsureJoltInitialized();

		auto* world = new PhysicsWorld();
		constexpr uint32_t cMaxBodies = 1024;
		constexpr uint32_t cMaxBodyPairs = 1024;
		constexpr uint32_t cMaxContactConstraints = 1024;
		world->System.Init(cMaxBodies, 0, cMaxBodyPairs, cMaxContactConstraints,
			world->BroadPhaseLayer, world->ObjectVsBroadPhase, world->ObjectVsObject);
		world->System.SetGravity(JPH::Vec3(0.0f, -9.81f, 0.0f));

		JPH::BodyInterface& bodyInterface = world->System.GetBodyInterface();

		for (auto entity : bodyView)
		{
			Entity e = { entity, &scene };
			if (!e.HasComponent<BoxColliderComponent>() || !e.HasComponent<TransformComponent>())
			{
				HZ_CORE_WARN("RigidBodyComponent on '{}' has no BoxColliderComponent", e.GetComponent<TagComponent>().Tag);
				continue;
			}

			auto& transform = e.GetComponent<TransformComponent>();
			auto& rigidBody = e.GetComponent<RigidBodyComponent>();
			auto& box = e.GetComponent<BoxColliderComponent>();

			glm::vec3 half = glm::abs(box.HalfSize * transform.Scale);
			half = glm::max(half, glm::vec3(0.01f));

			JPH::BoxShapeSettings shapeSettings(JPH::Vec3(half.x, half.y, half.z));
			JPH::ShapeSettings::ShapeResult shapeResult = shapeSettings.Create();
			if (shapeResult.HasError())
			{
				HZ_CORE_ERROR("Box collider failed: {}", shapeResult.GetError().c_str());
				continue;
			}

			const glm::quat rotation = glm::quat(transform.Rotation);
			const glm::vec3 center = transform.Translation + rotation * box.Offset;
			const bool moving = rigidBody.BodyType != RigidBodyComponent::Type::Static;

			JPH::BodyCreationSettings settings(
				shapeResult.Get(),
				JPH::RVec3(center.x, center.y, center.z),
				ToJoltQuat(rotation),
				ToMotionType(rigidBody.BodyType),
				moving ? Layers::MOVING : Layers::NON_MOVING);
			settings.mFriction = box.Friction;
			const bool planetGravity = e.HasComponent<PlanetGravityComponent>();
			settings.mGravityFactor = (rigidBody.DisableGravity || planetGravity) ? 0.0f : 1.0f;
			settings.mLinearDamping = rigidBody.LinearDamping;
			if (rigidBody.BodyType == RigidBodyComponent::Type::Dynamic)
				settings.mMotionQuality = JPH::EMotionQuality::LinearCast;
			if (moving)
			{
				settings.mOverrideMassProperties = JPH::EOverrideMassProperties::CalculateInertia;
				settings.mMassPropertiesOverride.mMass = std::max(rigidBody.Mass, 0.001f);
			}

			const JPH::BodyID bodyId = bodyInterface.CreateAndAddBody(
				settings, moving ? JPH::EActivation::Activate : JPH::EActivation::DontActivate);
			rigidBody.RuntimeBodyID = bodyId.GetIndexAndSequenceNumber();
		}

		scene.m_PhysicsWorld = world;
		scene.m_Physics3DActive = true;
	}

	void PhysicsScene::Shutdown(Scene& scene)
	{
		if (!scene.m_Physics3DActive)
			return;

		if (scene.m_PhysicsWorld)
		{
			JPH::BodyInterface& bodyInterface = scene.m_PhysicsWorld->System.GetBodyInterface();
			scene.m_Registry.view<RigidBodyComponent>().each([&](auto, RigidBodyComponent& rigidBody)
			{
				if (rigidBody.RuntimeBodyID == 0xFFFFFFFFu)
					return;

				const JPH::BodyID bodyId(rigidBody.RuntimeBodyID);
				if (bodyInterface.IsAdded(bodyId))
					bodyInterface.RemoveBody(bodyId);
				bodyInterface.DestroyBody(bodyId);
				rigidBody.RuntimeBodyID = 0xFFFFFFFFu;
			});

			delete scene.m_PhysicsWorld;
			scene.m_PhysicsWorld = nullptr;
		}

		scene.m_Physics3DActive = false;
	}

	void PhysicsScene::ApplyPlanetGravity(Scene& scene)
	{
		JPH::BodyInterface& bodyInterface = scene.m_PhysicsWorld->System.GetBodyInterface();
		scene.m_Registry.view<PlanetGravityComponent, RigidBodyComponent, TransformComponent>().each(
			[&](auto, PlanetGravityComponent& gravity, RigidBodyComponent& rigidBody, TransformComponent& transform)
			{
				if (rigidBody.BodyType != RigidBodyComponent::Type::Dynamic || rigidBody.RuntimeBodyID == 0xFFFFFFFFu)
					return;
				if (!gravity.Target)
					return;

				Entity target = scene.GetEntityWithUUID(gravity.Target);
				if (!target || !target.HasComponent<TransformComponent>())
					return;

				const glm::vec3 delta = target.GetComponent<TransformComponent>().Translation - transform.Translation;
				const float distance = glm::length(delta);
				if (distance < 0.05f)
					return;

				const float mass = std::max(rigidBody.Mass, 0.001f);
				const glm::vec3 force = (delta / distance) * mass * gravity.Acceleration;
				const JPH::BodyID bodyId(rigidBody.RuntimeBodyID);
				if (!bodyInterface.IsAdded(bodyId))
					return;

				bodyInterface.AddForce(bodyId, JPH::Vec3(force.x, force.y, force.z));
			});
	}

	void PhysicsScene::ApplyPlayerMove(Scene& scene)
	{
		JPH::BodyInterface& bodyInterface = scene.m_PhysicsWorld->System.GetBodyInterface();
		scene.m_Registry.view<PlayerMoveComponent, RigidBodyComponent, TransformComponent>().each(
			[&](auto entityHandle, PlayerMoveComponent& move, RigidBodyComponent& rigidBody, TransformComponent& transform)
			{
				if (rigidBody.BodyType != RigidBodyComponent::Type::Dynamic || rigidBody.RuntimeBodyID == 0xFFFFFFFFu)
					return;
				if (glm::length(move.WishDirection) < 0.001f || move.Acceleration == 0.0f)
					return;

				glm::vec3 up(0.0f, 1.0f, 0.0f);
				Entity entity{ entityHandle, &scene };
				if (entity.HasComponent<PlanetGravityComponent>())
				{
					const auto& gravity = entity.GetComponent<PlanetGravityComponent>();
					Entity planet = scene.GetEntityWithUUID(gravity.Target);
					if (planet && planet.HasComponent<TransformComponent>())
					{
						const glm::vec3 away = transform.Translation - planet.GetComponent<TransformComponent>().Translation;
						if (glm::length(away) > 0.05f)
							up = glm::normalize(away);
					}
				}

				glm::vec3 tangent = move.WishDirection - up * glm::dot(move.WishDirection, up);
				if (glm::length(tangent) < 0.001f)
					return;
				tangent = glm::normalize(tangent);

				const float mass = std::max(rigidBody.Mass, 0.001f);
				const glm::vec3 force = tangent * move.Acceleration * mass;
				const JPH::BodyID bodyId(rigidBody.RuntimeBodyID);
				if (!bodyInterface.IsAdded(bodyId))
					return;
				bodyInterface.AddForce(bodyId, JPH::Vec3(force.x, force.y, force.z));
			});
	}

	void PhysicsScene::AddImpulse(Scene& scene, Entity entity, const glm::vec3& impulse)
	{
		if (!scene.m_Physics3DActive || !scene.m_PhysicsWorld || !entity)
			return;
		if (!entity.HasComponent<RigidBodyComponent>() || glm::length(impulse) < 0.0001f)
			return;

		auto& rigidBody = entity.GetComponent<RigidBodyComponent>();
		if (rigidBody.BodyType != RigidBodyComponent::Type::Dynamic || rigidBody.RuntimeBodyID == 0xFFFFFFFFu)
			return;

		JPH::BodyInterface& bodyInterface = scene.m_PhysicsWorld->System.GetBodyInterface();
		const JPH::BodyID bodyId(rigidBody.RuntimeBodyID);
		if (!bodyInterface.IsAdded(bodyId))
			return;

		bodyInterface.AddImpulse(bodyId, JPH::Vec3(impulse.x, impulse.y, impulse.z));
	}

	void PhysicsScene::AddForce(Scene& scene, Entity entity, const glm::vec3& force)
	{
		if (!scene.m_Physics3DActive || !scene.m_PhysicsWorld || !entity)
			return;
		if (!entity.HasComponent<RigidBodyComponent>() || glm::length(force) < 0.0001f)
			return;

		auto& rigidBody = entity.GetComponent<RigidBodyComponent>();
		if (rigidBody.BodyType != RigidBodyComponent::Type::Dynamic || rigidBody.RuntimeBodyID == 0xFFFFFFFFu)
			return;

		JPH::BodyInterface& bodyInterface = scene.m_PhysicsWorld->System.GetBodyInterface();
		const JPH::BodyID bodyId(rigidBody.RuntimeBodyID);
		if (!bodyInterface.IsAdded(bodyId))
			return;

		bodyInterface.AddForce(bodyId, JPH::Vec3(force.x, force.y, force.z));
	}

	glm::vec3 PhysicsScene::GetLinearVelocity(Scene& scene, Entity entity)
	{
		if (!scene.m_Physics3DActive || !scene.m_PhysicsWorld || !entity)
			return {};
		if (!entity.HasComponent<RigidBodyComponent>())
			return {};

		auto& rigidBody = entity.GetComponent<RigidBodyComponent>();
		if (rigidBody.RuntimeBodyID == 0xFFFFFFFFu)
			return {};

		JPH::BodyInterface& bodyInterface = scene.m_PhysicsWorld->System.GetBodyInterface();
		const JPH::BodyID bodyId(rigidBody.RuntimeBodyID);
		if (!bodyInterface.IsAdded(bodyId))
			return {};

		const JPH::Vec3 velocity = bodyInterface.GetLinearVelocity(bodyId);
		return { velocity.GetX(), velocity.GetY(), velocity.GetZ() };
	}

	void PhysicsScene::SetLinearVelocity(Scene& scene, Entity entity, const glm::vec3& velocity)
	{
		if (!scene.m_Physics3DActive || !scene.m_PhysicsWorld || !entity)
			return;
		if (!entity.HasComponent<RigidBodyComponent>())
			return;

		auto& rigidBody = entity.GetComponent<RigidBodyComponent>();
		if (rigidBody.BodyType == RigidBodyComponent::Type::Static || rigidBody.RuntimeBodyID == 0xFFFFFFFFu)
			return;

		JPH::BodyInterface& bodyInterface = scene.m_PhysicsWorld->System.GetBodyInterface();
		const JPH::BodyID bodyId(rigidBody.RuntimeBodyID);
		if (!bodyInterface.IsAdded(bodyId))
			return;

		bodyInterface.SetLinearVelocity(bodyId, JPH::Vec3(velocity.x, velocity.y, velocity.z));
	}

	void PhysicsScene::Step(Scene& scene, Timestep ts)
	{
		if (!scene.m_Physics3DActive || !scene.m_PhysicsWorld)
			return;

		const float dt = ts;
		if (dt <= 0.0f)
			return;

		ApplyPlanetGravity(scene);
		ApplyPlayerMove(scene);

		// A debug-frame hitch is long enough for a box to jump through a thin floor.
		int collisionSteps = 1;
		if (dt > 1.0f / 60.0f)
		{
			collisionSteps = static_cast<int>(dt * 60.0f + 0.999f);
			if (collisionSteps > 8)
				collisionSteps = 8;
		}

		scene.m_PhysicsWorld->System.Update(dt, collisionSteps, &scene.m_PhysicsWorld->TempAllocator, &scene.m_PhysicsWorld->JobSystem);

		JPH::BodyInterface& bodyInterface = scene.m_PhysicsWorld->System.GetBodyInterface();
		scene.m_Registry.view<RigidBodyComponent, TransformComponent, BoxColliderComponent>().each(
			[&](auto, RigidBodyComponent& rigidBody, TransformComponent& transform, BoxColliderComponent& box)
			{
				if (rigidBody.BodyType == RigidBodyComponent::Type::Static || rigidBody.RuntimeBodyID == 0xFFFFFFFFu)
					return;

				const JPH::BodyID bodyId(rigidBody.RuntimeBodyID);
				if (!bodyInterface.IsAdded(bodyId))
					return;

				const JPH::RVec3 position = bodyInterface.GetPosition(bodyId);
				const glm::quat rotation = ToGlmQuat(bodyInterface.GetRotation(bodyId));
				transform.Translation = glm::vec3(position.GetX(), position.GetY(), position.GetZ()) - rotation * box.Offset;
				transform.Rotation = glm::eulerAngles(rotation);
			});

		AlignPlayers(scene);
	}

	void PhysicsScene::AlignPlayers(Scene& scene)
	{
		JPH::BodyInterface& bodyInterface = scene.m_PhysicsWorld->System.GetBodyInterface();
		scene.m_Registry.view<PlayerMoveComponent, RigidBodyComponent, TransformComponent, BoxColliderComponent>().each(
			[&](auto entityHandle, PlayerMoveComponent&, RigidBodyComponent& rigidBody, TransformComponent& transform, BoxColliderComponent& box)
			{
				if (rigidBody.BodyType != RigidBodyComponent::Type::Dynamic || rigidBody.RuntimeBodyID == 0xFFFFFFFFu)
					return;

				const JPH::BodyID bodyId(rigidBody.RuntimeBodyID);
				if (!bodyInterface.IsAdded(bodyId))
					return;

				glm::vec3 up(0.0f, 1.0f, 0.0f);
				Entity entity{ entityHandle, &scene };
				if (entity.HasComponent<PlanetGravityComponent>())
				{
					const auto& gravity = entity.GetComponent<PlanetGravityComponent>();
					Entity planet = scene.GetEntityWithUUID(gravity.Target);
					if (planet && planet.HasComponent<TransformComponent>())
					{
						const glm::vec3 away = transform.Translation - planet.GetComponent<TransformComponent>().Translation;
						if (glm::length(away) > 0.05f)
							up = glm::normalize(away);
					}
				}

				const glm::quat current = ToGlmQuat(bodyInterface.GetRotation(bodyId));
				glm::vec3 forward = glm::mat3(current) * glm::vec3(0.0f, 0.0f, -1.0f);
				forward -= up * glm::dot(forward, up);
				if (glm::length(forward) < 0.001f)
				{
					const glm::vec3 fallback = std::abs(up.y) < 0.9f ? glm::vec3(0.0f, 0.0f, -1.0f) : glm::vec3(1.0f, 0.0f, 0.0f);
					forward = fallback - up * glm::dot(fallback, up);
				}
				forward = glm::normalize(forward);
				const glm::vec3 right = glm::normalize(glm::cross(forward, up));
				const glm::quat aligned = glm::quat_cast(glm::mat3(right, up, -forward));

				bodyInterface.SetAngularVelocity(bodyId, JPH::Vec3::sZero());
				bodyInterface.SetRotation(bodyId, ToJoltQuat(aligned), JPH::EActivation::Activate);

				const JPH::RVec3 position = bodyInterface.GetPosition(bodyId);
				transform.Translation = glm::vec3(position.GetX(), position.GetY(), position.GetZ()) - aligned * box.Offset;
				transform.Rotation = glm::eulerAngles(aligned);
			});
	}

}
