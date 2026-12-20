#include "PhysicsComponent.hpp"

#include <Time.hpp>
#include <SceneSystem/Node.hpp>
#include <SceneSystem/Scene.hpp>
#include <Components/ScriptComponent.hpp>
#include <ScriptSystem/ScriptSystem.hpp>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Collision/Shape/MeshShape.h>
#include <Jolt/Physics/Collision/Shape/ConvexHullShape.h>
#include <Jolt/Physics/Collision/Shape/StaticCompoundShape.h>
#include <Jolt/Physics/Character/Character.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <SceneSystem/Components/Render/MeshComponent.hpp>
#include <Jolt/Physics/Collision/Shape/RotatedTranslatedShape.h>
#include <Jolt/Physics/Collision/Shape/ScaledShape.h>
#include <SceneSystem/Physics/MeshColliderManager.hpp>
#include <resource/GuidUtils.hpp>
#include <Editor/ResourceSlot.hpp>
#include <Graphics/Debug/DebugDraw.hpp>

using namespace Droplet::Scene;
using namespace Droplet::Graphics::Debug;

PhysicsComponent::~PhysicsComponent()
{
	RemoveCollider();
}

void PhysicsComponent::Initialize(const std::weak_ptr<Physics> p_physics, Transform *p_transform)
{
	m_physics = p_physics.lock();
}

void PhysicsComponent::OnCollisionEnter(std::shared_ptr<Node> p_otherNode, const Physics::CollisionInfo &p_info)
{
	std::vector<std::shared_ptr<ScriptComponent>> scripts = GetOwner()->GetComponents<ScriptComponent>();

	for (const auto &script : scripts)
	{
		Script::ScriptSystem::Get().CollisionEnterComponentScript(script.get(), Droplet::Time::Get().GetFixedDeltaTime(), p_otherNode, p_info);
	}
}

void PhysicsComponent::OnCollisionStay(std::shared_ptr<Node> p_otherNode, const Physics::CollisionInfo &p_info)
{
	std::vector<std::shared_ptr<ScriptComponent>> scripts = GetOwner()->GetComponents<ScriptComponent>();

	for (const auto &script : scripts)
	{
		Script::ScriptSystem::Get().CollisionStayComponentScript(script.get(), Droplet::Time::Get().GetFixedDeltaTime(), p_otherNode, p_info);
	}
}

void PhysicsComponent::OnCollisionExit(std::shared_ptr<Node> p_otherNode, const Physics::CollisionInfo &p_info)
{
	std::vector<std::shared_ptr<ScriptComponent>> scripts = GetOwner()->GetComponents<ScriptComponent>();

	for (const auto &script : scripts)
	{
		Script::ScriptSystem::Get().CollisionExitComponentScript(script.get(), Droplet::Time::Get().GetFixedDeltaTime(), p_otherNode, p_info);
	}
}

void PhysicsComponent::SetBoxCollider(const JPH::Vec3 p_halfExtents, const JPH::Vec3 &p_offset)
{
	if (!m_bodyID.IsInvalid())
	{
		RemoveCollider();
	}

	JPH::Ref<JPH::BoxShapeSettings> boxSettings = new JPH::BoxShapeSettings(p_halfExtents);
	CreateCollider(boxSettings, p_offset);
	m_shapeType = ShapeType::Box;
	m_serializeData.halfExtents.x = p_halfExtents.GetX();
	m_serializeData.halfExtents.y = p_halfExtents.GetY();
	m_serializeData.halfExtents.z = p_halfExtents.GetZ();
}

void PhysicsComponent::SetBoxCollider(const glm::vec3 p_halfExtents, const JPH::Vec3 &p_offset)
{
	SetBoxCollider(JPH::Vec3(p_halfExtents.x, p_halfExtents.y, p_halfExtents.z), p_offset);
}

void PhysicsComponent::SetSphereCollider(const float p_radius, const JPH::Vec3 &p_offset)
{
	if (!m_bodyID.IsInvalid())
	{
		RemoveCollider();
	}

	JPH::Ref<JPH::SphereShapeSettings> sphereSettings = new JPH::SphereShapeSettings(p_radius);
	CreateCollider(sphereSettings, p_offset);
	m_shapeType = ShapeType::Sphere;
	m_serializeData.r = p_radius;
}

void PhysicsComponent::SetCapsuleCollider(const float p_halfHeightOfCylinder, const float p_radius, const JPH::Vec3 &p_offset)
{
	if (!m_bodyID.IsInvalid())
	{
		RemoveCollider();
	}

	JPH::Ref<JPH::CapsuleShapeSettings> capsuleSettings = new JPH::CapsuleShapeSettings(p_halfHeightOfCylinder, p_radius);
	CreateCollider(capsuleSettings, p_offset);
	m_shapeType = ShapeType::Capsule;
	m_serializeData.h = p_halfHeightOfCylinder;
	m_serializeData.r = p_radius;
}

void PhysicsComponent::SetMeshCollider(const Droplet::GUID p_meshGuid, const JPH::Vec3 &p_offset)
{
	if (!m_bodyID.IsInvalid())
	{
		RemoveCollider();
	}
	
	JPH::Ref<JPH::MeshShapeSettings> meshSettings = new JPH::MeshShapeSettings(MeshColliderManager::Get().GetMeshSettings(p_meshGuid));
	
	CreateCollider(meshSettings, p_offset);
	m_shapeType = ShapeType::Mesh;
	m_meshGuid = p_meshGuid;
}

void PhysicsComponent::SetConvexHullCollider(const Droplet::GUID p_meshGuid, float p_edgeRadius, const JPH::Vec3 &p_offset)
{
	if (!m_bodyID.IsInvalid())
	{
		RemoveCollider();
	}
	
	JPH::Ref<JPH::ConvexHullShapeSettings> convexSettings = new JPH::ConvexHullShapeSettings(CreateConvexHullShapeSettings(p_meshGuid, p_edgeRadius));
	CreateCollider(convexSettings, p_offset);
	m_shapeType = ShapeType::ConvexHull;
	m_meshGuid = p_meshGuid;
	m_serializeData.r = p_edgeRadius;
}

void PhysicsComponent::SetCompoundCollider(const std::vector<CompoundShape> &p_shapes)
{
	if (!m_bodyID.IsInvalid())
	{
		RemoveCollider();
	}
	
	JPH::Ref<JPH::StaticCompoundShapeSettings> compoundSettings = new JPH::StaticCompoundShapeSettings();
	for (const CompoundShape &shape : p_shapes)
	{
		compoundSettings->AddShape(GLMtoJPH(shape.Pos), GLMtoJPH(shape.Rot), shape.Shape);
	}
	
	CreateCollider(compoundSettings);
	m_shapeType = ShapeType::Compound;
}

