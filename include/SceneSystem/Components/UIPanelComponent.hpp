/**
 * @file UIPanelComponent.hpp
 * @brief A UI element that fills its rectangle with a colour
 */
#pragma once

#include <SceneSystem/Components/UIElementComponent.hpp>

#include <glm/glm.hpp>

#include <string_view>

namespace Droplet::Scene
{
    /// @brief A solid rectangle in a canvas, translucent if its alpha is below one
    class UIPanelComponent : public UIElementComponent
    {
    public:
        [[nodiscard]] std::string_view GetTypeName() const override { return "UIPanelComponent"; }

        /// @brief Sets the colour, linear RGBA
        void SetColor(glm::vec4 p_color) { m_color = p_color; }
        [[nodiscard]] glm::vec4 GetColor() const { return m_color; }

        void AddGeometry(UI::CanvasMeshBuilder &p_builder, const UI::CanvasRect &p_rect) const override;

    protected:
        void RenderUIImpl() override;

        [[nodiscard]] nlohmann::json SerializeImpl() override;
        void DeserializeImpl(nlohmann::json p_compJson) override;

    private:
        glm::vec4 m_color{1.0f};
    };
}
