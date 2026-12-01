/**
 * @file GpuProfiler.cpp
 * @brief Tracy GPU profiling implementation.
 */
#include "Graphics/Vulkan/Core/GpuProfiler.hpp"

#include <algorithm>
#include <cstring>

namespace
{
    using Droplet::Graphics::Vulkan::GpuContext;

    /// @brief True if command buffers of `family` can reset and write timestamp queries (graphics or compute family
    ///        with valid timestamp bits); transfer-only families cannot reset queries
    bool SupportsTimestamps(const Droplet::Graphics::Vulkan::Device& p_device, const std::uint32_t p_family)
    {
        const std::vector<vk::QueueFamilyProperties> families { p_device.GetPhysicalDevice().getQueueFamilyProperties() };
        
        if (p_family >= families.size())
        {
            return false;
        }
        
        const vk::QueueFamilyProperties& properties { families[p_family] };
        const bool graphicsOrCompute 
        {
            properties.queueFlags & (vk::QueueFlagBits::eGraphics | vk::QueueFlagBits::eCompute)
        };
        
        return graphicsOrCompute && properties.timestampValidBits > 0;
    }

    /**
     * @brief Creates a Tracy context on queue, recording its setup command buffer from a new pool.
     * @param p_device the logical device
     * @param p_queue queue to time on
     * @param p_family queue family of queue
     * @param p_name name shown for the context in Tracy
     * @param p_pool receives the pool the setup command buffer came from; must outlive the context
     */
    GpuContext CreateContext(
        const Droplet::Graphics::Vulkan::Device& p_device,
        const vk::Queue p_queue,
        const std::uint32_t p_family,
        const char* p_name,
        vk::raii::CommandPool& p_pool)
    {
        p_pool = vk::raii::CommandPool
        {
            p_device.Get(),
            vk::CommandPoolCreateInfo
            {
                .flags = vk::CommandPoolCreateFlagBits::eResetCommandBuffer,
                .queueFamilyIndex = p_family
            }
        };
        
        const vk::raii::CommandBuffers commandBuffers
        {
            p_device.Get(),
            vk::CommandBufferAllocateInfo
            {
                .commandPool = *p_pool,
                .level = vk::CommandBufferLevel::ePrimary,
                .commandBufferCount = 1
            }
        };
        
        const vk::CommandBuffer setupCommandBuffer { *commandBuffers.front() };

        GpuContext context { nullptr };
        // Prefer calibrated timestamps so that CPU and GPU get lined by Tracy
        if (p_device.HasCalibratedTimestamps())
        {
            std::println("CALIBRATED TRACY CONTEXT ========================================");
            context = TracyVkContextCalibrated(
                *p_device.GetPhysicalDevice(),
                *p_device.Get(),
                p_queue,
                setupCommandBuffer,
                p_device.GetPhysicalDevice().getDispatcher()->vkGetPhysicalDeviceCalibrateableTimeDomainsEXT,
                p_device.Get().getDispatcher()->vkGetCalibratedTimestampsEXT)
        }
        else
        {
            std::println("NORMAL TRACY CONTEXT ========================================");
            context = TracyVkContext(*p_device.GetPhysicalDevice(), *p_device.Get(), p_queue, setupCommandBuffer)
        }
        
        TracyVkContextName(context, p_name, std::strlen(p_name))
        
        return context;
    }
}

namespace Droplet::Graphics::Vulkan
{
    GpuProfiler::GpuProfiler(const Device& p_device)
    {
        m_owned.reserve(QUEUE_INDEX_COUNT);
        const QueueInfo& info { p_device.GetQueueInfo() };
        
        // DISCUSSION: Why so many lambdas?
        const GpuContext graphics = [&]() -> GpuContext
        {
            if (!SupportsTimestamps(p_device, info.familyIndices[ToIndex(QueueKind::Graphics)]))
            {
                return nullptr;
            }
            
            vk::raii::CommandPool pool{nullptr};
            
            const GpuContext context
            {
                CreateContext(
                    p_device,
                    *p_device.GetGraphicsQueue(),
                    info.familyIndices[ToIndex(QueueKind::Graphics)],
                    "Graphics",
                    pool)
            };
            
            m_owned.push_back(OwnedContext{std::move(pool), context});
            return context;
        }();
        
        m_contexts[ToIndex(QueueKind::Graphics)] = { graphics };

        for (const QueueKind kind : {QueueKind::Compute, QueueKind::Transfer})
        {
            const vk::raii::Queue* queue { p_device.FindQueue(kind) };
            if (!queue)
            {
                m_contexts[ToIndex(kind)] = { graphics };
                continue;
            }
            if (!SupportsTimestamps(p_device, info.familyIndices[ToIndex(kind)]))
            {
                m_contexts[ToIndex(kind)] = { nullptr }; // e.g. a transfer-only queue: its work is not timed
                continue;
            }

            vk::raii::CommandPool pool{nullptr};
            const GpuContext context 
            {
                CreateContext(
                    p_device,
                    **queue,
                    info.familyIndices[ToIndex(kind)],
                    ToString(kind),
                    pool)
            };
            m_owned.push_back(OwnedContext{std::move(pool), context});
            m_contexts[ToIndex(kind)] = context;
        }
    }

    GpuProfiler::~GpuProfiler() noexcept
    {
        for (const OwnedContext& owned : m_owned)
        {
            TracyVkDestroy(owned.context)
        }
    }

    GpuContext GpuProfiler::ForQueue(const QueueKind p_kind) const noexcept
    {
        return m_contexts[ToIndex(p_kind)];
    }

    void GpuProfiler::BeginFrame() const noexcept
    {
        m_collected.clear();
    }

    void GpuProfiler::Collect([[maybe_unused]] const QueueKind p_kind, [[maybe_unused]] const vk::CommandBuffer p_cmd) const noexcept
    {
#ifdef TRACY_ENABLE
        const GpuContext context { m_contexts[ToIndex(p_kind)] };
        
        if (!context || std::ranges::find(m_collected, context) != m_collected.end())
        {
            return;
        }
        
        m_collected.push_back(context);
        TracyVkCollect(context, p_cmd)
#endif
    }

    GpuZone::GpuZone(
        [[maybe_unused]] const GpuProfiler& p_profiler,
        [[maybe_unused]] const QueueKind p_kind,
        [[maybe_unused]] const vk::CommandBuffer p_cmd,
        [[maybe_unused]] const char* p_name,
        [[maybe_unused]] const std::source_location &p_location)
    {
#ifdef TRACY_ENABLE
        if (const GpuContext context { p_profiler.ForQueue(p_kind) })
        {
            m_scope.emplace(
                context,
                p_location.line(),
                p_location.file_name(),
                std::strlen(p_location.file_name()),
                p_location.function_name(),
                std::strlen(p_location.function_name()),
                p_name,
                std::strlen(p_name),
                static_cast<VkCommandBuffer>(p_cmd),
                true);
        }
#endif
    }
}
