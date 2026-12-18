#include "resource/io/GliFormat.hpp"

#include "MetaUtils.hpp"

#include <algorithm>
#include <iostream>
#include <filesystem>
#include <stdexcept>

#include <gli/load.hpp>
#include <gli/texture.hpp>
#include <gli/texture2d.hpp>
#include <gli/save.hpp>

#define STB_IMAGE_IMPLEMENTATION
#include <Stb/stb_image.h>
#include <tracy/public/tracy/Tracy.hpp>
#undef STB_IMAGE_IMPLEMENTATION

namespace fs = std::filesystem;

namespace Droplet::IO::GliFormat
{
    /// @brief Reads an enum setting stored as its index. Out of range values fall back to the default.
    template<typename T>
    [[nodiscard]] static T ReadEnumSetting(const nlohmann::json &p_loadSettings, const MetaLoadSettings::Setting<T> &p_setting, int p_count)
    {
        const int index = p_loadSettings.value(p_setting.key, static_cast<int>(p_setting.defaultValue));
        return (index >= 0 && index < p_count) ? static_cast<T>(index) : p_setting.defaultValue;
    }

    /// @brief Reads how a texture is sampled from its load settings.
    [[nodiscard]] static TextureResource::SamplerSettings ReadSamplerSettings(const nlohmann::json &p_loadSettings)
    {
        TextureResource::SamplerSettings settings;
        settings.filter = ReadEnumSetting(p_loadSettings, MetaLoadSettings::C_TEXTURE_FILTER, 2);
        settings.mipFilter = ReadEnumSetting(p_loadSettings, MetaLoadSettings::C_TEXTURE_MIP_FILTER, 2);
        settings.wrapU = ReadEnumSetting(p_loadSettings, MetaLoadSettings::C_TEXTURE_WRAP_U, 4);
        settings.wrapV = ReadEnumSetting(p_loadSettings, MetaLoadSettings::C_TEXTURE_WRAP_V, 4);
        settings.maxAnisotropy = std::clamp(p_loadSettings.value(MetaLoadSettings::C_TEXTURE_MAX_ANISOTROPY.key,
            MetaLoadSettings::C_TEXTURE_MAX_ANISOTROPY.defaultValue), 1.0f, 16.0f);
        settings.mipLodBias = std::clamp(p_loadSettings.value(MetaLoadSettings::C_TEXTURE_MIP_LOD_BIAS.key,
            MetaLoadSettings::C_TEXTURE_MIP_LOD_BIAS.defaultValue), -4.0f, 4.0f);
        return settings;
    }
    /// @brief Converts a gli::format to our custom ResourceTexture::TextureFormat.
    /// @param p_format The GLI format.
    /// @return The equivalent format of gli::texture as TextureFormat.
    [[nodiscard]] static TextureResource::TextureFormat ConvertTextureFormat(gli::format p_format)
    {
        switch (p_format)
        {
        case gli::FORMAT_R8_UNORM_PACK8:
            return TextureResource::TextureFormat::R8_Unorm;

        case gli::FORMAT_RGB8_UNORM_PACK8:
            return TextureResource::TextureFormat::RGB8_Unorm;

        case gli::FORMAT_RGB8_SRGB_PACK8:
            std::cout << "TextureResourceFormat: RGB8_SRGB" << std::endl;
            return TextureResource::TextureFormat::RGB8_Srgb;

        case gli::FORMAT_RGBA8_UNORM_PACK8:
            return TextureResource::TextureFormat::RGBA8_Unorm;

        case gli::FORMAT_RGBA8_SRGB_PACK8:
            std::cout << "TextureResourceFormat: RGBA8_SRGB" << std::endl;
            return TextureResource::TextureFormat::RGBA8_Srgb;

        case gli::FORMAT_RGBA_DXT1_UNORM_BLOCK8:
            std::cout << "TextureResourceFormat: BC1" << std::endl;
            return TextureResource::TextureFormat::BC1;

        case gli::FORMAT_RGBA_DXT1_SRGB_BLOCK8:
            std::cout << "TextureResourceFormat: BC1_SRGB" << std::endl;
            return TextureResource::TextureFormat::BC1_Srgb;

        case gli::FORMAT_RGBA_DXT3_UNORM_BLOCK16:
            std::cout << "TextureResourceFormat: BC2" << std::endl;
            return TextureResource::TextureFormat::BC2;

        case gli::FORMAT_RGBA_DXT5_UNORM_BLOCK16:
            std::cout << "TextureResourceFormat: BC3" << std::endl;
            return TextureResource::TextureFormat::BC3;

        case gli::FORMAT_RGBA_DXT5_SRGB_BLOCK16:
            std::cout << "TextureResourceFormat: BC3_SRGB" << std::endl;
            return TextureResource::TextureFormat::BC3_Srgb;

        case gli::FORMAT_R_ATI1N_UNORM_BLOCK8:
            std::cout << "TextureResourceFormat: BC4" << std::endl;
            return TextureResource::TextureFormat::BC4;

        case gli::FORMAT_RG_ATI2N_UNORM_BLOCK16:
            std::cout << "TextureResourceFormat: BC5" << std::endl;
            return TextureResource::TextureFormat::BC5;

        case gli::FORMAT_RGB_BP_UFLOAT_BLOCK16:
            std::cout << "TextureResourceFormat: BC6H" << std::endl;
            return TextureResource::TextureFormat::BC6H;

        case gli::FORMAT_RGBA_BP_UNORM_BLOCK16:
            return TextureResource::TextureFormat::BC7;

        case gli::FORMAT_RGBA_BP_SRGB_BLOCK16:
            std::cout << "TextureResourceFormat: BC7_SRGB" << std::endl;
            return TextureResource::TextureFormat::BC7_Srgb;

        default:
            return TextureResource::TextureFormat::Unknown;
        }
    }
    
