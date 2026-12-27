/// @file Prepare.cpp
/// @brief Vulkan::Prepare implementation: GUIDs to GPU handles (or fallbacks), and a draw list per view.
#include "Graphics/Vulkan/Frame/Prepare.hpp"
#include "Graphics/Vulkan/Resources/MeshVertex.hpp"

#include <algorithm>
#include <array>
#include <format>
#include <print>
#include <span>
#include <tuple>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>


using namespace Droplet;
using namespace Droplet::Graphics;

namespace
{
    /// @brief TargetHandle for `targetId`, or an invalid handle if the world has no description for it.
    Render::TargetHandle ResolveTarget(
        GUID targetId,
        const std::unordered_map<GUID, Render::TargetHandle>& targetHandles)
    {
        const auto targetIt = targetHandles.find(targetId);
        return targetIt != targetHandles.end() ? targetIt->second : Render::TargetHandle{};
    }

    /// @brief The image an object shows: missing is the placeholder, none at all is white
    Render::ImageBinding ResolveImage(
        const Common::TextureData& texture,
        Vulkan::GpuResourceManager& gpu,
        const std::unordered_map<GUID, Render::TargetHandle>& targetHandles)
    {
        if (texture.GUID == C_INVALID_GUID)
        {
            return gpu.WhiteTexture(); // no texture on purpose: not a missing one
        }
        if (!texture.isRenderTarget)
        {
            return gpu.ResolveTexture(texture.GUID);
        }
        if (const Render::TargetHandle target = ResolveTarget(texture.GUID, targetHandles); target.IsValid())
        {
            return target;
        }
        if (const Render::TargetHandle idle = gpu.FindTarget(texture.GUID); idle.IsValid())
        {
            return idle; // its last image
        }
        return gpu.PlaceholderTexture(); // never rendered
    }

    /// @brief A target that a view samples as its history (last frame's copy) instead.
    struct HistorySubstitute
    {
        Render::TargetHandle target;
        Render::TargetHandle history; ///< invalid: none could be created
    };

    /// @brief Where a dynamic draw ended up in the frame's packed geometry
    struct PackedDynamicDraw
    {
        bool packed = false; ///< false: malformed (wrong size, or an index past its vertices), not drawn
        std::uint32_t vertexByteOffset = 0;
        bool indexed = false;
        std::uint32_t first = 0;
        std::uint32_t count = 0;
    };

