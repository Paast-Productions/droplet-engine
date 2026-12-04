#include "resource/io/MaterialFormat.hpp"

namespace Droplet::IO::MaterialFormat
{
    std::vector<std::pair<StaticResourceType, std::string>> ScanAssetResources(
        const std::filesystem::path &p_assetPath)
    {
        return {{StaticResourceType::Material, p_assetPath.stem().string()}};
    }
}
