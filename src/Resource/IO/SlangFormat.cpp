#include "resource/io/SlangFormat.hpp"

#include <resource/io/ShaderCompiler.hpp>
#include <resource/meta/MetaUtils.hpp>
#include <tracy/public/tracy/Tracy.hpp>

using json = nlohmann::json;

namespace Droplet::IO::SlangFormat
{
    std::unique_ptr<ShaderResource> CompileAndLoad(const std::filesystem::path &p_shaderPath, const json &p_loadSettings)
    {
        ZoneScoped;
        ZoneText(p_shaderPath.generic_string().c_str(), p_shaderPath.generic_string().size());

        ShaderResource::ShaderType type = p_loadSettings.value(MetaLoadSettings::C_SHADER_TYPE.key, MetaLoadSettings::C_SHADER_TYPE.defaultValue);
        
        try
        {
            thread_local ShaderCompiler s_compiler;
            ShaderCompilation compilation = s_compiler.CompileShader(p_shaderPath);
            return std::make_unique<ShaderResource>(
                type,
                std::move(compilation.byteCode),
                std::move(compilation.reflection));
        }
        catch (const std::exception&)
        {
            throw std::runtime_error("Failed to compile shader.");
        }
    }

    std::vector<std::pair<StaticResourceType, std::string>> ScanAssetResources(
        const std::filesystem::path &p_shaderPath)
    {
        ZoneScoped;
        ZoneText(p_shaderPath.generic_string().c_str(), p_shaderPath.generic_string().size());

        std::vector<std::pair<StaticResourceType, std::string>> resources{};
        
        std::string resourceName = p_shaderPath.stem().string();
        resources.emplace_back(StaticResourceType::Shader, resourceName);
        return resources;
    }
}
