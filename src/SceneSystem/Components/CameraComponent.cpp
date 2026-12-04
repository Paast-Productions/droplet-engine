#include "CameraComponent.hpp"

#include <SceneSystem/Scene.hpp>
#include <SceneSystem/Node.hpp>
#include <Graphics/Debug/DebugDraw.hpp>
#include <ImGui/imgui.h>

using namespace Droplet::Scene;
using namespace Droplet::Common;
using namespace Droplet::Graphics;
using namespace Droplet::Graphics::Debug;

namespace
{
    /// camera layers in the order of how they are stacked (Scene < ScreenSpace < UI)
    constexpr CameraLayer C_CAMERA_LAYERS[] = { CameraLayer::Scene, CameraLayer::ScreenSpace, CameraLayer::UI };

    /// The renderer's built-in effects, in the order the inspector lists them
    constexpr PostEffect C_POST_EFFECTS[] = {
        PostEffect::Grayscale, PostEffect::Contrast, PostEffect::Invert, PostEffect::Blur, PostEffect::AutoExposure,
        PostEffect::Noise
    };

    /// What an effect's amount means; nullptr if the effect has no amount
    const char* AmountLabel(PostEffect p_effect)
    {
        switch (p_effect)
        {
        case PostEffect::Contrast: return "Contrast"; // 1 = unchanged
        case PostEffect::Blur: return "Radius (px)";
        case PostEffect::AutoExposure: return "Brightness"; // 1 = mid grey
        case PostEffect::Noise: return "Noise";
        default: return nullptr;
        }
    }
}

void CameraComponent::AddEffect(const std::string& p_effect)
{
    PostEffect effect = ToEnum(p_effect);
    if (effect == PostEffect::Unknown)
    {
        return;
    }

    m_postEffects.push_back({ .effect = effect, .amount = 1.0f });
}

void CameraComponent::RemoveEffect(const std::string& p_effect)
{
    PostEffect effect = ToEnum(p_effect);
    int i             = 0;
    for (auto effectDesc : m_postEffects)
    {
        if (effectDesc.effect == effect)
        {
            m_postEffects.erase(m_postEffects.begin() + i);
            break;
        }
        ++i;
    }
}

void CameraComponent::SetEffectAmount(const std::string& p_effect, float p_amount)
{
    PostEffect effect = ToEnum(p_effect);

    for (auto& effectDesc : m_postEffects)
    {
        if (effectDesc.effect == effect)
        {
            effectDesc.amount = p_amount;
            break;
        }
    }
}

void CameraComponent::StartImpl()
{
    // store target id case meshes refer to it
    if (m_target.id == C_INVALID_GUID)
    {
        m_target.id = GuidUtils::Generate();
    }
    m_target.extent = {
        .width  = static_cast<std::uint32_t>(m_resolution.x),
        .height = static_cast<std::uint32_t>(m_resolution.y)
    };
}

void CameraComponent::LateUpdateImpl()
{
    if (m_camPosDirty)
    {
        Transform& t = GetOwner()->GetTransform();

        m_camera.SetPosition(t.GetPosition(Transform::Space::World));
        m_camera.SetOrientation(t.GetRotation(Transform::Space::World));

        m_frustum = m_camera.GetFrustum();
    }

    m_camPosDirty = true;
}

void CameraComponent::QueueRenderImpl()
{
    if (m_camPosDirty)
    {
        Transform& t = GetOwner()->GetTransform();

        m_camera.SetPosition(t.GetPosition(Transform::Space::World));
        m_camera.SetOrientation(t.GetRotation(Transform::Space::World));

        m_frustum     = m_camera.GetFrustum();
        m_camPosDirty = false;
    }

    if (m_dirty)
    {
        // same id, new size: the renderer replaces the image
        m_target.extent = { static_cast<std::uint32_t>(m_resolution.x), static_cast<std::uint32_t>(m_resolution.y) };
        m_dirty         = false;
    }

    if (EngineFlagsOwner::IsUpdateFlagSet(UpdateFlags::SkipAutoRender) || !m_autoRender)
    {
        if (!m_manualRender)
        {
            return;
        }
    }

    m_manualRender = false;

    std::weak_ptr<Scene> scene                  = GetOwner()->GetScene();
    std::shared_ptr<Component> comp             = shared_from_this();
    std::shared_ptr<CameraComponent> cameraComp = std::dynamic_pointer_cast<CameraComponent>(comp);

    scene.lock()->QueueRenderer(cameraComp);
}

