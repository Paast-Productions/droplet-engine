/**
 * @file DisplayedTargets.hpp
 * @brief Where each render target is shown on screen, for components that take mouse input from a view
 */
#pragma once

#include "Core/Guid.hpp"

#include <glm/glm.hpp>

#include <optional>

namespace Droplet::Common
{
    /// @brief A rectangle on screen, in window coordinates: the space of the mouse cursor, with the origin at the top left
    struct ScreenRect
    {
        glm::vec2 min{ 0.0f };
        glm::vec2 max{ 0.0f };
    };

    /// @brief Records where each render target is shown on screen
    /// @details A target can be shown as part of a window, such as the editor's game view, so components cannot tell
    ///          where it is without this. Whoever shows a target reports its rect with Show(). The editor clears the
    ///          table before it draws its windows, and game mode reports the presented target over the whole window.
    ///          Components read the rects reported in the previous frame.
    class DisplayedTargets
    {
    public:
        /// @brief Forgets every rect
        static void Clear();

        /// @brief Reports where a target is shown
        /// @param p_target The render target's id
        /// @param p_rect Where it is shown, in window coordinates
        static void Show(GUID p_target, ScreenRect p_rect);

        /// @return Where the target is shown, or nothing if no rect was reported for it
        [[nodiscard]] static std::optional<ScreenRect> Find(GUID p_target);
    };
}