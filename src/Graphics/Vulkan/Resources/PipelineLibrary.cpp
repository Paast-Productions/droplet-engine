/**
 * @file PipelineLibrary.cpp
 * @brief Shader and pipeline caches.
 */
#include "Graphics/Vulkan/Resources/PipelineLibrary.hpp"
#include "Resource/IO/ShaderCompiler.hpp"

#include <algorithm>
#include <cstring>
#include <exception>
#include <optional>
#include <print>
#include <stdexcept>
#include <utility>


namespace Droplet::Graphics::Vulkan
{
    ShaderLibrary::ShaderLibrary(const vk::raii::Device& device, bool geometryShaders, bool tessellationShaders)
    : m_device(device),
      m_compiler(std::make_unique<Droplet::IO::ShaderCompiler>()),
      m_geometryShaders(geometryShaders),
      m_tessellationShaders(tessellationShaders)
    {
    }
    
    ShaderLibrary::~ShaderLibrary() = default;

    bool ShaderLibrary::Upload(const Bridge::ShaderUpload& upload)
    {
        vk::ShaderStageFlagBits stage{};
        switch (upload.stage)
        {
        case Bridge::ShaderStage::Vertex: stage = vk::ShaderStageFlagBits::eVertex;
            break;
        case Bridge::ShaderStage::TessControl: stage = vk::ShaderStageFlagBits::eTessellationControl;
            break;
        case Bridge::ShaderStage::TessEvaluation: stage = vk::ShaderStageFlagBits::eTessellationEvaluation;
            break;
        case Bridge::ShaderStage::Geometry: stage = vk::ShaderStageFlagBits::eGeometry;
            break;
        case Bridge::ShaderStage::Fragment: stage = vk::ShaderStageFlagBits::eFragment;
            break;
        default:
            std::println("ShaderLibrary: shader {:016x} has an unknown stage; not uploaded", upload.id);
            return false;
        }
        // not recorded as failed: m_failed is per GUID, which would also block the shader's supported stages
        if ((stage == vk::ShaderStageFlagBits::eGeometry && !m_geometryShaders)
            || ((stage == vk::ShaderStageFlagBits::eTessellationControl || stage ==
                 vk::ShaderStageFlagBits::eTessellationEvaluation) && !m_tessellationShaders))
        {
            std::println(
                "ShaderLibrary: shader {:016x} needs a stage the device does not support; not uploaded",
                upload.id
            );
            return false;
        }
        // the same or an older revision than the one created: nothing to do
        if (IsReady(upload.id, stage) && upload.revision <= m_revisions[upload.id])
        {
            return true;
        }
        if (const auto failedIt = m_failed.find(upload.id);
            failedIt != m_failed.end() && failedIt->second >= upload.revision)
        {
            return false;
        }

        // a newer revision replaces the created stage; the old one stays in use if the new one does not compile
        try
        {
            constexpr std::uint32_t SPIRV_MAGIC = 0x07230203;
            if (upload.spirv.empty() || upload.spirv.size() % sizeof(std::uint32_t) != 0)
            {
                throw std::invalid_argument("no SPIR-V, or not whole words");
            }
            std::vector<std::uint32_t> words(upload.spirv.size() / sizeof(std::uint32_t));
            std::memcpy(words.data(), upload.spirv.data(), upload.spirv.size());
            if (words.front() != SPIRV_MAGIC)
            {
                throw std::invalid_argument("not SPIR-V");
            }
            Set(
                upload.id,
                ShaderCreateInfo{ .spirv = std::move(words), .stage = stage, .entrypoint = upload.entryPoint }
            );
            m_failed.erase(upload.id);
            m_revisions[upload.id] = upload.revision;
            return true;
        }
        catch (const std::exception& exception)
        {
            // a broken shader must not stop the renderer: report it once, the objects using it keep the last good one
            std::println(
                "ShaderLibrary: shader {:016x} revision {} cannot be used: {}",
                upload.id,
                upload.revision,
                exception.what()
            );
            m_failed[upload.id] = upload.revision;
            return false;
        }
    }