void CameraComponent::EditorUpdateImpl()
{
    if (/*!m_debugDraw && */!m_uiSelected)
    {
        return;
    }

    m_uiSelected = false;

    Transform& t = GetOwner()->GetTransform();

    m_camera.SetPosition(t.GetPosition(Transform::Space::World));
    m_camera.SetOrientation(t.GetRotation(Transform::Space::World));

    m_frustum = m_camera.GetFrustum();

    DebugDraw::DrawFrustum(
        m_frustum,
        glm::vec4(0.5f, 0.5f, 0.5f, 0.7f),
        false,
        true
    );
}

void CameraComponent::RenderUIImpl()
{
#ifdef _EDITOR
    using namespace ImGui;

    m_uiSelected = true;

    Common::DrawLayerUtility::SetLayerMaskUI("Draw Layers", m_drawLayerMask);

    InputInt("Priority", &m_priority);

    if (BeginCombo("Camera Layer", GetLayerName()))
    {
        for (const CameraLayer option : C_CAMERA_LAYERS)
        {
            if (Selectable(ToString(option), option == m_layer))
            {
                m_layer = option;
            }
        }
        EndCombo();
    }
    SetItemTooltip("Layer to draw to. Scene: default, ScreenSpace: Own depth, UI: on top");

    if (m_layer != CameraLayer::Scene)
    {
        std::vector<std::pair<GUID, std::string>> options{ { C_INVALID_GUID, "Main camera" } };
        if (const std::shared_ptr<Scene> scene = TryGetScene())
        {
            for (const std::weak_ptr<CameraComponent>& cameraWeak : scene->GetCameraStack())
            {
                std::shared_ptr<CameraComponent> camera = cameraWeak.lock();
                if (camera && camera.get() != this && camera->GetLayer() == CameraLayer::Scene && camera->GetTarget().id
                    != C_INVALID_GUID)
                {
                    const std::shared_ptr<Node> owner = camera->GetOwner();
                    options.emplace_back(
                        camera->GetTarget().id,
                        owner
                            ? owner->GetName()
                            : "Camera"
                    );
                }
            }
        }
        const auto current = std::ranges::find(options, m_layerTargetId, &std::pair<GUID, std::string>::first);
        if (BeginCombo("Draw Onto", current != options.end() ? current->second.c_str() : "missing camera"))
        {
            for (const auto& [targetId, name] : options)
            {
                PushID(static_cast<int>(targetId ^ (targetId >> 32))); // have to bit shift to make it fit the uint32
                if (Selectable(name.c_str(), targetId == m_layerTargetId))
                {
                    m_layerTargetId = targetId;
                }
                PopID();
            }
            EndCombo();
        }
        SetItemTooltip("The Scene camera whose image this camera draws onto. Not drawn while that camera is not");
    }


    Checkbox("Auto Render", &m_autoRender);

    bool orthographic = m_camera.GetProjection() == Projection::Orthographic;
    if (Checkbox("Orthographic", &orthographic))
    {
        m_camera.SetProjection(orthographic ? Projection::Orthographic : Projection::Perspective);
    }

    if (orthographic)
    {
        float height = m_camera.GetOrthographicHeight();
        if (DragFloat("Ortho Height", &height, 0.1f, 0.01f, 100000.0f))
        {
            m_camera.SetOrthographicHeight(std::max(0.01f, height));
        }
    }
    else
    {
        float fov = m_camera.GetFOV();
        if (SliderFloat("FOV", &fov, 1.0f, 179.0f))
        {
            m_camera.SetFOV(fov);
        }
    }

    glm::ivec2 res = m_resolution;
    if (DragInt2("Resolution", &res.x, 0.25f))
    {
        res = glm::max(res, glm::ivec2(1, 1));
        SetResolution(res);
    }

    glm::vec2 planes   = m_camera.GetPlanes();
    bool planesChanged = false;
    planesChanged      |= DragFloat("Near", &planes.x, 0.001f);
    planesChanged      |= DragFloat("Far", &planes.y, 0.1f);
    if (planesChanged)
    {
        m_camera.SetPlanes(std::max(0.01f, planes.x), std::max(0.01f, planes.y));
    }

    Checkbox("Debug Draw", &m_debugDraw);

    ColorEdit4("Clear Color", &m_clearColor.x);

    if (TreeNode("Post Effects"))
    {
        // applied top to bottom; changes are collected and applied after the loop
        int removeIndex = -1;
        int swapIndex   = -1; // swaps with the next effect
        for (int i = 0; i < static_cast<int>(m_postEffects.size()); ++i)
        {
            PostEffectDesc& effect = m_postEffects[i];
            PushID(i);

            SetNextItemWidth(120.0f);
            if (BeginCombo("##effect", ToString(effect.effect)))
            {
                for (const PostEffect candidate : C_POST_EFFECTS)
                {
                    if (Selectable(ToString(candidate), candidate == effect.effect))
                    {
                        effect.effect = candidate;
                    }
                }
                EndCombo();
            }

            if (const char* label = AmountLabel(effect.effect))
            {
                SameLine();
                SetNextItemWidth(80.0f);
                DragFloat(label, &effect.amount, 0.01f, 0.0f, 100.0f);
            }

            SameLine();
            if (ArrowButton("##up", ImGuiDir_Up) && i > 0)
            {
                swapIndex = i - 1;
            }
            SameLine();
            if (ArrowButton("##down", ImGuiDir_Down) && i + 1 < static_cast<int>(m_postEffects.size()))
            {
                swapIndex = i;
            }
            SameLine();
            if (SmallButton("X"))
            {
                removeIndex = i;
            }
            PopID();
        }

        if (swapIndex >= 0)
        {
            std::swap(m_postEffects[swapIndex], m_postEffects[swapIndex + 1]);
        }
        if (removeIndex >= 0)
        {
            m_postEffects.erase(m_postEffects.begin() + removeIndex);
        }
        if (Button("Add Effect"))
        {
            m_postEffects.push_back({});
        }
        TreePop();
    }

    if (Button("Trigger Render"))
    {
        TriggerRender();
    }

    if (TreeNode("Preview"))
    {
        ImTextureRef camViewTexture = ImTextureRef(Common::ImGuiTextureId(m_target.id));
        SliderFloat("Zoom", &m_uiScale, 0.0f, 2.0f);

        float availWidth  = GetContentRegionAvail().x;
        float imageWidth  = availWidth * m_uiScale;
        float imageHeight = imageWidth / m_camera.GetAspect();

        // Render the camera view texture to the scene view window
        ImGui::Image(camViewTexture, ImVec2(imageWidth, imageHeight), ImVec2(0, 0), ImVec2(1, 1));

        TreePop();
    }

#endif
}

