#include "TriggerComponent.hpp"
#include <Node.hpp>
#include <Transform.hpp>
#include <Components/ScriptComponent.hpp>
#include <Time.hpp>
#include <Graphics/Debug/DebugDraw.hpp>
#include <SceneSystem/Scene.hpp>

using namespace Droplet::Scene;
using namespace Droplet::Math;

// TODO: (COMPONENT) Ideally this check would be performed irrespective of FixedUpdates in Update, with a timer to trigger at certain intervals.
// That way, each trigger could be offset by a different amount of time, to avoid having to update all triggers in the same frame. 
// Overuse of FixedUpdate is a common cause of stuttering.
void TriggerComponent::FixedUpdateImpl()
{
    if (m_updatedThisFrame)
    {
		return; // Prevents multiple updates in the same frame if FixedUpdate is called multiple times
	}
    m_updatedThisFrame = true;

    m_isColliding = false;
    
    std::shared_ptr<Node> node = GetOwner();
    std::shared_ptr<Scene> scene = node->GetScene();
    std::vector<std::weak_ptr<Node>> insideNodes;
	glm::mat4 worldMatrix = node->GetTransform().GetMatrix(Transform::Space::World);

    for (const TriggerAABB &aabb : m_AABBs)
    {
		Math::AABB transformedAABB = aabb.aabb;
		if (m_scaleTriggersWithNode)
		{
			transformedAABB = Math::AABB::Transform(transformedAABB, worldMatrix);
		}

        std::vector<std::weak_ptr<Node>> nodesInShape;
        scene->GetNodesInShape(transformedAABB, nodesInShape, m_collisionLayerMask);
        insideNodes.insert(insideNodes.end(), nodesInShape.begin(), nodesInShape.end());
    }
    
    for (const TriggerOBB &obb : m_OBBs)
    {
        Math::OBB transformedOBB = obb.obb;
        if (m_scaleTriggersWithNode)
        {
            transformedOBB = Math::OBB::Transform(transformedOBB, worldMatrix);
        }

        std::vector<std::weak_ptr<Node>> nodesInShape;
        scene->GetNodesInShape(transformedOBB, nodesInShape, m_collisionLayerMask);
        insideNodes.insert(insideNodes.end(), nodesInShape.begin(), nodesInShape.end());
    }
    
    for (const TriggerSphere &sphere : m_spheres)
    {
        Math::Sphere transformedSphere = sphere.sphere;
        if (m_scaleTriggersWithNode)
        {
            transformedSphere = Math::Sphere::Transform(transformedSphere, worldMatrix);
        }

        std::vector<std::weak_ptr<Node>> nodesInShape;
        scene->GetNodesInShape(transformedSphere, nodesInShape, m_collisionLayerMask);
        insideNodes.insert(insideNodes.end(), nodesInShape.begin(), nodesInShape.end());
    }
    
    // Remove duplicated nodes
    std::vector<std::weak_ptr<Node>> uniqueNodes;
    for (const std::weak_ptr<Node> &node : insideNodes)
    {
        auto nodePtr = node.lock();
        if (nodePtr == nullptr)
        {
            continue;
        }
			
        bool exists = std::ranges::any_of(uniqueNodes,
            [&nodePtr](const std::weak_ptr<Node> &existing)
            {
                return existing.lock() == nodePtr;
            });
			
        if (!exists)
        {
            uniqueNodes.push_back(node);
        }
    }

	// Run OnTriggerExit for nodes that were colliding in the previous frame but are no longer colliding
	for (int i = m_collidingNodes.size() - 1; i >= 0; i--)
	{
		auto &weakNode = m_collidingNodes[i];

		auto otherNode = weakNode.lock();
		if (!otherNode)
		{
			m_collidingNodes.erase(m_collidingNodes.begin() + i);
			continue;
		}

		bool isStillColliding = std::ranges::any_of(uniqueNodes,
			[&otherNode](const std::weak_ptr<Node> &current)
			{
				return current.lock() == otherNode;
			});

        if (!isStillColliding)
        {
			m_collidingNodes.erase(m_collidingNodes.begin() + i);
			OnTriggerExit(otherNode);
        }
	}

	// Run OnTriggerEnter and OnTriggerStay for nodes that are currently colliding with the trigger
    for (const auto &weakNode : uniqueNodes)
    {
        auto otherNode = weakNode.lock();
        
        if (!otherNode || otherNode == node)
        {
            continue;
        }
        
        m_isColliding = true;
        
		bool isNewCollision = std::ranges::none_of(m_collidingNodes,
			[&otherNode](const std::weak_ptr<Node> &existing)
			{
				return existing.lock() == otherNode;
			});

		if (isNewCollision)
		{
			m_collidingNodes.push_back(otherNode);
			OnTriggerEnter(otherNode);
		}
		else
		{
            OnTriggerStay(otherNode);
		}
    }
}

