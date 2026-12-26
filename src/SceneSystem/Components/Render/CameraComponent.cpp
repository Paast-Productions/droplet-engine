#include "Render/CameraComponent.hpp"

#include <SceneSystem/Scene.hpp>
#include <SceneSystem/Node.hpp>
#include <SceneSystem/Serialization/SerializationContext.hpp>
#include <Graphics/Debug/DebugDraw.hpp>
#include <Editor/NodeSlot.hpp>
#include <ImGui/imgui.h>

#include <algorithm>
#include <string>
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

    /// true if the vector holds p_node
    bool ContainsNode(const std::vector<SceneReference<Node>>& p_nodes, const Node* p_node)
    {
        return std::ranges::any_of(p_nodes, [p_node](const SceneReference<Node>& node)
        {
            return node.GetTarget().get() == p_node;
        });
    }

    /// The renderer's built-in effects, in the order the inspector lists them
    constexpr PostEffect C_POST_EFFECTS[] = {
        PostEffect::Grayscale, PostEffect::Contrast, PostEffect::Invert, PostEffect::Blur, PostEffect::AutoExposure,
        PostEffect::Noise, PostEffect::Crt, PostEffect::Fade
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
        case PostEffect::Crt: return "Crt";
        case PostEffect::Fade: return "Fade";
        default: return nullptr;
        }
    }

#ifdef _EDITOR
    /// A titled section heading with a line, like SeparatorText, that collapses the fields under it
    /// @return true while the section is open
    bool SectionHeader(const char* p_label, const char* p_tooltip = nullptr, bool p_defaultOpen = true)
    {
        using namespace ImGui;

        // an unlabelled tree node gives the arrow and a full-width click area; the title and line go over it
        const float startX = GetCursorPosX();
        AlignTextToFramePadding(); // the arrow at the title's height
        PushID(p_label);
        const bool open = TreeNodeEx("##section",
                                     (p_defaultOpen ? ImGuiTreeNodeFlags_DefaultOpen : ImGuiTreeNodeFlags_None)
                                     | ImGuiTreeNodeFlags_NoTreePushOnOpen | ImGuiTreeNodeFlags_SpanAvailWidth
                                     | ImGuiTreeNodeFlags_AllowOverlap);
        PopID();
        if (p_tooltip)
        {
            SetItemTooltip("%s", p_tooltip);
        }
        SameLine();
        SetCursorPosX(startX + GetTreeNodeToLabelSpacing());

        // no line before the title (the arrow is there); title at the arrow's height
        PushStyleVar(ImGuiStyleVar_SeparatorTextPadding, ImVec2(0.0f, GetStyle().FramePadding.y));
        SeparatorText(p_label);
        PopStyleVar();
        return open;
    }

    void SectionEnd()
    {
        ImGui::Spacing();
        ImGui::Separator();
    }
#endif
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

