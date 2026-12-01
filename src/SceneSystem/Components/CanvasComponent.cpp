/**
 * @file CanvasComponent.cpp
 * @brief A UI canvas: lays out the UI elements beneath its node and draws them as one dynamic mesh
 */
#include <SceneSystem/Components/CanvasComponent.hpp>

#include <SceneSystem/Components/UIButtonComponent.hpp>
#include <SceneSystem/Components/UIElementComponent.hpp>
#include <SceneSystem/Node.hpp>
#include <SceneSystem/Scene.hpp>
#include <Resource/GuidUtils.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <vector>

#ifdef _EDITOR
#include <ImGui/imgui.h>
#include <glm/gtc/type_ptr.hpp>
#endif

using namespace Droplet;
using namespace Droplet::Scene;

namespace
{
    /// @brief The canvas is flat; a little depth keeps its box a volume for culling
    constexpr float BOUNDS_THICKNESS = 0.001f;

    UI::CanvasRect AreaOf(glm::vec2 p_size)
    {
        return UI::CanvasRect{.min = -p_size * 0.5f, .max = p_size * 0.5f};
    }

    bool HasActiveCanvas(const Node &p_node)
    {
        const auto canvases = p_node.GetComponents<CanvasComponent>();
        return std::ranges::any_of(canvases, [](const std::shared_ptr<CanvasComponent> &canvas)
        {
            return canvas->IsActiveSelf();
        });
    }

    /// @brief Appends the active elements of p_node's subtree in paint order: the node's own, then each child's subtree
    void GatherElements(const Node &p_node, std::vector<std::shared_ptr<UIElementComponent>> &p_elements)
    {
        for (const std::shared_ptr<UIElementComponent> &element : p_node.GetComponents<UIElementComponent>())
        {
            if (element->IsActiveSelf())
            {
                p_elements.push_back(element);
            }
        }

        for (const std::shared_ptr<Node> &child : p_node.GetChildren())
        {
            if (child->IsActiveSelf() && !HasActiveCanvas(*child))
            {
                GatherElements(*child, p_elements);
            }
        }
    }
}

CanvasComponent::CanvasComponent()
{
    UpdateBounds(AreaOf(m_size));
}

void CanvasComponent::LateUpdateImpl()
{
    Rebuild();
}

void CanvasComponent::EditorUpdateImpl()
{
    Rebuild();
}

void CanvasComponent::QueueRenderImpl()
{
    if (!m_mesh)
    {
        return;
    }

    GetOwner()->GetScene()->QueueRenderable(shared_from_this());
}

std::shared_ptr<UIElementComponent> CanvasComponent::FindElementAtPoint(glm::vec2 p_point) const
{
    const std::shared_ptr<Node> owner = GetOwner();
    if (!owner)
    {
        return nullptr;
    }

    std::vector<std::shared_ptr<UIElementComponent>> elements;
    GatherElements(*owner, elements);

    const glm::mat4 worldToCanvas = glm::inverse(owner->GetTransform().GetMatrix(Transform::Space::World));
    std::vector<UI::CanvasRect> rects;
    rects.reserve(elements.size());
    for (const std::shared_ptr<UIElementComponent> &element : elements)
    {
        rects.push_back(element->GetRect(worldToCanvas));
    }

    const std::optional<std::size_t> topmost = UI::TopmostAt(rects, p_point);
    if (!topmost)
    {
        return nullptr;
    }
    return elements[*topmost];
}

bool CanvasComponent::PressCanvasAtPoint(glm::vec2 p_point)
{
    if (!IsActive())
    {
        return false;
    }

    if (const std::shared_ptr<UIButtonComponent> pending = m_pressed.lock())
    {
        pending->Release(false);
    }
    m_pressed.reset();

    const std::shared_ptr<UIButtonComponent> button =
        std::dynamic_pointer_cast<UIButtonComponent>(FindElementAtPoint(p_point));
    const bool pressed = button && button->TryPress();
    if (pressed)
    {
        m_pressed = button;
    }
    Rebuild();
    return pressed;
}