    /**
     * @brief Packs every streamed dynamic mesh a drawn camera shows into `frame`, once
     * @details Vertices are grouped by stride (one vertex buffer offset per stride). Indices are made relative to the
     *          start of their group's vertices. Malformed meshes are left out
     * @returns Where each packed mesh ended up on the map
     */
    std::unordered_map<const Common::DynamicMeshData*, PackedDynamicDraw> PackStreamedMeshes(
        const Render::RenderWorld& world,
        std::span<const Render::ViewPlan> plans,
        Render::PreparedFrame& frame)
    {
        std::vector<const Common::DynamicMeshData*> meshes;
        std::vector<std::uint32_t> strides;

        // look at the dynamic meshes each camera draws and store their strides
        for (std::size_t cameraIndex = 0; cameraIndex < world.cameras.size(); ++cameraIndex)
        {
            if (!plans[cameraIndex].drawn)
            {
                continue;
            }

            for (const Common::RenderData& object : world.cameras[cameraIndex].renderData)
            {
                const Common::DynamicMeshData* mesh = object.dynamicMesh.get();
                if (!mesh || mesh->id != Droplet::C_INVALID_GUID || std::ranges::find(meshes, mesh) != meshes.end())
                {
                    continue;
                }

                meshes.push_back(mesh);

                if (std::ranges::find(strides, mesh->vertexStride) == strides.end())
                {
                    strides.push_back(mesh->vertexStride);
                }
            }
        }


        std::unordered_map<const Common::DynamicMeshData*, PackedDynamicDraw> packed; // avoid duplicate work
        
        for (const std::uint32_t stride : strides)
        {
            frame.dynamicVertexData.resize((frame.dynamicVertexData.size() + 15) / 16 * 16); // pack tightly, ensure alignment
            const auto groupStart       = static_cast<std::uint32_t>(frame.dynamicVertexData.size());
            std::uint32_t groupVertices = 0;

            for (const Common::DynamicMeshData* mesh : meshes)
            {
                if (mesh->vertexStride != stride || stride == 0 || mesh->vertexData.empty() ||
                    mesh->vertexData.size() % stride != 0)
                {
                    continue;
                }
                const auto meshVertices = static_cast<std::uint32_t>(mesh->vertexData.size() / stride);
                if (std::ranges::any_of(
                    mesh->indices,
                    [meshVertices](std::uint32_t index)
                    {
                        return index >= meshVertices;
                    }
                ))
                {
                    continue;
                }

                frame.dynamicVertexData.insert(
                    frame.dynamicVertexData.end(),
                    mesh->vertexData.begin(),
                    mesh->vertexData.end()
                );

                PackedDynamicDraw& result = packed[mesh];
                result.packed             = true;
                result.vertexByteOffset   = groupStart;

                if (mesh->indices.empty())
                {
                    result.first = groupVertices;
                    result.count = meshVertices;
                }
                else
                {
                    result.indexed = true;
                    result.first   = static_cast<std::uint32_t>(frame.dynamicIndices.size());
                    result.count   = static_cast<std::uint32_t>(mesh->indices.size());
                    for (const std::uint32_t index : mesh->indices)
                    {
                        frame.dynamicIndices.push_back(groupVertices + index);
                    }
                }
                groupVertices += meshVertices;
            }
        }
        return packed;
    }

    /// @brief A key for reporting a dynamic mesh once: its id, or its layout if it is streamed
    std::uint64_t ReportKey(const Common::DynamicMeshData& mesh)
    {
        if (mesh.id != Droplet::C_INVALID_GUID)
        {
            return mesh.id;
        }
        std::uint64_t key = mesh.vertexStride;
        // hash vertex attributes into a unique key
        for (const Common::VertexAttribute& attribute : mesh.attributes)
        {
            key = key * 1099511628211ull ^ (attribute.location << 16 | static_cast<std::uint32_t>(attribute.format) << 8
                                            | attribute.offset);
        }
        return key;
    }

    /// @brief Orders a view's dynamic items in order: opaque, then blended, then no depth test. Merges neighbours that share all state
    ///        and follow each other in the packed geometry. One draw call each
    void BatchDynamicItems(
        std::vector<std::pair<std::uint32_t, Render::DynamicDrawItem>>& rankedItems,
        std::vector<Render::DynamicDrawItem>& items)
    {
        std::ranges::stable_sort(rankedItems, {}, &std::pair<std::uint32_t, Render::DynamicDrawItem>::first);
        for (auto& [rank, item] : rankedItems)
        {
            if (!items.empty())
            {
                Render::DynamicDrawItem& previous = items.back();
                if (previous.pipeline == item.pipeline && previous.texture == item.texture &&
                    previous.model == item.model && previous.vertexByteOffset == item.vertexByteOffset &&
                    glm::all(glm::equal(previous.color, item.color)) &&
                    previous.effectStrength == item.effectStrength &&
                    previous.indexed == item.indexed && previous.first + previous.count == item.first)
                {
                    previous.count += item.count;
                    continue;
                }
            }
            items.push_back(item);
        }
    }

