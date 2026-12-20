#pragma once

#include <SceneSystem/Component.hpp>

#include <Jolt/Jolt.h>
#include <Jolt/Physics/Collision/Shape/Shape.h>
#include <glm/glm.hpp>
#include <Resource/Types/MeshResource.hpp>
#include <SceneSystem/Physics/Physics.hpp>
#include <Transform.hpp>
#include <Jolt/Physics/Character/Character.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Collision/Shape/ConvexHullShape.h>
#include <Jolt/Physics/Collision/Shape/MeshShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <resource/GuidUtils.hpp>
#include <SceneSystem/Physics/MeshColliderManager.hpp>

namespace Droplet::Scene
{
	/// @brief A physics component for some shape
	class PhysicsComponent : public Component
	{
	public:
		enum class ShapeType : std::uint8_t
		{
			None,
			Box,
			Sphere,
			Capsule,
			Mesh,
			ConvexHull,
			Compound,
			Player
		};
		
		/// @brief A struct containing necessary data to create a compound shape collider
		struct CompoundShape
		{
			glm::vec3 Pos = glm::vec3(0.0f, 0.0f, 0.0f);
			glm::quat Rot = glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
			JPH::Ref<JPH::ShapeSettings> Shape = nullptr;
			
			ShapeType GetShapeType() const { return ShapeType; }
			
			void SetBoxShape(const JPH::Vec3 p_halfExtents)
			{
				Shape = new JPH::BoxShapeSettings(p_halfExtents);
				ShapeType = ShapeType::Box;
			}
			void SetBoxShape(const glm::vec3 p_halfExtents)
			{
				Shape = new JPH::BoxShapeSettings(GLMtoJPH(p_halfExtents));
				ShapeType = ShapeType::Box;
			}
			void SetSphereShape(const float p_radius)
			{
				Shape = new JPH::SphereShapeSettings(p_radius);
				ShapeType = ShapeType::Sphere;
			}
			void SetCapsuleShape(const float p_halfHeightOfCylinder, const float p_radius)
			{
				Shape = new JPH::CapsuleShapeSettings(p_halfHeightOfCylinder, p_radius);
				ShapeType = ShapeType::Capsule;
			}
			void SetMeshShape(const Droplet::GUID p_meshGuid)
			{
				Shape = new JPH::MeshShapeSettings(MeshColliderManager::Get().GetMeshSettings(p_meshGuid));
				ShapeType = ShapeType::Mesh;
			}
			void SetConvexHullShape(const Droplet::GUID p_meshGuid, float p_edgeRadius = 0.0f)
			{
				Shape = new JPH::ConvexHullShapeSettings(CreateConvexHullShapeSettings(p_meshGuid, p_edgeRadius));
				ShapeType = ShapeType::ConvexHull;
			}
			
		private:
			ShapeType ShapeType = ShapeType::None;
		};
		
		PhysicsComponent() = default;
		/// @brief Destructs the physics component by removing and destroying the physics body
		~PhysicsComponent() override;
		
		/// @brief Gets the type name of the component.
		/// @return The type name of the component.
		std::string_view GetTypeName() const override { return "PhysicsComponent"; }
		[[nodiscard]] std::string_view GetIcon() const override { return ICON_LC_ROCKET; }

		/// @brief Initializes the PhysicsComponent
		/// @param p_physics The Physics instance of the Scene where this component exists
		/// @param p_transform The transform of the Node this component is added to
		void Initialize(const std::weak_ptr<Physics> p_physics, Transform *p_transform);
		
		/// @brief Removes the collider body from the physics simulation
		void RemoveCollider();

		/// @brief Called on the first step a body starts colliding with another body
		/// @param p_otherNode The Node owning the other body
		/// @param p_info Information about the collision, the normal points from this body towards the other body
		virtual void OnCollisionEnter(std::shared_ptr<Node> p_otherNode, const Physics::CollisionInfo &p_info);
		/// @brief Called every simulation step while this body keeps colliding with another body
		/// @copydetails OnCollisionEnter
		virtual void OnCollisionStay(std::shared_ptr<Node> p_otherNode, const Physics::CollisionInfo &p_info);
		/// @brief Called when this body stops colliding with another body
		/// @param p_otherNode The Node owning the other body
		/// @param p_info Empty collision information, see Physics::CollisionInfo
		virtual void OnCollisionExit(std::shared_ptr<Node> p_otherNode, const Physics::CollisionInfo &p_info);
		
		// ---------- Set colliders ----------
		
