/**
 * @file Shader.cpp
 * @brief Implementation details for a shader
 * @date 2026-12-08
 */
#include "Graphics/Vulkan/Abstraction/Shader.hpp"

#include <stdexcept>

using namespace Droplet::Graphics::Vulkan;

Shader::Shader(const vk::raii::Device& device, const ShaderCreateInfo& info)
: m_stage(info.stage),
  m_entryPoint(info.entrypoint)
{
    if (info.spirv.empty())
    {
        throw std::invalid_argument("SPIRV was empty");
    }
    if (m_entryPoint.empty())
    {
        throw std::invalid_argument("Entry point name cannot be empty");
    }

    const vk::ShaderModuleCreateInfo createInfo{
        .codeSize = info.spirv.size() * sizeof(std::uint32_t), // bytes, not words
        .pCode    = info.spirv.data()
    };

    m_module = vk::raii::ShaderModule(device, createInfo);

    // SHADER REFLECTION
    // checked by the pipeline on creation
    // Holds the vertex attributes the shader reads, and ensures the write-read between stages is correct
    std::optional<IO::ShaderExecutionModel> model;
    switch (m_stage)
    {
    case vk::ShaderStageFlagBits::eVertex:
        model = IO::ShaderExecutionModel::Vertex;
        break;
    case vk::ShaderStageFlagBits::eTessellationControl:
        model = IO::ShaderExecutionModel::TessControl;
        break;
    case vk::ShaderStageFlagBits::eTessellationEvaluation:
        model = IO::ShaderExecutionModel::TessEvaluation;
        break;
    case vk::ShaderStageFlagBits::eGeometry:
        model = IO::ShaderExecutionModel::Geometry;
        break;
    case vk::ShaderStageFlagBits::eFragment:
        model = IO::ShaderExecutionModel::Fragment;
        break;
    default: 
        break;
    }

    if (model)
    {
        m_interface = IO::ReflectInterface(info.spirv, m_entryPoint, *model);
    }
}