void TriggerComponent::LateUpdateImpl()
{
	m_updatedThisFrame = false;
}

void TriggerComponent::RenderUIImpl()
{
#ifdef _EDITOR
	CollisionLayerUtility::SetLayerMaskUI("Collision Layer Mask", m_collisionLayerMask);

    if (m_AABBs.empty() && m_OBBs.empty() && m_spheres.empty())
    {
        ImGui::TextWrapped("TriggerComponent currently has no trigger shape!");
    }
    
    // Add shapes
    static int currentShape = 0;

    AddShape(currentShape);
    int selectedIdx = ListShapes(currentShape);

	ImGui::Checkbox("Scale triggers with node", &m_scaleTriggersWithNode);
    
    // Draw wireframes of all shapes
    static bool drawShapes = true;
    ImGui::Checkbox("Draw trigger shapes", &drawShapes);
    if (drawShapes)
    {
        glm::mat4 worldMatrix = GetOwner()->GetTransform().GetMatrix(Transform::Space::World);
		glm::mat4 *matPtr = m_scaleTriggersWithNode ? &worldMatrix : nullptr;

        for (int i = 0; i < m_AABBs.size(); i++)
        {
            if (currentShape == 0 && i == selectedIdx)
            {
                m_AABBs[i].Draw(glm::vec4(0.0, 1.0, 0.0f, 1.0f), true, true, matPtr);
            }
            else
            {
                m_AABBs[i].Draw(glm::vec4(1.0, 0.0, 0.0f, 1.0f), true, true, matPtr);
            }
        }
    
        for (int i = 0; i < m_OBBs.size(); i++)
        {
            if (currentShape == 1 && i == selectedIdx)
            {
                m_OBBs[i].Draw(glm::vec4(0.0, 1.0, 0.0f, 1.0f), true, true, matPtr);
            }
            else
            {
                m_OBBs[i].Draw(glm::vec4(1.0, 0.0, 0.0f, 1.0f), true, true, matPtr);
            }
        }
    
        for (int i = 0; i < m_spheres.size(); i++)
        {
            if (currentShape == 2 && i == selectedIdx)
            {
                m_spheres[i].Draw(glm::vec4(0.0, 1.0, 0.0f, 1.0f), true, true, matPtr);
            }
            else
            {
                m_spheres[i].Draw(glm::vec4(1.0, 0.0, 0.0f, 1.0f), true, true, matPtr);
            }
        }
    }
    
    // Draw shapes when a node collides with the trigger
    static bool drawCollidingShapes = true;
    ImGui::Checkbox("Draw colliding shapes", &drawCollidingShapes);
    if (m_isColliding && drawCollidingShapes)
    {
        glm::mat4 worldMatrix = GetOwner()->GetTransform().GetMatrix(Transform::Space::World);
        glm::mat4 *matPtr = m_scaleTriggersWithNode ? &worldMatrix : nullptr;

        for (const TriggerAABB &aabb : m_AABBs)
        {
            aabb.Draw(glm::vec4(1.0, 0.0, 0.0f, 0.25f), true, false, matPtr);
        }
    
        for (const TriggerOBB &obb : m_OBBs)
        {
            obb.Draw(glm::vec4(1.0, 0.0, 0.0f, 0.25f), true, false, matPtr);
        }
    
        for (const TriggerSphere &sphere : m_spheres)
        {
            sphere.Draw(glm::vec4(1.0, 0.0, 0.0f, 0.25f), true, false, matPtr);
        }
        
        for (const auto &weakNode : m_collidingNodes)
        {
            auto otherNode = weakNode.lock();
            if (!otherNode)
            {
                continue;
            }
        
            const NodeBounds *otherBounds = otherNode->GetBounds();
            if (!otherBounds)
            {
                continue;
            }
        
            glm::mat4 otherVM = otherNode->GetTransform().GetMatrix(Transform::Space::World);
            const OBB& otherObb = otherBounds->GetTransformedOBB(otherVM);
            Graphics::Debug::DebugDraw::DrawBox(otherObb, glm::vec4(0.0 ,0.0,1.0f,1.0f), true, true );
        }
    }
    
    if (m_scaleTriggersWithNode)
    {
        for (TriggerAABB &aabb : m_AABBs)
        {
            aabb.aabb.center = aabb.offset;
        }
        for (TriggerOBB &obb : m_OBBs)
        {
            obb.obb.center = obb.offset;
        }
        for (TriggerSphere &sphere : m_spheres)
        {
			sphere.sphere.center = sphere.offset;
        }
    }
    else
    {
        // Move all shapes when the trigger node moves
        glm::vec3 nodePos = GetOwner()->GetTransform().GetPosition(Transform::Space::World);
        for (TriggerAABB &aabb : m_AABBs)
        {
            aabb.aabb.center = aabb.offset + nodePos;
        }
        for (TriggerOBB &obb : m_OBBs)
        {
            obb.obb.center = obb.offset + nodePos;
        }
        for (TriggerSphere &sphere : m_spheres)
        {
            sphere.sphere.center = sphere.offset + nodePos;
        }
    }
#endif
}