void PhysicsComponent::SetPlayerCollider(const float p_halfHeightOfCylinder, const float p_radius,
	const JPH::Vec3& p_offset)
{
	if (!m_bodyID.IsInvalid())
	{
		RemoveCollider();
	}
	
	JPH::Ref<JPH::CharacterSettings> characterSettings = new JPH::CharacterSettings();
	characterSettings->mShape = new JPH::CapsuleShape(p_halfHeightOfCylinder, p_radius);
	characterSettings->mLayer = Layers::MOVING;
	characterSettings->mMass = 80.0f;
	characterSettings->mFriction = 1.0f;
	characterSettings->mMaxSlopeAngle = JPH::DegreesToRadians(50.0f);
	m_character = new JPH::Character(
		characterSettings,
		GLMtoJPH(GetTransform().GetPosition()),
		GLMtoJPH(GetTransform().GetRotation()),
		0,
		m_physics->GetPhysicsSystem());
	m_character->AddToPhysicsSystem(JPH::EActivation::Activate);
	
	m_bodyID = m_character->GetBodyID();
	m_physics->RegisterBodyComponent(m_bodyID, this);
	
	m_shapeType = ShapeType::Player;
	m_serializeData.h = p_halfHeightOfCylinder;
	m_serializeData.r = p_radius;
	SetMotionType(JPH::EMotionType::Dynamic);
	SetObjectLayer(Layers::MOVING);
	
	m_serializeData.mass = characterSettings->mMass;
	m_serializeData.friction = characterSettings->mFriction;
	m_serializeData.restitution = 0.0f;
	
	m_serializeData.mass = characterSettings->mMass;
	m_serializeData.friction = characterSettings->mFriction;
	m_serializeData.restitution = 0.0f;
	
	m_currentPos = GetTransform().GetPosition(Transform::Space::World);
	m_previousPos = m_currentPos;

	m_transformPositionVersion = GetTransform().GetPositionVersion();
	m_transformRotationVersion = GetTransform().GetRotationVersion();
}

void PhysicsComponent::SetMotionType(const JPH::EMotionType p_motionType)
{
	m_motion = p_motionType;
	m_physics->GetBodyInterface()->SetMotionType(m_bodyID, p_motionType, JPH::EActivation::Activate);
}

void PhysicsComponent::SetObjectLayer(const Layers p_objectLayer)
{
	m_physics->GetBodyInterface()->SetObjectLayer(m_bodyID, p_objectLayer);
	m_layer = p_objectLayer;
}

void PhysicsComponent::SetActive(bool p_active)
{
	if (p_active)
	{
		m_physics->GetBodyInterface()->ActivateBody(m_bodyID);
	}
	else
	{
		m_physics->GetBodyInterface()->DeactivateBody(m_bodyID);
	}
}

void PhysicsComponent::RemoveCollider()
{
	if (m_shapeType != ShapeType::None && !m_bodyID.IsInvalid())
	{
		if (m_shapeType == ShapeType::Mesh || m_shapeType == ShapeType::ConvexHull)
		{
			MeshColliderManager::Get().UnloadMeshSetting(m_meshGuid);
		}
		
		m_physics->UnregisterBodyComponent(m_bodyID);
		
		if (m_character != nullptr)
		{
			m_character->RemoveFromPhysicsSystem();
		}
		else
		{
			JPH::BodyInterface *bodyInterface = m_physics->GetBodyInterface();
			bodyInterface->RemoveBody(m_bodyID);
			bodyInterface->DestroyBody(m_bodyID);
			m_bodyID = JPH::BodyID();
		}
		
		m_shapeType = ShapeType::None;
		return;
	}
	
	m_function = nullptr;
	if (m_isDeserialized && m_bodyID.IsInvalid())
	{
		if (m_shapeType == ShapeType::Mesh || m_shapeType == ShapeType::ConvexHull)
		{
			MeshColliderManager::Get().UnloadMeshSetting(m_meshGuid);
		}
		m_shapeType = ShapeType::None;
		m_meshGuid = C_INVALID_GUID;
	}
}

void PhysicsComponent::SetVelocity(const glm::vec3 &p_velocity)
{
	m_otherVelocity = p_velocity;
}

void PhysicsComponent::SetPlayerVelocity(const glm::vec3 &p_velocity)
{
	m_playerVelocity = p_velocity;
}

void PhysicsComponent::AddVelocity(const glm::vec3 &p_velocity)
{
	if (m_character != nullptr)
	{
		m_character->AddLinearVelocity(GLMtoJPH(p_velocity));
	}
	else
	{
		JPH::BodyInterface *bodyInterface = m_physics->GetBodyInterface();
		bodyInterface->AddLinearVelocity(m_bodyID, GLMtoJPH(p_velocity));
	}
}

void PhysicsComponent::AddForce(const glm::vec3 &p_force)
{
	JPH::BodyInterface *bodyInterface = m_physics->GetBodyInterface();
	bodyInterface->AddForce(m_bodyID, GLMtoJPH(p_force));
}

void PhysicsComponent::SetFriction(const float p_friction)
{
	const float friction = p_friction < 0.0f ? 0.0f : p_friction;
	JPH::BodyInterface *bodyInterface = m_physics->GetBodyInterface();
	bodyInterface->SetFriction(m_bodyID, friction);
	m_serializeData.friction = p_friction;
}

void PhysicsComponent::SetRestitution(const float p_restitution)
{
	JPH::BodyInterface *bodyInterface = m_physics->GetBodyInterface();
	bodyInterface->SetRestitution(m_bodyID, p_restitution);
	m_serializeData.restitution = p_restitution;
}

void PhysicsComponent::SetGravityFactor(const float p_gravityFactor)
{
	m_serializeData.gravityFactor = p_gravityFactor;

	JPH::BodyInterface *bodyInterface = m_physics->GetBodyInterface();
	bodyInterface->SetGravityFactor(m_bodyID, p_gravityFactor);
}

void PhysicsComponent::SetMass(const float p_mass)
{
	if (m_motion == JPH::EMotionType::Static)
	{
		return;
	}
	
	JPH::BodyLockWrite lock(m_physics->GetPhysicsSystem()->GetBodyLockInterface(), m_bodyID);
	
	if (lock.Succeeded())
	{
		JPH::Body &body = lock.GetBody();
		
		JPH::MotionProperties *motionProperties = body.GetMotionProperties();
		
		JPH::MassProperties massProperties = body.GetShape()->GetMassProperties();
		
		massProperties.ScaleToMass(p_mass);

		if (m_shapeType == ShapeType::Player)
		{
			JPH::EAllowedDOFs allowedDoFs = motionProperties->GetAllowedDOFs();
			motionProperties->SetMassProperties(allowedDoFs, massProperties);
		}
		else
		{
			motionProperties->SetMassProperties(JPH::EAllowedDOFs::All, massProperties);
		}
		
		m_serializeData.mass = p_mass;
	}
}

