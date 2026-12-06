#pragma once

#include "resource/IStaticResource.hpp"
#include "resource/GuidUtils.hpp"

#include <glm/vec4.hpp>

#include <memory>

namespace Droplet
{
    /// @brief Class for material resources.
    class MaterialResource : public IStaticResource
    {
    public:
        struct Properties
        {
            GUID textureGUID = C_INVALID_GUID;
            GUID vsGUID = C_INVALID_GUID;
            GUID tcsGUID = C_INVALID_GUID;
            GUID tesGUID = C_INVALID_GUID;
            GUID gsGUID = C_INVALID_GUID;
            GUID fsGUID = C_INVALID_GUID;
            glm::vec4 color{1.0f};
            float effectStrength{0.0f};

            bool operator==(const Properties &) const = default;
        };

        MaterialResource() = default;
        explicit MaterialResource(Properties p_properties) : m_properties(p_properties) {}

        /// @brief Creates an empty fallback material.
        [[nodiscard]] static std::unique_ptr<MaterialResource> CreateFallback()
        {
            return std::make_unique<MaterialResource>();
        }

        [[nodiscard]] const Properties &GetProperties() const { return m_properties; }
        void SetProperties(Properties p_properties) { m_properties = p_properties; }

    private:
        Properties m_properties{};
    };
}