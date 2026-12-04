#include "resource/meta/MetaUtils.hpp"
#include "resource/meta/MetaData.hpp"
#include "resource/types/MaterialResource.hpp"
#include "resource/types/ShaderResource.hpp"

#include <fstream>
#include <type_traits>

#include "Core/StringUtils.hpp"
#include <tracy/public/tracy/Tracy.hpp>

using json = nlohmann::json;

namespace Droplet::MetaUtils
{
    bool Read(const std::filesystem::path &p_metaFilePath, std::vector<MetaEntry> &p_metaData)
    {
        ZoneScoped;

        std::ifstream file(p_metaFilePath);
        if (!file.is_open())
        {
            // TODO: (LOGGING) Log file open error
            return false;
        }

        try
        {
            json j;
            file >> j;
            p_metaData.clear();
            
            if (j.contains("resources") && j["resources"].is_array())
            {
                for (const auto& entry : j["resources"])
                {
                    MetaEntry resourceData;
                    resourceData.guid = entry.value("guid", C_INVALID_GUID);
                    resourceData.type = static_cast<StaticResourceType>(entry.value("type", static_cast<uint8_t>(StaticResourceType::None)));
                    resourceData.sourceName = entry.value("sourceName", "");
                    resourceData.displayName = entry.value("displayName", "");
                    resourceData.loadFlags = static_cast<ResourceLoadFlag>(entry.value("loadFlags", static_cast<uint8_t>(ResourceLoadFlag::LoadCPU)));
                    resourceData.loadSettings = entry.value("loadSettings", json::object());
                    
                    p_metaData.push_back(resourceData);
                }
            }
        }
        catch (const std::exception&)
        {
            // TODO: (LOGGING) Log exception
            return false;
        }

        return true;
    }

    bool Write(const std::filesystem::path &p_metaFilePath, const std::vector<MetaEntry> &p_metaData)
    {
        ZoneScoped;

        std::ofstream file(p_metaFilePath);
        if (!file.is_open())
        {
            // TODO: (LOGGING) Log file open error
            return false;
        }
        
        json root;
        json resourcesArray = json::array();
        
        for (const auto& resourceData : p_metaData)
        {
            json j;
            
            j["guid"] = resourceData.guid;
            j["type"] = static_cast<uint8_t>(resourceData.type);
            j["sourceName"] = resourceData.sourceName;
            j["displayName"] = resourceData.displayName;
            j["loadFlags"] = static_cast<uint8_t>(resourceData.loadFlags);
            j["loadSettings"] = resourceData.loadSettings;
            
            resourcesArray.push_back(j);
        }
        
        root["resources"] = resourcesArray;
        
        file << root.dump(4);
        return true;
    }

    ShaderResource::ShaderType EvaluateShaderTypeFromPath(const std::filesystem::path &p_shaderPath)
    {
		// Assumed name convention: "type_name.ext" "name.type.ext"

        std::string shaderFileNameNoExt = p_shaderPath.filename().replace_extension().generic_string();
        StringUtils::ToLowerInPlace(shaderFileNameNoExt);
        
        if (shaderFileNameNoExt.starts_with("vs_") || shaderFileNameNoExt.ends_with(".vs"))
        {
            return ShaderResource::ShaderType::Vertex;
        }
        if (shaderFileNameNoExt.starts_with("fs_") || shaderFileNameNoExt.ends_with(".fs"))
        {
            return ShaderResource::ShaderType::Fragment;
        }
        if (shaderFileNameNoExt.starts_with("gs_") || shaderFileNameNoExt.ends_with(".gs"))
        {
            return ShaderResource::ShaderType::Geometry;
        }
        if (shaderFileNameNoExt.starts_with("cs_") || shaderFileNameNoExt.ends_with(".cs"))
        {
            return ShaderResource::ShaderType::Compute;
        }
        if (shaderFileNameNoExt.starts_with("tcs_") || shaderFileNameNoExt.ends_with(".tcs"))
        {
            return ShaderResource::ShaderType::TessellationControl;
        }
        if (shaderFileNameNoExt.starts_with("tes_") || shaderFileNameNoExt.ends_with(".tes"))
        {
            return ShaderResource::ShaderType::TessellationEvaluation;
        }
        if (shaderFileNameNoExt.starts_with("ms_") || shaderFileNameNoExt.ends_with(".ms"))
        {
            return ShaderResource::ShaderType::Mesh;
        }
        if (shaderFileNameNoExt.starts_with("ts_") || shaderFileNameNoExt.ends_with(".ts"))
        {
            return ShaderResource::ShaderType::Task;
        }

        return MetaLoadSettings::C_SHADER_TYPE.defaultValue;
    }