glm::vec3 PhysicsComponent::GetVelocity() const
{
	return JPHtoGLM(m_physics->GetBodyInterface()->GetLinearVelocity(m_bodyID));
}

glm::vec3 PhysicsComponent::GetPlayerVelocity() const
{
	return m_playerVelocity;
}

float PhysicsComponent::GetFriction() const
{
	return m_physics->GetBodyInterface()->GetFriction(m_bodyID);
}

float PhysicsComponent::GetRestitution() const
{
	return m_physics->GetBodyInterface()->GetRestitution(m_bodyID);
}

float Droplet::Scene::PhysicsComponent::GetGravityFactor() const
{
	return m_physics->GetBodyInterface()->GetGravityFactor(m_bodyID);
}

float PhysicsComponent::GetMass() const
{
	if (m_motion == JPH::EMotionType::Static)
	{
		return 0.0f;
	}
	
	JPH::BodyLockWrite lock(m_physics->GetPhysicsSystem()->GetBodyLockInterface(), m_bodyID);
	
	if (!lock.Succeeded())
	{
		return 0.0f;
	}
	
	JPH::Body &body = lock.GetBody();
	JPH::MotionProperties *motionProperties = body.GetMotionProperties();
	if (motionProperties == nullptr)
	{
		return 0.0f;
	}
	
	const float inverseMass = motionProperties->GetInverseMass();
	return inverseMass > 0.0f ? 1.0f / inverseMass : 0.0f;
}

void PhysicsComponent::StartImpl()
{
	m_physics = GetOwner()->GetScene()->GetPhysics().lock();
	if (m_physics == nullptr)
	{
		GetOwner()->GetScene()->InitializePhysics();
		m_physics = GetOwner()->GetScene()->GetPhysics().lock();
	}

	if (m_shapeType != ShapeType::None && m_bodyID.IsInvalid())
	{
		PushTransformToPhysics();
	}
}

void PhysicsComponent::UpdateImpl()
{
	glm::vec3 velocity = m_playerVelocity + m_otherVelocity;
	if (m_character != nullptr)
	{
		m_character->SetLinearVelocity(GLMtoJPH(velocity));
	}
	else
	{
		JPH::BodyInterface *bodyInterface = m_physics->GetBodyInterface();
		bodyInterface->SetLinearVelocity(m_bodyID, GLMtoJPH(velocity));
	}
	
	if (m_function != nullptr)
	{
		if (ResourceManager::GetInstance().LoadResource<MeshResource>(m_meshGuid).IsReady())
		{
			m_function(m_meshGuid, m_offset, m_serializeData.r);
			m_function = nullptr;
		}
		else
		{
			m_skipSyncFrame = true;
		}
	}
	
	TransformSync syncFlags = SyncNone;
	if (GetTransform().IsPositionOutdated(m_transformPositionVersion)) syncFlags = (TransformSync)(syncFlags | SyncPosition);
	if (GetTransform().IsRotationOutdated(m_transformRotationVersion)) syncFlags = (TransformSync)(syncFlags | SyncRotation);

	PushTransformToPhysics(syncFlags);
}

void PhysicsComponent::FixedUpdateImpl()
{
	if (m_character != nullptr)
	{
		m_character->PostSimulation(0.05f);
	}

	if (m_skipSyncFrame)
	{
		m_skipSyncFrame = false;
		return;
	}

	TransformSync syncFlags = SyncNone;
	if (GetTransform().IsPositionOutdated(m_transformPositionVersion)) syncFlags = (TransformSync)(syncFlags | SyncPosition);
	if (GetTransform().IsRotationOutdated(m_transformRotationVersion)) syncFlags = (TransformSync)(syncFlags | SyncRotation);

	if (syncFlags == SyncNone)
	{
		m_previousPos = m_currentPos;
		PullTransformFromPhysics();
	}
}

void PhysicsComponent::LateUpdateImpl()
{
	const static Time &time = Time::Get();
	const float alpha = time.GetFixedTimeAccumulator() / time.GetFixedDeltaTime();

	TransformSync syncFlags = SyncNone;
	if (GetTransform().IsPositionOutdated(m_transformPositionVersion)) syncFlags = (TransformSync)(syncFlags | SyncPosition);
	if (GetTransform().IsRotationOutdated(m_transformRotationVersion)) syncFlags = (TransformSync)(syncFlags | SyncRotation);

	if (syncFlags != SyncNone)
	{
		// Transform was modified outside of the physics system, since the last LateUpdate. 
		// We need to push the new transform to the physics system and update the previous and current positions accordingly.
		PushTransformToPhysics();
	}
	else
	{
		const glm::vec3 lerpPos = glm::mix(m_previousPos, m_currentPos, alpha);
		GetTransform().SetPosition(lerpPos, Transform::Space::World);
		m_transformPositionVersion = GetTransform().GetPositionVersion();
		m_transformRotationVersion = GetTransform().GetRotationVersion();
	}
}

void PhysicsComponent::ActiveChangedImpl(const bool p_active)
{
	if (p_active)
	{
		m_physics->GetBodyInterface()->ActivateBody(m_bodyID);
	}
	else
	{
		m_physics->GetBodyInterface()->DeactivateBody(m_bodyID);
	}
}

