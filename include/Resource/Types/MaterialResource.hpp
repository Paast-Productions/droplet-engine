#pragma once

#include "resource/GuidUtils.hpp"
#include "resource/IStaticResource.hpp"

#include <json/json.hpp>

#include <map>
#include <string>

namespace Droplet
{
    namespace MaterialSettings
    {
        inline constexpr char C_PIPELINE[] = "pipeline";
        inline constexpr char C_VERTEX_SHADER[] = "vertex";
        inline constexpr char C_TESS_CONTROL_SHADER[] = "tessControl";
        inline constexpr char C_TESS_EVALUATION_SHADER[] = "tessEvaluation";
        inline constexpr char C_GEOMETRY_SHADER[] = "geometry";
        inline constexpr char C_FRAGMENT_SHADER[] = "fragment";
        inline constexpr char C_RESOURCES[] = "resources";
        inline constexpr char C_RESOURCE_GUID[] = "guid";
        inline constexpr char C_RESOURCE_TYPE[] = "type";
        inline constexpr char C_PARAMETERS[] = "parameters";
    }

    /// @brief A material's pipeline shaders and values stored in its .meta load settings.
    class MaterialResource : public IStaticResource
    {
    public:
        struct ShaderStages
        {
            GUID vertex = C_INVALID_GUID;
            GUID tessControl = C_INVALID_GUID;
            GUID tessEvaluation = C_INVALID_GUID;
            GUID geometry = C_INVALID_GUID;
            GUID fragment = C_INVALID_GUID;
        };

        struct ResourceBinding
        {
            StaticResourceType type = StaticResourceType::Texture2D;
            GUID guid = C_INVALID_GUID;
        };

        using ResourceBindings = std::map<std::string, ResourceBinding>;

        MaterialResource() = default;
        explicit MaterialResource(const nlohmann::json &p_loadSettings);

        [[nodiscard]] static std::unique_ptr<MaterialResource> CreateFallback();
        [[nodiscard]] const ShaderStages &GetShaders() const { return m_shaders; }
        [[nodiscard]] const ResourceBindings &GetResources() const { return m_resources; }
        [[nodiscard]] const nlohmann::json &GetParameters() const { return m_parameters; }

        /// @brief Returns the first assigned 2D texture GUID for the renderer's current single-texture interface.
        [[nodiscard]] GUID GetPrimaryTextureGUID() const;

    private:
        ShaderStages m_shaders;
        ResourceBindings m_resources;
        nlohmann::json m_parameters = nlohmann::json::object();
    };
}
