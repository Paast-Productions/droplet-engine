#pragma once

#include <SceneSystem/Component.hpp>
#include <SceneSystem/Bounds/MeshNodeBounds.hpp>
#include <resource/StaticResourceHandle.hpp>
#include <resource/types/MaterialResource.hpp>
#include <resource/types/MeshResource.hpp>
#include <resource/types/Texture2DResource.hpp>

#include <glm/vec4.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace Droplet::Scene
{
    class CameraComponent; // forward declare
    
    /// @brief Component that attaches a mesh to a Node.
    /// 
    /// an example of a MeshComponent could be a 3D model of a character, an object, or an environment element.
    /// 
    class MeshComponent : public Component
    {
    public:
        MeshComponent();

        /// @brief Gets the type name of the component.
        /// @return The type name of the component.
        [[nodiscard]] std::string_view GetTypeName() const override { return "MeshComponent"; }
		[[nodiscard]] std::string_view GetIcon() const override { return ICON_LC_BOX; }

        /// @brief Getter-function for Mesh Resource
        /// @returns Resource Handle to a Mesh Resource
        [[nodiscard]] const StaticResourceHandle<MeshResource> &GetMeshResource() { return m_mesh; } 
        
        /// @brief Sets the mesh resource using its GUID.
        /// @param p_guid GUID identifying the mesh resource to load.
        void SetMeshGUID(GUID p_guid);

        /// @brief Gets the GUID of the assigned mesh resource.
        /// @return GUID of the assigned mesh resource, or the invalid GUID if none is assigned.
        [[nodiscard]] GUID GetMeshGUID() const { return m_mesh.GetGUID(); }

        /// @brief Sets the material resource using its GUID.
        void SetMaterialGUID(GUID p_guid);
        [[nodiscard]] GUID GetMaterialGUID() const { return m_material.GetGUID(); }
        [[nodiscard]] const StaticResourceHandle<MaterialResource> &GetMaterialResource() const { return m_material; }

        // Material overrides

        /// @brief Sets the 2D texture resource using its GUID. Sets m_textureIsTarget to false
        /// @param p_guid GUID identifying the texture resource to load.
        void SetTextureGUID(GUID p_guid);

        /// @brief Shows a camera's render target as a texture
        /// @note this needs to be done because lua can't handle GUIDs
        void ShowCamera(const CameraComponent& p_camera, const std::string& p_displayName);
        /// @brief Puts back a texture replaced by ShowCamera
        void StopShowingCamera();

        GUID m_textureBeforeCamera = C_INVALID_GUID; ///< the texture ShowCamera replaced
        /// @brief Gets the GUID of the assigned 2D texture resource.
        /// @return GUID of the assigned texture resource, or the invalid GUID if none is assigned.
        [[nodiscard]] GUID GetTextureGUID() const { return m_textureIsTarget ? m_textureTarget : m_2dTexture.GetGUID(); }

        /// @brief Shows a camera's output (its target id) instead of a texture resource
        void SetTextureTarget(GUID p_targetId, const std::string &p_displayName);
        [[nodiscard]] bool IsTextureRenderTarget() const { return m_textureIsTarget; }
        
        
        
        void SetVSGUID(GUID p_guid);
        [[nodiscard]] GUID GetVSGUID() const { return m_shaderData.vs.GetGUID(); }

        void SetTCSGUID(GUID p_guid);
        [[nodiscard]] GUID GetTCSGUID() const { return m_shaderData.tcs.GetGUID(); }
        
        void SetTESGUID(GUID p_guid);
        [[nodiscard]] GUID GetTESGUID() const { return m_shaderData.tes.GetGUID(); }
        
        void SetGSGUID(GUID p_guid);
        [[nodiscard]] GUID GetGSGUID() const { return m_shaderData.gs.GetGUID(); }
        
        void SetFSGUID(GUID p_guid);
        [[nodiscard]] GUID GetFSGUID() const { return m_shaderData.fs.GetGUID(); }
        
        /// @brief Determines whether the component provides custom bounds.
        /// @return True if the component provides custom bounds, otherwise false.
        [[nodiscard]] bool HasBoundsOverride() const override { return true; }

        /// @brief Gets the custom bounds provided by the component.
        /// @return The bounding box provided by the component.
        [[nodiscard]] const NodeBounds *GetBounds() const override { return &m_bounds; }

        /// @brief Determines whether a mesh, material, texture or shader resource fits one of the component's slots.
        [[nodiscard]] bool CanApplyResource(const Droplet::MetaEntry &p_entry) const override;

        /// @brief Applies a mesh, material, texture or shader resource to the slot it fits.
        bool TryApplyResource(const Droplet::MetaEntry &p_entry) override;

    protected:
        void StartImpl() override;
        void UpdateImpl() override;
		void QueueRenderImpl() override;
        void RenderUIImpl() override;
        [[nodiscard]] Droplet::Common::RenderData GetRenderDataImpl() override;

        nlohmann::json SerializeImpl() override;
        void DeserializeImpl(nlohmann::json p_compJson) override;

    private:
        void UpdateMaterialResources();

        // Settings
		bool m_transparent = false;
        std::optional<glm::vec4> m_colorOverride = glm::vec4(1.0f);
        std::optional<float> m_effectStrengthOverride = 1.0f;

        // Resource handles
        StaticResourceHandle<MeshResource> m_mesh {};
        StaticResourceHandle<MaterialResource> m_material {};

        // A texture that is not a resource
        GUID m_textureTarget = C_INVALID_GUID; ///< a camera's target id, when m_textureIsTarget
        bool m_textureIsTarget = false;

        StaticResourceHandle<Texture2DResource> m_2dTexture {};

        struct ShaderResources
        {
            StaticResourceHandle<ShaderResource> vs {};
            StaticResourceHandle<ShaderResource> tcs {};
            StaticResourceHandle<ShaderResource> tes {};
            StaticResourceHandle<ShaderResource> gs {};
            StaticResourceHandle<ShaderResource> fs {};
        } m_shaderData;

        StaticResourceHandle<Texture2DResource> m_materialTexture {};
        ShaderResources m_materialShaderData {};
        MaterialResource::Properties m_materialDependencyGuids {};

        // Display Names

		std::string m_meshDisplayName;
        std::string m_materialDisplayName;
		std::string m_textureDisplayName;

        std::string m_vsDisplayName;
        std::string m_tcsDisplayName;
        std::string m_tesDisplayName;
        std::string m_gsDisplayName;
        std::string m_fsDisplayName;

        MeshNodeBounds m_bounds;
    };
}