    std::uint64_t ShaderLibrary::Revision(GUID id) const
    {
        const auto revisionIt = m_revisions.find(id);
        return revisionIt != m_revisions.end() ? revisionIt->second : 0;
    }

    bool ShaderLibrary::GetOrCreate(GUID id, const Common::ShaderDesc& asset)
    {
        // check if we already have this shader
        if (IsReady(id, vk::ShaderStageFlagBits::eVertex) && IsReady(id, vk::ShaderStageFlagBits::eFragment))
        {
            return true;
        }
        // check if shader failed to compile already
        if (m_failed.contains(id))
        {
            return false;
        }

        /// compiler throws if fails
        try
        {
            Set(
                id,
                ShaderCreateInfo{
                    .spirv = m_compiler->CompileSpirv(
                        asset.moduleName.c_str(),
                        asset.sourcePath,
                        asset.vertexEntry.c_str()
                    ),
                    .stage      = vk::ShaderStageFlagBits::eVertex,
                    .entrypoint = asset.vertexEntry
                }
            );
            Set(
                id,
                ShaderCreateInfo{
                    .spirv = m_compiler->CompileSpirv(
                        asset.moduleName.c_str(),
                        asset.sourcePath,
                        asset.fragmentEntry.c_str()
                    ),
                    .stage      = vk::ShaderStageFlagBits::eFragment,
                    .entrypoint = asset.fragmentEntry
                }
            );
            return true;
        }
        catch (const std::exception& exception)
        {
            // a broken built-in shader must not stop the renderer: report it once, the caller falls back
            std::println(
                "ShaderLibrary: '{}' ({}) does not compile: {}",
                asset.moduleName,
                asset.sourcePath.string(),
                exception.what()
            );
            m_shaders.erase({ id, vk::ShaderStageFlagBits::eVertex });
            m_shaders.erase({ id, vk::ShaderStageFlagBits::eFragment });
            m_failed[id] = 0;
            return false;
        }
    }

    void ShaderLibrary::SetBuiltInDefault(GUID builtInId, Common::ShaderDesc builtIn)
    {
        m_builtInDefault  = builtInId;
        m_builtInResource = std::move(builtIn);
    }

    ShaderGroup ShaderLibrary::ResolveDefault(const ShaderGroup& defaultShaders)
    {
        const GUID builtIn         = m_builtInDefault;
        const ShaderGroup fallback = GetOrCreate(builtIn, m_builtInResource)
                                         ? ShaderGroup{ .vertex = builtIn, .fragment = builtIn }
                                         : ShaderGroup{};

        return Resolve(defaultShaders, fallback);
    }

    ShaderGroup ShaderLibrary::Resolve(const ShaderGroup& shaders, const ShaderGroup& fallback) const
    {
        // every stage the group uses must be created; an invalid group (no vertex or fragment stage, half a
        // tessellation pair) falls back
        const auto stageReady = [this](GUID id, vk::ShaderStageFlagBits stage)
        {
            return id == C_INVALID_GUID || IsReady(id, stage);
        };
        const bool ready = shaders.IsValid()
                           && stageReady(shaders.vertex, vk::ShaderStageFlagBits::eVertex)
                           && stageReady(shaders.tessControl, vk::ShaderStageFlagBits::eTessellationControl)
                           && stageReady(shaders.tessEvaluation, vk::ShaderStageFlagBits::eTessellationEvaluation)
                           && stageReady(shaders.geometry, vk::ShaderStageFlagBits::eGeometry)
                           && stageReady(shaders.fragment, vk::ShaderStageFlagBits::eFragment);

        return ready ? shaders : fallback;
    }

