/**
 * @file UIScriptButton.hpp
 * @brief A UI button that calls Lua functions on the script of its own node when it is pressed, released or clicked
 */
#pragma once

#include <SceneSystem/Components/UIButtonComponent.hpp>

#include <json/json.hpp>

#include <string>
#include <string_view>
#include <utility>

namespace Droplet::Scene
{
    /// @brief A button whose press, release and click call Lua functions on the ScriptComponent of its own node
    /// @details The functions take no arguments. A function name that is empty is not called, and a node without a
    ///          ScriptComponent calls nothing. The names default to OnPressed, OnReleased and OnClicked.
    class UIScriptButton : public UIButtonComponent
    {
    public:
        [[nodiscard]] std::string_view GetTypeName() const override { return "UIScriptButton"; }

        void SetPressedFunction(std::string p_name) { m_pressedFunction = std::move(p_name); }
        [[nodiscard]] const std::string &GetPressedFunction() const { return m_pressedFunction; }

        void SetReleasedFunction(std::string p_name) { m_releasedFunction = std::move(p_name); }
        [[nodiscard]] const std::string &GetReleasedFunction() const { return m_releasedFunction; }

        void SetClickedFunction(std::string p_name) { m_clickedFunction = std::move(p_name); }
        [[nodiscard]] const std::string &GetClickedFunction() const { return m_clickedFunction; }

    protected:
        void OnPressed() override;
        void OnReleased() override;
        void OnClicked() override;

        void RenderUIImpl() override;

        [[nodiscard]] nlohmann::json SerializeImpl() override;
        void DeserializeImpl(nlohmann::json p_compJson) override;

    private:
        /// @brief Calls a function on this node's script, if the name is set and the node has a script
        void CallScript(const std::string &p_functionName);

        std::string m_pressedFunction = "OnPressed";
        std::string m_releasedFunction = "OnReleased";
        std::string m_clickedFunction = "OnClicked";
    };
}