CameraComponent::CameraComponent()
{
    SetUpdateWhilePaused(true);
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

void CameraComponent::ReleaseTargetId() const
{
    std::unordered_map<GUID, const CameraComponent*>& owners = TargetOwners();
    if (const auto owner = owners.find(m_target.id); owner != owners.end() && owner->second == this)
    {
        owners.erase(owner);
    }
}

bool CameraComponent::AddOverlayCamera(const std::shared_ptr<Node>& p_cameraNode)
{
    if (!CanAddOverlay(p_cameraNode.get()))
    {
        return false;
    }

    SceneReference<Node> reference;
    reference.SetTarget(p_cameraNode);
    m_overlayCameras.push_back(reference);

    return true;
}

bool CameraComponent::CanAddOverlay(Node* p_cameraNode) const
{
    if (p_cameraNode == nullptr || p_cameraNode == GetOwner().get() || ContainsNode(m_overlayCameras, p_cameraNode))
    {
        return false;
    }

    const std::shared_ptr<CameraComponent> camera = p_cameraNode->GetComponent<CameraComponent>();
    if (!camera)
    {
        return false;
    }
    const bool hasOverlays = std::ranges::any_of(camera->m_overlayCameras, [](const SceneReference<Node>& p_overlay)
    {
        return p_overlay.GetTarget() != nullptr;
    });
    if (hasOverlays)
    {
        return false;
    }

    const std::shared_ptr<Scene> scene = TryGetScene();
    return !scene || std::ranges::none_of(CamerasIn(*scene),
                                          [this, p_cameraNode](const std::shared_ptr<CameraComponent>& other)
                                          {
                                              return other.get() != this
                                                  && ContainsNode(other->m_overlayCameras, p_cameraNode);
                                          });
}

void CameraComponent::RemoveOverlayCamera(const Node* p_cameraNode)
{
    std::erase_if(m_overlayCameras, [p_cameraNode](const SceneReference<Node>& node)
    {
        return node.GetTarget().get() == p_cameraNode;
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

std::vector<std::weak_ptr<Node>> CameraComponent::GetOverlayCameras() const
{
    std::vector<std::weak_ptr<Node>> nodes;
    nodes.reserve(m_overlayCameras.size());

    for (const SceneReference<Node>& reference : m_overlayCameras)
    {
        nodes.push_back(reference.GetTarget());
    }
    return nodes;
}

void CameraComponent::StartImpl()
{
    m_camera.SetOwner(weak_from_this());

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

void CameraComponent::TriggerRender()
{
    if (const std::shared_ptr<CameraComponent> base = FindStackBase())
    {
        base->TriggerRender(); // an overlay has no image of its own
        return;
    }
    m_manualRender = true;
}

void CameraComponent::PrepareView()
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
}

void CameraComponent::QueueRenderImpl()
{
    PrepareView();

    // an overlay gets queued when its base renders
    if (FindStackBase())
    {
        m_manualRender = false;
        return;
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

    for (const SceneReference<Node>& reference : m_overlayCameras)
    {
        const std::shared_ptr<Node> node = reference.GetTarget();
        const std::shared_ptr<CameraComponent> overlay = node
                                                             ? node->GetComponent<CameraComponent>()
                                                             : nullptr;
        // only from this scene: FindStackBase only finds bases there
        if (!overlay || overlay.get() == this || !overlay->IsActive() || node->GetScene() != scene.lock())
        {
            continue;
        }
        overlay->PrepareView(); // its own QueueRenderImpl may not have run yet this frame
        scene.lock()->QueueRenderer(overlay);
    }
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

    InputInt("Priority", &m_priority);

    if (SectionHeader("View"))
    {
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

        ColorEdit4("Clear Color", &m_clearColor.x);
        SectionEnd();
    }

    if (SectionHeader("Rendering"))
    {
        DrawLayerUtility::SetLayerMaskUI("Layers Drawn", m_drawLayerMask);

        Checkbox("Debug Draw", &m_debugDraw);

        const bool isOverlay = FindStackBase() != nullptr;
        BeginDisabled(isOverlay);
        Checkbox("Auto Render", &m_autoRender);
        EndDisabled();

        if (isOverlay)
        {
            SetItemTooltip("Follows the base camera");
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

            // render the camera view texture to the scene view window
            Image(camViewTexture, ImVec2(imageWidth, imageHeight), ImVec2(0, 0), ImVec2(1, 1));

            TreePop();
        }
        SectionEnd();
    }

    if (SectionHeader("Post Effects", "Applied top to bottom"))
    {
        // applied top to bottom
        int removeIndex = -1;
        int swapIndex = -1; // swaps with the next effect

        // the arrows and X sit at a fixed place, whatever the effect's amount label is
        const ImGuiStyle& style = GetStyle();
        const float buttonsX = GetCursorPosX() + GetContentRegionAvail().x - 2.0f
            * GetFrameHeight() - CalcTextSize("X").x - 2.0f
            * style.FramePadding.x - 2.0f
            * style.ItemSpacing.x;
        for (int i = 0; i < static_cast<int>(m_postEffects.size()); ++i)
        {
            PostEffectDesc& effect = m_postEffects[i];
            PushID(i);

            SetNextItemWidth(180.0f);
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
            SetCursorPosX(std::max(GetCursorPosX(), buttonsX));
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
        SectionEnd();
    }

    if (SectionHeader("Overlay Cameras", "Drawn over this camera in order top down"))
    {
        if (const std::shared_ptr<CameraComponent> base = FindStackBase())
        {
            const std::shared_ptr<Node> baseNode = base->GetOwner();
            TextDisabled("Overlay unavailable for this camera.");
            TextDisabled("Drawn onto: %s", baseNode
                                               ? baseNode->GetName().c_str()
                                               : "a camera");
        }
        else
        {
            // the camera already in slot p_slot, or one CanAddOverlay accepts
            const auto acceptCamera = [this](Node* p_node, int p_slot)
            {
                return (p_node != nullptr && m_overlayCameras[p_slot].GetTarget().get() == p_node) ||
                    CanAddOverlay(p_node);
            };


            // overlays are applied in order, from top to bottom
            int removeSlot = -1;
            int swapSlot = -1; // swaps with the next camera
            const ImGuiStyle& style = GetStyle();
            const float buttonsWidth = 2.0f * GetFrameHeight() + CalcTextSize("X").x + 2.0f * style.FramePadding.x
                + 3.0f * style.ItemSpacing.x;
            for (int i = 0; i < static_cast<int>(m_overlayCameras.size()); ++i)
            {
                PushID(i);

                // the camera slot (numbered in draw order): drop a camera node from the hierarchy, or click to pick by
                // name. Cleared with right-click
                const std::shared_ptr<Node> node = m_overlayCameras[i].GetTarget();
                std::weak_ptr<Node> slotNode = node;
                const ImGuiID pickPopup = ImGui::GetID("pick");
                AlignTextToFramePadding(); // the number lines up with the slot's text
                if (Editor::NodeSlot(
                    std::to_string(i + 1).c_str(),
                    slotNode,
                    ImVec2(std::max(1.0f, GetContentRegionAvail().x - buttonsWidth), 0.0f),
                    [&acceptCamera, i](Node* p_node) { return acceptCamera(p_node, i); },
                    [pickPopup]() { OpenPopup(pickPopup); },
                    "Not a camera that can be added"))
                {
                    m_overlayCameras[i].SetTarget(slotNode.lock());
                }
                SetItemTooltip("Click to pick, or drop a camera");

                if (BeginPopup("pick"))
                {
                    std::vector<std::shared_ptr<Node>> candidates;
                    if (const std::shared_ptr<Scene> scene = TryGetScene())
                    {
                        for (const std::shared_ptr<CameraComponent>& camera : CamerasIn(*scene))
                        {
                            const std::shared_ptr<Node> candidate = camera->GetOwner();
                            if (candidate && acceptCamera(candidate.get(), i))
                            {
                                candidates.push_back(candidate);
                            }
                        }
                    }

                    for (const std::shared_ptr<Node>& candidate : candidates)
                    {
                        // cameras that share a name are told apart by node id
                        const bool sharedName = std::ranges::count_if(candidates,
                                                                      [&candidate](const std::shared_ptr<Node>& other)
                                                                      {
                                                                          return other->GetName() == candidate->
                                                                              GetName();
                                                                      }) > 1;
                        const std::string label = sharedName
                                                      ? candidate->GetName() + " [node " + std::to_string(
                                                          candidate->GetID()) + "]"
                                                      : candidate->GetName();

                        PushID(candidate.get());
                        if (Selectable(label.c_str(), candidate == node))
                        {
                            m_overlayCameras[i].SetTarget(candidate);
                        }
                        PopID();
                    }
                    if (!candidates.empty())
                    {
                        Separator();
                    }
                    if (Selectable("Clear"))
                    {
                        m_overlayCameras[i].SetTarget(nullptr); // also drops a saved id that never resolved
                    }
                    EndPopup();
                }

                SameLine();
                if (ArrowButton("##up", ImGuiDir_Up) && i > 0)
                {
                    swapSlot = i - 1;
                }
                SameLine();
                if (ArrowButton("##down", ImGuiDir_Down) && i + 1 < static_cast<int>(m_overlayCameras.size()))
                {
                    swapSlot = i;
                }
                SameLine();
                if (SmallButton("X"))
                {
                    removeSlot = i;
                }
                PopID();
            }

            if (swapSlot >= 0)
            {
                std::swap(m_overlayCameras[swapSlot], m_overlayCameras[swapSlot + 1]);
            }
            if (removeSlot >= 0)
            {
                m_overlayCameras.erase(m_overlayCameras.begin() + removeSlot);
            }
            if (Button("Add Camera"))
            {
                m_overlayCameras.emplace_back(); // an empty slot, filled by picking or dropping
            }
        }
        SectionEnd();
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
    ZoneScoped;
    ZoneText(GetOwner()->GetName().c_str(), GetOwner()->GetName().size());

    auto visibleComponents = GetOwner()->GetScene()->GetNodesIntersectingFrustum(m_frustum);

    ZoneNamedN(filterRenderablesZone, "Filter Renderables", true);

    std::unordered_set<const Node *> visibleNodes;
    visibleNodes.reserve(visibleComponents.size());
    for (const auto &weakNode : visibleComponents)
    {
        if (auto sharedNode = weakNode.lock())
        {
            visibleNodes.insert(sharedNode.get());
        }
    }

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

		// Check if the node is visible in the camera's frustum
        if (visibleNodes.contains(node.get()))
        {
            if (!component->OnSeenByCamera(m_camera))
            {
                continue;
            }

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

    // by node id, resolved after load; ids not resolved yet are kept, empty slots are 0
    json overlaysJson = json::array();

    for (const SceneReference<Node>& reference : m_overlayCameras)
    {
        const std::shared_ptr<Node> node = reference.GetTarget();
        overlaysJson.push_back(node ? node->GetID() : reference.serializedID.nodeID);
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
        for (const json& id : p_compJson["overlayCameras"])
        {
            SceneReference<Node> reference;
            reference.SetSerializedID({.nodeID = id.get<std::uint64_t>()});
            m_overlayCameras.push_back(reference);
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

void CameraComponent::ResolveReferences(SerializationContext &p_context)
{
    for (SceneReference<Node> &reference : m_overlayCameras)
    {
        // a saved id that hasn't been resolved yet
        if (!reference.GetTarget() && reference.serializedID.nodeID != 0)
        {
            reference.ResolveReferences(p_context);
        }
    }
}

std::vector<GUID> CameraComponent::GetOverlayTargets() const
{
    std::vector<GUID> targets;
    targets.reserve(m_overlayCameras.size());

    for (const SceneReference<Node>& reference : m_overlayCameras)
    {
        // a removed node, a node whose camera was removed, or a camera without a target yet is skipped
        const std::shared_ptr<Node> node = reference.GetTarget();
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
