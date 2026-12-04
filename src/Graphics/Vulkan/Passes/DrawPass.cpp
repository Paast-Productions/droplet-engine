/// @file
/// @brief Vulkan::DrawPass: the scene shader interface and the draw loop.

#include "Graphics/Vulkan/Passes/DrawPass.hpp"

#include "Graphics/Vulkan/Context/Context.hpp"
#include "Graphics/Vulkan/Frame/RenderDevice.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <limits>
#include <optional>
#include <stdexcept>
#include <variant>

#include "Graphics/Vulkan/Resources/MeshVertex.hpp"

namespace
{
    /// @brief Bytes one attribute of `format` takes
    std::uint32_t FormatBytes(Droplet::Common::VertexFormat format)
    {
        switch (format)
        {
        case Droplet::Common::VertexFormat::Float1: return 4;
        case Droplet::Common::VertexFormat::Float2: return 8;
        case Droplet::Common::VertexFormat::Float3: return 12;
        case Droplet::Common::VertexFormat::Float4: return 16;
        case Droplet::Common::VertexFormat::UNorm8x4: return 4;
        }
        return 0;
    }

    /// @brief The Vulkan format of a vertex attribute
    vk::Format ToVk(Droplet::Common::VertexFormat format)
    {
        switch (format)
        {
        case Droplet::Common::VertexFormat::Float1: return vk::Format::eR32Sfloat;
        case Droplet::Common::VertexFormat::Float2: return vk::Format::eR32G32Sfloat;
        case Droplet::Common::VertexFormat::Float3: return vk::Format::eR32G32B32Sfloat;
        case Droplet::Common::VertexFormat::Float4: return vk::Format::eR32G32B32A32Sfloat;
        case Droplet::Common::VertexFormat::UNorm8x4: return vk::Format::eR8G8B8A8Unorm;
        }
        return vk::Format::eUndefined;
    }
}

namespace Droplet::Graphics::Vulkan
{
    namespace
    {
        /// Every stage a built-in or asset shader can run in: the view UBO and push constants are visible to all of them
        constexpr vk::ShaderStageFlags ALL_SHADER_STAGES =
            vk::ShaderStageFlagBits::eVertex |
            vk::ShaderStageFlagBits::eTessellationControl |
            vk::ShaderStageFlagBits::eTessellationEvaluation |
            vk::ShaderStageFlagBits::eGeometry |
            vk::ShaderStageFlagBits::eFragment;
    }