void PhysicsComponent::RenderUIImpl()
{
#ifdef _EDITOR
	DebugDrawShape();

	if (m_shapeType != ShapeType::None)
	{
		// Display the current collider shape
		{
			std::string shapeType = "Shape type: ";
			switch (m_shapeType)
			{
			case ShapeType::Box:
				shapeType += "Box";
				break;
			case ShapeType::Sphere:
				shapeType += "Sphere";
				break;
			case ShapeType::Capsule:
				shapeType += "Capsule";
				break;
			case ShapeType::Mesh:
				shapeType += "Mesh";
				break;
			case ShapeType::ConvexHull:
				shapeType += "Convex Hull";
				break;
			case ShapeType::Compound:
				shapeType += "Compound";
				break;
			case ShapeType::Player:
				shapeType += "Player";
				break;
			case ShapeType::None:
				break;
			}
		
			ImGui::Text(shapeType.data());
		}
		
		// Display the current motion type 
		std::string motionText = "Motion type: ";
		switch (m_motion)
		{
		case JPH::EMotionType::Static:
			motionText += "Static";
			break;
		case JPH::EMotionType::Kinematic:
			motionText += "Kinematic";
			break;
		case JPH::EMotionType::Dynamic:
			motionText += "Dynamic";
			break;
		}
		ImGui::Text(motionText.c_str());
	
		// Display the current layer type
		std::string layerText = "Layer type: ";
		switch (m_layer)
		{
		case NON_MOVING: 
			layerText += "Non-moving";
			break;
		case MOVING: 
			layerText += "Moving";
			break;
		case NUM_LAYERS: 
			layerText += "NumLayers";
			break;
		}
		ImGui::Text(layerText.c_str());

		ImGui::NewLine();
		
		// Display and apply MotionType and ObjectLayer
		const char* motionTypes[] = { "Static", "Kinematic", "Dynamic" };
		const char* objectLayers[] = { "Non-moving", "Moving", "NumLayers" };
		static int motionSelectedIdx = static_cast<int>(m_motion);
		static int layerSelectedIdx = m_layer;
		
		const char* motionPreview = motionTypes[motionSelectedIdx];
		const char* layerPreview = objectLayers[layerSelectedIdx];
		
		if (ImGui::BeginCombo("Motion type", motionPreview, 0))
		{
			for (int n = 0; n < IM_COUNTOF(motionTypes); n++)
			{
				const bool isSelected = (motionSelectedIdx == n);
				if (ImGui::Selectable(motionTypes[n], isSelected))
				{
					motionSelectedIdx = n;
				}
				
				if (isSelected)
				{
					ImGui::SetItemDefaultFocus();
				}
			}
			ImGui::EndCombo();
		}
		
		if (ImGui::BeginCombo("Object layer", layerPreview, 0))
		{
			for (int n = 0; n < IM_COUNTOF(objectLayers); n++)
			{
				const bool isSelected = (layerSelectedIdx == n);
				if (ImGui::Selectable(objectLayers[n], isSelected))
				{
					layerSelectedIdx = n;
				}
				
				if (isSelected)
				{
					ImGui::SetItemDefaultFocus();
				}
			}
			ImGui::EndCombo();
		}
		
		JPH::EMotionType motion = m_motion;
		switch (static_cast<JPH::EMotionType>(motionSelectedIdx))
		{
		case JPH::EMotionType::Static: 
			motion = JPH::EMotionType::Static;
			break;
		case JPH::EMotionType::Kinematic: 
			motion = JPH::EMotionType::Kinematic;
			break;
		case JPH::EMotionType::Dynamic: 
			motion = JPH::EMotionType::Dynamic;
			break;
		}
		
		Layers layer = m_layer;
		switch (layerSelectedIdx)
		{
		case NON_MOVING: 
			layer = NON_MOVING;
			break;
		case MOVING: 
			layer = MOVING;
			break;
		case NUM_LAYERS: 
			layer = NUM_LAYERS;
			break;
		default:
			break;
		}
		
		if (ImGui::Button("Apply Motion and Layer"))
		{
			SetMotionType(motion);
			SetObjectLayer(layer);
		}
		
		ImGui::NewLine();
		
		// Body settings
		if (m_motion != JPH::EMotionType::Static && ImGui::DragFloat("Mass", &m_serializeData.mass, 0.1f, 0.0f))
		{
			SetMass(m_serializeData.mass);
		}
		if (ImGui::DragFloat("Friction", &m_serializeData.friction, 0.1f, 0.0f))
		{
			SetFriction(m_serializeData.friction);
		}
		if (ImGui::DragFloat("Restitution", &m_serializeData.restitution, 0.1f, 0.0f))
		{
			SetRestitution(m_serializeData.restitution);
		}
		if (ImGui::DragFloat("Gravity Factor", &m_serializeData.gravityFactor, 0.1f, 0.0f))
		{
			SetGravityFactor(m_serializeData.gravityFactor);
		}
		
		ImGui::NewLine();
		
		// Display remove collider button
		if (ImGui::Button("Remove Collider Body"))
		{
			RemoveCollider();
		}
		
		return;
	}
	
	// ========== Collider type menu ==========
	if (m_meshGuid != C_INVALID_GUID && m_shape == nullptr)
	{
		ImGui::TextWrapped("This component contains a mesh/convex hull collider which has not been loaded. Play the scene to load the collider.");
		return;
	}
	
	const char* colliderTypes[] = { "Box", "Sphere", "Capsule", "Mesh", "Convex Hull", "Compound", "Player" };
	static int selectedColliderIdx = 0; // Here we store our selection data as an index.

	const char* comboPreviewValue1 = colliderTypes[selectedColliderIdx];
	if (ImGui::BeginCombo("Collider Type", comboPreviewValue1, 0))
	{
		for (int n = 0; n < IM_COUNTOF(colliderTypes); n++)
		{
			const bool isSelected = (selectedColliderIdx == n);
			if (ImGui::Selectable(colliderTypes[n], isSelected))
			{
				selectedColliderIdx = n;
			}

			// Set the initial focus when opening the combo (scrolling + keyboard navigation focus)
			if (isSelected)
			{
				ImGui::SetItemDefaultFocus();
			}
		}
		ImGui::EndCombo();
	}
	
	// ========== Collider settings ==========
	static float x = 0.0f;
	static float y = 0.0f;
	static float z = 0.0f;
	static float r = 0.0f;
	static float h = 0.0f;
	static float offsetX = 0.0f;
	static float offsetY = 0.0f;
	static float offsetZ = 0.0f;
	Droplet::GUID guid = 0;
	std::shared_ptr<Node> node = GetOwner();
	std::vector<std::shared_ptr<MeshComponent>> meshComponents = node->GetComponents<MeshComponent>();
	static std::vector<CompoundShape> compoundShapes{};
	static std::size_t selectedMeshIdx = 0; // Here we store our selection data as an index.
	switch (selectedColliderIdx)
	{
	case 0: // Box collider
		{
			static bool fitToBounds = false;
			ImGui::Checkbox("Fit to Bounds", &fitToBounds);
			
			if (fitToBounds)
			{
				const NodeBounds *bounds = GetOwner()->GetBounds();
				const Math::AABB &aabb = bounds->GetAABB();
				const glm::vec3 center = aabb.center;
				const glm::vec3 extents = aabb.extents;
				x = extents.x;
				y = extents.y;
				z = extents.z;
				
				offsetX = center.x;
				offsetY = center.y;
				offsetZ = center.z;
			}
			else
			{
				ImGui::TextWrapped("Input half extents:");
				ImGui::InputFloat("x##0", &x, 0.01f, 1.0f, "%.3f");
				ImGui::InputFloat("y##0", &y, 0.01f, 1.0f, "%.3f");
				ImGui::InputFloat("z##0", &z, 0.01f, 1.0f, "%.3f");
			}
			break;
		}
	case 1: // Sphere collider
		{
			ImGui::TextWrapped("Input radius:");
			ImGui::InputFloat("Radius##0", &r, 0.01f, 1.0f, "%.3f");
			break;
		}
	case 2: // Capsule collider
		{
			ImGui::TextWrapped("Input capsule radius and cylinder height:");
			ImGui::InputFloat("Radius##0", &r, 0.01f, 1.0f, "%.3f");
			ImGui::InputFloat("Cylinder height##0", &h, 0.1f, 1.0f, "%.3f");
			break;
		}
	case 4: // Convex hull collider
		{
			if (!meshComponents.empty())
			{
				ImGui::TextWrapped("Input edge radius:");
				ImGui::InputFloat("Radius##0", &r, 0.01f, 1.0f, "%.3f");
				ImGui::SetItemTooltip("Values <= 0.0 sets to default value of %.2f", JPH::cDefaultConvexRadius);
			}
		}
	case 3: // Mesh collider
		{   
			if (meshComponents.empty())
			{
				ImGui::TextWrapped("There's no mesh component on this node!");
			}
			else
			{
				std::vector<std::string> meshNames;
				meshNames.reserve(meshComponents.size());
				for (const std::shared_ptr<MeshComponent> &m : meshComponents)
				{
					Droplet::MetaEntry metaEntry{};
					if (Droplet::ResourceManager::GetInstance().GetResourceMetaEntry(m->GetMeshGUID(), metaEntry))
					{
						meshNames.push_back(metaEntry.displayName);
					}
				}
				
				if (meshComponents.size() != meshNames.size())
				{
					ImGui::TextWrapped("There's no valid mesh components on this node!");
					break;
				}

				ImGui::TextWrapped("Choose mesh:");
				
				// Pass in the preview value visible before opening the combo (it could technically be different contents or not pulled from items[])
				const char* comboPreviewValue2 = meshNames[selectedMeshIdx].c_str();
				if (ImGui::BeginCombo("Mesh GUID", comboPreviewValue2, 0))
				{
					for (std::size_t n = 0; n < meshComponents.size(); n++)
					{
						const bool isSelected = (selectedMeshIdx == n);
						if (meshNames[n].empty())
						{
							meshNames[n] = "##" + std::to_string(n);
						}
						if (ImGui::Selectable(meshNames[n].c_str(), isSelected))
						{
							selectedMeshIdx = n;
						}

						// Set the initial focus when opening the combo (scrolling + keyboard navigation focus)
						if (isSelected)
						{
							ImGui::SetItemDefaultFocus();
						}
					}
					ImGui::EndCombo();
				}
			}
			
			break;
		}
	case 5: // Compound collider
		{
			if (ImGui::Button("Empty list"))
			{
				compoundShapes.clear();
			}
			
			CompoundShape compoundShape{};
			static float shapePosX = 0.0f;
			static float shapePosY = 0.0f;
			static float shapePosZ = 0.0f;
			static float shapeRotW = 1.0f;
			static float shapeRotX = 0.0f;
			static float shapeRotY = 0.0f;
			static float shapeRotZ = 0.0f;
			
			ImGui::NewLine();
			ImGui::Text("Input shape position:");
			ImGui::InputFloat("x##1", &shapePosX, 0.01f, 1.0f, "%.3f");
			ImGui::InputFloat("y##1", &shapePosY, 0.01f, 1.0f, "%.3f");
			ImGui::InputFloat("z##1", &shapePosZ, 0.01f, 1.0f, "%.3f");
			
			ImGui::NewLine();
			ImGui::Text("Input shape rotation:");
			ImGui::InputFloat("w##0", &shapeRotW, 0.01f, 1.0f, "%.3f");
			ImGui::InputFloat("x##2", &shapeRotX, 0.01f, 1.0f, "%.3f");
			ImGui::InputFloat("y##2", &shapeRotY, 0.01f, 1.0f, "%.3f");
			ImGui::InputFloat("z##2", &shapeRotZ, 0.01f, 1.0f, "%.3f");
			
			static std::string displayName = "";
			static Droplet::GUID currentGUID = Droplet::C_INVALID_GUID;
			static std::string newName = "";
			static Droplet::GUID newGUID{};
			static int selectedColliderIdx1 = 0; // Here we store our selection data as an index.
			
			ImGui::NewLine();
			ImGui::Separator();
			ImGui::TextWrapped("Choose shape:");
			
			const char* comboPreviewValue2 = colliderTypes[selectedColliderIdx1];
			if (ImGui::BeginCombo("Collider Type##1", comboPreviewValue2, 0))
			{
				for (int n = 0; n < IM_COUNTOF(colliderTypes) - 1; n++)
				{
					const bool isSelected = (selectedColliderIdx1 == n);
					if (ImGui::Selectable(colliderTypes[n], isSelected))
					{
						selectedColliderIdx1 = n;
					}

					// Set the initial focus when opening the combo (scrolling + keyboard navigation focus)
					if (isSelected)
					{
						ImGui::SetItemDefaultFocus();
					}
				}
				ImGui::EndCombo();
			}
			
			static float x1 = 0.0f;
			static float y1 = 0.0f;
			static float z1 = 0.0f;
			static float r1 = 0.0f;
			static float h1 = 0.0f;
			
			switch (selectedColliderIdx1)
			{
			case 0: // Box collider
				{
					ImGui::TextWrapped("Input half extents:");
					ImGui::InputFloat("x##3", &x1, 0.01f, 1.0f, "%.3f");
					ImGui::InputFloat("y##3", &y1, 0.01f, 1.0f, "%.3f");
					ImGui::InputFloat("z##3", &z1, 0.01f, 1.0f, "%.3f");
					break;
				}
			case 1: // Sphere collider
				{
					ImGui::TextWrapped("Input radius:");
					ImGui::InputFloat("Radius##1", &r1, 0.01f, 1.0f, "%.3f");
					break;
				}
			case 2: // Capsule collider
				{
					ImGui::TextWrapped("Input capsule radius and cylinder height:");
					ImGui::InputFloat("Radius##1", &r1, 0.01f, 1.0f, "%.3f");
					ImGui::InputFloat("Cylinder height##1", &h1, 0.1f, 1.0f, "%.3f");
					break;
				}
			case 4: // Convex hull collider
				{
					if (!meshComponents.empty())
					{
						ImGui::Text("Input edge radius:");
						ImGui::InputFloat("Radius##1", &r1, 0.01f, 1.0f, "%.3f");
						ImGui::SetItemTooltip("Values <= 0.0 sets to default value of %.2f", JPH::cDefaultConvexRadius);
					}
				}
			case 3:
				if (ImGui::BeginTable("MeshProps", 2, ImGuiTableFlags_SizingStretchProp))
				{
					ImGui::TableSetupColumn("label", ImGuiTableColumnFlags_WidthFixed, 80.0f);
					ImGui::TableSetupColumn("value", ImGuiTableColumnFlags_WidthStretch);
				
					if (ResourceSlot(
						"Mesh",
						currentGUID,
						displayName,
						newGUID,
						newName,
						Droplet::StaticResourceType::Mesh))
					{
						currentGUID = newGUID;
						displayName = newName;
					}
					ImGui::EndTable();
				}
				break;
			}
			
			static bool displayError = false;
			if (ImGui::Button("Add shape"))
			{
				compoundShape.Pos = glm::vec3(shapePosX, shapePosY, shapePosZ);
				compoundShape.Rot = glm::quat(shapeRotW, shapeRotX, shapeRotY, shapeRotZ);
				switch (selectedColliderIdx1)
				{
				case 0: // Box collider
					if (x1 == 0.0f || y1 == 0.0f || z1 == 0.0f)
					{
						displayError = true;
						break;
					}
					compoundShape.SetBoxShape(glm::vec3(x, y, z));
					displayError = false;
					break;
				case 1: // Sphere collider
					if (r1 == 0.0f)
					{
						displayError = true;
						break;
					}
					displayError = false;
					compoundShape.SetSphereShape(r);
					break;
				case 2: // Capsule collider
					if (r1 == 0.0f || h1 == 0.0f)
					{
						displayError = true;
						break;
					}
					compoundShape.SetCapsuleShape(r, h);
					displayError = false;
					break;
				case 3: // Mesh collider
					if (newGUID == Droplet::C_INVALID_GUID)
					{
						displayError = true;
						break;
					}
					compoundShape.SetMeshShape(newGUID);
					displayError = false;
					break;
				case 4:
					if (newGUID == Droplet::C_INVALID_GUID)
					{
						displayError = true;
						break;
					}
					compoundShape.SetConvexHullShape(newGUID, r);
					displayError = false;
					break;
				default:
					break;
				}
				
				if (!displayError)
				{
					compoundShapes.push_back(compoundShape);
					m_meshGuid = newGUID;
				}
			}
			
			if (displayError)
			{
				ImGui::Text("Error: Invalid collider settings!");
			}
			
			ImGui::Separator();
			
			ImGui::Text("List of colliders:");
			
			// Display all compound shapes
			for (CompoundShape &cs : compoundShapes)
			{
				std::string shapeType = "Shape type: ";
				switch (cs.GetShapeType())
				{
				case ShapeType::Box:
					shapeType += "Box";
					break;
				case ShapeType::Sphere:
					shapeType += "Sphere";
					break;
				case ShapeType::Capsule:
					shapeType += "Capsule";
					break;
				case ShapeType::Mesh:
					shapeType += "Mesh";
					break;
				case ShapeType::ConvexHull:
					shapeType += "Convex Hull";
					break;
				case ShapeType::None:
				case ShapeType::Compound:
					break;
				}
				ImGui::Text(shapeType.c_str());
			}
			
			ImGui::NewLine();
			break;
		}
	case 6: // Player collider
		ImGui::TextWrapped("Input player capsule radius and cylinder height:");
		ImGui::InputFloat("Radius##2", &r, 0.01f, 1.0f, "%.3f");
		ImGui::InputFloat("Cylinder height##2", &h, 0.1f, 1.0f, "%.3f");
		break;
	default:
		break;
	}
	
	ImGui::Separator();
	
	ImGui::Text("Input offset:");
	ImGui::InputFloat("x##4", &offsetX, 0.01f, 1.0f, "%.3f");
	ImGui::InputFloat("y##4", &offsetY, 0.01f, 1.0f, "%.3f");
	ImGui::InputFloat("z##4", &offsetZ, 0.01f, 1.0f, "%.3f");
	
	// ========== Collider apply button ==========
	static bool displayError = false;
	if (ImGui::Button("Apply collider"))
	{
		displayError = false;
		switch (selectedColliderIdx)
		{
		case 0: // Box collider
			if (x == 0.0f || y == 0.0f || z == 0.0f)
			{
				displayError = true;
				break;
			}
			displayError = false;
			SetBoxCollider(glm::vec3(x, y, z), JPH::Vec3(offsetX, offsetY, offsetZ));
			break;
		case 1: // Sphere collider
			if (r == 0.0f)
			{
				displayError = true;
				break;
			}
			displayError = false;
			SetSphereCollider(r, JPH::Vec3(offsetX, offsetY, offsetZ));
			break;
		case 2: // Capsule collider
			if (r == 0.0f || h == 0.0f)
			{
				displayError = true;
				break;
			}
			displayError = false;
			SetCapsuleCollider(h, r, JPH::Vec3(offsetX, offsetY, offsetZ));
			break;
		case 3: // Mesh collider
			SetMeshCollider(meshComponents[selectedMeshIdx]->GetMeshResource().GetGUID(), JPH::Vec3(offsetX, offsetY, offsetZ));
			break;
		case 4:
			SetConvexHullCollider(meshComponents[selectedMeshIdx]->GetMeshResource().GetGUID(), r, JPH::Vec3(offsetX, offsetY, offsetZ));
			break;
		case 5:
			if (!compoundShapes.empty())
			{
				SetCompoundCollider(compoundShapes);
			}
			break;
		case 6:
			SetPlayerCollider(h, r, JPH::Vec3(offsetX, offsetY, offsetZ));
			break;
		default:
			break;
		}
	}
	
	if (displayError)
	{
		ImGui::Text("Error: Invalid collider settings!");
	}
#endif
}

