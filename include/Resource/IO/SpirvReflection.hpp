/**
 * @file SpirvReflection.hpp
 * @brief A shader stage's inputs and outputs read from the 
 */
#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace Droplet::IO
{
    /// @brief How an input's or output's values are read
    enum class ShaderNumeric : std::uint8_t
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
        std::uint32_t start{ 0 }; ///< the first value it uses, 0-3 (SPIR-V's Component decoration)
        std::uint32_t width{ 4 }; ///< how many values, from start
        ShaderNumeric numeric{ ShaderNumeric::Float };

        friend bool operator==(const InterfaceSlot&, const InterfaceSlot&) = default;
    };

    /// @brief What an entry point reads and writes through locations; built-ins (positions, vertex index, ...) left out
    struct ShaderInterface
    {
        std::vector<InterfaceSlot> inputs;  ///< by location, then start; a matrix or array takes several
        std::vector<InterfaceSlot> outputs; ///< the same
    };

    /**
     * @brief The inputs and outputs of an entry point
     * @details Per-vertex arrays (geometry inputs, tessellation control inputs and outputs, tessellation evaluation
     *          inputs) are read as one element, as the stages they connect to see them
     * @param spirv The module's words
     * @param entryPoint The entry point's name
     * @param model The stage it runs as
     * @return nullopt if the SPIR-V cannot be read or has no such entry point: then nothing is known about it
     */
    [[nodiscard]] std::optional<ShaderInterface> ReflectInterface(
        std::span<const uint32_t> spirv,
        std::string_view entrypoint,
        ShaderExecutionModel model);
}
