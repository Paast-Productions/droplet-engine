/**
 * @file ShaderInterfaceChecks.cpp
 * @brief Implementation of ShaderInterfaceChecks, helpers for shader reflection
 */
#include "Graphics/Vulkan/Abstraction/ShaderInterfaceChecks.hpp"

#include "Graphics/Vulkan/Abstraction/Shader.hpp"
#include "Graphics/Vulkan/Core/VulkanUtils.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>
#include <string>
#include <utility>

namespace
{
    using Droplet::Graphics::Vulkan::Shader;
    using Droplet::IO::InterfaceSlot;
    using Droplet::IO::ShaderInterface;
    using Droplet::IO::ShaderNumeric;

    /// @brief Throws std::invalid_argument with the formatted message
    template <typename... Args>
    [[noreturn]] void Fail(std::format_string<Args...> message, Args&&... args)
    {
        throw std::invalid_argument(std::format(message, std::forward<Args>(args)...));
    }

    /// @brief Gets `numeric` as a string
    const char* NameOf(ShaderNumeric numeric)
    {
        switch (numeric)
        {
        case ShaderNumeric::Float: return "float";
        case ShaderNumeric::SInt: return "int";
        case ShaderNumeric::UInt: return "uint";
        default: return "other";
        }
    }

    /// Gets `stage` as a string
    const char* NameOf(vk::ShaderStageFlagBits stage)
    {
        switch (stage)
        {
        case vk::ShaderStageFlagBits::eVertex: return "vertex";
        case vk::ShaderStageFlagBits::eTessellationControl: return "tessellation control";
        case vk::ShaderStageFlagBits::eTessellationEvaluation: return "tessellation evaluation";
        case vk::ShaderStageFlagBits::eGeometry: return "geometry";
        case vk::ShaderStageFlagBits::eFragment: return "fragment";
        default: return "unknown";
        }
    }

    /// @brief A shader as messages name it, e.g. "the vertex shader 'main'"
    std::string Describe(const Shader& shader)
    {
        return std::format("the {} shader '{}'", NameOf(shader.Stage()), shader.EntryPoint());
    }

    /// @brief Whether two numeric types are both known and differ
    bool Mismatch(ShaderNumeric lhs, ShaderNumeric rhs)
    {
        return lhs != ShaderNumeric::Other && rhs != ShaderNumeric::Other && lhs != rhs;
    }

    /// @brief One value of a location as messages name it, e.g. "3.z"
    std::string ValueName(std::uint32_t location, std::uint32_t value)
    {
        return std::format("{}.{}", location, value < 4 ? "xyzw"[value] : '?');
    }
}

namespace Droplet::Graphics::Vulkan
{
    std::vector<vk::VertexInputAttributeDescription> AttributesRead(
        const VertexLayout& layout,
        const Shader& vertexShader)
    {
        std::vector<vk::VertexInputAttributeDescription> attributes = layout.attributes;
        const std::optional<ShaderInterface>& shaderInterface = vertexShader.Interface();

        if (!shaderInterface)
        {
            return attributes; // not known -> declared as given
        }

        const std::vector<InterfaceSlot>& inputs = shaderInterface->inputs;

        // what the shader does not read is not declared
        std::erase_if(attributes, [&inputs](const vk::VertexInputAttributeDescription& attribute)
        {
            return std::ranges::find(inputs, attribute.location, &InterfaceSlot::location) == inputs.end();
        });

        for (const InterfaceSlot& input : inputs)
        {
            const auto attribute = std::ranges::find(
                attributes,
                input.location,
                &vk::VertexInputAttributeDescription::location
            );

            if (attribute == attributes.end())
            {
                Fail("{} reads location {}, which the mesh's vertex layout does not have",
                     Describe(vertexShader), input.location);
            }

            const ShaderNumeric given = Utils::NumericOf(attribute->format);
            
            if (Mismatch(given, input.numeric))
            {
                Fail("{} reads location {} as {}, the mesh has {}",
                     Describe(vertexShader), input.location, NameOf(input.numeric), NameOf(given));
            }
        }

        return attributes;
    }

    void CheckLinked(const Shader& previous, const Shader& next)
    {
        if (!previous.Interface() || !next.Interface())
        {
            return; // not known: not checked
        }
        const std::vector<InterfaceSlot>& outputs = previous.Interface()->outputs;

        for (const InterfaceSlot& input : next.Interface()->inputs)
        {
            // every value read is written, as the same numeric type
            for (std::uint32_t value = input.start; value < input.start + input.width; ++value)
            {
                const auto output = std::ranges::find_if(outputs, [&input, value](const InterfaceSlot& slot)
                {
                    return slot.location == input.location && value >= slot.start && value < slot.start + slot.width;
                });
                if (output == outputs.end())
                {
                    Fail("{} reads location {}, which {} does not write",
                         Describe(next), ValueName(input.location, value), Describe(previous));
                }

                if (Mismatch(output->numeric, input.numeric))
                {
                    Fail("{} reads location {} as {}, {} writes {}",
                         Describe(next), input.location, NameOf(input.numeric), Describe(previous),
                         NameOf(output->numeric));
                }
            }

            // not written wider than it is read
            const auto sameStart = std::ranges::find_if(outputs, [&input](const InterfaceSlot& slot)
            {
                return slot.location == input.location && slot.start == input.start;
            });
            if (sameStart != outputs.end() && sameStart->width > input.width)
            {
                Fail("{} writes location {} with {} values, {} reads {}",
                     Describe(previous), input.location, sameStart->width, Describe(next), input.width);
            }
        }
    }
}
