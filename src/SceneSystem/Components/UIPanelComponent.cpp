/**
 * @file UIPanelComponent.cpp
 * @brief A UI element that fills its rectangle with a colour
 */
#include <SceneSystem/Components/UIPanelComponent.hpp>

#include <array>

#ifdef _EDITOR
#include <ImGui/imgui.h>
#include <glm/gtc/type_ptr.hpp>
#endif

using namespace Droplet::Scene;

void UIPanelComponent::AddGeometry(UI::CanvasMeshBuilder &p_builder, const UI::CanvasRect &p_rect) const
{
    p_builder.AddQuad(p_rect, m_color);
}

void UIPanelComponent::RenderUIImpl()
{
#ifdef _EDITOR
    ImGui::PushID(this);
    if (ImGui::BeginTable("UIPanelProps", 2, ImGuiTableFlags_SizingStretchProp))
    {
        ImGui::TableSetupColumn("label", ImGuiTableColumnFlags_WidthFixed, 80.0f);
        ImGui::TableSetupColumn("value", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted("Color");
        ImGui::TableNextColumn();
        ImGui::ColorEdit4("##color", glm::value_ptr(m_color), ImGuiColorEditFlags_Float);
        ImGui::EndTable();
    }
    ImGui::PopID();
#endif
}

nlohmann::json UIPanelComponent::SerializeImpl()
{
    nlohmann::json json;
    json["color"] = std::array{m_color.r, m_color.g, m_color.b, m_color.a};
    return json;
}

void UIPanelComponent::DeserializeImpl(nlohmann::json p_compJson)
{
    if (p_compJson.contains("color"))
    {
        const auto color = p_compJson["color"].get<std::array<float, 4>>();
        m_color = glm::vec4(color[0], color[1], color[2], color[3]);
    }
}
