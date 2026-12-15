#pragma once

#include <Jolt/Jolt.h>
#include <SceneSystem/Physics/PhysicsHelpers.hpp>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Core/JobSystemThreadPool.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/Physics/Body/BodyInterface.h>
#include <Jolt/Physics/Collision/ContactListener.h>
#include <glm/glm.hpp>
#include <mutex>
#include <unordered_map>
#include <vector>

namespace Droplet::Scene
{
	class PhysicsComponent;
}

namespace Droplet
{
	/// @brief A class managing all physics
	class Physics
	{
	public:

		/// @brief Information about a collision passed to OnCollisionEnter, OnCollisionStay and OnCollisionExit callbacks
		/// @note On exit the normal and penetration depth are zero and there are no contact points
		struct CollisionInfo
		{
			/// @brief Normal pointing from the component's body towards the other body
			glm::vec3 normal = glm::vec3(0.0f);
			/// @brief Penetration depth of the contact
			float penetrationDepth = 0.0f;
			/// @brief World space contact points
			std::vector<glm::vec3> contactPoints;
		};

		/// @brief A struct containing  values to initialize Physics
		struct Initializer
		{
			std::uint32_t maxBodies = 1024; // Maximum number of bodies to support.
			std::uint32_t numBodyMutexes = 0; // Number of body mutexes to use. Should be a power of 2 in the range [1, 64], use 0 to auto detect.
			std::uint32_t maxBodyPairs = 1024; // Maximum amount of body pairs to process (anything else will fall through the world), this number should generally be much higher than the max amount of contact points as there will be lots of bodies close that are not actually touching.
			std::uint32_t maxContactConstraints = 1024; // Maximum amount of contact constraints to process (anything else will fall through the world).
		};

		Physics() = default;
		/// @brief Constructs physics with custom defined initialize values
		/// @param p_initializer Struct containing custom defined initialize values
		Physics(const Initializer p_initializer);
		~Physics() = default;

		/// @brief Initializes the Jolt job and physics systems
		/// @param p_maxBodies Maximum number of bodies to support.
		/// @param p_numBodyMutexes Number of body mutexes to use. Should be a power of 2 in the range [1, 64], use 0 to auto detect.
		/// @param p_maxBodyPairs Maximum amount of body pairs to process (anything else will fall through the world), this number should generally be much higher than the max amount of contact points as there will be lots of bodies close that are not actually touching.
		/// @param p_maxContactConstraints Maximum amount of contact constraints to process (anything else will fall through the world).
		void Initialize(const std::uint32_t p_maxBodies = 1024, const std::uint32_t p_numBodyMutexes = 0, 
			const std::uint32_t p_maxBodyPairs = 1024, const std::uint32_t p_maxContactConstraints = 1024);
		void Initialize(const Initializer p_initializer);

		/// @brief Updates the physics system and runs the OnCollisionEnter, OnCollisionStay and OnCollisionExit callbacks
		void FixedUpdate();

		/// @brief Associates a body with the PhysicsComponent that owns it, so collisions can be dispatched to it
		/// @param p_bodyID The body to register
		/// @param p_component The component owning the body
		void RegisterBodyComponent(const JPH::BodyID p_bodyID, Scene::PhysicsComponent *p_component);
		/// @brief Removes the association made by RegisterBodyComponent
		/// @param p_bodyID The body to unregister
		void UnregisterBodyComponent(const JPH::BodyID p_bodyID);

		/// @brief Set the gravity
		/// @param p_gravityVector The gravity acceleration vector
		void SetGravity(const JPH::Vec3 p_gravityVector);
		/// @brief Set the gravity
		/// @param p_gravityVector The gravity acceleration vector
		void SetGravity(const glm::vec3 p_gravityVector);

		[[nodiscard]] JPH::PhysicsSystem *GetPhysicsSystem();
		
		/// @brief Getter for the body interface
		/// @return Pointer to the body interface
		[[nodiscard]] JPH::BodyInterface *GetBodyInterface();

	private:
		/// @brief The kind of contact change a CollisionEvent describes
		enum class CollisionEventType : std::uint8_t
		{
			Enter,
			Stay,
			Exit
		};

		/// @brief A contact change between two bodies reported during a simulation step
		struct CollisionEvent
		{
			CollisionEventType type = CollisionEventType::Enter;
			JPH::BodyID body1{};
			JPH::BodyID body2{};
			glm::vec3 normal = glm::vec3(0.0f);
			float penetrationDepth = 0.0f;
			std::vector<glm::vec3> contactPoints;
		};

		/// @brief Records contacts reported by Jolt. Jolt calls these from worker threads, so events are only queued here.
		class CollisionListener final : public JPH::ContactListener
		{
		public:
			explicit CollisionListener(Physics &p_owner) : m_owner(p_owner) {}

			void OnContactAdded(const JPH::Body &p_body1, const JPH::Body &p_body2,
				const JPH::ContactManifold &p_manifold, JPH::ContactSettings &p_settings) override;
			void OnContactPersisted(const JPH::Body &p_body1, const JPH::Body &p_body2,
				const JPH::ContactManifold &p_manifold, JPH::ContactSettings &p_settings) override;
			void OnContactRemoved(const JPH::SubShapeIDPair &p_subShapePair) override;

		private:
			/// @brief Converts a manifold into a CollisionEvent of the given type and queues it
			void QueueManifoldEvent(CollisionEventType p_type, const JPH::Body &p_body1, const JPH::Body &p_body2,
				const JPH::ContactManifold &p_manifold);

			Physics &m_owner;
		};

		/// @brief Runs the collision callbacks on the components of all queued collision events
		void DispatchCollisions();

		std::unique_ptr<JPH::TempAllocatorImpl> m_tempAllocator{};
		JPH::JobSystemThreadPool m_jobSystem{};
		JPH::PhysicsSystem m_physicsSystem{};
		BPLayerInterfaceImpl m_broadPhaseLayerInterface{};
		ObjectVsBroadPhaseLayerFilterImpl m_objectVsBroadphaseLayerFilter{};
		ObjectLayerPairFilterImpl m_objectVsObjectLayerFilter{};

		JPH::BodyInterface *m_bodyInterface{};

		CollisionListener m_collisionListener{ *this };
		std::mutex m_collisionEventsMutex{};
		std::vector<CollisionEvent> m_pendingCollisionEvents{};
		std::unordered_map<std::uint32_t, Scene::PhysicsComponent *> m_bodyComponents{};

	};
}