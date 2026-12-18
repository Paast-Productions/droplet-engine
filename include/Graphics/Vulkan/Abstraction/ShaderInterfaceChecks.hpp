/**
 * @file ShaderInterfaceChecks.hpp
 * @brief Checks a pipeline's vertex layout and stages against what its shaders read and write (their reflected
 *        interface)
 */
#pragma once

#include "Graphics/Vulkan/Abstraction/GraphicsPipeline.hpp"

#include <vulkan/vulkan_raii.hpp>

#include <vector>

namespace Droplet::Graphics::Vulkan
{
    class Shader;

    /**
     * The attributes of `layout` the vertex shader reads. An attribute it does not read is left out (Vulkan's
     * validation reports it as a performance warning); one it reads but the layout lacks, or reads as another numeric
     * type, is an error.
     * @throws std::invalid_argument naming the location
     */
    [[nodiscard]] std::vector<vk::VertexInputAttributeDescription> AttributesRead(
        const VertexLayout& layout,
        const Shader& vertexShader);

    /**
     * Checks that `next` reads only what `previous` writes. An output nothing reads is fine (Vulkan's validation
     * reports it as a performance warning); an input no output writes, one written as another numeric type, or one
     * written wider than it is read (allowed only with maintenance4) is an error.
     * @throws std::invalid_argument naming the stages and the location
     */
    void CheckLinked(const Shader& previous, const Shader& next);
}