nlohmann::json TriggerComponent::SerializeImpl()
{
    nlohmann::json json;
    
	json["collisionLayerMask"] = m_collisionLayerMask;
    json["numAabb"] = m_AABBs.size();
    json["numObb"] = m_OBBs.size();
    json["numSphere"] = m_spheres.size();
	json["scaleTriggersWithNode"] = m_scaleTriggersWithNode;
    
    for (int i = 0; i < m_AABBs.size(); i++)
    {
        json[std::string("aabbOffX" + std::to_string(i))] = m_AABBs[i].offset.x;
        json[std::string("aabbOffY" + std::to_string(i))] = m_AABBs[i].offset.y;
        json[std::string("aabbOffZ" + std::to_string(i))] = m_AABBs[i].offset.z;
        
        json[std::string("aabbExtX" + std::to_string(i))] = m_AABBs[i].aabb.extents.x;
        json[std::string("aabbExtY" + std::to_string(i))] = m_AABBs[i].aabb.extents.y;
        json[std::string("aabbExtZ" + std::to_string(i))] = m_AABBs[i].aabb.extents.z;
    }
    for (int i = 0; i < m_OBBs.size(); i++)
    {
        json[std::string("obbOffX" + std::to_string(i))] = m_OBBs[i].offset.x;
        json[std::string("obbOffY" + std::to_string(i))] = m_OBBs[i].offset.y;
        json[std::string("obbOffZ" + std::to_string(i))] = m_OBBs[i].offset.z;
        
        json[std::string("obbExtX" + std::to_string(i))] = m_OBBs[i].obb.extents.x;
        json[std::string("obbExtY" + std::to_string(i))] = m_OBBs[i].obb.extents.y;
        json[std::string("obbExtZ" + std::to_string(i))] = m_OBBs[i].obb.extents.z;
        
        glm::vec3 rot = glm::eulerAngles(glm::quat_cast(m_OBBs[i].obb.orientation));
        json[std::string("obbRotX" + std::to_string(i))] = rot.x;
        json[std::string("obbRotY" + std::to_string(i))] = rot.y;
        json[std::string("obbRotZ" + std::to_string(i))] = rot.z;
    }
    for (int i = 0; i < m_spheres.size(); i++)
    {
        json[std::string("sphereOffX" + std::to_string(i))] = m_spheres[i].offset.x;
        json[std::string("sphereOffY" + std::to_string(i))] = m_spheres[i].offset.y;
        json[std::string("sphereOffZ" + std::to_string(i))] = m_spheres[i].offset.z;
    
        json[std::string("sphereRadZ" + std::to_string(i))] = m_spheres[i].sphere.radius;
    }
    
    return json; 
}

