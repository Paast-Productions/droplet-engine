/**
 * @file Device.cpp
 * @brief Device implementation: GPU selection, the logical device and its graphics/present, compute and
 *        transfer queues.
 */
#include "Graphics/Vulkan/Abstraction/Device.hpp"

#include <algorithm>
#include <bit>
#include <cstring>
#include <print>
#include <stdexcept>
#include <string>

#include "Graphics/Vulkan/Abstraction/Instance.hpp"
#include "Graphics/Vulkan/Abstraction/Surface.hpp"

namespace
{
    using namespace Droplet::Graphics::Vulkan;
    /**
     * @brief The first queue family of `candidate` that supports graphics, transfer and compute and can present to `surface`.
     * @param p_candidate GPU to look at
     * @param p_surface   surface the family must be able to present to
     * @return the family index, or vk::QueueFamilyIgnored if there is none
     */
    std::uint32_t FindGraphicsPresentQueueFamily(
        const vk::raii::PhysicalDevice& p_candidate,
        const vk::raii::SurfaceKHR& p_surface)
    {
        const std::vector<vk::QueueFamilyProperties> queueFamilies { p_candidate.getQueueFamilyProperties() };
        
        for (std::uint32_t familyIndex = 0; familyIndex < queueFamilies.size(); ++familyIndex)
        {
            if (queueFamilies[familyIndex].queueFlags & vk::QueueFlagBits::eGraphics
                && p_candidate.getSurfaceSupportKHR(familyIndex, *p_surface))
            {
                return familyIndex;
            }
        }
        
        return vk::QueueFamilyIgnored;
    }

    /**
     * @brief The family of `physicalDevice` that has all of `required`, none of `excluded` and the fewest other
     *        capabilities (the most specialised one); the first one wins a tie.
     * @return the family index, or vk::QueueFamilyIgnored if there is none
     */
    std::uint32_t FindDedicatedQueueFamily(
        const vk::raii::PhysicalDevice& p_physicalDevice,
        const vk::QueueFlags p_required,
        const vk::QueueFlags p_excluded)
    {
        const std::vector<vk::QueueFamilyProperties> queueFamilies { p_physicalDevice.getQueueFamilyProperties()};
        
        std::uint32_t bestFamily = vk::QueueFamilyIgnored;
        int bestCapabilityCount = 0;
        
        for (std::uint32_t familyIndex = 0; familyIndex < queueFamilies.size(); ++familyIndex)
        {
            const vk::QueueFlags capabilities = queueFamilies[familyIndex].queueFlags;
            if (queueFamilies[familyIndex].queueCount == 0 
                || (capabilities & p_required) != p_required
                || (capabilities & p_excluded))
            {
                continue;
            }

            const int capabilityCount = std::popcount(static_cast<std::uint32_t>(capabilities));
            if (bestFamily == vk::QueueFamilyIgnored || capabilityCount < bestCapabilityCount)
            {
                bestFamily = familyIndex;
                bestCapabilityCount = capabilityCount;
            }
        }
        
        return bestFamily;
    }

    /// @brief "family N", or "none (graphics queue)" for vk::QueueFamilyIgnored.
    std::string DescribeQueueFamily(const std::uint32_t p_familyIndex)
    {
        return p_familyIndex == vk::QueueFamilyIgnored
                   ? std::string("none (graphics queue)")
                   : "family " + std::to_string(p_familyIndex);
    }

    /**
     * @brief True if `name` is among a GPU's device extensions
     * @param p_availableExtensions the GPU's extensions (enumerateDeviceExtensionProperties)
     * @param p_name the extension's name
     */
    bool HasExtension(const std::vector<vk::ExtensionProperties>& p_availableExtensions, const char* p_name)
    {
        return std::ranges::any_of(
            p_availableExtensions,
            [p_name](const vk::ExtensionProperties& p_extension)
            {
                return std::strcmp(p_extension.extensionName, p_name) == 0;
            });
    }