    /// @brief What a dynamic mesh's pipeline depends on: stride, attributes, topology and depth test, hashed. Never 0.
    std::uint64_t LayoutKey(const Common::DynamicMeshData& mesh)
    {
        std::uint64_t key = 14695981039346656037ull ^ mesh.vertexStride;
        for (const Common::VertexAttribute& attribute : mesh.attributes)
        {
            key = (key ^ (std::uint64_t{ attribute.location } << 40
                          | std::uint64_t{ static_cast<std::uint8_t>(attribute.format) } << 32 | attribute.offset))
                  * 1099511628211ull;
        }
        key = (key ^ (static_cast<std::uint64_t>(mesh.topology) << 1 | (mesh.depthTest ? 1u : 0u))) * 1099511628211ull;
        return key == 0 ? 1 : key;
    }

    /// @brief Orders a list of items: texture > render targets > unresolved/invalid texture handle > meshes
    /// @param items list of items to be sorted
    /// @warning order of items gets changed
    void SortForBinding(std::vector<Render::DrawItem>& items)
    {
        const auto sortKey = [](const Render::DrawItem& item)
        {
            std::uint32_t rank         = 2u;
            std::uint32_t textureIndex = 0u;
            // item.texture can be either a texture or a render target, never both
            if (const Render::TextureHandle* texture = std::get_if<Render::TextureHandle>(&item.texture);
                texture && texture->IsValid())
            {
                rank         = 0u;
                textureIndex = texture->index;
            }
            else if (const Render::TargetHandle* target = std::get_if<Render::TargetHandle>(&item.texture))
            {
                rank         = 1u;
                textureIndex = target->index;
            }
            return std::tuple{ item.pipeline.index, item.mesh.index, rank, textureIndex, item.mesh.index };
        };

        std::ranges::stable_sort(
            items,
            [&](const Render::DrawItem& lhs, const Render::DrawItem& rhs)
            {
                return sortKey(lhs) < sortKey(rhs);
            }
        );
    }

    /// @brief What every view of a frame is prepared with
    struct FrameInputs
    {
        const Vulkan::PrepareContext& context;
        const std::unordered_map<GUID, Render::TargetHandle>& targetHandles;
        const std::unordered_map<const Common::DynamicMeshData*, PackedDynamicDraw>& packedStreamed;
        Vulkan::ShaderGroup defaultShaders;
        Vulkan::DrawPass::RenderModeState renderMode;
        bool vertexColorReady = false; ///< the vertex colour shader is compiled
    };

    /// @brief A view being prepared: its list, and the draws that are ordered once all of them are known
    struct ViewInProgress
    {
        vk::Format colorFormat; ///< of the view's target
        Render::DrawList list;
        std::vector<HistorySubstitute> substitutes{}; ///< targets the view samples as last frame's copy
        /// with their squared distance to the camera
        std::vector<std::pair<float, Render::DrawItem>> transparentItems{};
        std::vector<std::pair<std::uint32_t, Render::DynamicDrawItem>> rankedDynamic{};
    };

    /// @brief A render target for every drawn camera that is not stacked onto another
    std::unordered_map<GUID, Render::TargetHandle> CreateTargets(
        const Render::RenderWorld& world,
        std::span<const Render::ViewPlan> plans,
        Vulkan::GpuResourceManager& gpu)
    {
        std::unordered_map<GUID, Render::TargetHandle> targetHandles;
        for (std::size_t cameraIndex = 0; cameraIndex < world.cameras.size(); ++cameraIndex)
        {
            if (plans[cameraIndex].drawn && !plans[cameraIndex].stacked)
            {
                const Common::RenderTargetDesc& desc = world.cameras[cameraIndex].target;
                targetHandles.emplace(desc.id, gpu.GetOrCreateTarget(desc));
            }
        }
        return targetHandles;
    }