    DrawPass::DrawPass(
        const Context& context,
        RenderDevice& device,
        const DrawPassCreateInfo& info)
    : m_context(&context),
      m_gpu(&device.Resources()),
      m_textures(&device.Textures()),
      m_storageBuffers(&device.StorageBuffers()),
      m_perFrame(&device.PerFrame())
    {
        // set 0 = scene constants for one draw, selected by a dynamic offset
        constexpr vk::DescriptorSetLayoutBinding sceneDataBinding{
            .binding = 0,
            .descriptorType = vk::DescriptorType::eUniformBufferDynamic,
            .descriptorCount = 1,
            .stageFlags = ALL_SHADER_STAGES
        };
        m_sceneDataSetLayout = vk::raii::DescriptorSetLayout(
            context.GetDevice(),
            vk::DescriptorSetLayoutCreateInfo{
                .bindingCount = 1,
                .pBindings = &sceneDataBinding
            }
        );

        const std::array setLayouts{*m_sceneDataSetLayout, m_storageBuffers->Layout(), m_textures->Layout()};
        constexpr vk::PushConstantRange pushRange{
            .stageFlags = ALL_SHADER_STAGES,
            .offset = 0,
            .size = sizeof(Common::PushConstantData)
        };
        m_pipelineLayout = vk::raii::PipelineLayout(
            context.GetDevice(),
            vk::PipelineLayoutCreateInfo{
                .setLayoutCount = static_cast<std::uint32_t>(setLayouts.size()),
                .pSetLayouts = setLayouts.data(),
                .pushConstantRangeCount = 1,
                .pPushConstantRanges = &pushRange
            }
        );

        m_lights = m_perFrame->Create(); // create new handle for the frame

        // the scene-data sets point at their slot's buffer once it exists (BeginFrame)
        const vk::DeviceSize alignment = context.GetPhysicalDevice().getProperties().limits.
                                                 minUniformBufferOffsetAlignment;
        m_sceneDataStride = (sizeof(Common::ShaderSceneData) + alignment - 1) / alignment * alignment;

        const vk::DescriptorPoolSize sceneDataPoolSize{
            .type = vk::DescriptorType::eUniformBufferDynamic,
            .descriptorCount = info.framesInFlight
        };
        m_sceneDataPool = vk::raii::DescriptorPool(
            context.GetDevice(),
            vk::DescriptorPoolCreateInfo{
                .flags = vk::DescriptorPoolCreateFlagBits::eFreeDescriptorSet,
                .maxSets = info.framesInFlight,
                .poolSizeCount = 1,
                .pPoolSizes = &sceneDataPoolSize
            }
        );
        const std::vector<vk::DescriptorSetLayout> sceneDataLayouts(info.framesInFlight, *m_sceneDataSetLayout);
        m_sceneDataSets = vk::raii::DescriptorSets(
            context.GetDevice(),
            vk::DescriptorSetAllocateInfo{
                .descriptorPool = *m_sceneDataPool,
                .descriptorSetCount = info.framesInFlight,
                .pSetLayouts = sceneDataLayouts.data()
            }
        );
        m_sceneDataBuffers.resize(info.framesInFlight);

        m_dynamicVertexBuffers.resize(info.framesInFlight);
        m_dynamicIndexBuffers.resize(info.framesInFlight);
    }

    Common::ShaderDesc DrawPass::VertexColorShaderAsset()
    {
        return Common::ShaderDesc{
            .moduleName = "vertex_color",
            .sourcePath = ROOT_PATH "/Assets/Shader/vertex_color.slang",
            .vertexEntry = "vMain",
            .fragmentEntry = "fMain"
        };
    }

    void DrawPass::BeginFrame(std::uint32_t frameSlot, const Render::PreparedFrame& frame)
    {
        ZoneScoped
        m_frameSlot = frameSlot;

        // the slot's buffer is not in use any more: grow it in place, and point the slot's set at the new one
        Buffer& buffer = m_sceneDataBuffers[frameSlot];
        const vk::DeviceSize needed = std::max<vk::DeviceSize>(frame.sceneData.size(), 1) * m_sceneDataStride;
        if (!buffer || buffer.GetSize() < needed)
        {
            buffer = Buffer::Create(
                m_context->GetAllocator(),
                BufferCreateOptions::Uniform(std::max(needed * 2, 8 * m_sceneDataStride))
            );

            const vk::DescriptorBufferInfo bufferInfo{
                .buffer = buffer.Get(),
                .offset = 0,
                .range = sizeof(Common::ShaderSceneData)
            };
            m_context->GetDevice().updateDescriptorSets(
                vk::WriteDescriptorSet{
                    .dstSet = *m_sceneDataSets[frameSlot],
                    .dstBinding = 0,
                    .dstArrayElement = 0,
                    .descriptorCount = 1,
                    .descriptorType = vk::DescriptorType::eUniformBufferDynamic,
                    .pBufferInfo = &bufferInfo
                },
                {}
            );
        }

        // all scene lights, through the storage buffer table (shaders: buffer_lights, scene.lightCount)
        m_lightCount = static_cast<std::uint32_t>(frame.lights.size());
        m_lightBuffer = m_perFrame->Write(m_lights, frameSlot, std::span<const Common::LightData>(frame.lights));

        // the frame's dynamic geometry; the slot's buffers are not in use any more, so a small one is replaced
        const auto writeStream = [this](Buffer& stream, const void* data, vk::DeviceSize byteSize, bool isIndex)
        {
            if (byteSize == 0)
                return;
            if (!stream || stream.GetSize() < byteSize)
            {
                const vk::DeviceSize capacity = std::max<vk::DeviceSize>(byteSize * 2, 64 * 1024);
                stream = Buffer::Create(
                    m_context->GetAllocator(),
                    isIndex
                        ? BufferCreateOptions::Index(capacity, MemoryAccess::Dynamic)
                        : BufferCreateOptions::Vertex(capacity, MemoryAccess::Dynamic)
                );
            }
            stream.Write(data, byteSize);
        };
        writeStream(
            m_dynamicVertexBuffers[frameSlot],
            frame.dynamicVertexData.data(),
            frame.dynamicVertexData.size(),
            false
        );
        writeStream(
            m_dynamicIndexBuffers[frameSlot],
            frame.dynamicIndices.data(),
            frame.dynamicIndices.size() * sizeof(std::uint32_t),
            true
        );

        for (std::size_t sceneDataIndex = 0; sceneDataIndex < frame.sceneData.size(); ++sceneDataIndex)
        {
            Common::ShaderSceneData sceneData = frame.sceneData[sceneDataIndex];
            sceneData.lightCount = m_lightCount;
            const vk::DeviceSize offset = sceneDataIndex * m_sceneDataStride;
            if (offset > std::numeric_limits<std::uint32_t>::max())
            {
                throw std::runtime_error("Scene uniform dynamic offset exceeds Vulkan's uint32 limit.");
            }
            buffer.Write(&sceneData, sizeof(sceneData), offset);
        }
    }