void TriggerComponent::DeserializeImpl(const nlohmann::json p_compJson)
{
    if (p_compJson.empty())
    {
        TriggerOBB newObb;
        const std::shared_ptr<Node> node = GetOwner();
        const glm::mat4 worldMat = node->GetTransform().GetMatrix(Transform::Space::World);
        newObb.obb = node->GetBounds()->GetTransformedOBB(worldMat);
        newObb.offset = glm::vec3(0.0f, 0.0f, 0.0f);
        m_OBBs.push_back(newObb);
        return;
    }

    if (p_compJson.contains("collisionLayerMask"))
    {
        m_collisionLayerMask = p_compJson["collisionLayerMask"];
	}

	if (p_compJson.contains("scaleTriggersWithNode"))
	{
		m_scaleTriggersWithNode = p_compJson["scaleTriggersWithNode"];
	}
    
    if (p_compJson.contains("numAabb"))
    {
        m_AABBs.resize(p_compJson["numAabb"]);
    }
    if (p_compJson.contains("numObb"))
    {
        m_OBBs.resize(p_compJson["numObb"]);
    }
    if (p_compJson.contains("numSphere"))
    {
        m_spheres.resize(p_compJson["numSphere"]);
    }
    
    glm::vec3 pos{0.0f, 0.0f, 0.0f};
    if (!m_scaleTriggersWithNode)
    {
        pos = GetOwner()->GetTransform().GetPosition(Transform::Space::World);
    }

    for (int i = 0; i < m_AABBs.size(); i++)
    {
        std::string idx = std::to_string(i);
        if (p_compJson.contains(std::string("aabbOffX" + idx)))
        {
            m_AABBs[i].offset.x = p_compJson[std::string("aabbOffX" + idx)];
        }
        if (p_compJson.contains(std::string("aabbOffY" + idx)))
        {
            m_AABBs[i].offset.y = p_compJson[std::string("aabbOffY" + idx)];
        }
        if (p_compJson.contains(std::string("aabbOffZ" + idx)))
        {
            m_AABBs[i].offset.z = p_compJson[std::string("aabbOffZ" + idx)];
        }
        
        if (p_compJson.contains(std::string("aabbExtX" + idx)))
        {
            m_AABBs[i].aabb.extents.x = p_compJson[std::string("aabbExtX" + idx)];
        }
        if (p_compJson.contains(std::string("aabbExtY" + idx)))
        {
            m_AABBs[i].aabb.extents.y = p_compJson[std::string("aabbExtY" + idx)];
        }
        if (p_compJson.contains(std::string("aabbExtZ" + idx)))
        {
            m_AABBs[i].aabb.extents.z = p_compJson[std::string("aabbExtZ" + idx)];
        }
        
        m_AABBs[i].aabb.center = pos + m_AABBs[i].offset;
    }
    for (int i = 0; i < m_OBBs.size(); i++)
    {
        std::string idx = std::to_string(i);
        if (p_compJson.contains(std::string("obbOffX" + idx)))
        {
            m_OBBs[i].offset.x = p_compJson[std::string("obbOffX" + idx)];
        }
        if (p_compJson.contains(std::string("obbOffY" + idx)))
        {
            m_OBBs[i].offset.y = p_compJson[std::string("obbOffY" + idx)];
        }
        if (p_compJson.contains(std::string("obbOffZ" + idx)))
        {
            m_OBBs[i].offset.z = p_compJson[std::string("obbOffZ" + idx)];
        }

        if (p_compJson.contains(std::string("obbExtX" + idx)))
        {
            m_OBBs[i].obb.extents.x = p_compJson[std::string("obbExtX" + idx)];
        }
        if (p_compJson.contains(std::string("obbExtY" + idx)))
        {
            m_OBBs[i].obb.extents.y = p_compJson[std::string("obbExtY" + idx)];
        }
        if (p_compJson.contains(std::string("obbExtZ" + idx)))
        {
            m_OBBs[i].obb.extents.z = p_compJson[std::string("obbExtZ" + idx)];
        }
        
        const bool hasRot =
            p_compJson.contains(std::string("obbRotX" + idx)) ||
            p_compJson.contains(std::string("obbRotY" + idx)) ||
            p_compJson.contains(std::string("obbRotZ" + idx));
        if (hasRot)
        {
            glm::vec3 rot = glm::eulerAngles(glm::quat_cast(m_OBBs[i].obb.orientation));
            if (p_compJson.contains(std::string("obbRotX" + idx)))
            {
                rot.x = p_compJson[std::string("obbRotX" + idx)];
            }
            if (p_compJson.contains(std::string("obbRotY" + idx)))
            {
                rot.y = p_compJson[std::string("obbRotY" + idx)];
            }
            if (p_compJson.contains(std::string("obbRotZ" + idx)))
            {
                rot.z = p_compJson[std::string("obbRotZ" + idx)];
            }
        
            m_OBBs[i].obb.orientation = glm::mat3_cast(glm::quat(rot));
        }
        
        m_OBBs[i].obb.center = pos + m_OBBs[i].offset;
    }
    for (int i = 0; i < m_spheres.size(); i++)
    {
        std::string idx = std::to_string(i);
        if (p_compJson.contains(std::string("sphereOffX" + idx)))
        {
            m_spheres[i].offset.x = p_compJson[std::string("sphereOffX" + idx)];
        }
        if (p_compJson.contains(std::string("sphereOffY" + idx)))
        {
            m_spheres[i].offset.y = p_compJson[std::string("sphereOffY" + idx)];
        }
        if (p_compJson.contains(std::string("sphereOffZ" + idx)))
        {
            m_spheres[i].offset.z = p_compJson[std::string("sphereOffZ" + idx)];
        }

        if (p_compJson.contains(std::string("sphereRadZ" + idx)))
        {
            m_spheres[i].sphere.radius = p_compJson[std::string("sphereRadZ" + idx)];
        }
        
        m_spheres[i].sphere.center = pos + m_spheres[i].offset;
    }
}

