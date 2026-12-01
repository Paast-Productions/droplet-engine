/**
 * @file CanvasMouseInputComponent.cpp
 * @brief Sends the mouse, as seen through a camera, to a linked canvas as presses, releases and clicks
 */
#include <SceneSystem/Components/CanvasMouseInputComponent.hpp>

#include <Common/DisplayedTargets.hpp>
#include <Engine/EngineFlags.hpp>
#include <Platform/GameInput.hpp>
#include <SceneSystem/Components/CameraComponent.hpp>
#include <SceneSystem/Components/CanvasComponent.hpp>
#include <SceneSystem/Node.hpp>
#include <SceneSystem/Scene.hpp>
#include <SceneSystem/Serialization/SerializationContext.hpp>
#include <SceneSystem/UI/CanvasPointer.hpp>

#ifdef _EDITOR
#include <ImGui/imgui.h>
#endif

using namespace Droplet;
using namespace Droplet::Scene;

void CanvasMouseInputComponent::SetCanvasNode(std::shared_ptr<Node> p_canvasNode)
{
    m_canvasNode = p_canvasNode;
    m_serializedCanvasNodeID.reset();
}

void CanvasMouseInputComponent::LateUpdateImpl()
{
    if (!EngineFlagsOwner::IsUpdateFlagSet(UpdateFlags::InPlayMode))
    {
        return;
    }

    const std::shared_ptr<Node> canvasNode = GetCanvasNode();
    const std::shared_ptr<CanvasComponent> canvas = canvasNode ? canvasNode->GetComponent<CanvasComponent>() : nullptr;
    const std::shared_ptr<CameraComponent> camera = GetOwner()->GetComponent<CameraComponent>();
    if (!canvas || !camera || !camera->IsActive())
    {
        return;
    }

    // The camera's own LateUpdate may run after this one, so bring its pose up to date first
    camera->LateUpdate();

    const glm::mat4 canvasWorld = canvasNode->GetTransform().GetMatrix(Transform::Space::World);
    const std::optional<glm::vec2> point = FindCursorPoint(*camera, canvasWorld);

    GameInput &input = GameInput::Get();
    if (point && input.MousePressed(Mouse::LMB))
    {
        canvas->PressCanvasAtPoint(*point);
    }

    if (input.MouseReleased(Mouse::LMB))
    {
        if (point)
        {
            canvas->ReleaseCanvasAtPoint(*point);
        }
        else
        {
            canvas->CancelCanvasPress();
        }
    }
}

void CanvasMouseInputComponent::ActiveChangedImpl(const bool p_active)
{
    if (p_active)
    {
        return;
    }

    if (const std::shared_ptr<Node> canvasNode = GetCanvasNode())
    {
        if (const std::shared_ptr<CanvasComponent> canvas = canvasNode->GetComponent<CanvasComponent>())
        {
            canvas->CancelCanvasPress();
        }
    }
}

std::optional<glm::vec2> CanvasMouseInputComponent::FindCursorPoint(const CameraComponent &p_camera, const glm::mat4 &p_canvasWorld) const
{
    GameInput &input = GameInput::Get();
    if (input.IsCursorLocked())
    {
        return std::nullopt;
    }

    const std::optional<Common::ScreenRect> view = Common::DisplayedTargets::Find(p_camera.GetTarget().id);
    if (!view)
    {
        return std::nullopt;
    }

    const glm::vec2 size = view->max - view->min;
    if (size.x <= 0.0f || size.y <= 0.0f)
    {
        return std::nullopt;
    }

    const glm::vec2 cursor(input.GetCursorX(), input.GetCursorY());
    const glm::vec2 viewPos = (cursor - view->min) / size;
    if (viewPos.x < 0.0f || viewPos.y < 0.0f || viewPos.x > 1.0f || viewPos.y > 1.0f)
    {
        return std::nullopt;
    }

    return UI::ViewPointToCanvas(p_camera.GetCamera(), viewPos, p_canvasWorld);
}

void CanvasMouseInputComponent::ResolveReferences(SerializationContext &p_context)
{
    if (!m_serializedCanvasNodeID)
    {
        return;
    }

    m_canvasNode = p_context.FindNode(*m_serializedCanvasNodeID);
    m_serializedCanvasNodeID.reset();
}

void CanvasMouseInputComponent::RenderUIImpl()
{
#ifdef _EDITOR
    std::vector<std::shared_ptr<Node>> canvasNodes;
    const auto addCanvas = [&canvasNodes](const std::shared_ptr<Node> &p_node)
    {
        if (p_node->GetComponent<CanvasComponent>())
        {
            canvasNodes.push_back(p_node);
        }
    };

    const auto scene = GetOwner()->GetScene();
    if (scene)
    {
        for (const auto &root : scene->GetRoots())
        {
            if (!root)
            {
                continue;
            }
            addCanvas(root);
            for (const auto &child : root->GetChildren(true))
            {
                addCanvas(child);
            }
        }
    }

    const std::shared_ptr<Node> current = GetCanvasNode();
    ImGui::PushID(this);
    if (ImGui::BeginCombo("Canvas", current ? current->GetName().c_str() : "None"))
    {
        if (ImGui::Selectable("None", !current))
        {
            SetCanvasNode(nullptr);
        }
        for (const auto &node : canvasNodes)
        {
            const bool selected = node == current;
            if (ImGui::Selectable(node->GetName().c_str(), selected))
            {
                SetCanvasNode(node);
            }
            if (selected)
            {
                ImGui::SetItemDefaultFocus();
            }
        }
        ImGui::EndCombo();
    }
    ImGui::PopID();
#endif
}

nlohmann::json CanvasMouseInputComponent::SerializeImpl()
{
    nlohmann::json json;

    std::optional<std::uint64_t> canvasNodeID = m_serializedCanvasNodeID;
    if (const std::shared_ptr<Node> canvasNode = GetCanvasNode())
    {
        canvasNodeID = canvasNode->GetID();
    }

    if (canvasNodeID)
    {
        json["canvasNodeID"] = *canvasNodeID;
    }
    return json;
}

void CanvasMouseInputComponent::DeserializeImpl(nlohmann::json p_compJson)
{
    if (p_compJson.contains("canvasNodeID"))
    {
        m_serializedCanvasNodeID = p_compJson["canvasNodeID"].get<std::uint64_t>();
    }
}
