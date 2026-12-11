/**
 * @file RenderDesc.hpp
 * @author Sebastian Lorensson
 * @brief Describes data defined by Scene and used by rendering.
 * @date 2026-11-15
 */
#pragma once
#include <cstdint>
#include <filesystem>
#include <string>

#include <glm/glm.hpp>

#include "Core/Guid.hpp"

/// namespace shared by scene (CPU) side and the render (GPU) side
namespace Droplet::Common
{
    // == Images and render targets ==

    /// @brief pixel formats
    enum class PixelFormat
    {
        RGBA8_SRGB,
        RGBA8_UNORM,
        RGBA32_FLOAT
    };

    // == Post-processing ==

    /// @brief A post-process effect applied to a camera's output after rendering but before GUI
    enum class PostEffect
    {
        Grayscale, ///< amount does nothing
        Contrast, ///< amount: contrast factor (1 = unchanged)
        Invert, ///< inverts the colours
        Blur, ///< amount: radius in pixels
        AutoExposure, ///< amount: brightness the average is brought to, relative to mid grey (1 = 0.18)
        Noise, ///< amount: noise level (0 = none)
        Crt, ///< crt filter
        Unknown
    };

    /// Converts a post-effect to a string.
    inline const char* ToString(PostEffect effect)
    {
        switch (effect)
        {
        case PostEffect::Grayscale: return "Grayscale";
        case PostEffect::Contrast: return "Contrast";
        case PostEffect::Invert: return "Invert";
        case PostEffect::Blur: return "Blur";
        case PostEffect::AutoExposure: return "AutoExposure";
        case PostEffect::Noise: return "Noise";
        case PostEffect::Crt: return "Crt";
        }
        return "UNKNOWN";
    }

    /// Converts a string to a PostEffect enum.
    inline const PostEffect ToEnum(const std::string& p_effect)
    {
        if (p_effect == "Grayscale") return PostEffect::Grayscale;
        if (p_effect == "Contrast") return PostEffect::Contrast;
        if (p_effect == "Invert") return PostEffect::Invert;
        if (p_effect == "Blur") return PostEffect::Blur;
        if (p_effect == "AutoExposure") return PostEffect::AutoExposure;
        if (p_effect == "Noise") return PostEffect::Noise;
        if (p_effect == "Crt") return PostEffect::Crt;
        return PostEffect::Unknown;
    }

    /// @brief One effect of a camera's chain, as the renderer receives it.
    struct PostEffectDesc
    {
        PostEffect effect{PostEffect::Grayscale};
        float amount{1.0f};
    };

    // == Asset data, as the asset storage keeps it and the renderer receives it ==

    /// Describes a single vertex of a mesh. Uploaded as-is, so it matches the GPU's vertex layout
    struct MeshVertex
    {
        glm::vec3 position;
        glm::vec3 normal;
        glm::vec2 uv;
    };

    /// @brief How a texture's texels and mip levels are blended when sampling
    enum class TextureFilter
    {
        Linear, ///< smooth
        Nearest ///< blocky (good for pixel art)
    };

    /// @brief What happens to texture coordinates outside [0, 1]
    enum class TextureWrap
    {
        Repeat, ///< repeat
        MirroredRepeat, ///< repeat mirrored
        ClampToEdge, ///< clamp
        ClampToBorder ///< transparent black
    };

    /// @brief How a texture is sampled; chosen per texture, like its pixels
    struct TextureSampling
    {
        bool generateMips = true; ///< a full mip chain is built when the texture is uploaded
        TextureFilter filter = TextureFilter::Linear; ///< texel filtering (magnification and minification)
        TextureFilter mipFilter = TextureFilter::Linear; ///< blending between mip levels
        TextureWrap wrapU = TextureWrap::ClampToEdge;
        TextureWrap wrapV = TextureWrap::ClampToEdge;
        float maxAnisotropy = 1.0f; ///< 1: off; clamped to what the device supports
        float mipLodBias = 0.0f; ///< added to the mip level selected when sampling

        friend bool operator==(const TextureSampling&, const TextureSampling&) = default;
    };

    /// Describes the size of a 2D image.
    struct Extent2D
    {
        std::uint32_t width{0};
        std::uint32_t height{0};
    };

    /// Describes a render target.
    struct RenderTargetDesc
    {
        GUID id{C_INVALID_GUID}; ///< unique ID for render target
        Extent2D extent{.width = 0, .height = 0}; ///< Desired width and height for the render target texture
        PixelFormat format = PixelFormat::RGBA8_UNORM; ///< format for the render target texture
    };

    /// Describes a scene shader module. Must be compatible with Vulkan::DrawPass and follow the scene material interface.
    struct ShaderDesc
    {
        std::string moduleName; ///< Slang module name
        std::filesystem::path sourcePath; ///< relative to the working directory
        std::string vertexEntry = "vMain";
        std::string tessCtrlEntry = "tcMain";
        std::string tessEvalEntry = "teMain";
        std::string geometryEntry = "gMain";
        std::string fragmentEntry = "fMain";
    };
}