    void ShaderLibrary::AppendResident(Bridge::ResidentResources& resident) const
    {
        for (const auto& [id, revision] : m_revisions)
        {
            resident.shaders.push_back({ .id = id, .revision = revision });
        }
        for (const auto& [id, revision] : m_failed)
        {
            resident.failedShaders.push_back({ .id = id, .revision = revision });
        }
    }

    const Shader& ShaderLibrary::Set(GUID id, const ShaderCreateInfo& info)
    {
        // Safe even if pipelines were built from the previous shader: modules are not
        // referenced by pipelines after creation.
        auto& slot = m_shaders[{ id, info.stage }];
        slot       = std::make_unique<Shader>(m_device, info);
        return *slot;
    }

    const Shader* ShaderLibrary::Find(GUID id, vk::ShaderStageFlagBits stage) const
    {
        const auto shaderIt = m_shaders.find({ id, stage });
        return shaderIt != m_shaders.end() ? shaderIt->second.get() : nullptr;
    }

    const Shader& ShaderLibrary::Get(GUID id, vk::ShaderStageFlagBits stage) const
    {
        if (const Shader* shader = Find(id, stage))
        {
            return *shader;
        }
        throw std::runtime_error("ShaderLibrary: unknown shader GUID");
    }

    PipelineLibrary::PipelineLibrary(const vk::raii::Device& device, const ShaderLibrary& p_shaders)
    : m_device(device),
      m_shaders(p_shaders),
      m_vkCache(device, vk::PipelineCacheCreateInfo{})
    {
    }

    Render::PipelineHandle PipelineLibrary::GetOrCreate(const GraphicsPipelineDesc& p_desc)
    {
        const std::uint64_t key                         = p_desc.Hash();
        std::vector<Render::PipelineHandle>& candidates = m_lookup[key];
        const Revisions revisions                       = RevisionsOf(p_desc.shaders);
        for (const Render::PipelineHandle candidate : candidates)
        {
            if (const Entry* entry = m_pipelines.Get(candidate);
                entry && entry->desc == p_desc && entry->revisions == revisions)
            {
                return candidate;
            }
        }

        // already failed with these shaders: reported then, not tried again
        if (const auto failed = m_failures.find(key); failed != m_failures.end()
                                                      && std::ranges::any_of(
                                                          failed->second,
                                                          [&p_desc, &revisions](const Failure& failure)
                                                          {
                                                              return failure.desc == p_desc && failure.revisions ==
                                                                     revisions;
                                                          }
                                                      ))
        {
            return {};
        }

        // the created stage for each GUID the group uses; an unused stage stays null
        const auto stage = [this](GUID id, vk::ShaderStageFlagBits stageBit) -> const Shader*
        {
            return id != C_INVALID_GUID ? &m_shaders.Get(id, stageBit) : nullptr;
        };
        const GraphicsPipeline::Stages stages{
            .vertex         = stage(p_desc.shaders.vertex, vk::ShaderStageFlagBits::eVertex),
            .tessControl    = stage(p_desc.shaders.tessControl, vk::ShaderStageFlagBits::eTessellationControl),
            .tessEvaluation = stage(p_desc.shaders.tessEvaluation, vk::ShaderStageFlagBits::eTessellationEvaluation),
            .geometry       = stage(p_desc.shaders.geometry, vk::ShaderStageFlagBits::eGeometry),
            .fragment       = stage(p_desc.shaders.fragment, vk::ShaderStageFlagBits::eFragment),
        };

        std::optional<GraphicsPipeline> pipeline;
        try
        {
            pipeline.emplace(m_device, p_desc, stages, &m_vkCache);
        }
        catch (const std::invalid_argument& exception)
        {
            // a shader that does not fit the mesh: its draws are skipped, the frame goes on
            std::println(
                "PipelineLibrary: no pipeline for shaders vertex {:016x}, geometry {:016x}, fragment {:016x}: {}. "
                "Not drawn",
                p_desc.shaders.vertex,
                p_desc.shaders.geometry,
                p_desc.shaders.fragment,
                exception.what()
            );
            m_failures[key].push_back({ .desc = p_desc, .revisions = revisions });
            return {};
        }

        const Render::PipelineHandle handle = m_pipelines.Add(
            Entry{
                .desc      = p_desc,
                .revisions = revisions,
                .pipeline  = std::move(*pipeline)
            }
        );
        candidates.push_back(handle);
        return handle;
    }