    /**
     * @brief True if `candidate` meets everything listed in Device's class description.
     * @param p_candidate GPU to check
     * @param p_surface   surface a queue family must be able to present to
     * @param p_config    required extensions and API version
     */
    bool IsDeviceSuitable(
        const vk::raii::PhysicalDevice& p_candidate,
        const vk::raii::SurfaceKHR& p_surface,
        const DeviceConfig& p_config)
    {
        const vk::PhysicalDeviceProperties properties { p_candidate.getProperties() };
        std::println("Checking GPU: {}", properties.deviceName.data());
        
        // Check API version
        if (properties.apiVersion < p_config.minimumApiVersion)
        {
            return false;
        }
        
        // Find suitable queue family
        if (FindGraphicsPresentQueueFamily(p_candidate, p_surface) == vk::QueueFamilyIgnored)
        {
            return false;
        }
        
        // Check required extensions
        const auto availableDeviceExtensions = p_candidate.enumerateDeviceExtensionProperties();
        if (!std::ranges::all_of(
                p_config.requiredDeviceExtensions,
                [&availableDeviceExtensions](const char* p_requiredExtensions)
                {
                    return HasExtension(availableDeviceExtensions, p_requiredExtensions);
                })
            )
        {
            return false;
        }
        
        // Check available features
        const auto features 
        {
            p_candidate.getFeatures2<
                vk::PhysicalDeviceFeatures2,
                vk::PhysicalDeviceVulkan11Features,
                vk::PhysicalDeviceVulkan12Features,
                vk::PhysicalDeviceVulkan13Features,
                vk::PhysicalDeviceVulkan14Features,
                vk::PhysicalDeviceExtendedDynamicStateFeaturesEXT>()
        };

        // the texture array (set 2): an unsized array, entries left unwritten, grown by allocating a larger count
        const vk::PhysicalDeviceVulkan12Features& vulkan12 { features.get<vk::PhysicalDeviceVulkan12Features>() };
        
        const bool supportsTextureArray 
        {
            vulkan12.runtimeDescriptorArray && vulkan12.descriptorBindingPartiallyBound && vulkan12.descriptorBindingVariableDescriptorCount
        };
        
        const bool supportsBindless 
        {
            vulkan12.descriptorBindingSampledImageUpdateAfterBind && vulkan12.descriptorBindingUpdateUnusedWhilePending
        };

        if (!features.get<vk::PhysicalDeviceVulkan11Features>().shaderDrawParameters
            && supportsTextureArray && (!Droplet::Graphics::Vulkan::USE_BINDLESS || supportsBindless)
            && features.get<vk::PhysicalDeviceVulkan12Features>().timelineSemaphore
            && features.get<vk::PhysicalDeviceVulkan13Features>().dynamicRendering
            && features.get<vk::PhysicalDeviceVulkan13Features>().synchronization2
            && features.get<vk::PhysicalDeviceVulkan14Features>().bresenhamLines
            && features.get<vk::PhysicalDeviceExtendedDynamicStateFeaturesEXT>().extendedDynamicState)
        {
            return false;
        }

        // returns true if all criteria are supported
        return true;
    }

    /**
     * @brief How much a GPU of `deviceType` is preferred: Discrete (val: 4) > Integrated (val: 3) > Virtual (val: 2) > CPU (val: 1) > other (val: 0).
     * @return a higher value for a more preferred type
     */
    int DeviceTypeRank(const vk::PhysicalDeviceType p_deviceType)
    {
        switch (p_deviceType)
        {
            case vk::PhysicalDeviceType::eDiscreteGpu: return 4;
            case vk::PhysicalDeviceType::eIntegratedGpu: return 3;
            case vk::PhysicalDeviceType::eVirtualGpu: return 2;
            case vk::PhysicalDeviceType::eCpu: return 1;
                
            case vk::PhysicalDeviceType::eOther:
                [[fallthrough]];
            default:
                return 0;
        }
    }
}

namespace Droplet::Graphics::Vulkan
{
    Device::Device(
        const Instance& p_instance,
        const Surface& p_surface,
        const DeviceConfig& p_config)
    {
        SelectPhysicalDevice(p_instance, p_surface.Get(), p_config);
        CreateLogicalDevice(p_surface.Get(), p_config);
    }

    void Device::SelectPhysicalDevice(
        const Instance& p_instance,
        const vk::raii::SurfaceKHR& p_surface,
        const DeviceConfig& p_config)
    {
        std::vector<vk::raii::PhysicalDevice> physicalDevices { p_instance.Get().enumeratePhysicalDevices() };

        // keep the best-ranked suitable GPU; on a tie the one enumerated first stays
        vk::raii::PhysicalDevice* bestDevice { nullptr };
        int bestRank = -1;
        for (vk::raii::PhysicalDevice& candidate : physicalDevices)
        {
            if (!IsDeviceSuitable(candidate, p_surface, p_config))
            {
                continue;
            }

            const int candidateRank { DeviceTypeRank(candidate.getProperties().deviceType) };
            if (candidateRank > bestRank)
            {
                bestDevice = &candidate;
                bestRank = candidateRank;
            }
        }

        if (bestDevice == nullptr)
        {
            throw std::runtime_error("Failed to find a GPU with the required features.");
        }

        m_physicalDevice = std::move(*bestDevice);
        std::println("Selected GPU: {}", m_physicalDevice.getProperties().deviceName.data());
    }