    GraphicsPipelineDesc DrawPass::MakePipelineDesc(
        const ShaderGroup& shaders,
        vk::Format colorFormat,
        vk::Format depthFormat,
        bool transparent) const
    {
        ZoneScoped
        constexpr auto binding = Vertex::P3N3UV2::GetBindingDescription();
        constexpr auto attributes = Vertex::P3N3UV2::GetAttributeDescription();

        // Depth range 0..1, cleared to 1.0, so "less" keeps the nearest fragment
        const bool hasDepth = depthFormat != vk::Format::eUndefined;
        return GraphicsPipelineDesc{
            .shaders = shaders,
            .layout = *m_pipelineLayout,
            .vertexLayout = VertexLayout{
                .bindings = {binding},
                .attributes = {attributes.begin(), attributes.end()}
            },
            // tessellation draws patches, not triangles
            .topology = shaders.HasTessellation()
                            ? vk::PrimitiveTopology::ePatchList
                            : vk::PrimitiveTopology::eTriangleList,
            .raster = RasterState{
                .polygonMode = vk::PolygonMode::eFill,
                .cullMode = vk::CullModeFlagBits::eBack,
                .frontFace = vk::FrontFace::eCounterClockwise // the viewport's Y is flipped
            },
            .depth = DepthState{
                .testEnable = hasDepth,
                .writeEnable = hasDepth && !transparent, // transparent objects test against the opaque ones only
                .compareOp = vk::CompareOp::eLess
            },
            .colorFormats = {colorFormat},
            .colorBlend = {transparent ? BlendMode::AlphaBlend : BlendMode::Opaque},
            // No stencil: the pass attaches depth only, and the pipeline's formats must match the rendering info.
            .depthFormat = depthFormat,
            .samples = vk::SampleCountFlagBits::e1
        };
    }

    DrawPass::MeshInterface DrawPass::InterfaceOf(const Common::DynamicMeshData& mesh)
    {
        ZoneScoped
        using Droplet::Common::VertexFormat;
        const auto formatAt = [&mesh](std::uint32_t location) -> std::optional<VertexFormat>
        {
            const auto attribute = std::ranges::find(mesh.attributes, location, &Common::VertexAttribute::location);
            return attribute != mesh.attributes.end() ? std::optional{attribute->format} : std::nullopt;
        };
        const bool fits = std::ranges::all_of(
            mesh.attributes,
            [&mesh](const Common::VertexAttribute& attribute)
            {
                return attribute.offset + FormatBytes(attribute.format) <= mesh.vertexStride;
            }
        );
        if (!fits || formatAt(0) != VertexFormat::Float3)
            return MeshInterface::None;
        if (formatAt(1) == VertexFormat::Float3 && formatAt(2) == VertexFormat::Float2)
            return MeshInterface::Scene;
        // particles: centre, colour, size (width, height), rotation; must precede VertexColor, which also matches colour at 1
        if (mesh.topology == Common::MeshTopology::Points &&
            formatAt(1) == VertexFormat::Float4 && formatAt(2) == VertexFormat::Float2 && formatAt(3) ==
            VertexFormat::Float1)
            return MeshInterface::Particle;
        if (formatAt(1) == VertexFormat::Float4 || formatAt(1) == VertexFormat::UNorm8x4)
            return MeshInterface::VertexColor;
        return MeshInterface::None;
    }