    /// @brief Compiles the vertex colour shader if a dynamic mesh needs it
    /// @returns Whether it can be drawn with
    bool PrepareVertexColorShader(const Render::RenderWorld& world, const Vulkan::PrepareContext& context)
    {
        const bool used = std::ranges::any_of(
            world.cameras,
            [](const Common::CameraRenderData& camera)
            {
                return std::ranges::any_of(
                    camera.renderData,
                    [](const Common::RenderData& object)
                    {
                        return object.dynamicMesh && Vulkan::DrawPass::InterfaceOf(*object.dynamicMesh) ==
                               Vulkan::DrawPass::MeshInterface::VertexColor;
                    }
                );
            }
        );

        return used && context.shaders.GetOrCreate(
                   Vulkan::DrawPass::VERTEX_COLOR_SHADER,
                   Vulkan::DrawPass::VertexColorShaderAsset()
               );
    }

    /// @brief The drawn cameras in draw order: per target, the base camera first and its overlays stacked on top
    std::vector<std::size_t> DrawOrder(const Render::RenderWorld& world, std::span<const Render::ViewPlan> plans)
    {
        std::vector<std::size_t> cameraOrder;

        for (std::size_t cameraIndex = 0; cameraIndex < world.cameras.size(); ++cameraIndex)
        {
            if (plans[cameraIndex].drawn)
            {
                cameraOrder.push_back(cameraIndex);
            }
        }

        std::ranges::stable_sort(
            cameraOrder,
            {},
            [&](std::size_t index)
            {
                return std::pair{ plans[index].sceneView, plans[index].stackOrder };
            }
        );

        return cameraOrder;
    }

    /// @brief A view's draw list without any draws or reads
    Render::DrawList MakeDrawList(
        const Render::RenderWorld& world,
        const Common::CameraRenderData& rData,
        const Render::ViewPlan& plan,
        Render::TargetHandle target,
        Vulkan::GpuResourceManager& gpu,
        bool overdraw)
    {
        const auto settings = std::ranges::find(world.viewSettings, rData.target.id, &Render::ViewSettings::targetId);

        return Render::DrawList{
            .name = settings != world.viewSettings.end()
                        ? settings->name
                        : std::format("Camera {:016x}", rData.target.id),
            .view           = rData.camera.GetViewMatrix(),
            .proj           = rData.camera.GetProjectionMatrix(),
            .clearColor     = overdraw ? glm::vec4(0.0f, 0.0f, 0.0f, 1.0f) : rData.clearColor,
            .cameraPosition = rData.camera.GetPosition(),
            .cameraForward  = glm::normalize(rData.camera.GetForward()),
            .target         = target,
            .history        = plan.needsHistory
                           ? gpu.GetOrCreateHistory(target)
                           : Render::TargetHandle{},
            .stacked = plan.stacked,
            .effects = overdraw
                           ? std::vector<Common::PostEffectDesc>{}
                           : (settings != world.viewSettings.end() && !settings->effects.empty()
                                  ? settings->effects
                                  : rData.postEffects),
        };
    }

    /// @brief Adds the targets a view reads: other views' this frame, and the ones it samples as last frame's copy
    void AddReads(const Render::ViewPlan& plan, const FrameInputs& inputs, ViewInProgress& view)
    {
        // other views' targets, this frame's contents
        for (const GUID readId : plan.readIds)
        {
            if (const Render::TargetHandle read = ResolveTarget(readId, inputs.targetHandles); read.IsValid())
            {
                view.list.reads.push_back(read);
            }
        }

        // targets sampled as last frame's copy: the view's own (a view cannot sample what it draws into), and reads
        // that would close a loop between views (the same history the other view refreshes)
        view.substitutes.push_back({ .target = view.list.target, .history = view.list.history });

        for (const GUID previousId : plan.previousReadIds)
        {
            const Render::TargetHandle previous = ResolveTarget(previousId, inputs.targetHandles);
            if (!previous.IsValid())
            {
                continue;
            }
            const Render::TargetHandle history = inputs.context.gpu.GetOrCreateHistory(previous);

            view.substitutes.push_back({ .target = previous, .history = history });

            if (history.IsValid())
            {
                view.list.previousReads.push_back(history);
            }
        }
    }

