/**
 * @file UIElementComponent.cpp
 * @brief Base of the UI elements that a CanvasComponent draws
 */
#include <SceneSystem/Components/UIElementComponent.hpp>

#include <SceneSystem/Node.hpp>
#include <Transform.hpp>

using namespace Droplet::Scene;

UI::CanvasRect UIElementComponent::GetRect(const glm::mat4 &p_worldToCanvas) const
{
    const std::shared_ptr<Node> owner = GetOwner();
    if (!owner)
    {
        return {};
    }

    // the node's matrix in canvas space: the translation is the centre, and each axis's length is its size
    const glm::mat4 local = p_worldToCanvas * owner->GetTransform().GetMatrix(Transform::Space::World);
    const glm::vec2 centre(local[3]);
    const glm::vec2 size(glm::length(glm::vec3(local[0])), glm::length(glm::vec3(local[1])));
    return UI::CanvasRect{ .min = centre - size * 0.5f, .max = centre + size * 0.5f };
}