void CameraComponent::SetResolution(glm::ivec2 p_resolution)
{
    if (p_resolution.x <= 0 || p_resolution.y <= 0)
    {
        throw std::invalid_argument("Resolution must be greater than zero.");
    }

    m_resolution = p_resolution;
    m_camera.SetAspect(static_cast<float>(p_resolution.x) / static_cast<float>(p_resolution.y));
    m_dirty = true;
}

void CameraComponent::CullRenderables(
    const std::vector<std::pair<std::shared_ptr<Node>, std::shared_ptr<Component>>>& p_renderables)
{
    auto visibleComponents = GetOwner()->GetScene()->GetNodesIntersectingFrustum(m_frustum);

    // Filter the renderables to only include those that are visible in the camera's frustum
    for (const auto& [node, component] : p_renderables)
    {
        if (!node || !component)
        {
            continue;
        }

        if (!Core::LayerUtility::IsLayerEnabled(node->GetDrawLayer(), m_drawLayerMask))
        {
            continue;
        }

        // Check if the node is in the list of visible components
        auto it = std::find_if(
            visibleComponents.begin(),
            visibleComponents.end(),
            [&node](const std::weak_ptr<Droplet::Scene::Node>& weakNode)
            {
                auto sharedNode = weakNode.lock();
                return sharedNode && sharedNode == node;
            }
        );

        if (it != visibleComponents.end())
        {
            m_renderData.push_back(component->GetRenderData());
        }
    }
}

CameraRenderData CameraComponent::GetRenderData() const
{
    CameraRenderData renderData{};
    renderData.camera        = m_camera;
    renderData.priority      = m_priority;
    renderData.layer         = m_layer;
    renderData.layerTargetId = m_layerTargetId;
    renderData.target        = m_target;
    renderData.renderData    = m_renderData;
    renderData.debug         = m_debugDraw;
    renderData.clearColor    = m_clearColor;
    renderData.postEffects   = m_postEffects;

    return renderData;
}

