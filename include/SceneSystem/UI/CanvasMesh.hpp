/**
 * @file CanvasMesh.hpp
 * @brief Layout and geometry of UI canvases: rectangles, and the coloured quads that draw them
 */
#pragma once

#include <Common/RenderData.hpp>

#include <glm/glm.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace Droplet::Scene::UI
{
    /// @brief An axis-aligned rectangle in canvas space: the canvas's centre is the origin, +X right, +Y up
    struct CanvasRect
    {
        glm::vec2 min{0.0f};
        glm::vec2 max{0.0f};
    };

    /// @brief Whether a point lies in a rectangle: on or inside its min edge, before its max edge
    /// @details Empty and inverted rectangles contain no point
    [[nodiscard]] bool Contains(const CanvasRect &p_rect, glm::vec2 p_point);

    /// @brief The index of the last rectangle containing a point; rectangles later in the span are drawn over earlier ones
    /// @return The index, or nothing if no rectangle contains the point
    [[nodiscard]] std::optional<std::size_t> TopmostAt(std::span<const CanvasRect> p_rects, glm::vec2 p_point);

    /// @brief Which edge or middle of a rectangle content lines up with, horizontally
    enum class HorizontalAlign : std::uint8_t { Left, Center, Right };
    /// @brief Which edge or middle of a rectangle content lines up with, vertically
    enum class VerticalAlign : std::uint8_t { Bottom, Middle, Top };

    /// @brief The origin that places content inside a rectangle, with the chosen alignment
    /// @param p_rect The rectangle, in canvas space
    /// @param p_contentMin The content's lower-left extent, relative to its origin
    /// @param p_contentMax The content's upper-right extent, relative to its origin
    /// @return The origin in canvas space; content larger than the rectangle overflows it
    [[nodiscard]] glm::vec2 AlignedOrigin(
        const CanvasRect &p_rect, glm::vec2 p_contentMin, glm::vec2 p_contentMax,
        HorizontalAlign p_horizontal, VerticalAlign p_vertical);

    /// @brief Collects a canvas's coloured quads, to be drawn as one dynamic mesh
    /// @details Vertices hold a position and an unorm8x4 colour, drawn unlit with alpha blending. Quads keep the
    ///          order they were added in, so later quads are drawn over earlier ones.
    class CanvasMeshBuilder
    {
    public:
        /// @param p_bounds The area the canvas covers; the bounds grow to include every quad added
        explicit CanvasMeshBuilder(CanvasRect p_bounds);

        /// @brief Adds a filled quad. Empty rectangles are skipped
        /// @param p_rect The quad, in canvas space
        /// @param p_color Linear RGBA, each channel clamped to 0..1
        void AddQuad(const CanvasRect &p_rect, glm::vec4 p_color);

        /// @return True if no quad has been added
        [[nodiscard]] bool Empty() const { return m_indices.empty(); }

        /// @return The canvas area, grown by every quad added
        [[nodiscard]] const CanvasRect &Bounds() const { return m_bounds; }

        /// @brief The quads as a dynamic mesh drawn over everything (no depth test)
        /// @details The mesh has no id or revision: the owner sets them when it keeps the mesh on the GPU
        [[nodiscard]] Common::DynamicMeshData ToDynamicMesh() const;

    private:
        struct Vertex
        {
            glm::vec3 position;
            std::array<std::uint8_t, 4> color;
        };

        std::vector<Vertex> m_vertices;
        std::vector<std::uint32_t> m_indices;
        CanvasRect m_bounds;
    };
}
