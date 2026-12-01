/**
 * @file CanvasMesh.cpp
 * @brief Layout and geometry of UI canvases
 */
#include <SceneSystem/UI/CanvasMesh.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <span>

using namespace Droplet;
using namespace Droplet::Scene::UI;

namespace
{
    /// @brief A colour channel as an unorm8 value
    std::uint8_t ToUNorm8(float p_channel)
    {
        return static_cast<std::uint8_t>(std::lround(std::clamp(p_channel, 0.0f, 1.0f) * 255.0f));
    }
}

bool Droplet::Scene::UI::Contains(const CanvasRect &p_rect, glm::vec2 p_point)
{
    return p_point.x >= p_rect.min.x && p_point.x < p_rect.max.x &&
           p_point.y >= p_rect.min.y && p_point.y < p_rect.max.y;
}

std::optional<std::size_t> Droplet::Scene::UI::TopmostAt(std::span<const CanvasRect> p_rects, glm::vec2 p_point)
{
    for (std::size_t index = p_rects.size(); index-- > 0;)
    {
        if (Contains(p_rects[index], p_point))
        {
            return index;
        }
    }
    return std::nullopt;
}

glm::vec2 Droplet::Scene::UI::AlignedOrigin(
    const CanvasRect &p_rect, glm::vec2 p_contentMin, glm::vec2 p_contentMax,
    HorizontalAlign p_horizontal, VerticalAlign p_vertical)
{
    // the same point, as a fraction of each extent, on the rectangle and on the content
    const auto horizontal = [](HorizontalAlign p_align)
    {
        switch (p_align)
        {
        case HorizontalAlign::Left: return 0.0f;
        case HorizontalAlign::Center: return 0.5f;
        case HorizontalAlign::Right: return 1.0f;
        }
        return 0.5f;
    };
    const auto vertical = [](VerticalAlign p_align)
    {
        switch (p_align)
        {
        case VerticalAlign::Bottom: return 0.0f;
        case VerticalAlign::Middle: return 0.5f;
        case VerticalAlign::Top: return 1.0f;
        }
        return 0.5f;
    };
    const glm::vec2 fraction(horizontal(p_horizontal), vertical(p_vertical));

    const glm::vec2 rectPoint = p_rect.min + (p_rect.max - p_rect.min) * fraction;
    const glm::vec2 contentPoint = p_contentMin + (p_contentMax - p_contentMin) * fraction;
    return rectPoint - contentPoint;
}

CanvasMeshBuilder::CanvasMeshBuilder(CanvasRect p_bounds)
    : m_bounds(p_bounds)
{
}

void CanvasMeshBuilder::AddQuad(const CanvasRect &p_rect, glm::vec4 p_color)
{
    if (p_rect.max.x <= p_rect.min.x || p_rect.max.y <= p_rect.min.y)
    {
        return;
    }

    const std::array<std::uint8_t, 4> color{
        ToUNorm8(p_color.r), ToUNorm8(p_color.g), ToUNorm8(p_color.b), ToUNorm8(p_color.a)
    };
    const std::array<glm::vec2, 4> corners{
        glm::vec2(p_rect.min.x, p_rect.min.y),
        glm::vec2(p_rect.max.x, p_rect.min.y),
        glm::vec2(p_rect.max.x, p_rect.max.y),
        glm::vec2(p_rect.min.x, p_rect.max.y)
    };

    const auto first = static_cast<std::uint32_t>(m_vertices.size());
    for (const glm::vec2 &corner : corners)
    {
        m_vertices.push_back(Vertex{.position = glm::vec3(corner, 0.0f), .color = color});
    }
    m_indices.insert(m_indices.end(), {first, first + 1, first + 2, first, first + 2, first + 3});

    m_bounds.min = glm::min(m_bounds.min, p_rect.min);
    m_bounds.max = glm::max(m_bounds.max, p_rect.max);
}

Common::DynamicMeshData CanvasMeshBuilder::ToDynamicMesh() const
{
    Common::DynamicMeshData mesh{};
    mesh.vertexStride = sizeof(Vertex);
    mesh.attributes = {
        {.location = 0, .format = Common::VertexFormat::Float3, .offset = offsetof(Vertex, position)},
        {.location = 1, .format = Common::VertexFormat::UNorm8x4, .offset = offsetof(Vertex, color)}
    };

    const std::span<const std::byte> bytes = std::as_bytes(std::span<const Vertex>(m_vertices));
    mesh.vertexData.assign(bytes.begin(), bytes.end());
    mesh.indices = m_indices;
    mesh.depthTest = false; // an overlay: drawn over everything the camera shows
    return mesh;
}
