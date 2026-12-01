#include "Graphics/Vulkan/Abstraction/Shader.hpp"

#include <stdexcept>

using namespace Droplet::Graphics::Vulkan;

Shader::Shader(const vk::raii::Device& p_device, const ShaderCreateInfo& p_info) :
    m_stage(p_info.stage),
    m_entryPoint(p_info.entrypoint)
{
    if (p_info.spirv.empty())
    {
        throw std::invalid_argument("SPIR-V was empty");
    }
    
    if (m_entryPoint.empty())
    {
        throw std::invalid_argument("Entry point name cannot be empty");
    }
    
    const vk::ShaderModuleCreateInfo createInfo 
    {
      .codeSize = p_info.spirv.size() * sizeof(std::uint32_t), // bytes, not words
      .pCode = p_info.spirv.data()  
    };
    
    m_module = { vk::raii::ShaderModule {p_device, createInfo} };
}
