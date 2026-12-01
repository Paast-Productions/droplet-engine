/**
 * @file UIButtonComponent.hpp
 * @brief A UI element that is pressed and clicked through the CanvasComponent it sits in
 */
#pragma once

#include <SceneSystem/Components/UIElementComponent.hpp>

#include <glm/glm.hpp>

#include <string_view>

namespace Droplet::Scene
{
    /// @brief A rectangle that reacts to presses and clicks made on its canvas
    /// @details A click is a press followed by a release over the same button. Its colour follows its state: normal,
    ///          pressed, or disabled. Derived components override OnPressed, OnReleased and OnClicked to react; the
    ///          base versions do nothing.
    class UIButtonComponent : public UIElementComponent
    {
        friend class CanvasComponent;

    public:
        [[nodiscard]] std::string_view GetTypeName() const override { return "UIButtonComponent"; }

        /// @brief Enables or disables clicks. Disabling a button that is pressed cancels the press
        void SetInteractable(bool p_interactable);
        [[nodiscard]] bool IsInteractable() const { return m_interactable; }
        [[nodiscard]] bool IsPressed() const { return m_pressed; }

        void SetNormalColor(glm::vec4 p_color) { m_normalColor = p_color; }
        [[nodiscard]] glm::vec4 GetNormalColor() const { return m_normalColor; }
        void SetPressedColor(glm::vec4 p_color) { m_pressedColor = p_color; }
        [[nodiscard]] glm::vec4 GetPressedColor() const { return m_pressedColor; }
        void SetDisabledColor(glm::vec4 p_color) { m_disabledColor = p_color; }
        [[nodiscard]] glm::vec4 GetDisabledColor() const { return m_disabledColor; }

        void AddGeometry(UI::CanvasMeshBuilder &p_builder, const UI::CanvasRect &p_rect) const override;

    protected:
        /// @brief Called when the button is pressed
        virtual void OnPressed() {}
        /// @brief Called when a press ends, whether or not it is a click
        virtual void OnReleased() {}
        /// @brief Called when a press ends over the same button, if the button is still interactable
        virtual void OnClicked() {}

        void ActiveChangedImpl(const bool p_active) override;
        void RenderUIImpl() override;

        [[nodiscard]] nlohmann::json SerializeImpl() override;
        void DeserializeImpl(nlohmann::json p_compJson) override;

    private:
        /// @brief Starts a press. Fails if the button is disabled or already pressed
        /// @return True if the button was pressed
        bool TryPress();

        /// @brief Ends a press
        /// @param p_over Whether the release is over this button
        /// @return True if the button was clicked
        bool Release(bool p_over);

        /// @brief Ends a press without a click
        void CancelPress() { Release(false); }

        glm::vec4 m_normalColor{1.0f};
        glm::vec4 m_pressedColor{0.7f, 0.7f, 0.7f, 1.0f};
        glm::vec4 m_disabledColor{0.3f, 0.3f, 0.3f, 1.0f};
        bool m_interactable = true;
        bool m_pressed = false;
    };
}