nlohmann::json PhysicsComponent::SerializeImpl()
{
	nlohmann::json json;
	
	json["shapeType"] = m_shapeType;
	json["motionType"] = m_motion;
	json["layer"] = m_layer;
	
	json["meshGUID"] = m_meshGuid;
	json["offsetX"] = m_offset.GetX();
	json["offsetY"] = m_offset.GetY();
	json["offsetZ"] = m_offset.GetZ();
	
	json["halfExtentsX"] = m_serializeData.halfExtents.x;
	json["halfExtentsY"] = m_serializeData.halfExtents.y;
	json["halfExtentsZ"] = m_serializeData.halfExtents.z;
	json["r"] = m_serializeData.r;
	json["h"] = m_serializeData.h;
	json["mass"] = m_serializeData.mass;
	json["friction"] = m_serializeData.friction;
	json["restitution"] = m_serializeData.restitution;
	json["gravityFactor"] = m_serializeData.gravityFactor;
	
	return json;
}

void PhysicsComponent::DeserializeImpl(nlohmann::json p_compJson)
{
	if (p_compJson.contains("shapeType"))
	{
		m_shapeType = p_compJson["shapeType"].get<ShapeType>();
	}
	if (p_compJson.contains("motionType"))
	{
		m_motion = p_compJson["motionType"].get<JPH::EMotionType>();
	}
	if (p_compJson.contains("layer"))
	{
		m_layer = p_compJson["layer"].get<Layers>();
	}
	
	if (p_compJson.contains("meshGUID"))
	{
		m_meshGuid = p_compJson["meshGUID"].get<Droplet::GUID>();
	}
	if (p_compJson.contains("offsetX"))
	{
		m_offset.SetX(p_compJson["offsetX"].get<float>());
	}
	if (p_compJson.contains("offsetY"))
	{
		m_offset.SetY(p_compJson["offsetY"].get<float>());
	}
	if (p_compJson.contains("offsetZ"))
	{
		m_offset.SetZ(p_compJson["offsetZ"].get<float>());
	}
	
	if (p_compJson.contains("halfExtentsX"))
	{
		m_serializeData.halfExtents.x = p_compJson["halfExtentsX"].get<float>();
	}
	if (p_compJson.contains("halfExtentsY"))
	{
		m_serializeData.halfExtents.y = p_compJson["halfExtentsY"].get<float>();
	}
	if (p_compJson.contains("halfExtentsZ"))
	{
		m_serializeData.halfExtents.z = p_compJson["halfExtentsZ"].get<float>();
	}
	if (p_compJson.contains("r"))
	{
		m_serializeData.r = p_compJson["r"].get<float>();
	}
	if (p_compJson.contains("h"))
	{
		m_serializeData.h = p_compJson["h"].get<float>();
	}
	
	if (p_compJson.contains("mass"))
	{
		m_serializeData.mass = p_compJson["mass"].get<float>();
	}
	if (p_compJson.contains("friction"))
	{
		m_serializeData.friction = p_compJson["friction"].get<float>();
	}
	if (p_compJson.contains("restitution"))
	{
		m_serializeData.restitution = p_compJson["restitution"].get<float>();
	}
	if (p_compJson.contains("gravityFactor"))
	{
		m_serializeData.gravityFactor = p_compJson["gravityFactor"].get<float>();
	}
	
	StartImpl();
	
	if (!m_isDeserialized && m_physics != nullptr)
	{
		switch (m_shapeType)
		{
		case ShapeType::Box:
			SetBoxCollider(m_serializeData.halfExtents, m_offset);
			break;
		case ShapeType::Sphere:
			SetSphereCollider(m_serializeData.r, m_offset);
			break;
		case ShapeType::Capsule:
			SetCapsuleCollider(m_serializeData.h, m_serializeData.r, m_offset);
			break;
		case ShapeType::Mesh:
			m_function = std::function<void(Droplet::GUID, JPH::Vec3, float)>(
				[this](Droplet::GUID p_meshGuid, JPH::Vec3 p_offset, float p_r)
				{
				    SetMeshCollider(p_meshGuid, p_offset);
				});
			break;
		case ShapeType::ConvexHull:
			m_function = std::function<void(Droplet::GUID, JPH::Vec3, float)>(
				[this](Droplet::GUID p_meshGuid, JPH::Vec3 p_offset, float p_r)
				{
					SetConvexHullCollider(p_meshGuid, p_r, p_offset);
				});
			break;
		case ShapeType::Player:
			SetPlayerCollider(m_serializeData.h, m_serializeData.r, m_offset);
			break;
		case ShapeType::None:
		case ShapeType::Compound:
			break;
		}
	
		SetMotionType(m_motion);
		SetObjectLayer(m_layer);
		
		SetMass(m_serializeData.mass);
		SetFriction(m_serializeData.friction);
		SetRestitution(m_serializeData.restitution);
		SetGravityFactor(m_serializeData.gravityFactor);

		JPH::Vec3 pos = GLMtoJPH(GetTransform().GetPosition(Transform::Space::World));
		JPH::Quat rot = GLMtoJPH(GetTransform().GetRotation(Transform::Space::World));
		m_physics->GetBodyInterface()->SetPositionAndRotation(m_bodyID, pos, rot, JPH::EActivation::Activate);
		m_isDeserialized = true;
	}
}

