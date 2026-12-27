/**
* @file PipelineLibrary.hpp
 * @brief GUID-keyed shader storage and hash-keyed pipeline storage.
 */
#pragma once

#include <vulkan/vulkan_raii.hpp>

#include <array>
#include <cstdint>
#include <memory>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "Core/Guid.hpp"
#include "Core/Handle.hpp"
#include "ResourceBridge/ResourceTransfer.hpp"
#include "Common/RenderDesc.hpp"
#include "Graphics/Vulkan/Abstraction/GraphicsPipeline.hpp"
#include "Graphics/Vulkan/Abstraction/Shader.hpp"
#include "Graphics/Vulkan/Resources/DeletionQueue.hpp"
#include "Graphics/Render/Handles.hpp"

namespace Droplet::IO
{
    class ShaderCompiler;
}

namespace Droplet::Graphics::Vulkan
{
    /**
     * @brief Owns every Shader, keyed into by GUID and stage.
     * @details Uploaded shaders arrive as one compiled stage each; the renderer's built-in shaders are compiled from
     *          source, both stages under one GUID. A newer revision of a created shader replaces it; a newer revision
     *          of one that failed is tried again, and a failed replacement keeps the last good shader
     */
    class ShaderLibrary
    {
    public:
        explicit ShaderLibrary(const vk::raii::Device& device, bool geometryShaders, bool tessellationShaders);
        ~ShaderLibrary();

        ShaderLibrary(const ShaderLibrary&)            = delete;
        ShaderLibrary& operator=(const ShaderLibrary&) = delete;

        /**
         * @brief Creates an uploaded stage the first time it is seen (per revision)
         * @param upload One compiled stage
         * @returns false if it is not valid SPIR-V (reported once per revision)
         */
        bool Upload(const Bridge::ShaderUpload& upload);

        /**
         * @brief Compiles a built-in shader's vertex and fragment stages under a unique GUID the first time it is seen
         * @param id The built-in shader's GUID
         * @param asset The Slang module and its entry points
         * @returns false if it does not compile (reported once)
         */
        bool GetOrCreate(GUID id, const Common::ShaderDesc& asset);

        /// @brief Sets the renderer's own default shaders, compiled on first use.
        /// @note This only happens if the ordinary default shaders are not ready/faulty
        void SetBuiltInDefault(GUID builtInId, Common::ShaderDesc builtIn);

        /**
         * @brief Resolves the default (fallback) shader group to draw with this frame
         * @param defaultShaders The group of default shaders for this frame, defined in RenderWorld
         * @returns Itself once all stages are created, else the built-in default; an empty shader group if neither compiles
         */
        [[nodiscard]] ShaderGroup ResolveDefault(const ShaderGroup& defaultShaders);

        /// @brief resolves a shader group 
        /// @param shaders desired group to create
        /// @param fallback group to fall back to if `shaders` fails
        /// @returns `shaders` if all stages are created, else `fallback`
        [[nodiscard]] ShaderGroup Resolve(const ShaderGroup& shaders, const ShaderGroup& fallback) const;

        /// @brief Adds the created shaders and the failed ones, with their revisions, to `resident`.
        void AppendResident(Bridge::ResidentResources& resident) const;

        /// Adds or replaces (hot reload) the shader for this GUID and stage.
        const Shader& Set(GUID id, const ShaderCreateInfo& info);

        /// @brief true if `id` has `stage` created
        [[nodiscard]] bool IsReady(GUID id, vk::ShaderStageFlagBits stage) const { return Find(id, stage) != nullptr; }

        /// @brief True if `id` was tried and failed (tried again only for a newer revision)
        [[nodiscard]] bool HasFailed(GUID id) const { return m_failed.contains(id); }

        /// @brief The revision of the created shader for `id`; 0 for built-in and unknown shaders
        [[nodiscard]] std::uint64_t Revision(GUID id) const;
        
        /**
         * @param id the GUID for the shader
         * @param stage stage the shader belongs to
         * @returns const ptr to the shader if it exists, nullptr if not
         */
        [[nodiscard]] const Shader* Find(GUID id, vk::ShaderStageFlagBits stage) const;

        /**
         * @param id the GUID for the shader
         * @param stage stage the shader belongs to
         * @returns const reference to the shader if it exists
         * @throws std::runtime_error if shader doesn't exist
         */
        [[nodiscard]] const Shader& Get(GUID id, vk::ShaderStageFlagBits stage) const; ///< throws if missing

        /// The Slang compiler, for shaders outside the library (the compositor's).
        [[nodiscard]] const Droplet::IO::ShaderCompiler& Compiler() const { return *m_compiler; }

    private:
        using ShaderIDStagePair = std::pair<GUID, vk::ShaderStageFlagBits>;

        /// Helper struct to hash a GUID + ShaderStageFlagBits into an unordered map.
        struct StageKeyHash
        {
            std::size_t operator()(const ShaderIDStagePair& key) const noexcept
            {
                return std::hash<GUID>{}(key.first) ^ (static_cast<std::size_t>(key.second) << 1);
            }
        };

        using ShaderStageTable = std::unordered_map<ShaderIDStagePair, std::unique_ptr<Shader>, StageKeyHash>;