    namespace
    {
        /// @brief The JSON form of a setting value. Enums are stored as their index.
        template<typename T>
        nlohmann::json ToSettingJson(const T &p_value)
        {
            if constexpr (std::is_enum_v<T>)
            {
                return static_cast<int>(p_value);
            }
            else
            {
                return p_value;
            }
        }

        template<typename T>
        void AddDefaultSetting(nlohmann::json &p_settings, const MetaLoadSettings::Setting<T> &p_setting)
        {
            p_settings[p_setting.key] = ToSettingJson(p_setting.defaultValue);
        }

        template<typename T>
        MetaLoadSettings::Descriptor MakeDescriptor(const MetaLoadSettings::Setting<T> &p_setting, MetaLoadSettings::Type p_type,
            float p_minVal = 0.0f, float p_maxVal = 0.0f, std::vector<std::string> p_enumOptions = {})
        {
            return {
                p_setting.key,
                p_setting.displayName,
                p_type,
                p_minVal,
                p_maxVal,
                std::move(p_enumOptions),
                ToSettingJson(p_setting.defaultValue)
            };
        }
    }

    MetaEntry GenerateDefaultMetaEntry(StaticResourceType p_type, const std::string &p_name, const std::string &p_relAssetPath, const json &p_explicitLoadSettings)
    {
        MetaEntry entry;
        entry.guid = GuidUtils::Generate();
        entry.type = p_type;
        entry.sourceName = p_name;
        entry.displayName = p_name;
        entry.relAssetPath = p_relAssetPath;
        
        // Set type-specific flags
        switch (p_type)
        {
        case StaticResourceType::Texture2D:
        case StaticResourceType::Texture3D:
            entry.loadFlags = ResourceLoadFlag::LoadBoth;
            AddDefaultSetting(entry.loadSettings, MetaLoadSettings::C_GENERATE_MIPMAPS);
            AddDefaultSetting(entry.loadSettings, MetaLoadSettings::C_TEXTURE_FILTER);
            AddDefaultSetting(entry.loadSettings, MetaLoadSettings::C_TEXTURE_MIP_FILTER);
            AddDefaultSetting(entry.loadSettings, MetaLoadSettings::C_TEXTURE_WRAP_U);
            AddDefaultSetting(entry.loadSettings, MetaLoadSettings::C_TEXTURE_WRAP_V);
            AddDefaultSetting(entry.loadSettings, MetaLoadSettings::C_TEXTURE_MAX_ANISOTROPY);
            AddDefaultSetting(entry.loadSettings, MetaLoadSettings::C_TEXTURE_MIP_LOD_BIAS);
            break;
        case StaticResourceType::Mesh:
        case StaticResourceType::SkinnedMesh:
            entry.loadFlags = ResourceLoadFlag::LoadBoth;
            entry.loadSettings[MetaLoadSettings::C_GENERATE_NORMALS.key] = MetaLoadSettings::C_GENERATE_NORMALS.defaultValue;
            entry.loadSettings[MetaLoadSettings::C_JOIN_IDENTICAL_VERTICES.key] = MetaLoadSettings::C_JOIN_IDENTICAL_VERTICES.defaultValue;
            entry.loadSettings[MetaLoadSettings::C_TRIANGULATE.key] = MetaLoadSettings::C_TRIANGULATE.defaultValue;
            break;
        case StaticResourceType::Animation:
            entry.loadFlags = ResourceLoadFlag::LoadCPU;
            break;
        case StaticResourceType::Shader:
            entry.loadFlags = ResourceLoadFlag::LoadBoth;
            entry.loadSettings[MetaLoadSettings::C_SHADER_TYPE.key] = EvaluateShaderTypeFromPath(p_relAssetPath);
            break;
        case StaticResourceType::Material:
            entry.loadFlags = ResourceLoadFlag::LoadCPU;
            entry.loadSettings[MaterialSettings::C_PIPELINE] = {
                {MaterialSettings::C_VERTEX_SHADER, C_INVALID_GUID},
                {MaterialSettings::C_TESS_CONTROL_SHADER, C_INVALID_GUID},
                {MaterialSettings::C_TESS_EVALUATION_SHADER, C_INVALID_GUID},
                {MaterialSettings::C_GEOMETRY_SHADER, C_INVALID_GUID},
                {MaterialSettings::C_FRAGMENT_SHADER, C_INVALID_GUID}
            };
            entry.loadSettings[MaterialSettings::C_RESOURCES] = json::object();
            entry.loadSettings[MaterialSettings::C_PARAMETERS] = json::object();
            break;
        case StaticResourceType::Sound:
            entry.loadSettings[MetaLoadSettings::C_SOUND_TYPE.key] = MetaLoadSettings::C_SOUND_TYPE.defaultValue;
        default: 
            break;
        }
        
        entry.loadSettings.update(p_explicitLoadSettings);
        return entry;
    }