void PhysicsComponent::CreateCollider(JPH::ShapeSettings *p_shapeSettings, const JPH::Vec3 &p_offset)
{
	if (m_physics == nullptr)
	{
		throw std::runtime_error("Physics system is null");
	}
	
	Transform &t = GetTransform();
	JPH::Ref<JPH::RotatedTranslatedShapeSettings> offsetSettings = new JPH::RotatedTranslatedShapeSettings(p_offset, JPH::Quat::sIdentity(), p_shapeSettings);
	
	JPH::ShapeSettings::ShapeResult result = offsetSettings->Create();

	if (result.HasError())
	{
		throw std::runtime_error(result.GetError().c_str());
	}
	
	JPH::Shape::ShapeResult scaleResult = result.Get()->ScaleShape(GLMtoJPH(t.GetScale()));
	if (scaleResult.HasError())
	{
		throw std::runtime_error(scaleResult.GetError().c_str());
	}

	m_shape = scaleResult.Get();
	JPH::BodyCreationSettings bodySettings(m_shape, GLMtoJPH(t.GetPosition(Transform::Space::World)), 
		GLMtoJPH(t.GetRotation(Transform::Space::World)), JPH::EMotionType::Static, Layers::NON_MOVING);
	bodySettings.mFriction = 0.2f;
	bodySettings.mAllowDynamicOrKinematic = true;
	bodySettings.mOverrideMassProperties = JPH::EOverrideMassProperties::MassAndInertiaProvided;
	bodySettings.mMassPropertiesOverride = JPH::MassProperties(1.0f);

	JPH::Body *body = m_physics->GetBodyInterface()->CreateBody(bodySettings);
	if (body == nullptr)
	{
		throw std::runtime_error("Failed to create Jolt body");
	}
	m_bodyID = body->GetID();
	m_offset = p_offset;

	m_physics->RegisterBodyComponent(m_bodyID, this);
	m_physics->GetBodyInterface()->AddBody(m_bodyID, JPH::EActivation::Activate);
	
	SetMotionType(m_motion);
	SetObjectLayer(m_layer);
	
	m_currentPos = t.GetPosition(Transform::Space::World);
	m_previousPos = m_currentPos;

	m_transformPositionVersion = t.GetPositionVersion();
	m_transformRotationVersion = t.GetRotationVersion();
}