    /// @brief The image a view samples for a texture: a target it draws into, or reads across a loop, is sampled as
    ///        its history; an idle target is added to its reads
    Render::ImageBinding SampledImage(
        const Common::TextureData& texture,
        const FrameInputs& inputs,
        ViewInProgress& view)
    {
        Vulkan::GpuResourceManager& gpu = inputs.context.gpu;

        Render::ImageBinding image = ResolveImage(texture, gpu, inputs.targetHandles);
        if (const Render::TargetHandle* sampledTarget = std::get_if<Render::TargetHandle>(&image))
        {
            const auto substitute = std::ranges::find(view.substitutes, *sampledTarget, &HistorySubstitute::target);
            if (substitute != view.substitutes.end())
            {
                image = substitute->history.IsValid()
                            ? Render::ImageBinding{ substitute->history }
                            : Render::ImageBinding{ gpu.PlaceholderTexture() };
            }
            else if (std::ranges::find(view.list.reads, *sampledTarget) == view.list.reads.end())
            {
                view.list.reads.push_back(*sampledTarget); // idle target
            }
        }
        return image;
    }

    /// @brief The shader stages an object asks for
    Vulkan::ShaderGroup ShadersOf(const Common::RenderData& source)
    {
        return Vulkan::ShaderGroup{
            .vertex         = source.vsData.guid,
            .tessControl    = source.tcsData.guid,
            .tessEvaluation = source.tesData.guid,
            .geometry       = source.gsData.guid,
            .fragment       = source.fsData.guid
        };
    }

    /// @brief Adds a scene draw: opaque ones are sorted for binding, blended ones are drawn after them, farthest first
    void AddDrawItem(Render::DrawItem item, bool blended, ViewInProgress& view)
    {
        if (blended)
        {
            const glm::vec3 offset = glm::vec3(item.model[3]) - view.list.cameraPosition;
            view.transparentItems.emplace_back(glm::dot(offset, offset), std::move(item));
        }
        else
        {
            view.list.items.push_back(std::move(item));
        }
    }

    /// @brief Adds a text draw: its glyphs are appended to the frame's glyph instances
    void AddText(
        const Common::RenderData& source,
        const FrameInputs& inputs,
        Render::PreparedFrame& frame,
        ViewInProgress& view)
    {
        ZoneScopedN("Text / PrepareDraw")

        if (inputs.renderMode.overdraw)
        {
            return;
        }

        const Vulkan::PrepareContext& context = inputs.context;
        const Common::TextData& text          = *source.textData;

        if (!text.glyphInstances || text.glyphInstances->empty())
        {
            return;
        }

        const Render::TextureHandle fontTexture = context.gpu.FindTexture(text.fontGUID);
        if (!fontTexture.IsValid())
        {
            return;
        }

        const auto& instances = *text.glyphInstances;
        if (instances.size() > std::numeric_limits<uint32_t>::max() - frame.glyphInstances.size())
        {
            throw std::runtime_error("Too many glyph instances in prepared frame.");
        }

        const auto firstInstance = static_cast<uint32_t>(frame.glyphInstances.size());

        frame.glyphInstances.insert(frame.glyphInstances.end(), instances.begin(), instances.end());

        // looked up by a small key. The description is only built the first time
        const Vulkan::PipelineKey textKey{
            .shaders = Vulkan::ShaderGroup{
                .vertex   = Vulkan::TextPass::SHADER_ID,
                .fragment = Vulkan::TextPass::SHADER_ID
            },
            .colorFormat = view.colorFormat,
            .depthFormat = context.depthFormat
        };
        const auto pipeline = context.pipelines.GetOrCreate(
            textKey,
            [&]
            {
                return context.textPass.MakePipelineDesc(view.colorFormat, context.depthFormat);
            }
        );

        view.list.textItems.push_back(
            Render::TextDrawItem{
                .model          = source.transform,
                .color          = text.color * source.color,
                .effectStrength = source.effectStrength,
                .pipeline       = pipeline,
                .fontTexture    = fontTexture,
                .firstInstance  = firstInstance,
                .instanceCount  = static_cast<uint32_t>(instances.size())
            }
        );
    }

