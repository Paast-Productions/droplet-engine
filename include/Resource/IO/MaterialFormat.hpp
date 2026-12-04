#pragma once

#include <resource/IStaticResource.hpp>

#include <filesystem>
#include <string>
#include <utility>
#include <vector>

namespace Droplet::IO::MaterialFormat
{
    /// @brief Scans a .material marker file; all material data lives in its sibling .meta file.
    [[nodiscard]] std::vector<std::pair<StaticResourceType, std::string>> ScanAssetResources(
        const std::filesystem::path &p_assetPath);
}