    std::vector<MetaLoadSettings::Descriptor> GetSettingsSchema(StaticResourceType p_type)
    {
        using Type = MetaLoadSettings::Type;

        switch (p_type)
        {
        case StaticResourceType::Texture2D:
        case StaticResourceType::Texture3D:
            return {
                MakeDescriptor(MetaLoadSettings::C_GENERATE_MIPMAPS, Type::Bool),
                MakeDescriptor(MetaLoadSettings::C_TEXTURE_FILTER, Type::Enum, 0.0f, 0.0f,
                    {"Linear", "Nearest"}),
                MakeDescriptor(MetaLoadSettings::C_TEXTURE_MIP_FILTER, Type::Enum, 0.0f, 0.0f,
                    {"Linear", "Nearest"}),
                MakeDescriptor(MetaLoadSettings::C_TEXTURE_WRAP_U, Type::Enum, 0.0f, 0.0f,
                    {"Repeat", "Mirrored Repeat", "Clamp to Edge", "Clamp to Border"}),
                MakeDescriptor(MetaLoadSettings::C_TEXTURE_WRAP_V, Type::Enum, 0.0f, 0.0f,
                    {"Repeat", "Mirrored Repeat", "Clamp to Edge", "Clamp to Border"}),
                MakeDescriptor(MetaLoadSettings::C_TEXTURE_MAX_ANISOTROPY, Type::Float, 1.0f, 16.0f),
                MakeDescriptor(MetaLoadSettings::C_TEXTURE_MIP_LOD_BIAS, Type::Float, -4.0f, 4.0f)
            };
        case StaticResourceType::Mesh:
        case StaticResourceType::SkinnedMesh:
            return {
                MakeDescriptor(MetaLoadSettings::C_GENERATE_NORMALS, Type::Bool),
                MakeDescriptor(MetaLoadSettings::C_JOIN_IDENTICAL_VERTICES, Type::Bool),
                MakeDescriptor(MetaLoadSettings::C_TRIANGULATE, Type::Bool)
            };
        case StaticResourceType::Animation:
            return {};
        case StaticResourceType::Shader:
            return {
                MakeDescriptor(MetaLoadSettings::C_SHADER_TYPE, Type::Enum, 0.0f, 0.0f,
                    {"Vertex", "Fragment", "Geometry", "Compute", "TesselationControl", "TesselationEvaluation", "Mesh", "Task"})
            };
        case StaticResourceType::Material:
            return {};
        case StaticResourceType::Sound:
            return {
                MakeDescriptor(MetaLoadSettings::C_SOUND_TYPE, Type::Enum, 0.0f, 0.0f, {"Resident", "Streaming"})
            };

        default: 
            return {};
        }
    }
}