		/// @brief Set a box collider
		/// @param p_halfExtents Vector of the half extents of the box
		/// @param p_offset The offset position from the nodes position
		void SetBoxCollider(const JPH::Vec3 p_halfExtents, const JPH::Vec3 &p_offset = JPH::Vec3(0.0f, 0.0f, 0.0f));
		/// @brief Set a box collider
		/// @param p_halfExtents Vector of the half extents of the box
		/// @param p_offset The offset position from the nodes position
		void SetBoxCollider(const glm::vec3 p_halfExtents, const JPH::Vec3 &p_offset = JPH::Vec3(0.0f, 0.0f, 0.0f));

		/// @brief Set a sphere collider
		/// @param p_radius Radius of the sphere
		/// @param p_offset The offset position from the nodes position
		void SetSphereCollider(const float p_radius, const JPH::Vec3 &p_offset = JPH::Vec3(0.0f, 0.0f, 0.0f));

		/// @brief Set a capsule collider
		/// @param p_halfHeightOfCylinder Half height of the cylinder part of the capsule
		/// @param p_radius Radius of the capsule
		/// @param p_offset The offset position from the nodes position
		void SetCapsuleCollider(const float p_halfHeightOfCylinder, const float p_radius, const JPH::Vec3 &p_offset = JPH::Vec3(0.0f, 0.0f, 0.0f));

		/// @brief Set a mesh collider
		/// @param p_meshGuid The GUID of the mesh
		/// @param p_offset The offset position from the nodes position
		void SetMeshCollider(const Droplet::GUID p_meshGuid, const JPH::Vec3 &p_offset = JPH::Vec3(0.0f, 0.0f, 0.0f));
		
		/// @brief Set a convex hull collider
		/// @param p_meshGuid The mesh resource to make a collider of
		/// @param p_edgeRadius The radius of the edges of the collider, zero and negative values defaults to Jolts value
		/// @param p_offset The offset position from the nodes position
		void SetConvexHullCollider(const Droplet::GUID p_meshGuid, float p_edgeRadius = 0.0f,
			const JPH::Vec3 &p_offset = JPH::Vec3(0.0f, 0.0f, 0.0f));
		
		/// @brief Set a compound shape collider, merges multiple shapes into one shape
		/// @param p_shapes A vector containing data for each shape
		void SetCompoundCollider(const std::vector<CompoundShape> &p_shapes);
		
		/// @brief Set a player collider in the shape of a capsule
		/// @param p_halfHeightOfCylinder Half height of the cylinder part of the capsule
		/// @param p_radius Radius of the capsule
		/// @param p_offset The offset position from the nodes position
		void SetPlayerCollider(const float p_halfHeightOfCylinder, const float p_radius, const JPH::Vec3 &p_offset = JPH::Vec3(0.0f, 0.0f, 0.0f));

		/// @brief Set the motion type of the physics body
		/// @param p_motionType The motion type to be set
		/// 
		/// A motion type defines how a body is allowed to move and interact with the physics simulation.
		/// Motion types:
		/// @li Static, Non-movable
		/// @li Kinematic, Movable using velocities only, does not respond to forces
		/// @li Dynamic, Responds to forces as a normal physics object
		void SetMotionType(const JPH::EMotionType p_motionType);

		/// @brief Set what the physics body can collide with
		/// @param p_objectLayer The object layer to be set
		void SetObjectLayer(const Layers p_objectLayer);
		
		/// @brief Activate or deactivate the physics body
		/// @param p_active True to activate, false to deactivate
		void SetActive(bool p_active);
		
		// ---------- Set physics ----------
		
		/// @brief Set the velocity to the physics body
		/// @note Use SetPlayerVelocity() to set the velocity on the player, otherwise some things may not work
		/// @param p_velocity The velocity vector
		void SetVelocity(const glm::vec3 &p_velocity);
		
		/// @brief Set the velocity to the player physics body
		/// @note Use this only for the player
		/// @param p_velocity The velocity vector
		void SetPlayerVelocity(const glm::vec3 &p_velocity);
		
		/// @brief Add velocity to the physics body
		/// @param p_velocity The velocity vector
		void AddVelocity(const glm::vec3 &p_velocity);
		
		/// @brief Add force to the physics body
		/// @param p_force The force vector
		void AddForce(const glm::vec3 &p_force);
		
		/// @brief Set friction
		/// @param p_friction The friction
		/// @note If p_friction is negative, it will be set to 0.0f
		void SetFriction(const float p_friction);
		
		/// @brief Set restitution to the physics body
		/// @param p_restitution The restitution
		void SetRestitution(const float p_restitution);

