/**
 * @file Surface.cpp
 * @brief Surface implementation: the window surface, created through ISurfaceProvider (SDL today).
 */
#include "Graphics/Vulkan/Abstraction/Surface.hpp"

#include <print>
#include <stdexcept>

#include "Graphics/Vulkan/Core/SurfaceProvider.hpp"
#include "Graphics/Vulkan/Abstraction/Instance.hpp"

namespace Droplet::Graphics::Vulkan
{
    Surface::Surface(const ISurfaceProvider& p_surfaceProvider, const Instance& p_instance)
    {
        vk::SurfaceKHR rawSurface { nullptr };
        try
        {
            rawSurface = p_surfaceProvider.CreateSurface(*p_instance.Get());
        }
        catch (const std::exception& exception)
        {
            std::println("{} threw while creating raw surface: {}", __func__, exception.what());
            throw;
        }

        if (rawSurface == nullptr)
        {
            throw std::runtime_error("Surface: the surface provider returned nullptr");
        }

        // give ownership of surface to owned raii surface
        m_surface = vk::raii::SurfaceKHR { p_instance.Get(), rawSurface };
    }
}
