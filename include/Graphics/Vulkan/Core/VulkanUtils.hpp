#pragma once

#include "Resource/IO/SpirvReflection.hpp"

#include <vulkan/vulkan_raii.hpp>
#include <stdexcept>
#include <string_view>
#include <string>


namespace Droplet::Graphics::Vulkan::Utils
{
    /**
     * Throws a runtime error with the given reason and vk::Result as string
     * @param result vk::Result code
     * @param reason string with reason for failure
     * @throws std::runtime_error with reason + result as string
     */
    [[noreturn]] inline
    void ThrowResult(vk::Result result, std::string_view reason)
    {
        throw std::runtime_error(std::string(reason) + "\n  Result: " + vk::to_string(result));
    }

    /**
     * Helper function to throw if vk::Result is not one of the expected results
     * @tparam ExpectedResults acceptable vk::Result values.
     * @param result result to check
     * @param reason reason to throw if the result is not valid
     * @param expectedResults acceptable results, if left empty will check for vk::Result::eSuccess
     */
    template <typename... ExpectedResults>
        requires (std::same_as<ExpectedResults, vk::Result> && ...)
    void CheckResult(
        vk::Result result,
        std::string_view reason,
        ExpectedResults... expectedResults)
    {
        // if no expected results, only allow success
        if constexpr (sizeof...(expectedResults) == 0)
        {
            if (result == vk::Result::eSuccess)
            {
                return;
            }
        }
        else if (((result == expectedResults) || ...))
        {
            return;
        };

        ThrowResult(result, reason);
    }

    /**
     * @brief Resolves the aspects an image of a specific format can have, stencil/depth for different depth
     * formats, `eColor` for anything else.
     * @param format The image's desired format
     * @return resolved constexpr vk::ImageAspectFlags for the format 
     */
    constexpr vk::ImageAspectFlags ImageAspectsForFormat(vk::Format format)
    {
        switch (format)
        {
        case vk::Format::eD16Unorm:
        case vk::Format::eX8D24UnormPack32:
        case vk::Format::eD32Sfloat:
            return vk::ImageAspectFlagBits::eDepth;
        case vk::Format::eD16UnormS8Uint:
        case vk::Format::eD24UnormS8Uint:
        case vk::Format::eD32SfloatS8Uint:
            return vk::ImageAspectFlagBits::eDepth | vk::ImageAspectFlagBits::eStencil;
        case vk::Format::eS8Uint:
            return vk::ImageAspectFlagBits::eStencil;
        default:
            return vk::ImageAspectFlagBits::eColor;
        }
    }
    
    /**
     * @brief Checks a `vk::Format` against an `IO::ShaderNumeric` for the sake of reflection. >32bit values are not checked.
     * @param format What's being checked
     * @returns a matching `IO::ShaderNumeric`: Float, SInt, Uint, Other
     * @note unorm/snorm get set to float because that's what the reflection will refer to them as 
     */
    constexpr IO::ShaderNumeric NumericOf(vk::Format format) noexcept
    {
        using IO::ShaderNumeric;
        switch (format)
        {
        case vk::Format::eR32Sfloat:
        case vk::Format::eR32G32Sfloat:
        case vk::Format::eR32G32B32Sfloat:
        case vk::Format::eR32G32B32A32Sfloat:
        case vk::Format::eR16G16Sfloat:
        case vk::Format::eR16G16B16A16Sfloat:
        case vk::Format::eR8G8B8A8Unorm:
        case vk::Format::eR8G8B8A8Snorm:
        case vk::Format::eR16G16Unorm:
        case vk::Format::eR16G16B16A16Unorm:
        case vk::Format::eR16G16B16A16Snorm:
            return ShaderNumeric::Float;
        case vk::Format::eR32Sint:
        case vk::Format::eR32G32Sint:
        case vk::Format::eR32G32B32Sint:
        case vk::Format::eR32G32B32A32Sint:
        case vk::Format::eR16G16B16A16Sint:
        case vk::Format::eR8G8B8A8Sint:
            return ShaderNumeric::SInt;
        case vk::Format::eR32Uint:
        case vk::Format::eR32G32Uint:
        case vk::Format::eR32G32B32Uint:
        case vk::Format::eR32G32B32A32Uint:
        case vk::Format::eR16G16B16A16Uint:
        case vk::Format::eR8G8B8A8Uint:
            return ShaderNumeric::UInt;
        default:
            return ShaderNumeric::Other;
        }
    }

    /// @brief Returns true if the `vk::Format` contains a bit for `eStencil`
    /// @param format the format
    /// @return true if has the flag, else no
    constexpr bool FormatHasStencil(vk::Format format) noexcept
    {
        return static_cast<bool>(ImageAspectsForFormat(format) & vk::ImageAspectFlagBits::eStencil);
    }


    /**
     * @brief Chooses the first best dpeth format that a device supports from a list of 3
     * @returns first best supported depth vk::Format 
     * @throws std::runtime_error if none is supported (shouldn't happen, at least D16 should always be supported)
     */
    inline vk::Format ChooseDepthFormat(const vk::raii::PhysicalDevice& physicalDevice)
    {
        for (const vk::Format candidate :
        {vk::Format::eD32Sfloat, vk::Format::eX8D24UnormPack32, vk::Format::eD16Unorm})
        {
            const vk::FormatProperties props = physicalDevice.getFormatProperties(candidate);
            if (props.optimalTilingFeatures & vk::FormatFeatureFlagBits::eDepthStencilAttachment)
            {
                return candidate;
            }
        }

        throw std::runtime_error("No supported depth format");
    }
}
