#include "CameraComponent.hpp"

#include <SceneSystem/Scene.hpp>
#include <SceneSystem/Node.hpp>
#include <SceneSystem/Serialization/SerializationContext.hpp>
#include <Graphics/Debug/DebugDraw.hpp>
#include <ImGui/imgui.h>

#include <algorithm>
#include <unordered_map>

using Droplet::GUID;
using namespace Droplet::Scene;
using namespace Droplet::Common;
using namespace Droplet::Graphics;
using namespace Droplet::Graphics::Debug;

namespace
{
    /// Which camera draws into each target id, so a copied camera will gets its own id.
    std::unordered_map<GUID, const CameraComponent*>& TargetOwners()
    {
        static std::unordered_map<GUID, const CameraComponent*> owners;
        return owners;
    }

    /// The camera components in a scene's hierarchy
    std::vector<std::shared_ptr<CameraComponent>> CamerasIn(const Scene& p_scene)
    {
        std::vector<std::shared_ptr<CameraComponent>> cameras;
        for (const std::shared_ptr<Node>& root : p_scene.GetRoots())
        {
            if (!root)
            {
                continue;
            }

            std::vector<std::shared_ptr<Node>> nodes = root->GetChildren(true);
            nodes.push_back(root);

            for (const std::shared_ptr<Node>& node : nodes)
            {
                if (const std::shared_ptr<CameraComponent> camera = node
                                                                        ? node->GetComponent<CameraComponent>()
                                                                        : nullptr)
                {
                    cameras.push_back(camera);
                }
            }
        }
        return cameras;
    }

    /// True if `p_nodes` holds `p_node`
    bool ContainsNode(const std::vector<std::weak_ptr<Node>>& p_nodes, const Node* p_node)
    {
        return std::ranges::any_of(p_nodes, [p_node](const std::weak_ptr<Node>& node)
        {
            return node.lock().get() == p_node;
        });
    }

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

    m_postEffects.push_back({.effect = effect, .amount = 1.0f});
}

