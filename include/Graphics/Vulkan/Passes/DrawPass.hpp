/// @file DrawPass.hpp
/// @brief Vulkan::DrawPass: the scene pass. Draws one view's draw list with pipelines from the PipelineLibrary.
#pragma once
#include <vulkan/vulkan_raii.hpp>

#include <cstdint>
#include <vector>

#include "Core/Guid.hpp"
#include "Common/RenderData.hpp"
#include "Graphics/Render/PreparedFrame.hpp"
#include "Graphics/Vulkan/Abstraction/Buffer.hpp"
#include "Graphics/Render/RenderWorld.hpp"
#include "Graphics/Vulkan/Resources/DeletionQueue.hpp"
#include "Graphics/Vulkan/Resources/GpuResourceManager.hpp"
#include "Graphics/Vulkan/Abstraction/GraphicsPipeline.hpp"
#include "Graphics/Vulkan/Resources/PipelineLibrary.hpp"
#include "Graphics/Vulkan/Resources/TextureTable.hpp"
#include "Graphics/Vulkan/Resources/StorageBufferTable.hpp"

namespace Droplet::Graphics::Vulkan
{
    class Context;
    class RenderDevice;
    
    enum class DrawFilter
    {
        All,
        /// Leaves out draws that sample a render target (another camera's output or a history). Use until that
        /// camera has been rendered: sampling a target that has never been written is invalid
        SkipRenderTargetTextures,
    };

    struct DrawPassCreateInfo
    {
        std::uint32_t framesInFlight = 2; ///< one per-view uniform buffer per frame slot
    };

    /**
     * @brief The scene shader interface and the draw loop
     * @details Push constants: Common::PushConstantData (per draw). 
     * - Set 0: the view's ViewBuffer data
     * - Set 1: storage buffers
     * - Set 2: the texture table
     */
    class DrawPass
    {
    public:
        struct RenderModeState
        {
            bool overdraw = false;
            vk::PolygonMode polygonMode = vk::PolygonMode::eFill;
        };

        /// @brief The built-in shader interface a dynamic mesh's vertex layout fits
        enum class MeshInterface : std::uint8_t
        {
            None,       ///< no built-in shader reads it
            Scene,      ///< position, normal, uv at locations 0, 1, 2: the scene shaders and materials
            VertexColor, ///< position at 0, colour at 1: unlit, alpha blended
            Particle     ///< point list: centre, colour, size, rotation at 0-3; expanded to quads by the geometry shader
        };

        /// The renderer's shader for vertex-colour meshes (unlit), compiled on first use
        static constexpr GUID VERTEX_COLOR_SHADER = GuidFromName("shader/built-in-vertex-color");
        [[nodiscard]] static Common::ShaderDesc VertexColorShaderAsset();

        /**
         * @brief Creates the pipeline layout and the per-view uniform buffers
         * @param context Must outlive the pass
         * @param device Its resources and texture table; must outlive the pass
         * @param info The number of frame slots
         */
        DrawPass(const Context& context, RenderDevice& device, const DrawPassCreateInfo& info);

        /// @brief Snapshots the editor render mode, falling back to fill when wireframe is unsupported
        [[nodiscard]] RenderModeState GetRenderMode() const noexcept;

        /// The renderer's fragment shader for overdraw visualization
        static constexpr GUID OVERDRAW_SHADER = GuidFromName("shader/built-in-overdraw");
        [[nodiscard]] static Common::ShaderDesc OverdrawShaderAsset();

        /**
         * @brief The pipeline description for objects drawn with the scene layout
         * @param shaders A group of shader GUIDs
         * @param colorFormat The view's colour format
         * @param depthFormat The view's depth format
         * @param transparent Alpha blended without depth writes
         * @param overdraw Accumulate a fixed color contribution for every fragment
         * @param polygonMode The rasterization mode for this frame
         * @returns A description for PipelineLibrary::GetOrCreate
         */
        [[nodiscard]] GraphicsPipelineDesc MakePipelineDesc(
            const ShaderGroup &shaders,
            vk::Format colorFormat, 
            vk::Format depthFormat, 
            bool transparent,
            bool overdraw,
            vk::PolygonMode polygonMode) const;

        /**
         * @brief The built-in shader interface a mesh's vertex layout fits
         * @param mesh A dynamic mesh
         * @returns None if an attribute does not fit in the stride or no built-in shader reads the layout
         */
        [[nodiscard]] static MeshInterface InterfaceOf(const Common::DynamicMeshData& mesh);

        /**
         * @brief The pipeline description for a dynamic mesh: its own vertex layout, topology and depth test
         * @param shaders Group of shader ids
         * @param mesh A mesh whose interface is not None
         * @param colorFormat The view's colour format
         * @param depthFormat The view's depth format
         * @param transparent Alpha blended without depth writes (vertex-colour meshes always blend)
         * @param overdraw Accumulate a fixed color contribution for every fragment
         * @param polygonMode The rasterization mode for this frame
         * @returns A description for PipelineLibrary::GetOrCreate
         */
        [[nodiscard]] GraphicsPipelineDesc MakeMeshPipelineDesc(
			const ShaderGroup &shaders,
            const Common::DynamicMeshData& mesh,
            vk::Format colorFormat, vk::Format depthFormat, bool transparent, bool overdraw,
            vk::PolygonMode polygonMode) const;

        /// @brief Writes every view's ViewBuffer and the frame's packed dynamic geometry. @pre the GPU is done with `frameSlot`'s last frame
        void BeginFrame(std::uint32_t frameSlot, const Render::PreparedFrame& frame);

        /// @brief Records `view`'s draws inside an open dynamic-rendering scope; sets viewport (Y flipped) and scissor.
        /// @param viewIndex the list's position in the frame given to BeginFrame (its uniforms)
        void Record(
            vk::CommandBuffer cmd,
            vk::Extent2D extent,
            const Render::DrawList& list,
            std::uint32_t viewIndex,
            const PipelineLibrary& pipelines,
            DrawFilter filter = DrawFilter::All);

    private:
        /// @brief The texture table index a draw samples; the placeholder's for a stale handle
        [[nodiscard]] std::uint32_t TextureIndexOf(const Render::ImageBinding& binding) const;

        const Context* m_context; ///< Not owned, outlives this.
        GpuResourceManager* m_gpu; ///< the device's; not owned
        TextureTable* m_textures;  ///< the device's; not owned
        StorageBufferTable* m_storageBuffers;  ///< the device's; not owned

        vk::raii::DescriptorSetLayout m_viewSetLayout{nullptr};
        vk::raii::PipelineLayout m_pipelineLayout{nullptr};

        // == Per-view uniforms == a buffer and a set per frame slot; the pool is declared before the sets
        vk::raii::DescriptorPool m_viewPool{nullptr};
        std::vector<vk::raii::DescriptorSet> m_viewSets;
        std::vector<Buffer> m_viewBuffers;
        
        PerFrameBuffers * m_perFrame{nullptr};
        Render::StorageBufferHandle m_lights{};
        
        // == Dynamic geometry == rewritten every frame, a vertex and an index buffer per frame slot
        std::vector<Buffer> m_dynamicVertexBuffers;
        std::vector<Buffer> m_dynamicIndexBuffers;
        
        vk::DeviceSize m_viewUniformStride = 0; ///< sizeof(ViewBuffer), aligned for dynamic offsets
        std::uint32_t m_frameSlot = 0;
    };
}