        const vk::raii::Device& m_device;                    ///< unowned reference to device; must outlive this
        std::unique_ptr<IO::ShaderCompiler> m_compiler;      ///< owned instance of slang ShaderCompiler
        bool m_geometryShaders;                              ///< the device has the geometry stage
        bool m_tessellationShaders;                          ///< the device has the tessellation stages
        ShaderStageTable m_shaders;                          ///< hashes shader groups to stage bits
        std::unordered_map<GUID, std::uint64_t> m_failed;    ///< assets that did not compile, at this revision
        std::unordered_map<GUID, std::uint64_t> m_revisions; ///< revision each compiled asset was compiled from
        std::unordered_map<GUID, std::uint64_t> m_ignored;   ///< newest ignored revision per asset (reported once)

        GUID m_builtInDefault{ C_INVALID_GUID }; ///< the renderer's own default shader
        Common::ShaderDesc m_builtInResource;
    };

    /**
     * @brief key for pipelines that are looked up every frame, allowing full description to only build on a miss
     */
    struct PipelineKey
    {
        ShaderGroup shaders{};
        std::uint64_t vertexLayout{ 0 }; ///< 0, pass's own vertex layout, else a hash of mesh's own layout
        vk::Format colorFormat{ vk::Format::eUndefined };
        vk::Format depthFormat{ vk::Format::eUndefined };
        vk::PolygonMode polygonMode{ vk::PolygonMode::eFill };
        bool overdraw{ false };
        bool transparent{ false };

        friend bool operator==(const PipelineKey&, const PipelineKey&) = default;
    };

    struct PipelineKeyHash
    {
        [[nodiscard]] std::size_t operator()(const PipelineKey& key) const noexcept;
    };

    /**
     * @brief Builds pipelines on demand and caches them.
     *
     * Key = desc.Hash() (shader GUIDs, layout, vertex layout, formats, fixed state), checked against the full
     * description and the shader revisions on a hit. A pipeline whose shader was replaced is rebuilt by the next
     * GetOrCreate after RetireStale moved it out. Pipelines are requested during Prepare and bound by handle when drawing.
     */
    class PipelineLibrary
    {
    public:
        PipelineLibrary(const vk::raii::Device& device, const ShaderLibrary& p_shaders);

        /// @brief The pipeline for desc, built the first time
        /// @returns invalid handle if desc
        /// @throws std::runtime_error if a shader is missing
        Render::PipelineHandle GetOrCreate(const GraphicsPipelineDesc& p_desc);
        
        /**
         * @brief Gets the handle for a key
         * @param key Everything the description depends on
         * @param makeDesc Returns the GraphicsPipelineDesc for `key`
         * @return As GetOrCreate(desc): invalid if it cannot be built
         * @throws std::runtime_error if a shader is missing
         */
        template <class MakeDesc>
        Render::PipelineHandle GetOrCreate(const PipelineKey& key, MakeDesc&& makeDesc)
        {
            if (const auto found = m_byKey.find(key); found != m_byKey.end())
            {
                return found->second.handle;
            }
            
            const Render::PipelineHandle handle = GetOrCreate(makeDesc());

            m_byKey.emplace(key, KeyEntry{ 
                .handle = handle, 
                .revisions = RevisionsOf(key.shaders) 
            });

            return handle;
        }
        /// @brief Moves the pipelines whose shader revisions changed out of the cache into `deletions`, to be destroyed
        ///        once the GPU is past `retireValues`. Call before requesting this frame's pipelines.
        void RetireStale(DeletionQueue& deletions, const QueueTimelineValues& retireValues);

        [[nodiscard]] const GraphicsPipeline* Find(Render::PipelineHandle handle) const;

        /// Drops every pipeline. Caller must make sure the GPU no longer uses them.
        void Clear();

    private:
        using Revisions = std::array<std::uint64_t, 5>; ///< per GraphicsPipelineDesc::ShaderGroup stage

        /// an entry in the library
        struct Entry
        {
            GraphicsPipelineDesc desc;
            Revisions revisions; ///< the shader revisions the pipeline was built from
            GraphicsPipeline pipeline;
        };

        /// What a key found, and the shader revisions it was found with
        /// @note RetireStale drops it when they change
        struct KeyEntry
        {
            Render::PipelineHandle handle; ///< invalid, the description did not compile
            Revisions revisions;
        };

        /// A description that could not be built, with the shader revisions it was tried with
        struct Failure
        {
            GraphicsPipelineDesc desc;
            Revisions revisions;
        };

        [[nodiscard]] Revisions RevisionsOf(const ShaderGroup& shaders) const;

    private:
        const vk::raii::Device& m_device;
        const ShaderLibrary& m_shaders;
        vk::raii::PipelineCache m_vkCache{ nullptr }; ///< Driver-side cache TODO: can be persisted to disk later
        HandlePool<Render::PipelineTag, Entry> m_pipelines;
        std::unordered_map<std::uint64_t, std::vector<Render::PipelineHandle>> m_lookup; ///< by desc.Hash()


        std::unordered_map<PipelineKey, KeyEntry, PipelineKeyHash> m_byKey;
        std::unordered_map<std::uint64_t, std::vector<Failure>> m_failures; ///< by desc.Hash(); not tried again
    };
}
