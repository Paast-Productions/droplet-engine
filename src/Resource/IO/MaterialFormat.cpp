#include "resource/io/MaterialFormat.hpp"

#include <fstream>
#include <stdexcept>

namespace Droplet::IO::MaterialFormat
{
    std::unique_ptr<MaterialResource> LoadMaterial(
        const std::filesystem::path &p_assetPath,
        [[maybe_unused]] const std::string &p_sourceName,
        [[maybe_unused]] const nlohmann::json &p_loadSettings)
    {
        std::ifstream file(p_assetPath);
        if (!file.is_open())
        {
            throw std::runtime_error("Could not open material asset: " + p_assetPath.generic_string());
        }

        nlohmann::json definition;
        file >> definition;
        if (!definition.is_object())
        {
            throw std::runtime_error("Material asset must contain a JSON object.");
        }

        MaterialResource::Properties properties;
        properties.textureGUID = definition.value("textureGUID", C_INVALID_GUID);
        properties.vsGUID = definition.value("vs", C_INVALID_GUID);
        properties.tcsGUID = definition.value("tcs", C_INVALID_GUID);
        properties.tesGUID = definition.value("tes", C_INVALID_GUID);
        properties.gsGUID = definition.value("gs", C_INVALID_GUID);
        properties.fsGUID = definition.value("fs", C_INVALID_GUID);
        if (definition.contains("color"))
        {
            const auto &color = definition["color"];
            if (!color.is_array() || color.size() != 4)
            {
                throw std::runtime_error("Material color must be an array of four values.");
            }
            properties.color = glm::vec4(
                color[0].get<float>(),
                color[1].get<float>(),
                color[2].get<float>(),
                color[3].get<float>());
        }
        properties.effectStrength = definition.value("effectStrength", 0.0f);

        return std::make_unique<MaterialResource>(properties);
    }

    std::vector<std::pair<StaticResourceType, std::string>> ScanAssetResources(
        const std::filesystem::path &p_assetPath)
    {
        if (!std::filesystem::is_regular_file(p_assetPath))
        {
            throw std::runtime_error("Material asset path does not represent a file.");
        }

        return {{StaticResourceType::Material, p_assetPath.stem().string()}};
    }

    void SaveMaterial(const std::filesystem::path &p_assetPath, const MaterialResource::Properties &p_properties)
    {
        std::ofstream file(p_assetPath);
        if (!file.is_open())
        {
            throw std::runtime_error("Could not write material asset: " + p_assetPath.generic_string());
        }

        const nlohmann::json definition{
            {"textureGUID", p_properties.textureGUID},
            {"vs", p_properties.vsGUID},
            {"tcs", p_properties.tcsGUID},
            {"tes", p_properties.tesGUID},
            {"gs", p_properties.gsGUID},
            {"fs", p_properties.fsGUID},
            {"color", {
                p_properties.color.r,
                p_properties.color.g,
                p_properties.color.b,
                p_properties.color.a
            }},
            {"effectStrength", p_properties.effectStrength}
        };
        file << definition.dump(4);
        if (!file)
        {
            throw std::runtime_error("Failed while writing material asset: " + p_assetPath.generic_string());
        }
    }
}