void TriggerComponent::OnTriggerEnter(std::shared_ptr<Node> p_otherNode)
{
    std::vector<std::shared_ptr<ScriptComponent>> scripts = GetOwner()->GetComponents<ScriptComponent>();

    for (const auto &script : scripts)
    {
        Script::ScriptSystem::Get().TriggerEnterComponentScript(script.get(), Droplet::Time::Get().GetFixedDeltaTime(), p_otherNode);
    }
}

void TriggerComponent::OnTriggerStay(std::shared_ptr<Node> p_otherNode)
{
    std::vector<std::shared_ptr<ScriptComponent>> scripts = GetOwner()->GetComponents<ScriptComponent>();

    for (const auto &script : scripts)
    {
        Script::ScriptSystem::Get().TriggerStayComponentScript(script.get(), Droplet::Time::Get().GetFixedDeltaTime(), p_otherNode);
    }
}

void TriggerComponent::OnTriggerExit(std::shared_ptr<Node> p_otherNode)
{
    std::vector<std::shared_ptr<ScriptComponent>> scripts = GetOwner()->GetComponents<ScriptComponent>();

    for (const auto &script : scripts)
    {
        Script::ScriptSystem::Get().TriggerExitComponentScript(script.get(), Droplet::Time::Get().GetFixedDeltaTime(), p_otherNode);
    }
}

#ifdef _EDITOR
void TriggerComponent::AddShape(int& p_currentShape)
{
    glm::vec3 nodePos = GetOwner()->GetTransform().GetPosition(Transform::Space::World);
    
    const char *shapes[] = { "AABB", "OBB", "Sphere" };
    ImGui::Combo("Shape", &p_currentShape, shapes, IM_COUNTOF(shapes));

    static glm::vec3 pos = glm::vec3(0.0f, 0.0f, 0.0f);
    static glm::vec3 ext = glm::vec3(0.5f, 0.5f, 0.5f);
    static glm::vec3 rot = glm::vec3(0.0f, 0.0f, 0.0f);
    static float r = 0.5f;

    static TriggerAABB newAabb = { { pos }, AABB(pos, ext) };
    static TriggerOBB newObb = { { pos }, OBB(pos, ext, glm::quat(rot)) };
    static TriggerSphere newSphere = { { pos }, Sphere(pos, r) };

    static bool fitNodeBounds = false;
    if (p_currentShape == 1)
    {
        ImGui::Checkbox("Fit to node bounds", &fitNodeBounds);
    }

    if (!fitNodeBounds)
    {
        ImGui::DragFloat3("Position", &pos.x, 0.1f);
    }

    glm::mat4 worldMatrix = GetOwner()->GetTransform().GetMatrix(Transform::Space::World);
    glm::mat4 *matPtr = m_scaleTriggersWithNode ? &worldMatrix : nullptr;

    switch (p_currentShape)
    {
    case 0: // AABB
        ImGui::DragFloat3("Extents", &ext.x, 0.1f);
        newAabb.offset = pos;
        newAabb.aabb.center = newAabb.offset;
        if (!m_scaleTriggersWithNode)
            newAabb.aabb.center += nodePos;
        newAabb.aabb.extents = ext;
        newAabb.Draw(glm::vec4(0.0f, 1.0f, 1.0f, 1.0f), true, true, matPtr);
        break;

    case 1: // OBB
        if (fitNodeBounds)
        {
            if (m_scaleTriggersWithNode)
            {
				const std::shared_ptr<Node> node = GetOwner();
                newObb.obb = node->GetBounds()->GetTransformedOBB(glm::mat4(1.0f));
				newObb.offset = newObb.obb.center;
				newObb.obb.center = glm::vec3(0.0f, 0.0f, 0.0f);
            }
            else
            { 
                const std::shared_ptr<Node> node = GetOwner();
                const glm::mat4 worldMat = node->GetTransform().GetMatrix(Transform::Space::World);
                newObb.obb = node->GetBounds()->GetTransformedOBB(worldMat);
                newObb.offset = glm::vec3(0.0f, 0.0f, 0.0f);
            }
        }
        else
        {
            ImGui::DragFloat3("Extents", &ext.x, 0.1f);
            ImGui::DragFloat3("Rotation", &rot.x, 0.1f);
            newObb.offset = pos;
            newObb.obb.center = pos;
            if (!m_scaleTriggersWithNode)
                newObb.obb.center +=  nodePos;
            newObb.obb.extents = ext;
            newObb.obb.orientation = glm::mat3_cast(glm::quat(glm::radians(rot)));
        }

        newObb.Draw(glm::vec4(0.0f, 1.0f, 1.0f, 1.0f), true, true, matPtr);
        break;

    case 2: // Sphere
        ImGui::DragFloat("Radius", &r, 0.1f);
        newSphere.offset = pos;
        newSphere.sphere.center = pos;
		if (!m_scaleTriggersWithNode)
			newSphere.sphere.center += nodePos;
        newSphere.sphere.radius = r;
        newSphere.Draw(glm::vec4(0.0f, 1.0f, 1.0f, 1.0f), true, true, matPtr);
        break;

    default:
        break;
    }

    if (ImGui::Button("Add shape"))
    {
        switch (p_currentShape)
        {
        case 0: // AABB
            m_AABBs.push_back(newAabb);
            break;
        case 1: // OBB
            m_OBBs.push_back(newObb);
            break;
        case 2: // Sphere
            m_spheres.push_back(newSphere);
            break;
        default:
            break;
        }
    }
}