    GraphicsPipelineDesc DrawPass::MakeMeshPipelineDesc(
        const ShaderGroup& shaders,
        const Common::DynamicMeshData& mesh,
        vk::Format colorFormat,
        vk::Format depthFormat,
        bool transparent) const
    {
        ZoneScoped
        const MeshInterface meshInterface = InterfaceOf(mesh);
        const bool vertexColor = meshInterface == MeshInterface::VertexColor;
        const bool particle = meshInterface == MeshInterface::Particle;
        GraphicsPipelineDesc desc = MakePipelineDesc(
            shaders,
            colorFormat,
            depthFormat,
            transparent || vertexColor || particle
        );

        desc.vertexLayout.bindings = {
            vk::VertexInputBindingDescription{
                .binding = 0,
                .stride = mesh.vertexStride,
                .inputRate = vk::VertexInputRate::eVertex
            }
        };
        desc.vertexLayout.attributes.clear();

        for (const Common::VertexAttribute& attribute : mesh.attributes)
        {
            desc.vertexLayout.attributes.push_back(
                {
                    .location = attribute.location, .binding = 0, .format = ToVk(attribute.format),
                    .offset = attribute.offset
                }
            );
        }
        if (mesh.topology == Common::MeshTopology::Points)
        {
            desc.topology = vk::PrimitiveTopology::ePointList;
        }
        if (particle)
        {
            // the geometry shader expands each point into a quad facing the view: both faces are visible
            desc.raster.cullMode = vk::CullModeFlagBits::eNone;
        }
        if (mesh.topology == Common::MeshTopology::Lines)
        {
            // as wide as production's debug lines were, where the device allows
            constexpr float DEBUG_LINE_WIDTH = 1.5f;
            desc.topology = vk::PrimitiveTopology::eLineList;
            desc.raster.lineWidth = std::min(DEBUG_LINE_WIDTH, m_context->GetMaxLineWidth());
        }
        if (vertexColor)
        {
            // as production's debug drawing: both faces, depth written where tested, equal depths pass
            desc.raster.cullMode = vk::CullModeFlagBits::eNone;
            desc.depth.writeEnable = desc.depth.testEnable;
            desc.depth.compareOp = vk::CompareOp::eLessOrEqual;
        }
        if (!mesh.depthTest)
        {
            desc.depth.testEnable = false;
            desc.depth.writeEnable = false;
        }
        return desc;
    }

    std::uint32_t DrawPass::TextureIndexOf(const Render::ImageBinding& binding) const
    {
        if (const Render::TextureHandle* textureHandle = std::get_if<Render::TextureHandle>(&binding))
        {
            if (const GpuTexture* texture = m_gpu->Find(*textureHandle))
                return texture->slot.Index();
        }
        else if (const Render::TargetHandle* targetHandle = std::get_if<Render::TargetHandle>(&binding))
        {
            if (const GpuRenderTarget* target = m_gpu->Find(*targetHandle))
                return target->slot.Index();
        }

        // stale handle: the placeholder texture, so the missing image is obvious
        return m_gpu->Find(m_gpu->PlaceholderTexture())->slot.Index();
    }