bool CanvasComponent::ReleaseCanvasAtPoint(glm::vec2 p_point)
{
    const std::shared_ptr<UIButtonComponent> pressed = m_pressed.lock();
    m_pressed.reset();
    if (!pressed)
    {
        return false;
    }

    const bool over = FindElementAtPoint(p_point).get() == pressed.get();
    const bool clicked = pressed->Release(over);
    Rebuild();
    return clicked;
}

bool CanvasComponent::ClickCanvasAtPoint(glm::vec2 p_point)
{
    return PressCanvasAtPoint(p_point) && ReleaseCanvasAtPoint(p_point);
}

void CanvasComponent::CancelCanvasPress()
{
    const std::shared_ptr<UIButtonComponent> pending = m_pressed.lock();
    m_pressed.reset();
    if (!pending)
    {
        return;
    }

    pending->Release(false);
    Rebuild();
}

Common::RenderData CanvasComponent::GetRenderDataImpl()
{
    Common::RenderData renderData{};
    renderData.dynamicMesh = m_mesh;
    renderData.transparent = true;
    return renderData;
}

void CanvasComponent::Rebuild()
{
    const std::shared_ptr<Node> owner = GetOwner();
    if (!owner)
    {
        return;
    }

    const UI::CanvasRect area = AreaOf(m_size);
    UI::CanvasMeshBuilder builder(area);
    const glm::mat4 worldToCanvas = glm::inverse(owner->GetTransform().GetMatrix(Transform::Space::World));
    std::vector<std::shared_ptr<UIElementComponent>> elements;
    GatherElements(*owner, elements);
    for (const std::shared_ptr<UIElementComponent> &element : elements)
    {
        element->AddGeometry(builder, element->GetRect(worldToCanvas));
    }
    UpdateBounds(builder.Bounds());

    if (builder.Empty())
    {
        m_mesh.reset();
        return;
    }

    Common::DynamicMeshData mesh = builder.ToDynamicMesh();
    if (m_mesh && m_mesh->vertexData == mesh.vertexData && m_mesh->indices == mesh.indices)
    {
        return; // unchanged: the GPU keeps the current revision
    }

    if (m_meshId == C_INVALID_GUID)
    {
        m_meshId = GuidUtils::Generate();
    }
    mesh.id = m_meshId;
    mesh.revision = ++m_meshRevision;
    m_mesh = std::make_shared<const Common::DynamicMeshData>(std::move(mesh));
}

void CanvasComponent::UpdateBounds(const UI::CanvasRect &p_area)
{
    const glm::vec3 center(glm::vec2(p_area.min + p_area.max) * 0.5f, 0.0f);
    const glm::vec3 extents(glm::vec2(p_area.max - p_area.min) * 0.5f, BOUNDS_THICKNESS);
    if (center == m_bounds.GetLocalCenter() && extents == m_bounds.GetLocalExtents())
    {
        return;
    }

    m_bounds.SetCenter(center);
    m_bounds.SetExtents(extents);
    if (const std::shared_ptr<Node> owner = GetOwner())
    {
        owner->GetTransform().MakeDirty();
    }
}

void CanvasComponent::RenderUIImpl()
{
#ifdef _EDITOR
    ImGui::PushID(this);
    if (ImGui::BeginTable("CanvasProps", 2, ImGuiTableFlags_SizingStretchProp))
    {
        ImGui::TableSetupColumn("label", ImGuiTableColumnFlags_WidthFixed, 80.0f);
        ImGui::TableSetupColumn("value", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted("Size");
        ImGui::TableNextColumn();
        glm::vec2 size = m_size;
        if (ImGui::InputFloat2("##size", glm::value_ptr(size)))
        {
            SetSize(glm::max(size, glm::vec2(0.0f)));
        }
        ImGui::EndTable();
    }
    ImGui::PopID();
#endif
}

nlohmann::json CanvasComponent::SerializeImpl()
{
    return {{"size", std::array{m_size.x, m_size.y}}};
}

void CanvasComponent::DeserializeImpl(nlohmann::json p_compJson)
{
    if (p_compJson.contains("size"))
    {
        const auto size = p_compJson["size"].get<std::array<float, 2>>();
        m_size = glm::vec2(size[0], size[1]);
    }
}
