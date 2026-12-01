/**
 * @file UIElementComponent.hpp
 * @brief Base of the UI elements that a CanvasComponent draws
 */
#pragma once

#include <SceneSystem/Component.hpp>
#include <SceneSystem/UI/CanvasMesh.hpp>

#include <glm/glm.hpp>

namespace Droplet::Scene
{
    /// @brief A UI element: a rectangle in its canvas, placed and sized by its node's transform
    /// @details The rectangle is centred on the node's position in canvas space, and its size is the node's scale in
    ///          canvas units. Rotation is ignored, so the rectangle stays axis-aligned. The node must be a descendant of
    ///          the canvas's node. Each rebuild of the canvas asks every element to add its geometry, so derived elements
    ///          decide what they look like.
    class UIElementComponent : public Component
    {
    public:
        /// @param p_worldToCanvas The inverse of the canvas node's world matrix
        /// @return The element's rectangle in canvas space
        [[nodiscard]] UI::CanvasRect GetRect(const glm::mat4 &p_worldToCanvas) const;

        /// @brief Adds the element's geometry to the canvas being built
        /// @param p_builder The canvas's mesh builder
        /// @param p_rect The element's rectangle, from GetRect()
        virtual void AddGeometry(UI::CanvasMeshBuilder &p_builder, const UI::CanvasRect &p_rect) const = 0;
    };
}
