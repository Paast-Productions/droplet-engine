/**
 * @file UIScriptButton.cpp
 * @brief A UI button that calls Lua functions on the script of its own node when it is pressed, released or clicked
 */
#include <SceneSystem/Components/UIScriptButton.hpp>

#include <SceneSystem/Components/ScriptComponent.hpp>
#include <SceneSystem/Node.hpp>

#ifdef _EDITOR
#include <ImGui/imgui.h>
#include <ImGui/imgui_stdlib.h>
#endif

using namespace Droplet::Scene;

namespace
{
#ifdef _EDITOR
    void FunctionRow(const char *p_label, std::string &p_name)
    {
        ImGui::PushID(p_label);
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(p_label);
        ImGui::TableNextColumn();
        ImGui::InputText("##function", &p_name);
        ImGui::PopID();
    }
#endif
}

void UIScriptButton::OnPressed()
{
    CallScript(m_pressedFunction);
}

void UIScriptButton::OnReleased()
{
    CallScript(m_releasedFunction);
}

void UIScriptButton::OnClicked()
{
    CallScript(m_clickedFunction);
}

void UIScriptButton::CallScript(const std::string &p_functionName)
{
    if (p_functionName.empty())
    {
        return;
    }

    const std::shared_ptr<Node> owner = GetOwner();
    if (!owner)
    {
        return;
    }

    if (const std::shared_ptr<ScriptComponent> script = owner->GetComponent<ScriptComponent>())
    {
        script->Call(p_functionName);
    }
}

void UIScriptButton::RenderUIImpl()
{
    UIButtonComponent::RenderUIImpl();

#ifdef _EDITOR
    ImGui::PushID(this);
    if (ImGui::BeginTable("UIScriptButtonProps", 2, ImGuiTableFlags_SizingStretchProp))
    {
        ImGui::TableSetupColumn("label", ImGuiTableColumnFlags_WidthFixed, 80.0f);
        ImGui::TableSetupColumn("value", ImGuiTableColumnFlags_WidthStretch);
        FunctionRow("Pressed", m_pressedFunction);
        FunctionRow("Released", m_releasedFunction);
        FunctionRow("Clicked", m_clickedFunction);
        ImGui::EndTable();
    }
    ImGui::PopID();
#endif
}

nlohmann::json UIScriptButton::SerializeImpl()
{
    nlohmann::json json = UIButtonComponent::SerializeImpl();
    json["pressedFunction"] = m_pressedFunction;
    json["releasedFunction"] = m_releasedFunction;
    json["clickedFunction"] = m_clickedFunction;
    return json;
}

void UIScriptButton::DeserializeImpl(nlohmann::json p_compJson)
{
    UIButtonComponent::DeserializeImpl(p_compJson);
    if (p_compJson.contains("pressedFunction"))
    {
        m_pressedFunction = p_compJson["pressedFunction"].get<std::string>();
    }
    if (p_compJson.contains("releasedFunction"))
    {
        m_releasedFunction = p_compJson["releasedFunction"].get<std::string>();
    }
    if (p_compJson.contains("clickedFunction"))
    {
        m_clickedFunction = p_compJson["clickedFunction"].get<std::string>();
    }
}
