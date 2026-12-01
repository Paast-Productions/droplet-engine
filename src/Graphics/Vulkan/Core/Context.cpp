/**
 * @file Context.cpp
 * @brief Vulkan::Context implementation: instance, surface, device and allocator, in that order.
 */
#include "Graphics/Vulkan/Core/Context.hpp"

#include <exception>
#include <print>
#include <vector>

namespace
{
    using namespace Droplet::Graphics::Vulkan;
    
    /**
     * @brief `instanceConfig` with the window system's instance extensions added.
     * @param p_surfaceProvider the window system
     * @param p_instanceConfig  configuration from ContextCreateInfo
     */
    InstanceConfig WithPlatformExtensions(
        const ISurfaceProvider& p_surfaceProvider,
        InstanceConfig p_instanceConfig)
    {
        const std::vector<const char*> platformExtensions { p_surfaceProvider.GetRequiredInstanceExtensions() };
        
        p_instanceConfig.platformExtensions.insert(
            p_instanceConfig.platformExtensions.end(),
            platformExtensions.begin(),
            platformExtensions.end());
        
        return p_instanceConfig;
    }
}

namespace Droplet::Graphics::Vulkan
{
    Context::Context(const ISurfaceProvider& p_surfaceProvider, const ContextCreateInfo& p_createInfo) : 
        m_surfaceProvider{&p_surfaceProvider},
        m_instance{WithPlatformExtensions(p_surfaceProvider, p_createInfo.instance)},
        m_surface{p_surfaceProvider, m_instance},
        m_device{m_instance, m_surface, p_createInfo.device},
        m_gpuProfiler{m_device}
    {
        CreateAllocator();
    }

    Context::~Context() noexcept
    {
        try
        {
            WaitIdle();
        }
        catch (const std::exception& exception)
        {
            std::println("Vulkan device wait during shutdown failed: {}", exception.what());
        }
        catch (...)
        {
            std::println("Vulkan device wait during shutdown failed.");
        }
    }

    void Context::WaitIdle() const
    {
        m_device.Get().waitIdle();
    }

    void Context::CreateAllocator()
    {
        const vma::AllocatorCreateInfo createInfo
        {
            .flags = {},
            .physicalDevice = *m_device.GetPhysicalDevice()
        };

        m_allocator = vma::raii::Allocator
        {
            m_instance.Get(),
            m_device.Get(),
            createInfo
        };
    }
}
