#include "Graphics/Vulkan/Abstraction/Instance.hpp"

#include <algorithm>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include <string>

namespace
{
    /// @brief Prints validation warnings and errors to stderr. Never aborts the call (returns VK_FALSE).
    VKAPI_ATTR vk::Bool32 VKAPI_CALL DebugCallback(
            const vk::DebugUtilsMessageSeverityFlagBitsEXT p_severity,
            const vk::DebugUtilsMessageTypeFlagsEXT p_type,
            const vk::DebugUtilsMessengerCallbackDataEXT* p_callbackData,
            void*)
    {
        if (p_severity == vk::DebugUtilsMessageSeverityFlagBitsEXT::eWarning
            || p_severity == vk::DebugUtilsMessageSeverityFlagBitsEXT::eError)
        {
            std::println(std::cerr, "Validation layer: type {0}, msg: {1}\n", vk::to_string(p_type), p_callbackData->pMessage);
        }

        return vk::False;
    }

    /**
     * @brief The layers to enable: config.validationLayers with validation, none otherwise.
     * @param p_loaderContext loader to ask for the installed layers
     * @param p_config        layers and whether validation is enabled
     * @throws std::runtime_error if one of them is not installed
     */
    std::vector<const char*> GetRequiredLayers(
        const vk::raii::Context& p_loaderContext,
        const Droplet::Graphics::Vulkan::InstanceConfig& p_config)
    {
        std::vector<const char*> requiredLayers {};
        if (p_config.enableValidation)
        {
            requiredLayers.assign(p_config.validationLayers.begin(), p_config.validationLayers.end());
        }

        // Check if the required layers are supported by the Vulkan implementation.
        const std::vector<vk::LayerProperties> layerProperties { p_loaderContext.enumerateInstanceLayerProperties() };
        const auto unsupportedLayerIt = std::ranges::find_if(
            requiredLayers,
            [&layerProperties](const char* p_requiredLayer)
            {
                return std::ranges::none_of(
                    layerProperties,
                    [p_requiredLayer](const vk::LayerProperties& p_layerProperty)
                    {
                        return std::strcmp(p_layerProperty.layerName, p_requiredLayer) == 0;
                    });
            });

        if (unsupportedLayerIt != requiredLayers.end())
        {
            throw std::runtime_error("Required layer not supported: " + std::string(*unsupportedLayerIt));
        }

        return requiredLayers;
    }
    
    /**
    * @brief The instance extensions to enable: the platform's, plus VK_EXT_debug_utils with validation.
    * @param p_loaderContext loader to ask for the supported extensions
    * @param p_config        platform extensions and whether validation is enabled
    * @throws std::runtime_error if one of them is not supported
    */
    std::vector<const char*> GetRequiredExtensions(
        const vk::raii::Context& p_loaderContext,
        const Droplet::Graphics::Vulkan::InstanceConfig& p_config)
    {
        // the window system's extensions (surface creation), handed in by Context
        std::vector<const char*> requiredExtensions { p_config.platformExtensions };
        if (p_config.enableValidation)
        {
            requiredExtensions.push_back(vk::EXTDebugUtilsExtensionName);
        }

        // See which extensions are available
        const std::vector<vk::ExtensionProperties> availableExtensions 
        {
            p_loaderContext.enumerateInstanceExtensionProperties()
        };

        // Make sure all required are available
        for (const char* required : requiredExtensions)
        {
            const bool supported = std::ranges::any_of(
                availableExtensions,
                [required](const vk::ExtensionProperties& p_extension)
                {
                    return std::strcmp(p_extension.extensionName, required) == 0;
                });

            if (!supported)
            {
                throw std::runtime_error(
                    std::format("Required Vulkan instance extension is not supported: {0} ", required));
            }
        }

        return requiredExtensions;
    }
}


using namespace Droplet::Graphics::Vulkan;

Instance::Instance(const InstanceConfig& p_config)
      : m_validationEnabled{p_config.enableValidation}
{
    CreateInstance(p_config);
    SetupDebugMessenger();
}

    void Instance::CreateInstance(const InstanceConfig& p_config)
    {
        // Required version for dynamic rendering
        if (m_context.enumerateInstanceVersion() < p_config.minimumApiVersion)
        {
            throw std::runtime_error("Vulkan 1.4 or newer is required. Context reports older API version.");
        }

        const vk::ApplicationInfo appInfo
        {
            .pApplicationName = p_config.appName,
            .applicationVersion = VK_MAKE_VERSION(1, 0, 0),
            .pEngineName = p_config.engineName,
            .engineVersion = VK_MAKE_VERSION(1, 0, 0),
            .apiVersion = p_config.apiVersion
        };

        // No layers is valid (release builds); the platform always asks for at least VK_KHR_surface.
        const std::vector<const char*> enabledLayers { GetRequiredLayers(m_context, p_config) };
        const std::vector<const char*> enabledExtensions { GetRequiredExtensions(m_context, p_config) };

        const vk::InstanceCreateInfo createInfo
        {
            .pApplicationInfo = &appInfo,
            .enabledLayerCount = static_cast<std::uint32_t>(enabledLayers.size()),
            .ppEnabledLayerNames = enabledLayers.data(),
            .enabledExtensionCount = static_cast<std::uint32_t>(enabledExtensions.size()),
            .ppEnabledExtensionNames = enabledExtensions.data()
        };

        m_instance = { vk::raii::Instance(m_context, createInfo) };
    }

    void Instance::SetupDebugMessenger()
    {
        if (!m_validationEnabled)
        {
            return;
        }

        constexpr vk::DebugUtilsMessageSeverityFlagsEXT severityFlags 
        {
            vk::DebugUtilsMessageSeverityFlagBitsEXT::eWarning
            | vk::DebugUtilsMessageSeverityFlagBitsEXT::eError
        };
    
        constexpr vk::DebugUtilsMessageTypeFlagsEXT messageTypeFlags 
        {
            vk::DebugUtilsMessageTypeFlagBitsEXT::eGeneral
            | vk::DebugUtilsMessageTypeFlagBitsEXT::ePerformance
            | vk::DebugUtilsMessageTypeFlagBitsEXT::eValidation
        };
    
        constexpr vk::DebugUtilsMessengerCreateInfoEXT messengerCreateInfo
        {
            .messageSeverity = severityFlags,
            .messageType = messageTypeFlags,
            .pfnUserCallback = &DebugCallback
        };
    
        m_debugMessenger = m_instance.createDebugUtilsMessengerEXT(messengerCreateInfo);
    }