void PhysicsComponent::PushTransformToPhysics(TransformSync p_syncFlags)
{
	if (p_syncFlags == SyncNone)
		return;

	if (m_shapeType == ShapeType::None)
	{
		return;
	}

	Transform &t = GetTransform();

	if (p_syncFlags & SyncPosition)
	{
		m_previousPos = m_currentPos = t.GetPosition(Transform::Space::World);
	}

	if (m_character != nullptr)
	{
		if (p_syncFlags & SyncPosition)		m_character->SetPosition(GLMtoJPH(m_currentPos));
		if (p_syncFlags & SyncRotation)		m_character->SetRotation(GLMtoJPH(t.GetRotation(Transform::Space::World)));
	}
	else
	{
		auto bI = m_physics->GetBodyInterface();
		if (p_syncFlags & SyncAll)			 bI->SetPositionAndRotation(m_bodyID, GLMtoJPH(m_currentPos), GLMtoJPH(t.GetRotation(Transform::Space::World)), JPH::EActivation::Activate);
		else if (p_syncFlags & SyncPosition) bI->SetPosition(m_bodyID, GLMtoJPH(m_currentPos), JPH::EActivation::Activate);
		else if (p_syncFlags & SyncRotation) bI->SetRotation(m_bodyID, GLMtoJPH(t.GetRotation(Transform::Space::World)), JPH::EActivation::Activate);
	}

	if (p_syncFlags & SyncPosition) m_transformPositionVersion = t.GetPositionVersion();
	if (p_syncFlags & SyncRotation) m_transformRotationVersion = t.GetRotationVersion();
}