    /// @brief The shaders a dynamic mesh is drawn with; invalid if none can draw it
    Vulkan::ShaderGroup DynamicMeshShaders(
        const Common::RenderData& source,
        Vulkan::DrawPass::MeshInterface meshInterface,
        const FrameInputs& inputs)
    {
        if (meshInterface == Vulkan::DrawPass::MeshInterface::VertexColor)
        {
            return Vulkan::ShaderGroup{
                .vertex   = Vulkan::DrawPass::VERTEX_COLOR_SHADER,
                .fragment = Vulkan::DrawPass::VERTEX_COLOR_SHADER
            };
        }

        // particles have their own vertex layout, so scene shaders cannot stand in for them
        const bool particle                = meshInterface == Vulkan::DrawPass::MeshInterface::Particle;
        const Vulkan::ShaderGroup fallback = particle ? Vulkan::ShaderGroup() : inputs.defaultShaders;

        return inputs.context.shaders.Resolve(ShadersOf(source), fallback);
    }

    /// @brief Adds a dynamic mesh: a resident one as a scene draw, a streamed one from the frame's packed geometry
    void AddDynamicMesh(const Common::RenderData& source, const FrameInputs& inputs, ViewInProgress& view)
    {
        const Vulkan::PrepareContext& context = inputs.context;
        const Common::DynamicMeshData& mesh   = *source.dynamicMesh;

        const Vulkan::DrawPass::MeshInterface meshInterface = Vulkan::DrawPass::InterfaceOf(mesh);
        if (meshInterface == Vulkan::DrawPass::MeshInterface::None)
        {
            if (context.reportedMeshes.insert(ReportKey(mesh)).second)
            {
                std::println(
                    "Prepare: dynamic mesh {:016x} has a vertex layout no built-in shader reads (position "
                    "float3 at 0, then normal float3 and uv float2, or a float4 or unorm8x4 colour). Not drawn",
                    mesh.id
                );
            }
            return;
        }

        const bool vertexColor = meshInterface == Vulkan::DrawPass::MeshInterface::VertexColor;
        const bool particle    = meshInterface == Vulkan::DrawPass::MeshInterface::Particle;
        if (vertexColor && !inputs.vertexColorReady)
        {
            return;
        }

        const Vulkan::ShaderGroup shaders = DynamicMeshShaders(source, meshInterface, inputs);
        if (!shaders.IsValid())
        {
            return;
        }
        Vulkan::ShaderGroup pipelineShaders = shaders;
        if (inputs.renderMode.overdraw)
        {
            pipelineShaders.fragment = Vulkan::DrawPass::OVERDRAW_SHADER;
        }

        const Render::ImageBinding texture = vertexColor
                                                 ? Render::ImageBinding{ context.gpu.WhiteTexture() }
                                                 : SampledImage(source.texData, inputs, view);
        const Vulkan::PipelineKey key{
            .shaders      = pipelineShaders,
            .vertexLayout = LayoutKey(mesh),
            .colorFormat  = view.colorFormat,
            .depthFormat  = context.depthFormat,
            .polygonMode  = inputs.renderMode.polygonMode,
            .overdraw     = inputs.renderMode.overdraw,
            .transparent  = source.transparent
        };
        const Render::PipelineHandle pipeline = context.pipelines.GetOrCreate(
            key,
            [&]
            {
                return context.scenePass.MakeMeshPipelineDesc(
                    pipelineShaders,
                    mesh,
                    view.colorFormat,
                    context.depthFormat,
                    source.transparent,
                    inputs.renderMode.overdraw,
                    key.polygonMode
                );
            }
        );
        const bool blended = vertexColor || particle || source.transparent;

        if (mesh.id != C_INVALID_GUID)
        {
            // kept on the GPU: uploaded before Prepare
            const Render::MeshHandle handle = context.gpu.FindDynamicMesh(mesh.id);
            if (!handle.IsValid())
            {
                return;
            }

            Render::DrawItem item{
                .model          = source.transform,
                .color          = source.color,
                .effectStrength = source.effectStrength,
                .pipeline       = pipeline,
                .mesh           = handle,
                .texture        = texture
            };
            if (!mesh.depthTest)
            {
                view.list.lateItems.push_back(std::move(item));
            }
            else
            {
                AddDrawItem(std::move(item), blended, view);
            }
            return;
        }

        // streamed: packed for this frame
        const auto packed = inputs.packedStreamed.find(&mesh);
        if (packed == inputs.packedStreamed.end())
        {
            return;
        }

        const std::uint32_t rank = !mesh.depthTest ? 2u : (blended ? 1u : 0u);
        view.rankedDynamic.emplace_back(
            rank,
            Render::DynamicDrawItem{
                .model            = source.transform,
                .color            = source.color,
                .effectStrength   = source.effectStrength,
                .pipeline         = pipeline,
                .texture          = texture,
                .vertexByteOffset = packed->second.vertexByteOffset,
                .indexed          = packed->second.indexed,
                .first            = packed->second.first,
                .count            = packed->second.count
            }
        );
    }