    void DrawPass::BindSceneData(vk::CommandBuffer cmd, std::uint32_t p_index) const
    {
        const vk::DeviceSize offset = static_cast<vk::DeviceSize>(p_index) * m_sceneDataStride;
        if (offset > std::numeric_limits<std::uint32_t>::max())
        {
            throw std::runtime_error("Scene uniform dynamic offset exceeds Vulkan's uint32 limit.");
        }
        cmd.bindDescriptorSets(
            vk::PipelineBindPoint::eGraphics,
            *m_pipelineLayout,
            0,
            *m_sceneDataSets[m_frameSlot],
            static_cast<std::uint32_t>(offset)
        );
    }

    void DrawPass::PushMaterialIndices(
        vk::CommandBuffer cmd,
        const PipelineLibrary& pipelines,
        Render::PipelineHandle pipeline,
        const Render::ImageBinding& texture,
        const std::vector<Render::NamedImageBinding>& materialTextures,
        const std::vector<Render::NamedBufferBinding>& materialBuffers)
    {
        const std::uint32_t whiteTextureIndex = TextureIndexOf(Render::ImageBinding{m_gpu->WhiteTexture()});
        for (const PipelineIndexBinding& indexBinding : pipelines.IndexBindings(pipeline))
        {
            std::uint32_t index = 0;
            if (indexBinding.binding.kind == ShaderIndexKind::Texture)
            {
                const auto namedBinding = std::ranges::find(
                    materialTextures, indexBinding.binding.name, &Render::NamedImageBinding::name);
                if (namedBinding != materialTextures.end())
                {
                    index = TextureIndexOf(namedBinding->image);
                }
                else if (indexBinding.binding.name == "default")
                {
                    index = TextureIndexOf(texture);
                }
                else
                {
                    index = whiteTextureIndex;
                }
            }
            else if (indexBinding.binding.name == "lights")
            {
                index = m_lightBuffer;
            }
            else
            {
                const auto namedBinding = std::ranges::find(
                    materialBuffers, indexBinding.binding.name, &Render::NamedBufferBinding::name);
                if (namedBinding != materialBuffers.end())
                {
                    index = namedBinding->index;
                }
            }

            cmd.pushConstants<std::uint32_t>(
                *m_pipelineLayout,
                // The pipeline layout exposes this byte range to every graphics stage, so Vulkan requires every
                // write to include the full range stage mask, even when reflection found the field in one stage.
                ALL_SHADER_STAGES,
                indexBinding.binding.offset,
                index
            );
        }
    }

