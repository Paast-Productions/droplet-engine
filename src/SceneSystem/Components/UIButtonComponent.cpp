/**
 * @file UIButtonComponent.cpp
 * @brief A UI element that is pressed and clicked through the CanvasComponent it sits in
 */
#include <SceneSystem/Components/UIButtonComponent.hpp>

#include <array>

#ifdef _EDITOR
#include <ImGui/imgui.h>
#include <glm/gtc/type_ptr.hpp>
#endif

using namespace Droplet::Scene;

namespace
{
    std::array<float, 4> ToArray(glm::vec4 p_color)
    {
        return {p_color.r, p_color.g, p_color.b, p_color.a};
    }

    /// @brief Reads a colour; keeps p_color if p_key is missing
    glm::vec4 ReadColor(const nlohmann::json &p_json, const char *p_key, glm::vec4 p_color)
    {
        if (!p_json.contains(p_key))
        {
            return p_color;
        }
        const auto values = p_json.at(p_key).get<std::array<float, 4>>();
        return glm::vec4(values[0], values[1], values[2], values[3]);
    }

#ifdef _EDITOR
    void ColorRow(const char *p_label, glm::vec4 &p_color)
    {
        ImGui::PushID(p_label);
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(p_label);
        ImGui::TableNextColumn();
        ImGui::ColorEdit4("##color", glm::value_ptr(p_color), ImGuiColorEditFlags_Float);
        ImGui::PopID();
    }
#endif
}

void UIButtonComponent::SetInteractable(bool p_interactable)
{
    if (!p_interactable)
    {
        CancelPress();
    }
    m_interactable = p_interactable;
}

bool UIButtonComponent::TryPress()
{
    if (!m_interactable || m_pressed)
    {
        return false;
    }
    m_pressed = true;
    OnPressed();
    return true;
}

bool UIButtonComponent::Release(bool p_over)
{
    if (!m_pressed)
    {
        return false;
    }
    m_pressed = false;
    OnReleased();

    // a hook may have disabled the button; it then does not click
    if (!p_over || !m_interactable)
    {
        return false;
    }
    OnClicked();
    return true;
}

void UIButtonComponent::ActiveChangedImpl(const bool p_active)
{
    if (!p_active)
    {
        CancelPress();
    }
}

void UIButtonComponent::AddGeometry(UI::CanvasMeshBuilder &p_builder, const UI::CanvasRect &p_rect) const
{
    glm::vec4 color = m_normalColor;
    if (!m_interactable)
    {
        color = m_disabledColor;
    }
    else if (m_pressed)
    {
        color = m_pressedColor;
    }
    p_builder.AddQuad(p_rect, color);
}

void UIButtonComponent::RenderUIImpl()
{
#ifdef _EDITOR
    ImGui::PushID(this);
    if (ImGui::BeginTable("UIButtonProps", 2, ImGuiTableFlags_SizingStretchProp))
    {
        ImGui::TableSetupColumn("label", ImGuiTableColumnFlags_WidthFixed, 80.0f);
        ImGui::TableSetupColumn("value", ImGuiTableColumnFlags_WidthStretch);

        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted("Interactable");
        ImGui::TableNextColumn();
        bool interactable = m_interactable;
        if (ImGui::Checkbox("##interactable", &interactable))
        {
            SetInteractable(interactable);
        }

        ColorRow("Normal", m_normalColor);
        ColorRow("Pressed", m_pressedColor);
        ColorRow("Disabled", m_disabledColor);
        ImGui::EndTable();
    }
    ImGui::PopID();
#endif
}

nlohmann::json UIButtonComponent::SerializeImpl()
{
    nlohmann::json json;
    json["interactable"] = m_interactable;
    json["normalColor"] = ToArray(m_normalColor);
    json["pressedColor"] = ToArray(m_pressedColor);
    json["disabledColor"] = ToArray(m_disabledColor);
    return json;
}

void UIButtonComponent::DeserializeImpl(nlohmann::json p_compJson)
{
    if (p_compJson.contains("interactable"))
    {
        m_interactable = p_compJson["interactable"].get<bool>();
    }
    m_normalColor = ReadColor(p_compJson, "normalColor", m_normalColor);
    m_pressedColor = ReadColor(p_compJson, "pressedColor", m_pressedColor);
    m_disabledColor = ReadColor(p_compJson, "disabledColor", m_disabledColor);
}
