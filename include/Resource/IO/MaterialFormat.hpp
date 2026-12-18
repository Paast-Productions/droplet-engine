#pragma once

#include "resource/types/MaterialResource.hpp"

#include <json/json.hpp>

#include <filesystem>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace Droplet::IO::MaterialFormat
{
    /// @brief Loads a material definition from a .material asset.
    [[nodiscard]] std::unique_ptr<MaterialResource> LoadMaterial(
        const std::filesystem::path &p_assetPath,
        const std::string &p_sourceName,
        const nlohmann::json &p_loadSettings);

    /// @brief Lists the material resource stored in a .material asset.
    [[nodiscard]] std::vector<std::pair<StaticResourceType, std::string>> ScanAssetResources(
        const std::filesystem::path &p_assetPath);

    /// @brief Writes material properties to a .material asset.
    void SaveMaterial(const std::filesystem::path &p_assetPath, const MaterialResource::Properties &p_properties);
}