nlohmann::json CameraComponent::SerializeImpl()
{
    using namespace nlohmann;

    json compJson = json::object();

    json cameraJson = json::object();
    {
        cameraJson["fov"]                = m_camera.GetFOV();
        cameraJson["planes"]             = { m_camera.GetPlanes().x, m_camera.GetPlanes().y };
        cameraJson["orthographic"]       = m_camera.GetProjection() == Projection::Orthographic;
        cameraJson["orthographicHeight"] = m_camera.GetOrthographicHeight();
    }
    compJson["camera"] = cameraJson;

    compJson["drawLayerMask"] = m_drawLayerMask;
    compJson["priority"]      = m_priority;
    compJson["layer"]         = GetLayerName();
    compJson["layerTargetId"] = m_layerTargetId;
    compJson["autoRender"]    = m_autoRender;
    compJson["resolution"]    = { m_resolution.x, m_resolution.y };
    compJson["clearColor"]    = { m_clearColor.r, m_clearColor.g, m_clearColor.b, m_clearColor.a };
    compJson["debugDraw"]     = m_debugDraw;

    json effectsJson = json::array();
    for (const PostEffectDesc& effect : m_postEffects)
    {
        effectsJson.push_back({ { "effect", ToString(effect.effect) }, { "amount", effect.amount } });
    }
    compJson["postEffects"] = effectsJson;
    compJson["targetId"]    = m_target.id; // if a mesh uses the output as a texture

    return compJson;
}

void CameraComponent::DeserializeImpl(nlohmann::json p_compJson)
{
    using namespace nlohmann;

    if (p_compJson.contains("camera"))
    {
        json cameraJson = p_compJson["camera"];
        if (cameraJson.contains("fov"))
        {
            m_camera.SetFOV(cameraJson["fov"].get<float>());
        }

        if (cameraJson.contains("planes"))
        {
            auto& planes = cameraJson["planes"];
            if (planes.is_array() && planes.size() == 2)
            {
                float nearPlane = planes[0].get<float>();
                float farPlane  = planes[1].get<float>();
                m_camera.SetPlanes(nearPlane, farPlane);
            }
        }

        if (cameraJson.contains("orthographic"))
        {
            m_camera.SetProjection(
                cameraJson["orthographic"].get<bool>() ? Projection::Orthographic : Projection::Perspective
            );
        }

        if (cameraJson.contains("orthographicHeight"))
        {
            m_camera.SetOrthographicHeight(cameraJson["orthographicHeight"].get<float>());
        }
    }

    if (p_compJson.contains("drawLayerMask"))
    {
        m_drawLayerMask = static_cast<DrawLayer>(p_compJson["drawLayerMask"].get<std::uint32_t>());
    }

    if (p_compJson.contains("priority"))
    {
        m_priority = p_compJson["priority"].get<int32_t>();
    }

    if (p_compJson.contains("layer"))
    {
        const std::string name = p_compJson["layer"].get<std::string>();

        const auto layer = std::ranges::find_if(
            C_CAMERA_LAYERS,
            [&name](CameraLayer p_layer) { return name == ToString(p_layer); }
        );
        m_layer = layer != std::end(C_CAMERA_LAYERS)
                      ? *layer
                      : CameraLayer::Scene;
    }
    if (p_compJson.contains("layerTargetId"))
    {
        m_layerTargetId = p_compJson["layerTargetId"].get<GUID>();
    }

    if (p_compJson.contains("autoRender"))
    {
        m_autoRender = p_compJson["autoRender"].get<bool>();
    }

    if (p_compJson.contains("resolution"))
    {
        auto& res = p_compJson["resolution"];
        if (res.is_array() && res.size() == 2)
        {
            int width  = res[0].get<int>();
            int height = res[1].get<int>();
            SetResolution(glm::ivec2(width, height));
        }
    }

    if (p_compJson.contains("clearColor"))
    {
        auto& color = p_compJson["clearColor"];
        if (color.is_array() && color.size() == 4)
        {
            m_clearColor.r = color[0].get<float>();
            m_clearColor.g = color[1].get<float>();
            m_clearColor.b = color[2].get<float>();
            m_clearColor.a = color[3].get<float>();
        }
    }

    if (p_compJson.contains("postEffects") && p_compJson["postEffects"].is_array())
    {
        // by name, so reordering the enum does not change saved scenes; unknown names are skipped
        m_postEffects.clear();
        for (const json& effectJson : p_compJson["postEffects"])
        {
            const std::string name = effectJson.value("effect", std::string{});
            const auto known       = std::ranges::find_if(
                C_POST_EFFECTS,
                [&name](PostEffect p_effect) { return name == ToString(p_effect); }
            );
            if (known != std::end(C_POST_EFFECTS))
            {
                m_postEffects.push_back({ .effect = *known, .amount = effectJson.value("amount", 1.0f) });
            }
        }
    }

    if (p_compJson.contains("debugDraw"))
    {
        m_debugDraw = p_compJson["debugDraw"].get<bool>();
    }

    if (p_compJson.contains("targetId"))
    {
        m_target.id = p_compJson["targetId"].get<GUID>();
    }

    m_dirty = true;
}
