#include "resource/types/MaterialResource.hpp"

namespace Droplet
{
    namespace
    {
        GUID ReadGUID(const nlohmann::json &p_object, const char *p_key)
        {
            if (!p_object.is_object() || !p_object.contains(p_key))
            {
                return C_INVALID_GUID;
            }

            const nlohmann::json &value = p_object[p_key];
            if (!value.is_number_integer() && !value.is_number_unsigned())
            {
                return C_INVALID_GUID;
            }

            return value.get<GUID>();
        }
    }

    MaterialResource::MaterialResource(const nlohmann::json &p_loadSettings)
    {
        const nlohmann::json pipeline = p_loadSettings.value(
            MaterialSettings::C_PIPELINE, nlohmann::json::object());
        m_shaders.vertex = ReadGUID(pipeline, MaterialSettings::C_VERTEX_SHADER);
        m_shaders.tessControl = ReadGUID(pipeline, MaterialSettings::C_TESS_CONTROL_SHADER);
        m_shaders.tessEvaluation = ReadGUID(pipeline, MaterialSettings::C_TESS_EVALUATION_SHADER);
        m_shaders.geometry = ReadGUID(pipeline, MaterialSettings::C_GEOMETRY_SHADER);
        m_shaders.fragment = ReadGUID(pipeline, MaterialSettings::C_FRAGMENT_SHADER);

        const nlohmann::json resources = p_loadSettings.value(
            MaterialSettings::C_RESOURCES, nlohmann::json::object());
        if (resources.is_object())
        {
            for (auto it = resources.begin(); it != resources.end(); ++it)
            {
                if (it.value().is_object())
                {
                    const GUID guid = ReadGUID(it.value(), MaterialSettings::C_RESOURCE_GUID);
                    StaticResourceType type = StaticResourceType::Texture2D;
                    if (it.value().contains(MaterialSettings::C_RESOURCE_TYPE) &&
                        (it.value()[MaterialSettings::C_RESOURCE_TYPE].is_number_integer() ||
                         it.value()[MaterialSettings::C_RESOURCE_TYPE].is_number_unsigned()))
                    {
                        type = static_cast<StaticResourceType>(
                            it.value()[MaterialSettings::C_RESOURCE_TYPE].get<std::uint8_t>());
                    }
                    m_resources.emplace(it.key(), ResourceBinding{type, guid});
                }
                else if (it.value().is_number_integer() || it.value().is_number_unsigned())
                {
                    m_resources.emplace(it.key(), ResourceBinding{
                        StaticResourceType::Texture2D,
                        it.value().get<GUID>()
                    });
                }
            }
        }

        const nlohmann::json parameters = p_loadSettings.value(
            MaterialSettings::C_PARAMETERS, nlohmann::json::object());
        if (parameters.is_object())
        {
            m_parameters = parameters;
        }
    }

    std::unique_ptr<MaterialResource> MaterialResource::CreateFallback()
    {
        return std::make_unique<MaterialResource>();
    }

    GUID MaterialResource::GetPrimaryTextureGUID() const
    {
        for (const auto &[name, binding] : m_resources)
        {
            static_cast<void>(name);
            if (binding.type == StaticResourceType::Texture2D && binding.guid != C_INVALID_GUID)
            {
                return binding.guid;
            }
        }
        return C_INVALID_GUID;
    }
}
