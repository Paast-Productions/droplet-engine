#include <SceneSystem/Components/HazardComponent.hpp>
#include <SceneSystem/Node.hpp>
#include <Graphics/Debug/DebugDraw.hpp>

using namespace Droplet::Scene;

glm::vec3 HazardComponent::GetDirection()
{
    if (glm::length(m_direction) == 0.0f)
    {
        m_direction = glm::vec3(0.0f, 0.0f, 1.0f);
    }
    return glm::normalize(m_direction);
}

void HazardComponent::SetDirection(glm::vec3 p_direction)
{
    m_localDirection = p_direction;
    if (glm::length(m_localDirection) == 0.0f)
    {
        m_localDirection = glm::vec3(0.0f, 0.0f, 1.0f);
    }
    
    glm::quat rot = glm::quat_cast(GetTransform().GetMatrix(Transform::Space::World));
    m_direction = glm::normalize(rot * m_localDirection);
}

void HazardComponent::RenderUIImpl()
{
#ifdef _EDITOR
    ImGui::SeparatorText("Damage/Strength");
    
    ImGui::DragFloat("Damage/Strength", &m_damage, 1.0f, 0.0f, 100.0f);
    m_damage = std::max(0.5f, m_damage);
    
    ImGui::SeparatorText("Direction");
    
    static glm::vec3 direction = glm::vec3(0.0f, 0.0f, 1.0f);
    if (ImGui::DragFloat3("Direction", &direction.x, 0.005f) || GetTransform().IsDirty())
    {
        SetDirection(direction);
    }
    
    // std::string directionStr = "Direction (" + std::to_string(m_direction.x) + ", " + std::to_string(m_direction.y) + ", " + std::to_string(m_direction.z) + ")";
    // ImGui::Text(directionStr.c_str());
    static bool drawDir = false;
    ImGui::Checkbox("Draw direction", &drawDir);
    if (drawDir)
    {
        glm::vec3 start = GetOwner()->GetTransform().GetPosition(Transform::Space::World);
        Graphics::Debug::DebugDraw::DrawLine(start, start + m_direction, glm::vec4(0.0f, 1.0f, 0.0f, 1.0f), true);
    }
    
    ImGui::SeparatorText("Zone");

    ImGui::RadioButton("Zone 1", &m_zone, 1);
    ImGui::SameLine();
    ImGui::RadioButton("Zone 2", &m_zone, 2);
    ImGui::SameLine();
    ImGui::RadioButton("Zone 3", &m_zone, 3);
    ImGui::SameLine();
    ImGui::RadioButton("Zone 4", &m_zone, 4);
    ImGui::SameLine();
    ImGui::RadioButton("Zone 5", &m_zone, 5);
#endif
}

nlohmann::json HazardComponent::SerializeImpl()
{
    nlohmann::json json;
    
    json["damage"] = m_damage;
    json["zone"] = m_zone;
    json["direction"][0] = m_localDirection.x;
    json["direction"][1] = m_localDirection.y;
    json["direction"][2] = m_localDirection.z;
    
    return json;
}

void HazardComponent::DeserializeImpl(const nlohmann::json p_compJson)
{
    if (p_compJson.contains("damage"))
    {
        m_damage = p_compJson["damage"];
    }
    if (p_compJson.contains("direction"))
    {
        m_localDirection.x = p_compJson["direction"][0];
        m_localDirection.y = p_compJson["direction"][1];
        m_localDirection.z = p_compJson["direction"][2];
        SetDirection(m_localDirection);
    }
    if (p_compJson.contains("zone"))
    {
        m_zone = p_compJson["zone"];
    }
}
