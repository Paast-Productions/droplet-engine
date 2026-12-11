#pragma once

#include <glm/glm.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>
#include <utility>

#include "Common/Camera.hpp"
#include "Common/RenderDesc.hpp"

namespace Droplet::Common
{
    /// @brief What every scene draw pushes. Only what changes per draw / mesh
    struct PushConstantData
    {
        glm::mat4 world{};
        glm::vec4 color{ 1.0f };
        float effectStrength{ 0.0f };
        std::uint32_t textureID{ 0 };
        std::uint32_t materialIndex{ 0 }; ///< the draw's entry in the frame's material buffer (ViewBuffer::materialBuffer)
        std::uint32_t reserved{ 0 };      ///< free: a light list
    };

    // must match the shaders' push constants
    static_assert(sizeof(PushConstantData) == 96, "the push constants game shaders declare");
    static_assert(offsetof(PushConstantData, color) == 64);
    static_assert(offsetof(PushConstantData, effectStrength) == 80);
    static_assert(offsetof(PushConstantData, textureID) == 84);
    static_assert(offsetof(PushConstantData, materialIndex) == 88);
    

    /// @brief The view's data at set 0, binding 0 of the scene shaders, one per camera per frame
    /// @note See Modules/View.md.slang
    struct ViewBuffer
    {
        glm::mat4 view{}; ///< view matrix
        glm::mat4 proj{}; ///< projection matrix
        glm::vec4 position{}; ///< camera position in world space, w = 1
        glm::vec4 forward{}; ///< camera's forward direction in world space, w = 0
        glm::vec4 clearColor{1.0f}; ///< colour the view's image clears to
        float time { 0.0f }; ///< seconds since start, not delta
        std::uint32_t lightCount{ 0 }; ///< number of lights drawn
        std::uint32_t lightBuffer{ 0 }; ///< storage buffer table index of this frame's lights
        std::uint32_t materialBuffer{ 0 }; ///< storage buffer table index of this frame's materials (MaterialData)
    };
    // must match shaders' uniform buffer
    static_assert(sizeof(ViewBuffer) == 192, "view buffer that game shaders declare");

    struct ShaderData
    {
        std::uint64_t guid{ 0 };
    };

    struct PipelineData
    {
        ShaderData vsData{};
        ShaderData tcsData{};
        ShaderData tesData{};
        ShaderData gsData{};
        ShaderData fsData{};
    };

    struct MeshData
    {
        //Extra mesh rendering options could possibly be added here
        std::uint64_t GUID{ 0 };
    };

    struct TextureData
    {
        //Texture sampling options could be added here
        std::uint64_t GUID{ 0 };
        bool isRenderTarget{ false };
    };

    // == Materials ==

    /// @brief A material's parameters, as the scene gives them and the shaders read them (Modules/Material.md.slang)
    /// @details The frame's material buffer holds one entry per material asset (RenderData::materialId), shared by
    ///          every object that uses it. Uploaded as-is: keep it the same layout as the shaders' Material.
    struct alignas(16) MaterialData
    {
        std::uint32_t reserved[4]{}; ///< free: the material's parameters
    };

    // must match the shaders' Material
    static_assert(sizeof(MaterialData) % 16 == 0, "material entries are read as an array");

    // == Dynamic meshes ==

    /// @brief How one vertex attribute is stored
    enum class VertexFormat : std::uint8_t
    {
        Float1,
        Float2,
        Float3,
        Float4,
        UNorm8x4 ///< four consecutive bytes read as floats from 0..1 (colours)
    };

    /// @brief How a mesh's vertices or indices form primitives
    enum class MeshTopology : std::uint8_t
    {
        Triangles,
        Lines,
        Points
    };

    /// @brief One attribute of a vertex: where the shader reads it and where it sits in the vertex
    struct VertexAttribute
    {
        std::uint32_t location{ 0 };
        VertexFormat format{ VertexFormat::Float3 };
        std::uint32_t offset{ 0 }; ///< bytes from the start of the vertex
    };