void PhysicsComponent::PullTransformFromPhysics(TransformSync p_syncFlags)
{
	if (p_syncFlags == SyncNone)
		return;

	if (m_shapeType == ShapeType::None)
	{
		return;
	}

	JPH::RMat44 joltTransform{};
	if (m_character != nullptr)
	{
		joltTransform = m_character->GetWorldTransform();
	}
	else
	{
		joltTransform = m_physics->GetBodyInterface()->GetWorldTransform(m_bodyID);
	}

	Transform &t = GetTransform();

	if (p_syncFlags & SyncPosition)
	{
		m_currentPos = JPHtoGLM(joltTransform.GetTranslation());
		m_transformPositionVersion = t.GetPositionVersion();
	}

	if (p_syncFlags & SyncRotation)
	{
		const glm::quat rot = JPHtoGLM(joltTransform.GetQuaternion());
		t.SetRotation(rot, Transform::Space::World);
		m_transformRotationVersion = t.GetRotationVersion();
	}

	t.MakePhysicsDirty();
}

void PhysicsComponent::DebugDrawShape()
{
	using namespace Droplet::Graphics::Debug;
	using namespace glm;

	// Interpret m_serializeData based on the shape type and draw the appropriate debug shape

	vec4 color(0, 0.7f, 0, 1); // Default color for debug drawing

	switch (m_shapeType)
	{
	case PhysicsComponent::ShapeType::Box:
	{
		Math::OBB obb{ JPHtoGLM(m_offset), m_serializeData.halfExtents };
		obb = Math::OBB::Transform(obb, GetTransform().GetMatrix(Transform::Space::World));

		DebugDraw::DrawBox(
			obb,
			color, false, true
		);
		break;
	}

	case PhysicsComponent::ShapeType::Sphere:
	{
		// Draw three circles in the local axis planes of the sphere to represent it in 3D space

		vec3 center = JPHtoGLM(m_offset);
		float radius = m_serializeData.r;

		// Transform the center to world space
		center = vec3(GetTransform().GetMatrix(Transform::Space::World) * vec4(center, 1.0f));

		vec3 up = vec3(GetTransform().GetUp(Transform::Space::World));
		vec3 right = vec3(GetTransform().GetRight(Transform::Space::World));
		vec3 forward = vec3(GetTransform().GetForward(Transform::Space::World));

		DebugDraw::DrawCircle(center, up, radius, color, 24, false, true);
		DebugDraw::DrawCircle(center, right, radius, color, 24, false, true);
		DebugDraw::DrawCircle(center, forward, radius, color, 24, false, true);

		break;
	}

	case PhysicsComponent::ShapeType::Capsule:
	case PhysicsComponent::ShapeType::Player:
	{
		// Draw two 180-degree arcs on each end to represent the capsule's hemispherical ends and four lines connecting them to represent the cylindrical part
		// Then draw two circles at the ends to represent the capsule's cross-section

		vec3 center = JPHtoGLM(m_offset);
		float radius = m_serializeData.r;
		float halfHeight = m_serializeData.h * 0.5f;

		center = vec3(GetTransform().GetMatrix(Transform::Space::World) * vec4(center, 1.0f));

		vec3 up = vec3(GetTransform().GetUp(Transform::Space::World));
		vec3 right = vec3(GetTransform().GetRight(Transform::Space::World));
		vec3 forward = vec3(GetTransform().GetForward(Transform::Space::World));

		// Calculate the top and bottom centers of the capsule
		vec3 topCenter = center + up * halfHeight;
		vec3 bottomCenter = center - up * halfHeight;

		// Draw the hemispherical ends
		DebugDraw::DrawArc(topCenter, forward, right, radius, 180.0f, color, 12, false, true);
		DebugDraw::DrawArc(topCenter, -right, forward, radius, 180.0f, color, 12, false, true);
		DebugDraw::DrawArc(bottomCenter, -forward, right, radius, 180.0f, color, 12, false, true);
		DebugDraw::DrawArc(bottomCenter, right, forward, radius, 180.0f, color, 12, false, true);

		// Draw the cylindrical part
		DebugDraw::DrawLine(topCenter + right * radius, bottomCenter + right * radius, color, false);
		DebugDraw::DrawLine(topCenter - right * radius, bottomCenter - right * radius, color, false);
		DebugDraw::DrawLine(topCenter + forward * radius, bottomCenter + forward * radius, color, false);
		DebugDraw::DrawLine(topCenter - forward * radius, bottomCenter - forward * radius, color, false);

		// Draw circles at the ends to represent the cross-section
		DebugDraw::DrawCircle(topCenter, up, radius, color, 24, false, true);
		DebugDraw::DrawCircle(bottomCenter, up, radius, color, 24, false, true);

		break;
	}

	default:
	case PhysicsComponent::ShapeType::None:
	case PhysicsComponent::ShapeType::Mesh:
	case PhysicsComponent::ShapeType::Compound:
	case PhysicsComponent::ShapeType::ConvexHull:
		break;
	}
}

JPH::ConvexHullShapeSettings PhysicsComponent::CreateConvexHullShapeSettings(const Droplet::GUID p_meshGuid, float p_edgeRadius)
{
	StaticResourceHandle<MeshResource> meshHandle = ResourceManager::GetInstance().LoadResource<MeshResource>(p_meshGuid);
	MeshResource *mesh = meshHandle.Get();
	const std::size_t C_BYTES_PER_VERTEX = mesh->GetVertexByteSize();
	const std::size_t C_VERTEX_COUNT = mesh->GetVertexData().size() / C_BYTES_PER_VERTEX;
	
	JPH::Array<JPH::Vec3> points;
	points.reserve(C_VERTEX_COUNT);
	
	std::vector<std::byte> vertexData = mesh->GetVertexData();
	for (size_t i = 0; i < C_VERTEX_COUNT; ++i)
	{
		JPH::Vec3 pos;
		std::memcpy(&pos, vertexData.data() + i * C_BYTES_PER_VERTEX, sizeof(JPH::Vec3));
		
		points.emplace_back(pos);
	}
	
	if (p_edgeRadius <= 0.0f)
	{
		return JPH::ConvexHullShapeSettings(points);
	}
	return JPH::ConvexHullShapeSettings(points, p_edgeRadius);
}