    /// @brief The pipeline for an object drawn with `shaders` into the view
    Render::PipelineHandle ObjectPipeline(
        const Vulkan::ShaderGroup& shaders,
        bool transparent,
        const FrameInputs& inputs,
        const ViewInProgress& view)
    {
        const Vulkan::PrepareContext& context = inputs.context;

        Vulkan::ShaderGroup pipelineShaders = shaders;
        if (inputs.renderMode.overdraw)
        {
            pipelineShaders.fragment = Vulkan::DrawPass::OVERDRAW_SHADER;
        }

        const Vulkan::PipelineKey key{
            .shaders     = pipelineShaders,
            .colorFormat = view.colorFormat,
            .depthFormat = context.depthFormat,
            .polygonMode = inputs.renderMode.polygonMode,
            .overdraw    = inputs.renderMode.overdraw,
            .transparent = transparent
        };
        return context.pipelines.GetOrCreate(
            key,
            [&]
            {
                return context.scenePass.MakePipelineDesc(
                    pipelineShaders,
                    view.colorFormat,
                    context.depthFormat,
                    transparent,
                    inputs.renderMode.overdraw,
                    key.polygonMode
                );
            }
        );
    }

    /// @brief Adds an object with an asset mesh. A missing mesh shows the placeholder
    void AddObject(
        const Common::RenderData& source,
        const FrameInputs& inputs,
        ViewInProgress& view)
    {
        Vulkan::GpuResourceManager& gpu = inputs.context.gpu;

        const Render::MeshHandle mesh        = gpu.ResolveMesh(source.meshData.GUID);
        const Render::ImageBinding baseColor = SampledImage(source.texData, inputs, view);

        // a shader that has not arrived or does not compile is replaced by the default
        const Vulkan::ShaderGroup shaders = inputs.context.shaders.Resolve(ShadersOf(source), inputs.defaultShaders);
        if (!shaders.IsValid())
        {
            return; // no pipeline to draw it with
        }

        Render::DrawItem item{
            .model          = source.transform,
            .color          = source.color,
            .effectStrength = source.effectStrength,
            .pipeline       = ObjectPipeline(shaders, source.transparent, inputs, view),
            .mesh           = mesh,
            .texture        = baseColor
        };
        AddDrawItem(std::move(item), source.transparent, view);
    }