    /// @brief Converts a PNG texture to KTX and stores the asset file
    /// @return True if PNG successfully converted to KTX.
    /// @param p_inputPath The path to the asset file that stores the texture.
    /// @param p_outputPath The new path to the asset file that stores the texture.
    /// @throws std::runtime_error If the texture cannot be found or loaded.
    [[nodiscard]] static gli::texture ConvertPNGToKTX(const fs::path &p_inputPath, const fs::path &p_outputPath)
    {
        ZoneScoped;
        ZoneText(p_inputPath.generic_string().c_str(), p_inputPath.generic_string().size());

        int width = 0;
        int height = 0;
        int channels = 0;
        
        std::string inputPathStr = p_inputPath.generic_string();
        stbi_uc* data = stbi_load(inputPathStr.c_str(), &width, &height, &channels, 4);

        if (!data)
        {
            throw std::runtime_error("Could not load PNG file: " + inputPathStr);
        }
        
        // Instantiate a 2D texture with allocated memory
        gli::texture2d texture2D(gli::FORMAT_RGBA8_UNORM_PACK8, gli::extent2d(width, height), 1);
        std::memcpy(texture2D.data(), data, width * height * 4);
        stbi_image_free(data);

        /*if (!gli::save(texture2D, p_outputPath.generic_string()))
        {
            // TODO: (LOGGING) Use logger to log error
            std::cout << "Could not save KTX file" << std::endl;
        }*/
        
        return texture2D;
    }
    
	std::unique_ptr<Texture2DResource> LoadTexture2D(const fs::path &p_assetPath, const nlohmann::json &p_loadSettings)
	{
        ZoneScoped;
        ZoneText(p_assetPath.generic_string().c_str(), p_assetPath.generic_string().size());

        const bool generateMipMaps = p_loadSettings.value(MetaLoadSettings::C_GENERATE_MIPMAPS.key, MetaLoadSettings::C_GENERATE_MIPMAPS.defaultValue);

		if (!fs::exists(p_assetPath))
		{
			throw std::runtime_error("File was not found");
		}
        
        // Protect against empty files as gli crashes when it attempts to load one
        if (fs::file_size(p_assetPath) == 0)
        {
            throw std::runtime_error("File is empty.");
        }

		std::string extension = p_assetPath.extension().string();

        gli::texture texture;
        gli::texture2d texture2d;
		if (extension == ".ktx" || extension == ".dds")
		{
			texture = gli::load(p_assetPath.string());
		    if (texture.empty())
		    {
		        throw std::runtime_error("Texture is empty.");
		    }
		}
		else
		{
			fs::path outputPath = p_assetPath;
			outputPath.replace_extension(".ktx");
			texture = ConvertPNGToKTX(p_assetPath, outputPath);
		    // NOTE: Doing this during runtime could be problematic as two threads could potentially try to read/write
		    // to the same file at the same time. We should change this!
		    if (texture.empty())
		    {
		        throw std::runtime_error("Texture is empty.");
		    }
		}
        texture2d = gli::texture2d(texture);
        if (texture2d.empty())
        {
            throw std::runtime_error("Texture is empty.");
        }

		// Translate the gli texture to our custom format
		TextureResource::TextureFormat format = ConvertTextureFormat(texture2d.format());
		if (format == TextureResource::TextureFormat::Unknown)
		{
			throw std::runtime_error("Texture format is not supported.");
		}
		auto resource = std::make_unique<Texture2DResource>();
		resource->SetDimensions(texture2d.extent().x, texture2d.extent().y);
        
		resource->SetMipLevels(static_cast<int>(texture2d.levels()));
		resource->SetGenerateMipmaps(generateMipMaps);
		resource->SetSamplerSettings(ReadSamplerSettings(p_loadSettings));
        
		resource->SetPixelData(texture2d.data(), texture2d.size());
		resource->SetFormat(format, static_cast<int>(texture2d.size()));

		return resource;
	}
    
    std::vector<std::pair<StaticResourceType, std::string>> ScanAssetResources(
        const std::filesystem::path &p_assetPath)
    {
        ZoneScoped;
        ZoneText(p_assetPath.generic_string().c_str(), p_assetPath.generic_string().size());

        std::vector<std::pair<StaticResourceType, std::string>> resources{};
        
        std::string resourceName = p_assetPath.stem().string();
        resources.emplace_back(StaticResourceType::Texture2D, resourceName);
        return resources;
    }
}