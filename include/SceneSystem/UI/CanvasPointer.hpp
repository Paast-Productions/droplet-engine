/**
 * @file CanvasPointer.hpp
 * @brief Maps a point of a camera's view onto a canvas
 */
#pragma once

#include <Common/Camera.hpp>

#include <glm/glm.hpp>

#include <optional>

namespace Droplet::Scene::UI
{
    /// @brief The canvas-space point that a point of a camera's view shows
    /// @param p_camera The camera whose view the point is in
    /// @param p_viewPos The point, normalised across the view to 0..1, with the origin at the top left
    /// @param p_canvasWorld The canvas node's world matrix; the canvas lies in the XY plane of its local space
    /// @return The point in canvas units, or nothing if the ray through it does not reach the canvas, or the canvas has no area
    [[nodiscard]] std::optional<glm::vec2> ViewPointToCanvas(
        const Common::Camera &p_camera, glm::vec2 p_viewPos, const glm::mat4 &p_canvasWorld);
}