    /// @brief Adds a draw for every object the view's camera sees
    void AddDraws(
        const Common::CameraRenderData& camera,
        const FrameInputs& inputs,
        Render::PreparedFrame& frame,
        ViewInProgress& view)
    {
        view.list.items.reserve(camera.renderData.size());

        for (const Common::RenderData& source : camera.renderData)
        {
            if (source.textData)
            {
                AddText(source, inputs, frame, view);
            }
            else if (source.dynamicMesh)
            {
                AddDynamicMesh(source, inputs, view);
            }
            else if (source.meshData.GUID != Droplet::C_INVALID_GUID) // none on purpose (e.g. a particle emitter)
            {
                AddObject(source, inputs, view);
            }
        }
    }

    /// @brief Orders a view's draws now that all of them are known
    Render::DrawList FinishView(ViewInProgress& view)
    {
        SortForBinding(view.list.items);

        BatchDynamicItems(view.rankedDynamic, view.list.dynamicItems);

        // transparent draws blend over what is behind them: farthest from the camera first
        std::ranges::stable_sort(
            view.transparentItems,
            std::ranges::greater{},
            &std::pair<float, Render::DrawItem>::first
        );
        for (auto& [depth, item] : view.transparentItems)
        {
            view.list.items.push_back(std::move(item));
        }

        return std::move(view.list);
    }
}

Render::PreparedFrame Vulkan::Prepare(
    const Render::RenderWorld& world,
    std::span<const Render::ViewPlan> plans,
    const Vulkan::PrepareContext& context)
{
    ZoneScoped

    GpuResourceManager& gpu = context.gpu;

    Vulkan::DrawPass::RenderModeState renderMode = context.scenePass.GetRenderMode();
    if (renderMode.overdraw &&
        !context.shaders.GetOrCreate(Vulkan::DrawPass::OVERDRAW_SHADER, Vulkan::DrawPass::OverdrawShaderAsset()))
    {
        std::println("Prepare: overdraw visualization shader could not be compiled; using normal rendering.");
        renderMode.overdraw = false;
    }

    Render::PreparedFrame frame;
    frame.time   = world.time;
    frame.lights = world.lights;    

    // default shaders for the frame: fallbacks to built-ins until world's are available
    const ShaderGroup defaultShaders = context.shaders.ResolveDefault(
        {
            .vertex   = world.defaultVertexShader,
            .fragment = world.defaultFragmentShader
        }
    );
    const auto targetHandles = CreateTargets(world, plans, gpu);
    
    const auto packedStreamed = PackStreamedMeshes(world, plans, frame);

    const FrameInputs inputs{
        .context          = context,
        .targetHandles    = targetHandles,
        .packedStreamed   = packedStreamed,
        .defaultShaders   = defaultShaders,
        .renderMode       = renderMode,
        .vertexColorReady = PrepareVertexColorShader(world, context) // fallback
    };

    const Render::TargetHandle presented = ResolveTarget(world.presentedId, targetHandles);
    bool presentedFound                  = false;

    frame.views.reserve(world.cameras.size());
    for (const std::size_t cameraIndex : DrawOrder(world, plans))
    {
        const Common::CameraRenderData& camera = world.cameras[cameraIndex];
        const Render::ViewPlan& plan           = plans[cameraIndex];

        const Render::TargetHandle target = ResolveTarget(plan.targetId, targetHandles);
        const GpuRenderTarget* gpuTarget  = gpu.Find(target);

        // skip cameras with no target
        if( gpuTarget )
        {
            // read first. Creating a history in MakeDrawList can grow the target pool and move gpuTarget, we don't want that
            ViewInProgress view
            {
                .colorFormat = gpuTarget->target.Format(),
                .list        = MakeDrawList(world, camera, plan, target, gpu, renderMode.overdraw)
            };
            
            // resolve presentation
            view.list.presented = !presentedFound && !plan.stacked && target == presented;
            presentedFound      = presentedFound || view.list.presented;
            
            // add reads and draws to view
            AddReads(plan, inputs, view);
            AddDraws(camera, inputs, frame, view);
            
            frame.views.push_back(FinishView(view));            
        }
    }

    return frame;
}
