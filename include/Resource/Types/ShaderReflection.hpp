#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace Droplet
{
    enum class ShaderResourceKind : std::uint8_t
    {
        Texture2D
    };

    struct ShaderResourceBinding
    {
        std::string name;
        ShaderResourceKind kind = ShaderResourceKind::Texture2D;
        std::uint32_t set = 0;
        std::uint32_t binding = 0;
        bool isArray = false;
    };

    enum class ShaderParameterType : std::uint8_t
    {
        Bool,
        Int,
        UInt,
        Float,
        Float2,
        Float3,
        Float4
    };

    struct ShaderParameter
    {
        std::string name;
        ShaderParameterType type = ShaderParameterType::Float;
    };

    enum class ShaderIndexKind : std::uint8_t
    {
        Texture,
        Buffer
    };

    /// A named uint field in a push-constant block. `name` excludes the `texture_` or `buffer_` prefix.
    struct ShaderIndexBinding
    {
        std::string name;
        ShaderIndexKind kind = ShaderIndexKind::Texture;
        std::uint32_t offset = 0;
    };

    struct ShaderReflection
    {
        std::vector<ShaderResourceBinding> resources;
        std::vector<ShaderParameter> parameters;
        std::vector<ShaderIndexBinding> indexBindings;
    };
}
