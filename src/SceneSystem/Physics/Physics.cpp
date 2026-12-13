#include <SceneSystem/Physics/Physics.hpp>

#include <Time.hpp>
#include <SceneSystem/Components/PhysicsComponent.hpp>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Core/JobSystemThreadPool.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/Physics/Body/BodyInterface.h>

Droplet::Physics::Physics(const Initializer p_initializer)
{
	Initialize(p_initializer);
}

void Droplet::Physics::Initialize(const std::uint32_t p_maxBodies, const std::uint32_t p_numBodyMutexes,
	const std::uint32_t p_maxBodyPairs, const std::uint32_t p_maxContactConstraints)
{
	m_tempAllocator = std::make_unique<JPH::TempAllocatorImpl>(10 * 1024 * 1024);
	m_jobSystem.Init(JPH::cMaxPhysicsJobs, JPH::cMaxPhysicsBarriers, std::thread::hardware_concurrency() - 1);

	m_physicsSystem.Init(p_maxBodies, p_numBodyMutexes, p_maxBodyPairs, p_maxContactConstraints,
		m_broadPhaseLayerInterface, m_objectVsBroadphaseLayerFilter, m_objectVsObjectLayerFilter);

	m_physicsSystem.SetContactListener(&m_collisionListener);
	m_bodyInterface = &m_physicsSystem.GetBodyInterface();
}

void Droplet::Physics::Initialize(const Initializer p_initializer)
{
	Initialize(p_initializer.maxBodies, p_initializer.numBodyMutexes, p_initializer.maxBodyPairs, p_initializer.maxContactConstraints);
}

void Droplet::Physics::FixedUpdate()
{
	m_physicsSystem.Update(Droplet::Time::Get().GetFixedDeltaTime(), 1, m_tempAllocator.get(), &m_jobSystem);
	DispatchCollisions();
}

void Droplet::Physics::RegisterBodyComponent(const JPH::BodyID p_bodyID, Scene::PhysicsComponent *p_component)
{
	m_bodyComponents[p_bodyID.GetIndexAndSequenceNumber()] = p_component;
}

void Droplet::Physics::UnregisterBodyComponent(const JPH::BodyID p_bodyID)
{
	m_bodyComponents.erase(p_bodyID.GetIndexAndSequenceNumber());
}

void Droplet::Physics::CollisionListener::OnContactAdded(const JPH::Body &p_body1, const JPH::Body &p_body2,
	const JPH::ContactManifold &p_manifold, [[maybe_unused]] JPH::ContactSettings &p_settings)
{
	QueueManifoldEvent(CollisionEventType::Enter, p_body1, p_body2, p_manifold);
}

void Droplet::Physics::CollisionListener::OnContactPersisted(const JPH::Body &p_body1, const JPH::Body &p_body2,
	const JPH::ContactManifold &p_manifold, [[maybe_unused]] JPH::ContactSettings &p_settings)
{
	QueueManifoldEvent(CollisionEventType::Stay, p_body1, p_body2, p_manifold);
}

void Droplet::Physics::CollisionListener::OnContactRemoved(const JPH::SubShapeIDPair &p_subShapePair)
{
	CollisionEvent event;
	event.type = CollisionEventType::Exit;
	event.body1 = p_subShapePair.GetBody1ID();
	event.body2 = p_subShapePair.GetBody2ID();

	std::lock_guard<std::mutex> lock(m_owner.m_collisionEventsMutex);
	m_owner.m_pendingCollisionEvents.push_back(std::move(event));
}

void Droplet::Physics::CollisionListener::QueueManifoldEvent(CollisionEventType p_type, const JPH::Body &p_body1, const JPH::Body &p_body2,
	const JPH::ContactManifold &p_manifold)
{
	CollisionEvent event;
	event.type = p_type;
	event.body1 = p_body1.GetID();
	event.body2 = p_body2.GetID();
	event.normal = JPHtoGLM(p_manifold.mWorldSpaceNormal);
	event.penetrationDepth = p_manifold.mPenetrationDepth;

	event.contactPoints.reserve(p_manifold.mRelativeContactPointsOn1.size());
	for (JPH::uint i = 0; i < p_manifold.mRelativeContactPointsOn1.size(); i++)
	{
		event.contactPoints.push_back(JPHtoGLM(JPH::Vec3(p_manifold.GetWorldSpaceContactPointOn1(i))));
	}

	std::lock_guard<std::mutex> lock(m_owner.m_collisionEventsMutex);
	m_owner.m_pendingCollisionEvents.push_back(std::move(event));
}

void Droplet::Physics::DispatchCollisions()
{
	std::vector<CollisionEvent> events;
	{
		std::lock_guard<std::mutex> lock(m_collisionEventsMutex);
		events.swap(m_pendingCollisionEvents);
	}

	// Looked up on every call, since a callback may destroy components
	auto findComponent = [this](const JPH::BodyID p_bodyID) -> Scene::PhysicsComponent *
	{
		auto it = m_bodyComponents.find(p_bodyID.GetIndexAndSequenceNumber());
		return it != m_bodyComponents.end() ? it->second : nullptr;
	};

	for (const CollisionEvent &event : events)
	{
		for (int side = 0; side < 2; side++)
		{
			const JPH::BodyID selfID = side == 0 ? event.body1 : event.body2;
			const JPH::BodyID otherID = side == 0 ? event.body2 : event.body1;

			Scene::PhysicsComponent *otherComponent = findComponent(otherID);
			if (otherComponent == nullptr || findComponent(selfID) == nullptr)
			{
				continue;
			}

			CollisionInfo info;
			info.normal = side == 0 ? event.normal : -event.normal;
			info.penetrationDepth = event.penetrationDepth;
			info.contactPoints = event.contactPoints;

			std::shared_ptr<Scene::Node> otherNode = otherComponent->GetOwner();
			if (Scene::PhysicsComponent *selfComponent = findComponent(selfID))
			{
				switch (event.type)
				{
				case CollisionEventType::Enter:
					selfComponent->OnCollisionEnter(otherNode, info);
					break;
				case CollisionEventType::Stay:
					selfComponent->OnCollisionStay(otherNode, info);
					break;
				case CollisionEventType::Exit:
					selfComponent->OnCollisionExit(otherNode, info);
					break;
				}
			}
		}
	}
}

void Droplet::Physics::SetGravity(const JPH::Vec3 p_gravityVector)
{
	m_physicsSystem.SetGravity(p_gravityVector);
}

void Droplet::Physics::SetGravity(const glm::vec3 p_gravityVector)
{
	m_physicsSystem.SetGravity(GLMtoJPH(p_gravityVector));
}

JPH::PhysicsSystem *Droplet::Physics::GetPhysicsSystem()
{
	return &m_physicsSystem;
}

JPH::BodyInterface *Droplet::Physics::GetBodyInterface()
{
	return m_bodyInterface;
}
