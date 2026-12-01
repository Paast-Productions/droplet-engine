#pragma once

#include <cstdint>
#include <vector>

#include <vulkan/vulkan_raii.hpp>

namespace Droplet::Graphics::Vulkan
{
    /// Vulkan::Instance creation config struct
    struct InstanceConfig
    {
#ifdef NDEBUG
        static constexpr bool DEFAULT_ENABLE_VALIDATION{false}; ///< release builds (NDEBUG) run w/o validation
#else
        static constexpr bool DEFAULT_ENABLE_VALIDATION{true}; ///< debug builds want validation
#endif

        std::vector<const char*> validationLayers{"VK_LAYER_KHRONOS_validation"}; ///< validation layers are enabled based on enableValidation
        std::vector<const char*> platformExtensions{};
        bool enableValidation = DEFAULT_ENABLE_VALIDATION; ///< sets validationLayers on Instance creation
        std::uint32_t minimumApiVersion{vk::ApiVersion14}; ///< lowest acceptable API version
        std::uint32_t apiVersion{vk::ApiVersion14}; ///< target api version
#ifdef _EDITOR
        const char* appName{"Editor"};  ///< name of the application as visible to vulkan
#elifdef _GAME
        const char* appName{"Game"}
#endif
        const char* engineName{"Droplet Engine"}; ///< name of the engine as visible to vulkan
    };

    /// Vulkan instance abstraction + debug messenger when validation is enabled
    class Instance
    {
    public:
        // HACK: Default constructor should be deleted
        Instance() = default;
        Instance(std::nullptr_t) {}
        
        explicit Instance(const InstanceConfig& p_config);
        ~Instance() = default;

        // immutable
        Instance(const Instance&) = delete;
        Instance& operator=(const Instance&) = delete;
        Instance(Instance&&) = delete;
        Instance& operator=(Instance&&) = delete;

        /// const reference to internal vk::raii::instance
        [[nodiscard]] const vk::raii::Instance& Get() const { return m_instance; }
        /// returns true if validation was enabled on instance creation
        [[nodiscard]] bool ValidationEnabled() const noexcept { return m_validationEnabled; }

    private:
        /**
         * Creates m_instance
         * @param p_config valid config
         * @throws std::runtime_error see constructor
         */
        void CreateInstance(const InstanceConfig& p_config);

        /// Sets up the debug messenger to report on validation layers
        void SetupDebugMessenger();

    private:
        // dependency order top to bottom
        // DISCUSSION: Should this be IFDEF'd?
        bool m_validationEnabled{false}; ///< whether to use validation layers
        
        vk::raii::Context m_context; ///< stored context
        vk::raii::Instance m_instance{nullptr}; ///< stored instance
        vk::raii::DebugUtilsMessengerEXT m_debugMessenger{nullptr}; ///< debug messenger instance
    };
}