int TriggerComponent::ListShapes(const int p_currentShape)
{
    glm::mat4 worldMatrix = GetOwner()->GetTransform().GetMatrix(Transform::Space::World);
    glm::mat4 *matPtr = m_scaleTriggersWithNode ? &worldMatrix : nullptr;

    // List all shapes & remove shapes
    static int returnSelected = -1;
    switch (p_currentShape)
    {
    case 0: // AABB
    {
        static int selected = -1;
        for (int i = 0; i < m_AABBs.size(); i++)
        {
            ImGui::SetNextItemAllowOverlap();
            if (ImGui::Selectable(std::string("AABB##" + std::to_string(i)).c_str(), selected == i))
            {
                selected = i;
                returnSelected = selected;
            }
            if (i == selected)
            {
                m_AABBs[selected].Draw(glm::vec4(0.0f, 1.0f, 0.0f, 1.0f), false, true, matPtr);
            }
            
            ImGui::SameLine();
            if (ImGui::SmallButton(std::string("X##" + std::to_string(i)).c_str()))
            {
                m_AABBs.erase(m_AABBs.begin() + i);
            }
        }
        break;
    }
    case 1: // OBB
    {
        static int selected = -1;
        for (int i = 0; i < m_OBBs.size(); i++)
        {
            ImGui::SetNextItemAllowOverlap();
            if (ImGui::Selectable(std::string("OBB##" + std::to_string(i)).c_str(), selected == i))
            {
                selected = i;
                returnSelected = selected;
            }
            if (i == selected)
            {
                m_OBBs[selected].Draw(glm::vec4(0.0f, 1.0f, 0.0f, 1.0f), false, true, matPtr);
            }
        
            ImGui::SameLine();
            if (ImGui::SmallButton(std::string("X##" + std::to_string(i)).c_str()))
            {
                m_OBBs.erase(m_OBBs.begin() + i);
            }
        }
        break;
    }
    case 2: // Sphere
    {
        static int selected = -1;
        for (int i = 0; i < m_spheres.size(); i++)
        {
            ImGui::SetNextItemAllowOverlap();
            if (ImGui::Selectable(std::string("Sphere##" + std::to_string(i)).c_str(), selected == i))
            {
                selected = i;
                returnSelected = selected;
            }
            if (i == selected)
            {
                m_spheres[selected].Draw(glm::vec4(0.0f, 1.0f, 0.0f, 1.0f), false, true, matPtr);
            }
        
            ImGui::SameLine();
            if (ImGui::SmallButton(std::string("X##" + std::to_string(i)).c_str()))
            {
                m_spheres.erase(m_spheres.begin() + i);
            }
        }
        break;
    }
    default:
        break;
    }
    
    return returnSelected;
}
#endif