    std::size_t PipelineKeyHash::operator()(const PipelineKey& key) const noexcept
    {
        std::uint64_t seed = key.vertexLayout;
        const auto combine = [&seed](std::uint64_t value)
        {
            seed ^= value + 0x9e3779b97f4a7c15ull + (seed << 6) + (seed >> 2);
        };
        combine(key.shaders.vertex);
        combine(key.shaders.tessControl);
        combine(key.shaders.tessEvaluation);
        combine(key.shaders.geometry);
        combine(key.shaders.fragment);
        combine(static_cast<std::uint64_t>(key.colorFormat) << 32 | static_cast<std::uint32_t>(key.depthFormat));
        combine(static_cast<std::uint64_t>(key.polygonMode));
        combine(key.overdraw ? 1u : 0u);
        combine(key.transparent ? 1u : 0u);
        return static_cast<std::size_t>(seed);
    }

    void PipelineLibrary::RetireStale(DeletionQueue& deletions, const QueueTimelineValues& retireValues)
    {
        // a key whose shaders changed is looked up again: its pipeline is rebuilt, or a failure tried again
        std::erase_if(
            m_byKey,
            [this](const auto& keyEntry)
            {
                return keyEntry.second.revisions != RevisionsOf(keyEntry.first.shaders);
            }
        );

        // a failure from older shaders is tried again with the new ones
        for (auto failedIt = m_failures.begin(); failedIt != m_failures.end();)
        {
            std::erase_if(
                failedIt->second,
                [this](const Failure& failure)
                {
                    return failure.revisions != RevisionsOf(failure.desc.shaders);
                }
            );
            failedIt = failedIt->second.empty() ? m_failures.erase(failedIt) : std::next(failedIt);
        }

        for (auto lookupIt = m_lookup.begin(); lookupIt != m_lookup.end();)
        {
            std::vector<Render::PipelineHandle>& candidates = lookupIt->second;
            std::erase_if(
                candidates,
                [this, &deletions, &retireValues](Render::PipelineHandle handle)
                {
                    const Entry* entry = m_pipelines.Get(handle);
                    if (!entry || entry->revisions == RevisionsOf(entry->desc.shaders))
                    {
                        return false;
                    }
                    if (std::optional<Entry> removed = m_pipelines.Remove(handle))
                    {
                        deletions.Retire(std::move(*removed), retireValues);
                    }
                    return true;
                }
            );
            lookupIt = candidates.empty() ? m_lookup.erase(lookupIt) : std::next(lookupIt);
        }
    }

    PipelineLibrary::Revisions PipelineLibrary::RevisionsOf(const ShaderGroup& shaders) const
    {
        return {
            m_shaders.Revision(shaders.vertex),
            m_shaders.Revision(shaders.tessControl),
            m_shaders.Revision(shaders.tessEvaluation),
            m_shaders.Revision(shaders.geometry),
            m_shaders.Revision(shaders.fragment),
        };
    }

    const GraphicsPipeline* PipelineLibrary::Find(Render::PipelineHandle handle) const
    {
        const Entry* entry = m_pipelines.Get(handle);
        return entry ? &entry->pipeline : nullptr;
    }

    void PipelineLibrary::Clear()
    {
        for (const auto& [key, handles] : m_lookup)
        {
            for (const Render::PipelineHandle handle : handles)
            {
                m_pipelines.Remove(handle);
            }
        }
        m_lookup.clear();
        m_failures.clear();
        m_byKey.clear();
    }
}
