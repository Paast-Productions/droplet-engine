/**
 * @file CanvasMouseInputComponent.hpp
 * @brief Sends the mouse, as seen through a camera, to a linked canvas as presses, releases and clicks
 */
#pragma once

#include <SceneSystem/Component.hpp>

#include <json/json.hpp>

#include <glm/glm.hpp>

#include <cstdint>
#include <memory>
#include <optional>
#include <string_view>

namespace Droplet::Scene
{
    class CameraComponent;
    class Node;

    /// @brief Turns the mouse over a camera's view into presses, releases and clicks on a linked canvas
    /// @details Attach it to the node of a CameraComponent, and link the node of a CanvasComponent. It works in play
    ///          mode only. The cursor counts while it is over the view that the camera's output is shown in (see
    ///          Common::DisplayedTargets). A press on a canvas point starts it, and a release ends it; a release outside
    ///          the view cancels the press without a click. The cursor is ignored while it is locked.
    class CanvasMouseInputComponent : public Component
    {
    public:
        [[nodiscard]] std::string_view GetTypeName() const override { return "CanvasMouseInputComponent"; }

        /// @brief Links the node of the canvas that receives the input. Null unlinks it
        void SetCanvasNode(std::shared_ptr<Node> p_canvasNode);

        /// @return The linked canvas node, or null if none is linked or it no longer exists
        [[nodiscard]] std::shared_ptr<Node> GetCanvasNode() const { return m_canvasNode.lock(); }

        void ResolveReferences(SerializationContext &p_context) override;

    protected:
        void LateUpdateImpl() override;
        void ActiveChangedImpl(const bool p_active) override;
        void RenderUIImpl() override;

        [[nodiscard]] nlohmann::json SerializeImpl() override;
        void DeserializeImpl(nlohmann::json p_compJson) override;

    private:
        /// @brief The canvas point under the cursor, if the cursor is over the camera's view and the view's ray reaches the canvas
        [[nodiscard]] std::optional<glm::vec2> FindCursorPoint(const CameraComponent &p_camera, const glm::mat4 &p_canvasWorld) const;

        std::weak_ptr<Node> m_canvasNode{};
        std::optional<std::uint64_t> m_serializedCanvasNodeID{}; ///< the canvas node's ID from a file, until it is resolved
    };
}
