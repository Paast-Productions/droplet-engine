/**
 * @file Semaphore.cpp
 * @brief Vulkan::Semaphore implementation.
 */
#include "Graphics/Vulkan/Abstraction/Semaphore.hpp"

#include <stdexcept>
#include <string>

#include "Graphics/Vulkan/Core/VulkanUtils.hpp"

namespace Droplet::Graphics::Vulkan
{
    Semaphore::Semaphore(const vk::raii::Device& p_device, const Type p_type, const TimelineValue p_initialValue)
        : m_device(&p_device),
          m_type(p_type),
          m_issued(p_initialValue)
    {
        const vk::SemaphoreTypeCreateInfo typeInfo
        {
            .semaphoreType = p_type == Type::Timeline ? vk::SemaphoreType::eTimeline : vk::SemaphoreType::eBinary,
            .initialValue = p_type == Type::Timeline ? p_initialValue : 0
        };
        
        m_semaphore = vk::raii::Semaphore 
        {
            p_device, 
            vk::SemaphoreCreateInfo
            {
                .pNext = &typeInfo
            }
        };
    }

    vk::SemaphoreSubmitInfo Semaphore::SubmitInfo(const vk::PipelineStageFlags2 p_stages, const TimelineValue p_value) const
    {
        return vk::SemaphoreSubmitInfo
        {
            .semaphore = *m_semaphore,
            .value = IsTimeline() ? p_value : 0,
            .stageMask = p_stages
        };
    }

    TimelineValue Semaphore::Completed() const
    {
        RequireTimeline("Completed");
        return m_semaphore.getCounterValue();
    }

    void Semaphore::Wait(const TimelineValue p_value, const std::chrono::nanoseconds p_timeout) const
    {
        RequireTimeline("Wait");
        if (p_value == 0)
        {
            return;
        }
        
        const vk::Semaphore handle { *m_semaphore };
        const vk::SemaphoreWaitInfo waitInfo
        {
            .semaphoreCount = 1,
            .pSemaphores = &handle,
            .pValues = &p_value
        };
        
        Utils::CheckResult(
            m_device->waitSemaphores(waitInfo, p_timeout.count()), "Timeline semaphore wait failed");
    }

    TimelineValue Semaphore::Issued() const
    {
        RequireTimeline("Issued");
        return m_issued;
    }

    TimelineValue Semaphore::Reserve(const std::uint32_t p_count)
    {
        RequireTimeline("Reserve");
        const TimelineValue base { m_issued };
        m_issued += p_count;
        return base;
    }

    void Semaphore::RequireTimeline(const char* p_operation) const
    {
        if (!IsTimeline())
        {
            throw std::logic_error(
                std::format("Semaphore::{0} called on a binary semaphore", p_operation));
        }
    }
}