    /// @brief Geometry built by the game side; never changed once handed over (build a new one instead)
    struct DynamicMeshData
    {
        GUID id{ C_INVALID_GUID };       ///< invalid: sent every frame; valid: kept on the GPU by id
        std::uint64_t revision{ 0 };     ///< kept meshes: a higher revision replaces the GPU copy
        std::uint32_t vertexStride{ 0 }; ///< bytes per vertex
        std::vector<VertexAttribute> attributes;
        std::vector<std::byte> vertexData;
        std::vector<std::uint32_t> indices; ///< empty: drawn in vertex order
        MeshTopology topology{ MeshTopology::Triangles };
        bool depthTest{ true }; ///< false -> drawn over everything
    };

    /// @brief Contains the per-glyph data required for instanced text rendering.
    /// @details Stores the glyph's transformation, dimensions, color, and
    /// band metadata used by the Slug rendering shader.
    struct GlyphInstance
    {
        /// @brief Glyph quad scale (xy) and position (zw).
        glm::vec4 scaleBias;

        /// @brief Glyph dimensions (xy) and band scaling factors (zw).
        glm::vec4 glyphBandScale;

        /// @brief Maximum horizontal and vertical band indices (xy),
        /// and starting coordinates in the band texture (zw).
        glm::uvec4 bandMaxTexCoords;
    };

    /// @brief Needed information to render a text component
    struct TextData
    {
        GUID fontGUID{ C_INVALID_GUID };
        glm::vec4 color{ 1.0f };

        std::shared_ptr<const std::vector<GlyphInstance>> glyphInstances;
    };

    struct RenderData
    {
        ShaderData vsData{};
        ShaderData tcsData{};
        ShaderData tesData{};
        ShaderData gsData{};
        ShaderData fsData{};

        MeshData meshData{};
        TextureData texData{};
        TextureData texPressData{};

        glm::mat4 transform{};
        glm::vec4 color{1.0f}; ///< Per-draw tint passed in the `color` push constant.
        float effectStrength{0.0f}; ///< Per-draw value available to shaders; interpretation is shader-defined.
        GUID materialId{ C_INVALID_GUID }; ///< the material asset; invalid: the default material
        MaterialData material{};           ///< the material's parameters
        
        // Settings
        bool transparent{ false };

        /// drawn instead of meshData when set
        std::shared_ptr<const DynamicMeshData> dynamicMesh{};

        /// drawn instead of meshData and dynamicmeshdata when set
        std::optional<TextData> textData{};

        // HACK: Sort based on transparency
        bool operator<(const RenderData& p_other) const
        {
            return transparent < p_other.transparent;
        }
    };

    /// Data that gets passed for a single rendering camera
    struct CameraRenderData
    {
        Camera camera{}; ///< Camera data
        RenderTargetDesc target{}; ///< Camera render target's properties
        std::int32_t priority{ 0 }; ///< higher is lower priority
        /// ids of cameras that stack on top of this one
        std::vector<GUID> overlayTargets{};
        std::vector<RenderData> renderData{}; ///< objects this camera sees and wants drawn
        glm::vec4 clearColor{ glm::vec4(0.0f, 0.0f, 0.0f, 1.0f) }; ///< clear colour for this camera
        std::vector<PostEffectDesc> postEffects{}; ///< the renderer's built-in effects, applied to the image in order

        // DEBUG
        bool debug = false; ///< true to include debug shapes when rendering
    };

    /// Properties for a light
    struct alignas(16) LightData
    {
        glm::vec4 positionAndRange{};
        glm::vec4 colorAndIntensity{};
        glm::vec4 directionAndInnerCos{};

        float outerCos{};
        uint32_t type{};
        uint32_t padding[2]{};
    };

    /// Ensure alignment for the sake of the structured buffer
    static_assert(sizeof(LightData) == 64);

#ifdef _EDITOR
    // == ImGui ==

    /// The ImGui texture id that shows render target or texture p_image, resolved by renderer each frame
    constexpr std::uint64_t ImGuiTextureId(GUID p_image) noexcept { return p_image; }
#endif
}
