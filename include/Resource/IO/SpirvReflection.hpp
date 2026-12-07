/**
 * @file SpirvReflection.hpp
 * @brief A shader stage's inputs and outputs read from the 
 */
#pragma once

namespace Droplet::IO
{
    enum class ShaderNumeric : uint8_t
    {
        Float,
        SInt,
        UInt,
        Other ///< not checked
    };

    /// matches SpvExecutionModel
    enum class ShaderExecutionModel : std::uint32_t
    {
        Vertex         = 0,
        TessControl    = 1,
        TessEvaluation = 2,
        Geometry       = 3,
        Fragment       = 4
    };

    struct InterfaceSlot
    {
        std::uint32_t location{ 0 };
        std::uint32_t start{ 0 }; ///< first value used, 0-3 (spirv Component).
        std::uint32_t width{ 4 }; ///< how many values from start
        ShaderNumeric numeric{ ShaderNumeric::Float }; ///< type of value
    };

    struct ShaderInterface
    {
        std::vector<InterfaceSlot> inputs;  // what comes in
        std::vector<InterfaceSlot> outputs; // what goes into the next stage
    };

    [[nodiscard]] std::optional<ShaderInterface> ReflectInterface(
        std::span<const uint32_t> spirv,
        std::string_view entrypoint,
        ShaderExecutionModel model);
}