    void DrawPass::Record(
        vk::CommandBuffer cmd,
        vk::Extent2D extent,
        const Render::DrawList& list,
        [[maybe_unused]] std::uint32_t viewIndex,
        const PipelineLibrary& pipelines,
        DrawFilter filter)
    {
        ZoneScoped
        // Same Y flip as the existing scene pass: negative height with the origin moved to the bottom.
        const vk::Viewport viewport{
            .x = 0.0f,
            .y = static_cast<float>(extent.height),
            .width = static_cast<float>(extent.width),
            .height = -static_cast<float>(extent.height),
            .minDepth = 0.0f,
            .maxDepth = 1.0f
        };
        const vk::Rect2D scissor{
            .offset = {
                .x = 0,
                .y = 0
            },
            .extent = extent
        };
        cmd.setViewport(0, viewport);
        cmd.setScissor(0, scissor);

        // the storage buffers and texture table stay bound; each draw selects its own scene uniform
        cmd.bindDescriptorSets(
            vk::PipelineBindPoint::eGraphics,
            *m_pipelineLayout,
            1,
            m_storageBuffers->Set(m_frameSlot),
            {}
        );
        cmd.bindDescriptorSets(
            vk::PipelineBindPoint::eGraphics,
            *m_pipelineLayout,
            2,
            m_textures->Set(m_frameSlot),
            {}
        );

        const auto push = [&](
            Render::PipelineHandle pipeline,
            std::uint32_t sceneDataIndex,
            const Render::ImageBinding& texture,
            const std::vector<Render::NamedImageBinding>& materialTextures,
            const std::vector<Render::NamedBufferBinding>& materialBuffers)
        {
            BindSceneData(cmd, sceneDataIndex);
            PushMaterialIndices(cmd, pipelines, pipeline, texture, materialTextures, materialBuffers);
        };

        Render::PipelineHandle boundPipeline{};
        const auto bindPipeline = [&](Render::PipelineHandle handle)
        {
            if (handle == boundPipeline)
                return true;
            const GraphicsPipeline* pipeline = pipelines.Find(handle);
            if (!pipeline)
                return false;
            pipeline->Bind(cmd);
            boundPipeline = handle;
            return true;
        };

        // objects and kept dynamic meshes: items are sorted by pipeline, then mesh
        const GpuMesh* boundMesh = nullptr;
        const auto drawItems = [&](const std::vector<Render::DrawItem>& items)
        {
            for (const Render::DrawItem& item : items)
            {
                if (filter == DrawFilter::SkipRenderTargetTextures
                    && std::holds_alternative<Render::TargetHandle>(item.texture))
                {
                    continue;
                }

                // Prepare resolved every handle this frame, so these lookups only fail for a list kept past its frame
                // (a stale handle): skip rather than crash, or draw with a pipeline whose attachment formats need not match
                const GpuMesh* mesh = m_gpu->Find(item.mesh);
                if (!mesh || !bindPipeline(item.pipeline))
                {
                    continue;
                }
                push(item.pipeline, item.sceneDataIndex, item.texture, item.materialTextures, item.materialBuffers);

                // don't rebind if we're already using this mesh
                if (mesh != boundMesh)
                {
                    cmd.bindVertexBuffers(0, mesh->vertexBuffer.Get(), vk::DeviceSize{0});
                    if (mesh->indexCount != 0)
                    {
                        cmd.bindIndexBuffer(mesh->indexBuffer.Get(), 0, mesh->indexType);
                    }
                    boundMesh = mesh;
                }

                if (mesh->indexCount == 0)
                {
                    cmd.draw(mesh->vertexCount, 1, 0, 0); // drawn in vertex order
                }
                else
                {
                    cmd.drawIndexed(mesh->indexCount, 1, 0, 0, 0);
                }
            }
        };
        {
            const GpuZone zone{m_context->GetGpuProfiler(), QueueKind::Graphics, cmd, "Draw kept meshes"};
            drawItems(list.items);
        }

        // dynamic geometry, from this frame's stream buffers (BeginFrame)
        if (!list.dynamicItems.empty())
        {
            const GpuZone zone{m_context->GetGpuProfiler(), QueueKind::Graphics, cmd, "Draw streamed meshes"};
            const Buffer& vertexStream = m_dynamicVertexBuffers[m_frameSlot];
            const Buffer& indexStream = m_dynamicIndexBuffers[m_frameSlot];
            if (indexStream)
                cmd.bindIndexBuffer(indexStream.Get(), 0, vk::IndexType::eUint32);
            std::uint32_t boundVertexOffset = ~0u;
            for (const Render::DynamicDrawItem& item : list.dynamicItems)
            {
                if (!vertexStream || (item.indexed && !indexStream))
                    break; // nothing was written this frame: a list kept past its frame
                if (!bindPipeline(item.pipeline))
                    continue;
                push(
                    item.pipeline,
                    item.sceneDataIndex,
                    item.material,
                    item.materialTextures,
                    item.materialBuffers);

                if (item.vertexByteOffset != boundVertexOffset)
                {
                    cmd.bindVertexBuffers(0, vertexStream.Get(), vk::DeviceSize{item.vertexByteOffset});
                    boundVertexOffset = item.vertexByteOffset;
                }
                if (item.indexed)
                    cmd.drawIndexed(item.count, 1, item.first, 0, 0);
                else
                    cmd.draw(item.count, 1, item.first, 0);
            }
        }
        
        // the streamed meshes above bound their own vertex and index buffers
        boundMesh = nullptr;

        // kept dynamic meshes without depth test, over everything
        {
            const GpuZone zone{m_context->GetGpuProfiler(), QueueKind::Graphics, cmd, "Draw late meshes (no depth)"};
            drawItems(list.lateItems);
        }
    }
}