    void Device::CreateLogicalDevice(const vk::raii::SurfaceKHR& p_surface, const DeviceConfig& p_config)
    {
        // IsDeviceSuitable has checked that there is one
        m_graphicsPresentQueueFamily = { FindGraphicsPresentQueueFamily(m_physicalDevice, p_surface) };
        if (m_graphicsPresentQueueFamily == vk::QueueFamilyIgnored)
        {
            throw std::logic_error("Device: the selected GPU has no graphics/present queue family");
        }

        // anisotropic filtering is optional: enabled if the GPU has it and set to the higher value
        const std::uint32_t hasSamplerAnisotropy { m_physicalDevice.getFeatures().samplerAnisotropy };
        
        m_maxSamplerAnisotropy = hasSamplerAnisotropy
                                     ? m_physicalDevice.getProperties().limits.maxSamplerAnisotropy
                                     : 1.0f;

        // wide lines are optional too (debug drawing uses them)
        const std::uint32_t hasWideLines { m_physicalDevice.getFeatures().wideLines };
        m_maxLineWidth = hasWideLines ? m_physicalDevice.getProperties().limits.lineWidthRange[1] : 1.0f;

        // geometry and tessellation stages are optional too: particles need the geometry stage
        m_hasGeometryShader = { m_physicalDevice.getFeatures().geometryShader };
        m_hasTessellationShader = { m_physicalDevice.getFeatures().tessellationShader };

        // features to enable, checked by IsDeviceSuitable
        const vk::StructureChain<
            vk::PhysicalDeviceFeatures2,
            vk::PhysicalDeviceVulkan11Features,
            vk::PhysicalDeviceVulkan12Features,
            vk::PhysicalDeviceVulkan13Features,
            vk::PhysicalDeviceVulkan14Features,
            vk::PhysicalDeviceExtendedDynamicStateFeaturesEXT> featureChain
            {
                // Features2
                { 
                    .features = 
                    {
                        .geometryShader = m_hasGeometryShader,
                        .tessellationShader = m_hasTessellationShader,
                        .wideLines = hasWideLines,
                        .samplerAnisotropy = hasSamplerAnisotropy,
                    }
                },
            
                // vk::PhysicalDeviceVulkan11Features
                { 
                    .shaderDrawParameters = vk::True
                }, 
            
                // vk::PhysicalDeviceVulkan12Features
                { 
                    .descriptorBindingSampledImageUpdateAfterBind = Droplet::Graphics::Vulkan::USE_BINDLESS ? vk::True : vk::False,
                    .descriptorBindingUpdateUnusedWhilePending = Droplet::Graphics::Vulkan::USE_BINDLESS ? vk::True : vk::False,
                    .descriptorBindingPartiallyBound = vk::True,
                    .descriptorBindingVariableDescriptorCount = vk::True,
                    .runtimeDescriptorArray = vk::True,
                    .timelineSemaphore = vk::True
                }, 
            
                // vk::PhysicalDeviceVulkan13Features
                { 
                    .synchronization2 = vk::True,
                    .dynamicRendering = vk::True
                }, 
                
                // vk::PhysicalDeviceVulkan14Features
                {
                    .bresenhamLines = vk::True // Vulkan 1.4 spec guarantees at least bresenham
                },
            
                // vk::PhysicalDeviceExtendedDynamicStateFeaturesEXT
                { 
                    .extendedDynamicState = vk::True
                } 
            };

        // A compute family that cannot draw and a transfer-only family, where the GPU has them: work submitted there
        // runs next to the graphics queue's. Video families are left alone. Without one, that work goes to the
        // graphics queue (FrameSubmitter).
        const std::uint32_t computeQueueFamily 
        {
            FindDedicatedQueueFamily(
                m_physicalDevice,
                vk::QueueFlagBits::eCompute,
                vk::QueueFlagBits::eGraphics)
        };
        
        const std::uint32_t transferQueueFamily 
        {
            FindDedicatedQueueFamily(
                m_physicalDevice,
                vk::QueueFlagBits::eTransfer,
                vk::QueueFlagBits::eGraphics | vk::QueueFlagBits::eCompute
                | vk::QueueFlagBits::eVideoDecodeKHR | vk::QueueFlagBits::eVideoEncodeKHR)
        };

        // one queue in each family
        constexpr float queuePriority = 1.0f;
        std::vector<vk::DeviceQueueCreateInfo> queueCreateInfos {};
        for (const std::uint32_t queueFamily : { m_graphicsPresentQueueFamily, computeQueueFamily, transferQueueFamily })
        {
            if (queueFamily == vk::QueueFamilyIgnored)
            {
                continue;
            }
            
            queueCreateInfos.push_back(
        {
                .queueFamilyIndex = queueFamily,
                .queueCount = 1,
                .pQueuePriorities = &queuePriority
            });
        }
        
        // == Extensions ==
        // Look for calibrated timestamps for the sake of profiling timings
        std::vector<const char*> extensions { p_config.requiredDeviceExtensions };
        m_calibratedTimestamps = 
        {
            HasExtension(m_physicalDevice.enumerateDeviceExtensionProperties(),
                          VK_EXT_CALIBRATED_TIMESTAMPS_EXTENSION_NAME)
        };
        
        if (m_calibratedTimestamps)
        {
            extensions.push_back(VK_EXT_CALIBRATED_TIMESTAMPS_EXTENSION_NAME);
        }
        

        const vk::DeviceCreateInfo deviceCreateInfo
        {
            .pNext = &featureChain.get<vk::PhysicalDeviceFeatures2>(),
            .queueCreateInfoCount = static_cast<std::uint32_t>(queueCreateInfos.size()),
            .pQueueCreateInfos = queueCreateInfos.data(),
            .enabledExtensionCount = static_cast<std::uint32_t>(extensions.size()),
            .ppEnabledExtensionNames = extensions.data(),
        };

        m_device = vk::raii::Device { m_physicalDevice, deviceCreateInfo };

        // retrieve the first queue of each family
        m_graphicsQueue = vk::raii::Queue(m_device, m_graphicsPresentQueueFamily, 0);
        if (computeQueueFamily != vk::QueueFamilyIgnored)
        {
            m_computeQueue = vk::raii::Queue(m_device, computeQueueFamily, 0);
        }
        
        if (transferQueueFamily != vk::QueueFamilyIgnored)
        {
            m_transferQueue = vk::raii::Queue(m_device, transferQueueFamily, 0);
        }
        
        // DISCUSSION: Should this be a lambda?
        const auto setQueueInfo = [this](const QueueKind p_kind, const vk::raii::Queue& p_queue, const std::uint32_t p_family)
        {
            if (p_family == vk::QueueFamilyIgnored)
            {
                return;
            }
            
            m_queueInfo.queues[ToIndex(p_kind)] = *p_queue;
            m_queueInfo.familyIndices[ToIndex(p_kind)] = p_family;
            m_queueInfo.counts[ToIndex(p_kind)] = 1;
        };
        
        setQueueInfo(QueueKind::Graphics, m_graphicsQueue, m_graphicsPresentQueueFamily);
        setQueueInfo(QueueKind::Compute, m_computeQueue, computeQueueFamily);
        setQueueInfo(QueueKind::Transfer, m_transferQueue, transferQueueFamily);
        m_queueInfo.timestampValidBits = 
        {
            m_physicalDevice.getQueueFamilyProperties()[m_graphicsPresentQueueFamily].timestampValidBits 
        };

        std::println("Queues: graphics family {}, compute {}, transfer {}",
                     m_graphicsPresentQueueFamily,
                     DescribeQueueFamily(computeQueueFamily),
                     DescribeQueueFamily(transferQueueFamily));
    }

    const vk::raii::Queue* Device::FindQueue(const QueueKind p_kind) const noexcept
    {
        switch (p_kind)
        {
            case QueueKind::Graphics: return &m_graphicsQueue;
            case QueueKind::Compute: return m_queueInfo.Has(p_kind) ? &m_computeQueue : nullptr;
            case QueueKind::Transfer: return m_queueInfo.Has(p_kind) ? &m_transferQueue : nullptr;
            case QueueKind::Count: break;
        }
        return nullptr;
    }
}
