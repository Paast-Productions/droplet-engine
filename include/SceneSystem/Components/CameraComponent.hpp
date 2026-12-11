#pragma once

#include <memory>
#include <string_view>
#include <vector>

#include <glm/glm.hpp>
#include <json/json.hpp>

#include <SceneSystem/Component.hpp>
#include <SceneSystem/Scene.hpp>
#include <Common/RenderDesc.hpp>
#include <Common/Camera.hpp>
#include <Common/DrawLayer.hpp>

namespace Droplet::Scene
{
    /// @brief Component representing a camera attached to a scene Node.e
    class CameraComponent : public Component
    {
    public:
        /// @brief Gets the type name of the component.
        /// @return The type name of the component.
        [[nodiscard]] std::string_view GetTypeName() const override
        {
            return "CameraComponent";
        }

        ~CameraComponent() final;

        /// Gets a reference to the camera instance.
        [[nodiscard]] Common::Camera& GetCamera() { return m_camera; }
        /// Gets a const reference to the camera instance.
        [[nodiscard]] const Common::Camera& GetCamera() const { return m_camera; }

        /// Gets the camera's view frustum.
        [[nodiscard]] Math::Frustum& GetFrustum() { return m_frustum; }
        /// Gets a const reference to the camera's view frustum.
        [[nodiscard]] const Math::Frustum& GetFrustum() const { return m_frustum; }

        /// Gets the draw layer mask of the camera. Only objects with a draw layer that is a subset of the mask will be drawn.
        [[nodiscard]] Common::DrawLayer GetDrawLayerMask() const { return m_drawLayerMask; }
        /// Sets the draw layer mask of the camera. Only objects with a draw layer that is a subset of the mask will be drawn.
        void SetDrawLayerMask(Common::DrawLayer p_mask) { m_drawLayerMask = p_mask; }

        /// Gets the priority of the camera. Lower priority cameras are drawn first.
        [[nodiscard]] int32_t GetPriority() const { return m_priority; }
        /// Sets the priority of the camera. Lower priority cameras are drawn first.
        void SetPriority(int32_t p_priority) { m_priority = p_priority; }

        /// Gets the parent nodes of all cameras that draw on top of this one's output.
        [[nodiscard]] std::vector<std::weak_ptr<Node>> GetOverlayCameras() const;

        /// @brief Adds a camera node at the top of the stack.
        /// @returns false if camera cannot be an overlay here
        bool AddOverlayCamera(const std::shared_ptr<Node>& p_cameraNode);

        /// returns true if the node being added is not this, not already an overlay and doesn't have its own overlays
        [[nodiscard]] bool CanAddOverlay(Node* p_cameraNode) const;
        /// Removes a camera node from the stack.
        void RemoveOverlayCamera(const Node* p_cameraNode);

        /// Gets the resolution of the camera.
        [[nodiscard]] glm::ivec2 GetResolution() const { return m_resolution; }
        /// Sets the resolution of the camera.
        void SetResolution(glm::ivec2 p_resolution);

        /// @brief The camera whose Overlay Cameras list this one; null if this
        /// camera draws its own image
        [[nodiscard]] std::shared_ptr<CameraComponent> FindStackBase() const;

        void ResolveReferences(SerializationContext& p_context) override;


        /// @brief Returns true if this camera is rendering once per frame.
        [[nodiscard]] bool IsAutoRenderEnabled() const { return m_autoRender; }
        /// @brief Enables or disables auto rendering.
        void SetAutoRender(bool p_enabled) { m_autoRender = p_enabled; }

        /// @brief Renders once. On an overlay camera it renders its base camera's stack
        void TriggerRender();

        /// @brief Culls renderables based on the camera's frustum.
        void CullRenderables(
            const std::vector<std::pair<std::shared_ptr<Node>, std::shared_ptr<Component>>>& p_renderables);

        /// @brief Gets the camera's render data.
        [[nodiscard]] Common::CameraRenderData GetRenderData() const;
        /// @brief Clears the camera's render data vector.
        void ClearRenderData() { m_renderData.clear(); }

        /// Gets the camera's render target description
        [[nodiscard]] const Common::RenderTargetDesc& GetTarget() const { return m_target; }

        /// @brief Sets the camera's render target description
        void SetTarget(const Common::RenderTargetDesc& p_renderTarget)
        {
            ReleaseTargetId(); // free up id before replacing it
            m_target = p_renderTarget;
        }

        /// @brief Gets the camera's clear color.
        [[nodiscard]] glm::vec4 GetClearColor() const { return m_clearColor; }
        /// @brief Sets the camera's clear color.
        void SetClearColor(const glm::vec4& p_clearColor) { m_clearColor = p_clearColor; }

        /// @brief The built-in post effects applied to the camera's image, in order
        [[nodiscard]] const std::vector<Common::PostEffectDesc>& GetPostEffects() const { return m_postEffects; }
        /// @brief Sets the camera's post effects vector.
        void SetPostEffects(const std::vector<Common::PostEffectDesc>& p_effects) { m_postEffects = p_effects; }

        /// @brief Adds a post effect at the back of the camera's post effects vector
        void AddEffect(const std::string& p_effect);
        /// @brief Removes a post effect from the camera's post effects vector
        void RemoveEffect(const std::string& p_effect);
        /// @brief Sets the amount of a post effect in the camera's post effects vector
        void SetEffectAmount(const std::string& p_effect, float p_amount);

    protected:
        void StartImpl() override;
        void LateUpdateImpl() override;
        void QueueRenderImpl() override;
        void EditorUpdateImpl() override;
        void RenderUIImpl() override;

        nlohmann::json SerializeImpl() override;
        void DeserializeImpl(nlohmann::json p_compJson) override;

    private:
        /// Gives the camera a unique target id  (fix for copied cameras)
        void ClaimTargetId();
        /// Frees the camera's render target id
        void ReleaseTargetId() const;

        /// Updates the target id, view and target size for this frame
        void PrepareView();

        /// ID of the image for the inspector preview, either camera's own or the one at its stack base
        [[nodiscard]] GUID PreviewTargetId() const;
        /// Gets the GUID of the camera's rendering as overlays onto this camera's target
        [[nodiscard]] std::vector<GUID> GetOverlayTargets() const;


        Common::Camera m_camera{};
        Math::Frustum m_frustum{};

        Common::DrawLayer m_drawLayerMask{Common::DrawLayer::All}; ///< what layers to draw
        int32_t m_priority{0}; ///< higher is drawn later

        std::vector<SceneReference<Node>> m_overlayCameras{};
        ///< drawn over this camera, in order; may hold empty slots

        Common::RenderTargetDesc m_target{}; /// Render target description
        glm::ivec2 m_resolution{256, 256}; /// Camera resolution
        bool m_dirty{true};
        bool m_camPosDirty{true};

        bool m_autoRender{true};
        bool m_manualRender{false};

        bool m_debugDraw{false};
        bool m_uiSelected{false};
        float m_uiScale{1.0f};

        glm::vec4 m_clearColor{0.0f, 0.0f, 0.3f, 1.0f};
        std::vector<Common::PostEffectDesc> m_postEffects{}; ///< applied in order

        std::vector<Common::RenderData> m_renderData{}; ///< Filled by QueueRenderImpl() every frame when auto-rendering
    };
}