void CameraComponent::RemoveEffect(const std::string& p_effect)
{
    PostEffect effect = ToEnum(p_effect);
    int i = 0;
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

CameraComponent::~CameraComponent()
{
    ReleaseTargetId(); // free up this camera's target id
}

void CameraComponent::ClaimTargetId()
{
    std::unordered_map<GUID, const CameraComponent*>& owners = TargetOwners();

    if (m_target.id != C_INVALID_GUID)
    {
        const auto [owner, claimed] = owners.try_emplace(m_target.id, this);
        if (claimed || owner->second == this)
        {
            return;
        }
    }

    // if code reaches here, this camera does not have a unique target id and it was most likely copy pasted, or another
    // camera draws onto this
    ReleaseTargetId();
    m_target.id = GuidUtils::Generate();
    owners.emplace(m_target.id, this);
}

void CameraComponent::ReleaseTargetId()
{
    std::unordered_map<GUID, const CameraComponent*>& owners = TargetOwners();
    if (const auto owner = owners.find(m_target.id); owner != owners.end() && owner->second == this)
    {
        owners.erase(owner);
    }
}

void CameraComponent::AddOverlayCamera(const std::shared_ptr<Node>& p_cameraNode)
{
    if (p_cameraNode && p_cameraNode != GetOwner() && !ContainsNode(m_overlayCameras, p_cameraNode.get()))
    {
        m_overlayCameras.push_back(p_cameraNode);
    }
}

void CameraComponent::RemoveOverlayCamera(const Node* p_cameraNode)
{
    std::erase_if(m_overlayCameras, [p_cameraNode](const std::weak_ptr<Node>& node)
    {
        return node.lock().get() == p_cameraNode;
    });
}

std::shared_ptr<CameraComponent> CameraComponent::FindStackBase() const
{
    const std::shared_ptr<Scene> scene = TryGetScene();
    const std::shared_ptr<Node> owner = GetOwner();
    if (!scene || !owner)
    {
        return nullptr;
    }
    for (const std::shared_ptr<CameraComponent>& camera : CamerasIn(*scene))
    {
        if (camera.get() != this && ContainsNode(camera->m_overlayCameras, owner.get()))
        {
            return camera;
        }
    }
    return nullptr;
}

GUID CameraComponent::PreviewTargetId() const
{
    // an overlay draws onto its base's image and has none of its own
    const std::shared_ptr<CameraComponent> base = FindStackBase();
    return base ? base->GetTarget().id : m_target.id;
}

void CameraComponent::ResolveReferences(SerializationContext& p_context)
{
    std::vector<std::uint64_t> stillUnresolved;
    for (const std::uint64_t id : m_unresolvedOverlayIDs)
    {
        if (const std::shared_ptr<Node> node = p_context.FindNode(id))
        {
            AddOverlayCamera(node);
        }
        else
        {
            stillUnresolved.push_back(id); // not in this load (a pasted camera whose overlays were not copied)
        }
    }
    m_unresolvedOverlayIDs = std::move(stillUnresolved);
}

void CameraComponent::StartImpl()
{
    // store target id case meshes refer to it
    ClaimTargetId();

    m_target.extent = {
        .width = static_cast<std::uint32_t>(m_resolution.x),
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
    ClaimTargetId(); // called every frame so a copy-pasted camera has its own id

    if (m_camPosDirty)
    {
        Transform& t = GetOwner()->GetTransform();

        m_camera.SetPosition(t.GetPosition(Transform::Space::World));
        m_camera.SetOrientation(t.GetRotation(Transform::Space::World));

        m_frustum = m_camera.GetFrustum();
        m_camPosDirty = false;
    }

    if (m_dirty)
    {
        // same id, new size: the renderer replaces the image
        m_target.extent = {static_cast<std::uint32_t>(m_resolution.x), static_cast<std::uint32_t>(m_resolution.y)};
        m_dirty = false;
    }

    if (EngineFlagsOwner::IsUpdateFlagSet(UpdateFlags::SkipAutoRender) || !m_autoRender)
    {
        if (!m_manualRender)
        {
            return;
        }
    }

    m_manualRender = false;

    std::weak_ptr<Scene> scene = GetOwner()->GetScene();
    std::shared_ptr<Component> comp = shared_from_this();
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

    if (const std::shared_ptr<CameraComponent> base = FindStackBase())
    {
        const std::shared_ptr<Node> baseNode = base->GetOwner();
        TextDisabled("Drawn over: %s", baseNode ? baseNode->GetName().c_str() : "a camera");
        SetItemTooltip(
            "In that camera's Overlay Cameras: draws onto its image, after it. Remove it there to draw on its own");
    }
    else
    {
        // a camera node that is not this one, not listed yet, not in another stack and without overlays of its own
        const auto acceptCamera = [this](Node* p_node)
        {
            if (p_node == nullptr || p_node == GetOwner().get() || ContainsNode(m_overlayCameras, p_node))
            {
                return false;
            }

            const std::shared_ptr<CameraComponent> camera = p_node->GetComponent<CameraComponent>();
            if (!camera || !camera->m_overlayCameras.empty())
            {
                return false;
            }

            const std::shared_ptr<Scene> scene = TryGetScene();
            return !scene || std::ranges::none_of(CamerasIn(*scene),
                                                  [p_node](const std::shared_ptr<CameraComponent>& other)
                                                  {
                                                      return ContainsNode(other->m_overlayCameras, p_node);
                                                  });
        };

        // makes the last item accept a camera dragged from the hierarchy
        const auto cameraDropTarget = [this, &acceptCamera]()
        {
            if (!BeginDragDropTarget())
            {
                return;
            }
            const ImGuiPayload* payload = GetDragDropPayload();
            if (payload && payload->IsDataType("SCENE_NODE") && payload->DataSize == sizeof(Node*))
            {
                Node* dropped = *static_cast<Node**>(payload->Data);
                if (!acceptCamera(dropped))
                {
                    SetTooltip(
                        "Needs a camera node: not this one, not already in a stack, without overlays of its own");
                }
                else if (AcceptDragDropPayload("SCENE_NODE"))
                {
                    AddOverlayCamera(dropped->shared_from_this());
                }
            }
            EndDragDropTarget();
        };

        const bool open = TreeNode("Overlay Cameras");
        SetItemTooltip("Drawn over this camera in order of top to bottom.");
        cameraDropTarget();
        if (open)
        {
            // changes are collected and applied after the loop, as in Post Effects
            int removeIndex = -1;
            int swapIndex = -1; // swaps with the next camera
            const float arrowsWidth = 2.0f * GetFrameHeight() + 2.0f * GetStyle().ItemSpacing.x;
            for (int i = 0; i < static_cast<int>(m_overlayCameras.size()); ++i)
            {
                PushID(i);
                const std::shared_ptr<Node> node = m_overlayCameras[i].lock();
                Selectable(node ? node->GetName().c_str() : "(missing)", false, 0,
                           ImVec2(std::max(1.0f, GetContentRegionAvail().x - arrowsWidth), 0.0f));
                if (BeginPopupContextItem())
                {
                    if (MenuItem("Remove"))
                    {
                        removeIndex = i;
                    }
                    EndPopup();
                }
                SetItemTooltip("Right-click to remove");

                SameLine();
                if (ArrowButton("##up", ImGuiDir_Up) && i > 0)
                {
                    swapIndex = i - 1;
                }
                SameLine();
                if (ArrowButton("##down", ImGuiDir_Down) && i + 1 < static_cast<int>(m_overlayCameras.size()))
                {
                    swapIndex = i;
                }
                PopID();
            }

            if (swapIndex >= 0)
            {
                std::swap(m_overlayCameras[swapIndex], m_overlayCameras[swapIndex + 1]);
            }
            if (removeIndex >= 0)
            {
                m_overlayCameras.erase(m_overlayCameras.begin() + removeIndex);
            }

            if (Button("Add Camera"))
            {
                OpenPopup("AddOverlayCamera");
            }
            cameraDropTarget();
            if (BeginPopup("AddOverlayCamera"))
            {
                bool anyCamera = false;
                if (const std::shared_ptr<Scene> scene = TryGetScene())
                {
                    for (const std::shared_ptr<CameraComponent>& camera : CamerasIn(*scene))
                    {
                        const std::shared_ptr<Node> node = camera->GetOwner();
                        if (!node || !acceptCamera(node.get()))
                        {
                            continue;
                        }
                        anyCamera = true;
                        PushID(node.get());
                        if (Selectable(node->GetName().c_str()))
                        {
                            AddOverlayCamera(node);
                        }
                        PopID();
                    }
                }
                if (!anyCamera)
                {
                    TextDisabled("No camera can be added");
                }
                EndPopup();
            }
            TreePop();
        }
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

    glm::vec2 planes = m_camera.GetPlanes();
    bool planesChanged = false;
    planesChanged |= DragFloat("Near", &planes.x, 0.001f);
    planesChanged |= DragFloat("Far", &planes.y, 0.1f);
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
        int swapIndex = -1; // swaps with the next effect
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
        ImTextureRef camViewTexture = ImTextureRef(Common::ImGuiTextureId(PreviewTargetId()));
        SliderFloat("Zoom", &m_uiScale, 0.0f, 2.0f);

        float availWidth = GetContentRegionAvail().x;
        float imageWidth = availWidth * m_uiScale;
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
    renderData.camera = m_camera;
    renderData.priority = m_priority;
    renderData.overlayTargets = GetOverlayTargets();
    renderData.target = m_target;
    renderData.renderData = m_renderData;
    renderData.debug = m_debugDraw;
    renderData.clearColor = m_clearColor;
    renderData.postEffects = m_postEffects;

    return renderData;
}

nlohmann::json CameraComponent::SerializeImpl()
{
    using namespace nlohmann;

    json compJson = json::object();

    json cameraJson = json::object();
    {
        cameraJson["fov"] = m_camera.GetFOV();
        cameraJson["planes"] = {m_camera.GetPlanes().x, m_camera.GetPlanes().y};
        cameraJson["orthographic"] = m_camera.GetProjection() == Projection::Orthographic;
        cameraJson["orthographicHeight"] = m_camera.GetOrthographicHeight();
    }
    compJson["camera"] = cameraJson;

    compJson["drawLayerMask"] = m_drawLayerMask;
    compJson["priority"] = m_priority;

    // by node id, resolved after load; ids not resolved yet are kept
    json overlaysJson = json::array();
    for (const std::weak_ptr<Node>& weakNode : m_overlayCameras)
    {
        if (const std::shared_ptr<Node> node = weakNode.lock())
        {
            overlaysJson.push_back(node->GetID());
        }
    }

    for (const std::uint64_t id : m_unresolvedOverlayIDs)
    {
        overlaysJson.push_back(id);
    }

    compJson["overlayCameras"] = overlaysJson;
    compJson["autoRender"] = m_autoRender;
    compJson["resolution"] = {m_resolution.x, m_resolution.y};
    compJson["clearColor"] = {m_clearColor.r, m_clearColor.g, m_clearColor.b, m_clearColor.a};
    compJson["debugDraw"] = m_debugDraw;

    json effectsJson = json::array();
    for (const PostEffectDesc& effect : m_postEffects)
    {
        effectsJson.push_back({{"effect", ToString(effect.effect)}, {"amount", effect.amount}});
    }
    compJson["postEffects"] = effectsJson;
    compJson["targetId"] = m_target.id; // if a mesh uses the output as a texture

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
                float farPlane = planes[1].get<float>();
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

    if (p_compJson.contains("overlayCameras") && p_compJson["overlayCameras"].is_array())
    {
        m_overlayCameras.clear();
        m_unresolvedOverlayIDs.clear();
        for (const json& id : p_compJson["overlayCameras"])
        {
            m_unresolvedOverlayIDs.push_back(id.get<std::uint64_t>());
        }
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
            int width = res[0].get<int>();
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
            const auto known = std::ranges::find_if(
                C_POST_EFFECTS,
                [&name](PostEffect p_effect) { return name == ToString(p_effect); }
            );
            if (known != std::end(C_POST_EFFECTS))
            {
                m_postEffects.push_back({.effect = *known, .amount = effectJson.value("amount", 1.0f)});
            }
        }
    }

    if (p_compJson.contains("debugDraw"))
    {
        m_debugDraw = p_compJson["debugDraw"].get<bool>();
    }

    if (p_compJson.contains("targetId"))
    {
        ReleaseTargetId();
        m_target.id = p_compJson["targetId"].get<GUID>();
    }

    m_dirty = true;
}

std::vector<GUID> CameraComponent::GetOverlayTargets() const
{
    std::vector<GUID> targets;
    targets.reserve(m_overlayCameras.size());

    for (const std::weak_ptr<Node>& weakNode : m_overlayCameras)
    {
        // a removed node, a node whose camera was removed, or a camera without a target yet is skipped
        const std::shared_ptr<Node> node = weakNode.lock();
        const std::shared_ptr<CameraComponent> camera = node
                                                            ? node->GetComponent<CameraComponent>()
                                                            : nullptr;
        if (camera && camera.get() != this && camera->GetTarget().id != C_INVALID_GUID)
        {
            targets.push_back(camera->GetTarget().id);
        }
    }

    return targets;
}
