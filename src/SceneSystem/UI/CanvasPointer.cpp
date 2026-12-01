/**
 * @file CanvasPointer.cpp
 * @brief Maps a point of a camera's view onto a canvas
 */
#include <SceneSystem/UI/CanvasPointer.hpp>

#include <Math/Bounds/Intersection.hpp>

#include <cmath>

using namespace Droplet;
using namespace Droplet::Scene::UI;

std::optional<glm::vec2> Droplet::Scene::UI::ViewPointToCanvas(
    const Common::Camera &p_camera, glm::vec2 p_viewPos, const glm::mat4 &p_canvasWorld)
{
    const glm::vec3 xAxis(p_canvasWorld[0]);
    const glm::vec3 yAxis(p_canvasWorld[1]);
    const glm::vec3 zAxis(p_canvasWorld[2]);
    // relative to the axes' lengths, so a small canvas is not mistaken for a flat one
    const float volume = std::abs(glm::determinant(glm::mat3(p_canvasWorld)));
    if (volume <= 1e-6f * glm::length(xAxis) * glm::length(yAxis) * glm::length(zAxis))
    {
        return std::nullopt;
    }

    // the canvas is the plane through the origin of its local space that its X and Y axes span
    const Math::Ray ray = p_camera.GetViewRay(p_viewPos);
    const glm::vec3 origin = glm::vec3(p_canvasWorld[3]);
    const Math::RayHit hit = Math::Raycast(ray, Math::Plane(origin, glm::normalize(glm::cross(xAxis, yAxis))));
    if (!hit.didHit)
    {
        return std::nullopt;
    }

    const glm::vec4 local = glm::inverse(p_canvasWorld) * glm::vec4(hit.point, 1.0f);
    return glm::vec2(local);
}
