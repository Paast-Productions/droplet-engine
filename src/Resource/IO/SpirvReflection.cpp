/**
 * @file SpirvReflection.cpp
 * @brief Implementation of SpirvReflection using the spirv_cross library. Lets the renderer know what inputs/outputs a shader has and what type it is, among other things.
 */
#include "Resource/IO/SpirvReflection.hpp"

// included in LunarG
#include <spirv_cross/spirv_cross.hpp>

#include <algorithm>
#include <utility>

namespace
{
    using Droplet::IO::ShaderExecutionModel;
    using Droplet::IO::ShaderNumeric;
    using Droplet::IO::InterfaceSlot;
    using Droplet::IO::ShaderInterface;
    
    /// Whether shader model's in/outputs are arrays with one element per vertex 
    bool IsPerVertexArray(ShaderExecutionModel model, bool input)
    {
        switch (model)
        {
        case ShaderExecutionModel::TessControl: 
            return true;
        case ShaderExecutionModel::TessEvaluation:
        case ShaderExecutionModel::Geometry:
            return input;
        default:
            return false;
        }
    }
    
    /// convert type to valid numeric
    ShaderNumeric NumericOf(const spirv_cross::SPIRType &type)
    {
        // not an int or float
        if (type.width != 32)
        {
            return ShaderNumeric::Other;
        }

        switch (type.basetype)
        {
        case spirv_cross::SPIRType::Float:
            return ShaderNumeric::Float;
        case spirv_cross::SPIRType::Int:
            return ShaderNumeric::SInt;
        case spirv_cross::SPIRType::UInt:
            return ShaderNumeric::UInt;
        default:
            return ShaderNumeric::Other;
        }
    }

    /// @brief Adds the slots a variable takes from location
    void AddSlots(
        const spirv_cross::SPIRType& type,
        std::uint32_t location,
        std::uint32_t start,
        bool perVertex,
        std::vector<InterfaceSlot>& slots)
    {
        std::uint32_t count = std::max(type.columns, 1u);

        // a per-vertex array is seen as one element by the stage on the other side
        const std::size_t dims = type.array.size() - (perVertex && !type.array.empty() ? 1 : 0);
        for (std::size_t dim = 0; dim < dims; ++dim)
        {
            if (type.array_size_literal[dim])
            {
                count *= std::max(type.array[dim], 1u);
            }
        }

        const ShaderNumeric numeric = NumericOf(type);
        for (std::uint32_t i = 0; i < count; ++i)
        {
            slots.push_back({
                .location = location + i,
                .start    = start,
                .width    = std::min(type.vecsize, 4u),
                .numeric  = numeric
            });
        }
    }
    
    /// Adds an entry point's inputs or outputs to the interface slot vector
    void AddVariables(
        const spirv_cross::Compiler& compiler,
        const spirv_cross::SmallVector<spirv_cross::Resource>& variables,
        bool perVertex,
        std::vector<InterfaceSlot>& slots)
    {
        for (const spirv_cross::Resource& variable : variables)
        {
            // see if contains a tesselation patch
            const bool patch = compiler.has_decoration(variable.id, spv::DecorationPatch);
            
            if (compiler.has_decoration(variable.id, spv::DecorationLocation))
            {
                AddSlots(
                    compiler.get_type(variable.type_id),
                    compiler.get_decoration(variable.id, spv::DecorationLocation),
                    compiler.get_decoration(variable.id, spv::DecorationComponent),
                    perVertex && !patch,
                    slots
                );
                continue;
            }

            const spirv_cross::SPIRType& block = compiler.get_type(variable.base_type_id);
            for (std::uint32_t member = 0; member < block.member_types.size(); ++member)
            {
                if (!compiler.has_member_decoration(variable.base_type_id, member, spv::DecorationLocation) ||
                    compiler.has_member_decoration(variable.base_type_id, member, spv::DecorationBuiltIn))
                {
                    continue;
                }

                AddSlots(
                    compiler.get_type(block.member_types[member]),
                    compiler.get_member_decoration(variable.base_type_id, member, spv::DecorationLocation),
                    compiler.get_member_decoration(variable.base_type_id, member, spv::DecorationComponent),
                    false,
                    slots
                );
            }
        }

        // sort by location, then start. Each once.
        const auto slotKey = [](const InterfaceSlot& slot)
        {
            return std::pair{ slot.location, slot.start };
        };
        
        // order and remove duplicates
        std::ranges::sort(slots, {}, slotKey);
        const auto [first, last] = std::ranges::unique(slots, {}, slotKey);
        slots.erase(first, last);
    }
    
}

namespace Droplet::IO
{
    std::optional<ShaderInterface> ReflectInterface(
       std::span<const std::uint32_t> spirv,
       std::string_view entryPoint,
       ShaderExecutionModel model)
    {
        if (spirv.empty() || entryPoint.empty())
        {
            return std::nullopt;
        }
        
        try
        {
            // only reads the spirv, doesn't actually compile anything
            spirv_cross::Compiler compiler(spirv.data(), spirv.size());
            compiler.set_entry_point(std::string(entryPoint), static_cast<spv::ExecutionModel>(model));
            
            const spirv_cross::ShaderResources resources = compiler.get_shader_resources();
            
            ShaderInterface shaderInterface;
            AddVariables(compiler, resources.stage_inputs, IsPerVertexArray(model, true), shaderInterface.inputs);
            AddVariables(compiler, resources.stage_outputs, IsPerVertexArray(model, false), shaderInterface.outputs);
            return shaderInterface;   
        }
        catch (const std::exception&)
        {
            // spirv compiler throws if the SPIR-V is invalid or entry point doesn't exist
            return std::nullopt;
        }
    }
}