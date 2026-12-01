/**
 * @file CanvasComponent.hpp
 * @brief A UI canvas: lays out the UI elements beneath its node and draws them as one dynamic mesh
 */
#pragma once

#include <SceneSystem/Component.hpp>
#include <SceneSystem/Bounds/DefaultNodeBounds.hpp>
#include <SceneSystem/UI/CanvasMesh.hpp>
#include <Common/RenderData.hpp>

#include <glm/glm.hpp>

#include <cstdint>
#include <memory>
#include <string_view>

namespace Droplet::Scene
{
    class UIButtonComponent;
    class UIElementComponent;

    /// @brief Draws the UI elements beneath its node as one kept dynamic mesh, and routes pointer input to them
    /// @details The canvas is a flat area centred on its node, sized in canvas units. Elements are placed in it by
    ///          their node's transform: the position is the centre and the scale is the size, in canvas units. The
    ///          canvas's own transform places it in the world.
    ///          Elements draw over everything the camera shows, in hierarchy order: a node's own, then its children's.
    ///          A child with an active canvas of its own is left to that canvas.
    ///          Points are in canvas space, the same units as the size. The topmost element under a point takes the
    ///          input: a press on a button starts there, and a click needs the release over that same button.
    ///          UIText children are placed by their own transform and draw over every panel here.
    ///          For a screen overlay, look at the canvas with an orthographic camera whose height matches the canvas.
    class CanvasComponent : public Component
    {
    public:
        CanvasComponent();

        [[nodiscard]] std::string_view GetTypeName() const override { return "CanvasComponent"; }

        /// @brief Sets the canvas size, in canvas units
        void SetSize(glm::vec2 p_size) { m_size = p_size; }
        [[nodiscard]] glm::vec2 GetSize() const { return m_size; }

        /// @brief The topmost active element under a point
        /// @return The element, or null if no element covers the point
        [[nodiscard]] std::shared_ptr<UIElementComponent> FindElementAtPoint(glm::vec2 p_point) const;

        /// @brief Presses the button under a point. A press that is still pending ends without a click
        /// @return True if a button was pressed
        bool PressCanvasAtPoint(glm::vec2 p_point);

        /// @brief Releases the pressed button. It is clicked if the release point is over the same button
        /// @return True if a button was clicked
        bool ReleaseCanvasAtPoint(glm::vec2 p_point);

        /// @brief Presses and releases at a point, as a mouse click does
        /// @return True if a button was clicked
        bool ClickCanvasAtPoint(glm::vec2 p_point);

        /// @brief Ends a pending press without a click. Does nothing if no press is pending
        void CancelCanvasPress();

        [[nodiscard]] bool HasBoundsOverride() const override { return true; }
        [[nodiscard]] const NodeBounds *GetBounds() const override { return &m_bounds; }

    protected:
        void LateUpdateImpl() override;
        void EditorUpdateImpl() override;
        void QueueRenderImpl() override;
        [[nodiscard]] Common::RenderData GetRenderDataImpl() override;
        void RenderUIImpl() override;

        [[nodiscard]] nlohmann::json SerializeImpl() override;
        void DeserializeImpl(nlohmann::json p_compJson) override;

    private:
        /// @brief Lays out the elements. Only a changed mesh gets a new revision, so the GPU copy is replaced when needed
        void Rebuild();
        /// @brief Sets the bounds the canvas is culled by
        void UpdateBounds(const UI::CanvasRect &p_area);

        glm::vec2 m_size{1920.0f, 1080.0f};
        GUID m_meshId = C_INVALID_GUID; ///< made on the first build that has elements
        std::uint64_t m_meshRevision = 0;
        std::shared_ptr<const Common::DynamicMeshData> m_mesh{}; ///< null: no elements to draw
        DefaultNodeBounds m_bounds{glm::vec3(0.0f), glm::vec3(0.0f)}; ///< set from the size in the constructor
        std::weak_ptr<UIButtonComponent> m_pressed{}; ///< the button a press is pending on
    };
}