		/// @brief Set gravity factor to the physics body
		/// @param p_gravityFactor The gravity factor
		void SetGravityFactor(const float p_gravityFactor);
		
		/// @brief Set the mass
		/// @param p_mass The mass
		/// @note This updates the inertia to the body
		void SetMass(const float p_mass);
		
		// ---------- Get physics ----------
		
		/// @brief Get the velocity of the physics body
		/// @return A vector of the velocity
		glm::vec3 GetVelocity() const;
		
		/// @brief Get the velocity of the player physics body
		/// @return A vector of the velocity
		glm::vec3 GetPlayerVelocity() const;
		
		/// @brief Get the friction
		/// @return Friction number
		float GetFriction() const;
		
		/// @brief Get the restitution
		/// @return Restitution number
		float GetRestitution() const;

		/// @brief Get the gravity factor
		/// @return Gravity factor number
		float GetGravityFactor() const;
		
		/// @brief Get the mass
		/// @return Mass number
		float GetMass() const;

	protected:
		/// @brief Starts the component.
		void StartImpl() override;
		
		/// @brief Updates the component.
		void UpdateImpl() override;
		
		void FixedUpdateImpl() override;

		/// @brief Late updates the physics component.
		void LateUpdateImpl() override;
		
		void ActiveChangedImpl(const bool p_active) override;
		
		void RenderUIImpl() override;

		nlohmann::json SerializeImpl() override;
		void DeserializeImpl(nlohmann::json p_compJson) override;

	private:
		enum TransformSync
		{
			SyncPosition = 1 << 0,
			SyncRotation = 1 << 1,

			SyncNone = 0,
			SyncAll = SyncPosition | SyncRotation
		};

		/// @brief Helper function for creating collider body
		/// @param p_shapeSettings The shape settings for the collider body
		/// @param p_offset The offset position from the nodes position
		/// @throw std::runtime_error Mesh collider could not be created
		void CreateCollider(JPH::ShapeSettings *p_shapeSettings, const JPH::Vec3 &p_offset = JPH::Vec3(0.0f, 0.0f, 0.0f));

		/// @brief Sends transform changes from the game engine to Jolt
		void PushTransformToPhysics(TransformSync p_syncFlags = SyncAll);

		/// @brief Applies the simulated Jolt transform to the Node Transform
		void PullTransformFromPhysics(TransformSync p_syncFlags = SyncAll);

		/// @brief Draw the collider shape
		/// @note This does not draw mesh, convex hull, and compound colliders
		void DebugDrawShape();
		
		/// @brief Helper function creating convex hull shape settings
		/// @param p_meshGuid The mesh resource to make a collider of
		/// @param p_edgeRadius The radius of the edges of the collider, zero and negative values defaults to Jolts value
		static JPH::ConvexHullShapeSettings CreateConvexHullShapeSettings(const Droplet::GUID p_meshGuid, float p_edgeRadius = 0.0f);
		
		bool m_skipSyncFrame = false;

		ShapeType m_shapeType = ShapeType::None;
		JPH::EMotionType m_motion = JPH::EMotionType::Static;
		Layers m_layer = NON_MOVING;

		std::shared_ptr<Physics> m_physics;
		std::size_t m_transformPositionVersion = 0;
		std::size_t m_transformRotationVersion = 0;

		JPH::BodyID m_bodyID{JPH::BodyID::cInvalidBodyID};
		JPH::ShapeRefC m_shape{};
		JPH::Ref<JPH::Character> m_character;
		JPH::Vec3 m_offset{};
		
		// Linear interpolation positions
		glm::vec3 m_currentPos = glm::vec3(0.0f, 0.0f, 0.0f);
		glm::vec3 m_previousPos = glm::vec3(0.0f, 0.0f, 0.0f);
		
		glm::vec3 m_playerVelocity = glm::vec3(0.0f, 0.0f, 0.0f);
		glm::vec3 m_otherVelocity = glm::vec3(0.0f, 0.0f, 0.0f);
		
		Droplet::GUID m_meshGuid = C_INVALID_GUID;

		// Member variables solely for (de)serialization
		struct SerializeData
		{
			glm::vec3 halfExtents = glm::vec3(0.0f, 0.0f, 0.0f);
			float r = 0.0f;
			float h = 0.0f;
			float mass = 1.0f;
			JPH::BodyCreationSettings temp;
			float friction = temp.mFriction;
			float restitution = temp.mRestitution;
			float gravityFactor = 1.0f;
		} m_serializeData;
		bool m_isDeserialized = false;
		std::function<void(Droplet::GUID, JPH::Vec3, float)> m_function;
	};
}
