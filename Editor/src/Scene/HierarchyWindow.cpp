#include <algorithm>
#include "HierarchyWindow.hpp"
#include "InteractionState.hpp"

#include <SceneSystem/SceneManager.hpp>
#include <SceneSystem/Scene.hpp>
#include <SceneSystem/Node.hpp>
#include <SceneSystem/Component.hpp>
#include <SceneSystem/Components/ScriptComponent.hpp>
#include <SceneSystem/Serialization/SceneSerializer.hpp>
#include <EditorShortcuts.hpp>
#include <Editor/DragDropFields.hpp>
#include <Scene/ResourceDropTarget.hpp>
#include <SceneSystem/ComponentRegistry.hpp>
#include <IconFontCppHeaders/IconsLucide.h>
#include <memory>
#include <optional>


using namespace Droplet::Editor;
using namespace Droplet::Scene;

namespace
{
    /// @brief Gets the nodes a drag of p_dragged should move. If the dragged node is part of a multi-selection, all
    /// selected nodes are moved.
    std::vector<std::weak_ptr<Node>> GetDraggedNodes(
        const InteractionState &p_state,
        const std::weak_ptr<Node> &p_dragged,
        bool p_includeChildren = false)
    {
        std::vector<std::weak_ptr<Node>> candidates;

        if (p_state.IsNodeSelected(p_dragged))
        {
            candidates = p_state.GetSelectedNodes();
        }
        else
        {
            candidates.push_back(p_dragged);
        }

		if (p_includeChildren)
		{
			return candidates;
		}

        std::vector<std::weak_ptr<Node>> result;
		result.reserve(candidates.size());

        for (const auto &weakNode : candidates)
        {
            auto node = weakNode.lock();
            if (!node)
            {
                continue;
            }

            bool ancestorMoved = false;

            for (auto parent = node->GetParent().lock(); parent; parent = parent->GetParent().lock())
            {
                const bool parentIsCandidate = std::any_of(
                    candidates.begin(),
                    candidates.end(),
                    [&parent](const std::weak_ptr<Node> &p_candidate)
                    {
                        return p_candidate.lock() == parent;
                    });

                if (parentIsCandidate)
                {
                    ancestorMoved = true;
                    break;
                }
            }

            if (!ancestorMoved)
            {
                result.push_back(node);
            }
        }

        return result;
    }

    /// @brief Marks p_node if it matches p_query or has a matching descendant.
    /// @return Whether p_node was marked.
    bool MarkSearchMatches(
        const Node &p_node,
        const NodeSearchQuery &p_query,
        std::unordered_set<const Node *> &p_visible,
        size_t &p_matchCount)
    {
        // Every child is visited, so that all matches in the subtree are marked
        bool childMatched = false;
        for (const auto &child : p_node.GetChildren())
        {
            if (MarkSearchMatches(*child, p_query, p_visible, p_matchCount))
            {
                childMatched = true;
            }
        }

        const bool matches = p_query.Matches(p_node);
        if (matches)
        {
            ++p_matchCount;
        }

        if (matches || childMatched)
        {
            p_visible.insert(&p_node);
            return true;
        }

        return false;
    }
}

void HierarchyWindow::InitImpl()
{   
    SetName("Node Hierarchy");
    ToggleToolbar(true);
}

void HierarchyWindow::RenderToolbar()
{
    auto scene = m_editorContext->GetActiveScene().lock();

	bool isEnabled = true; //scene && !EngineFlagsOwner::IsUpdateFlagSet(UpdateFlags::InPlayMode);

    if (ImGui::BeginMenu("Scene", isEnabled))
    {
        DrawSceneWindow();

		ImGui::EndMenu();
    }

    if (ImGui::BeginMenu("Nodes", isEnabled))
    {
        bool collapseNodesOnLoad = EditorConfig::LoadBool("Editor.CollapseNodesOnLoad", false);
        if (ImGui::Checkbox("Collapse Hierarchy", &collapseNodesOnLoad))
        {
            EditorConfig::StoreBool("Editor.CollapseNodesOnLoad", collapseNodesOnLoad);
        }

		ImGui::Separator();

        std::weak_ptr<Node> newNode{};

        if (ImGui::Button(ICON_LC_CIRCLE_PLUS" Add Empty Node " ))
        {
            newNode = scene->AddNode("Empty Node");
        }

        if (ImGui::Button(ICON_LC_FILE_BOX " Add Mesh Node " ))
        {
            newNode = scene->AddNode("Mesh Node");
			newNode.lock()->AttachComponent("MeshComponent");
        }

        if (ImGui::Button(ICON_LC_CAMERA" Add Camera Node " ))
        {
            newNode = scene->AddNode("Camera Node");
			newNode.lock()->AttachComponent("CameraComponent");
        }

        if (ImGui::Button(ICON_LC_FILE_CODE_CORNER " Add Script Node " ))
        {
            newNode = scene->AddNode("Script Node");
			newNode.lock()->AttachComponent("ScriptComponent");
        }

        if (ImGui::Button(ICON_LC_ATOM " Add Physics Node " ))
        {
            newNode = scene->AddNode("Physics Node");
			newNode.lock()->AttachComponent("PhysicsComponent");
        }

        if (ImGui::Button(ICON_LC_VOLUME_2 " Add Audio Emitter Node"))
        {
            newNode = scene->AddNode("Audio Emitter Node");
            newNode.lock()->AttachComponent("AudioEmitterComponent");
        }
        
        if (ImGui::Button(ICON_LC_TYPE " Add Text Node"))
        {
            newNode = scene->AddNode("Text Node");
            newNode.lock()->AttachComponent("TextComponent");
        }

        if (ImGui::Button(ICON_LC_PARTY_POPPER " Add Particle Emitter Node"))
        {
            newNode = scene->AddNode("Particle Emitter Node");
            newNode.lock()->AttachComponent("ParticleEmitterComponent");
        }
        
        if (ImGui::Button(ICON_LC_APP_WINDOW " Add UI Node"))
        {
            newNode = scene->AddNode("UI node");
            newNode.lock()->AttachComponent("UIElementComponent");
        }

		m_editorContext->GetUndoRecorder().RecordNodeCreated(newNode.lock());

		if (!newNode.expired())
		{
            m_editorContext->GetInteractionState().SelectNode(newNode, true);
            m_editorContext->SetNodeScrollFocus(newNode);

			// Move the new node to the center of the view
			auto &editorCamera = m_editorContext->GetEditorCamera();
			glm::vec3 position = editorCamera.GetPosition() + editorCamera.GetForward() * EditorConfig::LoadFloat("Editor.CameraPivotRadius", 8.0f);
			newNode.lock()->GetTransform().SetPosition(position, Transform::Space::World);
		}

		ImGui::EndMenu();
    }

    if (ImGui::MenuItem(ICON_LC_CIRCLE_PLUS" Add Empty Node " , nullptr,false,isEnabled))
    {
        std::weak_ptr<Node> newNode{};
        newNode = scene->AddNode("Empty Node");
        m_editorContext->GetUndoRecorder().RecordNodeCreated(newNode.lock());

        m_editorContext->GetInteractionState().SelectNode(newNode, true);
        m_editorContext->SetNodeScrollFocus(newNode);

        // Move the new node to the center of the view
        auto &editorCamera = m_editorContext->GetEditorCamera();
        glm::vec3 position = editorCamera.GetPosition() + editorCamera.GetForward() * EditorConfig::LoadFloat("Editor.CameraPivotRadius", 8.0f);
        newNode.lock()->GetTransform().SetPosition(position, Transform::Space::World);
    }
}

void HierarchyWindow::RenderImpl()
{
    auto scene = m_editorContext->GetActiveScene().lock();
    if (ImGui::IsWindowFocused())
    {
        EditorShortcuts::GetInstance().ProcessSceneViewKeyShortcuts(*m_editorContext);
    }

    if (!scene)
    {
        return;
    }

    if (m_advancedSearchActive)
    {
        ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
    }

    if (ImGui::Button(ICON_LC_LIST_FILTER " Advanced Search"))
    {
        m_advancedSearchOpen = !m_advancedSearchOpen;
    }

    if (m_advancedSearchActive)
    {
        ImGui::PopStyleColor();
    }

    ImGui::SameLine();

    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
    ImGui::InputTextWithHint("##Filter", "Search", &m_searchFilter, ImGuiInputTextFlags_AutoSelectAll);
    std::transform(m_searchFilter.begin(), m_searchFilter.end(), m_searchFilter.begin(), ::tolower);

    if (m_advancedSearchOpen)
    {
        DrawAdvancedSearchPanel();
    }

    UpdateAdvancedSearchResults(*scene);

    if (m_editorContext->IsEditingPrefab() && ImGui::Button("Close Prefab"))
    {
        m_editorContext->ClosePrefabEditing();
        return;
    }

    ImGui::SeparatorText(scene->GetName().c_str());

    // Reserve a thin strip on the left for dropping nodes as roots.
    const float rootDropWidth = 6.0f;
    const float rootDropHeight = ImGui::GetContentRegionAvail().y;

    // Left-side root drop target.
    ImGui::BeginGroup();

    ImVec2 cursorPos = ImGui::GetCursorPos();

    ImGui::SetCursorPos(cursorPos + ImVec2(0.0f, ImGui::GetScrollY()));

    ImGui::Dummy(ImVec2(rootDropWidth, rootDropHeight));

    // The node area starts at the top of the root drop strip and spans the rest of the window
    const ImVec2 nodeAreaMin = ImGui::GetItemRectMin();
    const ImVec2 nodeAreaMax = ImGui::GetWindowPos() + ImGui::GetWindowSize();

    if (ImGui::BeginDragDropTarget())
    {
        if (const ImGuiPayload *payload =
            ImGui::AcceptDragDropPayload("SCENE_NODE"))
        {
            Node *draggedNode = *static_cast<Node **>(payload->Data);

            if (draggedNode)
            {
                // Remove all dragged nodes from their current parents, if any.
                for (const auto &node : GetDraggedNodes(m_editorContext->GetInteractionState(), draggedNode->shared_from_this(), true))
                {
                    auto oldParent = node.lock()->GetParent();

                    if (!oldParent.expired())
                    {
                        m_editorContext->GetUndoRecorder().RecordNodeBeforeChange(node.lock());
                        oldParent.lock()->RemoveChild(node.lock(), true);
                    }
                }
            }
        }

        if (const ImGuiPayload *payload =
            ImGui::AcceptDragDropPayload("SCENE_NODE_MULTI"))
        {
            Node **draggedNodes = static_cast<Node **>(payload->Data);
            size_t count = payload->DataSize / sizeof(Node *);
            for (size_t i = 0; i < count; ++i)
            {
                if (auto draggedNodeShared = draggedNodes[i]->weak_from_this().lock())
                {
                    auto oldParent = draggedNodeShared->GetParent();
                    if (!oldParent.expired())
                    {
                        m_editorContext->GetUndoRecorder().RecordNodeBeforeChange(draggedNodeShared);
                        oldParent.lock()->RemoveChild(draggedNodeShared, true);
                    }
                }
            }
		}

        ImGui::EndDragDropTarget();
    }

    if (ImGui::BeginDragDropTarget())
    {
        if (const ImGuiPayload *payload = ImGui::AcceptDragDropPayload("PREFAB_PATH"))
        {
            if (payload->Data != nullptr && payload->DataSize > 0)
            {
                const char *droppedData = static_cast<const char *>(payload->Data);
                glm::vec3 position = m_editorContext->GetEditorCamera().GetPosition() + m_editorContext->GetEditorCamera().GetForward() * 5.0f;
                m_editorContext->GetUndoRecorder().RecordNodeCreated(scene->LoadNodeFromFile(droppedData, position));
            }
        }
        ImGui::EndDragDropTarget();

    }
    ImGui::EndGroup();

    // Put the root nodes to the right of the drop target.
    ImGui::SameLine();

    ImGui::BeginGroup();

    m_visibleNodes.clear();
    m_visibleNodeRects.clear();
    m_rangeSelectTarget.reset();

    for (const auto &root : scene->GetRoots())
    {
        if (!IsVisibleInSearch(root.get()))
        {
            continue;
        }

        if (!m_searchFilter.empty())
        {
            std::string lowerName = root->GetName();
            std::transform(lowerName.begin(), lowerName.end(), lowerName.begin(), ::tolower);

            if (lowerName.find(m_searchFilter) == std::string::npos)
            {
                continue;
            }
        }

        DrawNode(root);
    }

    // Resolve a shift-click range selection now that the display order of all nodes is known
    if (auto target = m_rangeSelectTarget.lock())
    {
        InteractionState &interactionState = m_editorContext->GetInteractionState();
        auto anchor = m_selectionAnchor.lock();

        const auto targetIt = std::find_if(
            m_visibleNodes.begin(),
            m_visibleNodes.end(),
            [&target](const std::weak_ptr<Node> &p_node) {
                return p_node.lock() == target;
            });

        auto anchorIt = anchor
            ? std::find_if(
                m_visibleNodes.begin(),
                m_visibleNodes.end(),
                [&anchor](const std::weak_ptr<Node> &p_node) {
                    return p_node.lock() == anchor;
                })
            : m_visibleNodes.end();

        if (anchorIt == m_visibleNodes.end())
        {
            // No usable anchor, so the target becomes the anchor
            anchorIt = targetIt;
            m_selectionAnchor = target;
        }

        if (targetIt != m_visibleNodes.end())
        {
            if (!m_rangeSelectAdditive)
            {
                interactionState.ClearNodeSelection();
            }

            for (auto it = std::min(anchorIt, targetIt);
                it <= std::max(anchorIt, targetIt); ++it)
            {
                if (auto node = it->lock())
                {
                    interactionState.SelectNode(node, false);
                }
            }
        }

        m_rangeSelectTarget.reset();
    }

    // Create an invisible item covering the remaining content area.
    const ImVec2 contentSize = ImGui::GetContentRegionAvail();
    
    if (contentSize.x > 0.0f && contentSize.y > 0.0f)
    {
        ImGui::Dummy(contentSize);

        if (ImGui::BeginDragDropTarget())
        {
            if (const ImGuiPayload *payload =
                ImGui::AcceptDragDropPayload("SCENE_NODE"))
            {
                Node *draggedNode = *static_cast<Node **>(payload->Data);

                if (auto draggedNodeShared = draggedNode->weak_from_this().lock())
                {
                    for (const auto &weakNode : GetDraggedNodes(
                        m_editorContext->GetInteractionState(),
                        draggedNodeShared, 
                        true))
                    {
                        auto node = weakNode.lock();
                        if (!node)
                        {
                            continue;
                        }

                        if (auto oldParent = node->GetParent().lock())
                        {
                            m_editorContext->GetUndoRecorder().RecordNodeBeforeChange(node);
                            oldParent->RemoveChild(node, true);
                        }
                    }
                }
            }

            if (const ImGuiPayload *payload = ImGui::AcceptDragDropPayload("SCENE_NODE_MULTI"))
            {
                Node **draggedNodes = static_cast<Node **>(payload->Data);
                size_t count = payload->DataSize / sizeof(Node *);
                for (size_t i = 0; i < count; ++i)
                {
                    if (auto draggedNodeShared = draggedNodes[i]->weak_from_this().lock())
                    {
                        auto oldParent = draggedNodeShared->GetParent();
                        if (!oldParent.expired())
                        {
                            m_editorContext->GetUndoRecorder().RecordNodeBeforeChange(draggedNodeShared);
                            oldParent.lock()->RemoveChild(draggedNodeShared, true);
                        }
                    }
                }
			}

            ImGui::EndDragDropTarget();
        }
    }

    if (ImGui::BeginDragDropTarget())
    {
        if (const ImGuiPayload *payload = ImGui::AcceptDragDropPayload("PREFAB_PATH"))
        {
            if (payload->Data != nullptr && payload->DataSize > 0)
            {
                const char *droppedData = static_cast<const char *>(payload->Data);
                glm::vec3 position = m_editorContext->GetEditorCamera().GetPosition() + m_editorContext->GetEditorCamera().GetForward()*5.0f;
                m_editorContext->GetUndoRecorder().RecordNodeCreated(scene->LoadNodeFromFile(droppedData, position));
            }
        }
        ImGui::EndDragDropTarget();

    }

    ImGui::EndGroup();

    HandleRectSelection(nodeAreaMin, nodeAreaMax);

    // A node is only selected by a press and release on the same row, so clear the recorded press once the button is released
    if (ImGui::IsMouseReleased(ImGuiMouseButton_Left))
    {
        m_pressedNode.reset();
    }

    if (!m_nodesToReparent.empty() && !m_newParent.expired())
    {
        for (const auto &node : m_nodesToReparent)
        {
            // Skip invalid moves, such as moving a node into itself or its own descendants
            if (node.lock() == m_newParent.lock() || m_newParent.lock()->IsDescendantOf(node.lock()))
            {
                continue;
            }

            m_editorContext->GetUndoRecorder().RecordNodeBeforeChange(node.lock());
            m_newParent.lock()->AddChild(node.lock(), true);
        }
    }

    m_nodesToReparent.clear();
    m_newParent.reset();

    if (!m_nodeToAddChildTo.expired())
    {
        auto newNode = scene->AddNode("New Node");
        m_editorContext->GetUndoRecorder().RecordNodeCreated(newNode);

        m_nodeToAddChildTo.lock()->AddChild(newNode);
        m_nodeToAddChildTo.reset();
    }

    if (!m_nodesToRemove.empty())
    {
        for (const auto &weakNode : m_nodesToRemove)
        {
            m_editorContext->GetUndoRecorder().RecordNodeBeforeChange(weakNode.lock());
        }

        for (const auto &weakNode : m_nodesToRemove)
        {
            auto node = weakNode.lock();
            if (!node)
            {
                continue;
            }

            if (auto parent = node->GetParent().lock())
            {
                parent->RemoveChild(node);
            }

            scene->RemoveRoot(node);
        }

        m_nodesToRemove.clear();

        m_editorContext->GetInteractionState().ClearNodeSelection();
    }

    if (!m_nodesToUnparent.empty())
    {
        for (const auto &weakNode : m_nodesToUnparent)
        {
            m_editorContext->GetUndoRecorder().RecordNodeBeforeChange(weakNode.lock());
        }

        for (const auto &weakNode : m_nodesToUnparent)
        {
            auto node = weakNode.lock();
            if (!node)
            {
                continue;
            }

            if (auto parent = node->GetParent().lock())
            {
                parent->RemoveChild(node, true);
            }
        }

        m_nodesToUnparent.clear();
    }

    if (!m_nodesToDuplicate.empty())
    {
        DuplicateNodes(*scene);
    }

    if (m_pasteRequested)
    {
        EditorShortcuts::GetInstance().PasteNodes(*m_editorContext, m_pasteParent);
        m_pasteRequested = false;
		m_pasteParent.reset();
    }

    if (!m_nodeToReplaceWithPrefab.expired())
    {
		auto node = m_nodeToReplaceWithPrefab.lock();

		if (m_replaceWithPrefabRequested)
        {
            ImGui::OpenPopup("Replace with Prefab");
			m_replaceWithPrefabRequested = false;
	    }

        if (ImGui::BeginPopupModal("Replace with Prefab", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        {
			static std::string s_prefabFilter = "";
            ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
            ImGui::InputTextWithHint("##Filter", "Search", &s_prefabFilter, ImGuiInputTextFlags_AutoSelectAll);
            std::transform(s_prefabFilter.begin(), s_prefabFilter.end(), s_prefabFilter.begin(), ::tolower);

			std::vector<std::string> prefabFiles;

			// Fetch all prefab files from the Prefabs directory recursively
			const std::filesystem::path prefabsDirectory = ROOT_PATH "/GameData/Prefabs";
            for (const auto &entry : std::filesystem::recursive_directory_iterator(prefabsDirectory))
            {
                if (!entry.is_regular_file())
					continue;

                if (entry.path().extension() != ".json")
					continue;

                prefabFiles.push_back(entry.path().filename().string());
			}

            for (const auto &prefab : prefabFiles)
            { 
                if (!s_prefabFilter.empty())
                {
                    std::string lowerName = prefab;
                    std::transform(lowerName.begin(), lowerName.end(), lowerName.begin(), ::tolower);

                    if (lowerName.find(s_prefabFilter) == std::string::npos)
                    {
                        continue;
                    }
                }

                if (ImGui::Selectable(prefab.c_str()))
                {
					// Create the prefab
					auto prefabNode = scene->LoadNodeFromFile(prefab);
                    
                    if (auto parent = node->GetParent().lock())
                    {
					    // Place it in the hierarchy where the node being replaced is
					    parent->AddChild(prefabNode);
					    parent->MoveChildAfter(prefabNode, node);
					}
                    else
                    {
						// Move the prefab to the root index after the node being replaced
						scene->MoveRootAfter(prefabNode, node);
                    }

                    // Move it to the position of the node being replaced
					auto &newTrans = prefabNode->GetTransform();
					auto &oldTrans = node->GetTransform();

					newTrans.SetPosition(oldTrans.GetPosition());
					newTrans.SetRotation(oldTrans.GetRotation());

					bool selectNewNode = m_editorContext->GetInteractionState().IsNodeSelected(node);
                    
					// Remove the node being replaced
					node->Destroy();

                    if (selectNewNode)
                    {
                        m_editorContext->GetInteractionState().SelectNode(prefabNode);
					}

                    m_nodeToReplaceWithPrefab.reset();
                    ImGui::CloseCurrentPopup();
				}
            }

            ImGui::EndPopup();
		}
	}
    
    DrawRenamePopup();
}

void HierarchyWindow::RefreshLoadedScenes(std::vector<std::string> &p_sceneFiles)
{
    
    const std::filesystem::path scenesDirectory = ROOT_PATH "/GameData/Scenes";

    p_sceneFiles.clear();

    std::error_code error;

    if (std::filesystem::exists(scenesDirectory, error) && std::filesystem::is_directory(scenesDirectory, error))
    {
        for (const std::filesystem::directory_entry &entry : std::filesystem::directory_iterator(scenesDirectory, error))
        {
            if (entry.is_regular_file())
            {
                p_sceneFiles.push_back(
                    entry.path().filename().string()
                );
            }
        }
    }

    std::sort(p_sceneFiles.begin(), p_sceneFiles.end());
}

void HierarchyWindow::RefreshLoadedNodes(std::vector<std::string> &p_nodeFiles)
{
    const std::filesystem::path nodesDirectory = ROOT_PATH "/GameData/Prefabs";

    p_nodeFiles.clear();

    std::error_code error;

    if (std::filesystem::exists(nodesDirectory, error) && std::filesystem::is_directory(nodesDirectory, error))
    {
        for (const std::filesystem::directory_entry &entry : std::filesystem::directory_iterator(nodesDirectory, error))
        {
            if (entry.is_regular_file())
            {
                p_nodeFiles.push_back(entry.path().filename().string());
            }
        }
    }

    std::sort(p_nodeFiles.begin(), p_nodeFiles.end());
}

void HierarchyWindow::DrawSceneWindow()
{
    static char fileName[128] = "MyScene";
    static std::weak_ptr<Droplet::Scene::Scene> previousScene;
    static bool hasPreviousScene = false;

    auto activeScene = m_editorContext->GetActiveScene().lock();
    if (activeScene && hasPreviousScene && previousScene.lock() != activeScene)
    {
        const std::string sceneName = activeScene->GetName();
        std::strncpy(fileName, sceneName.c_str(), sizeof(fileName) - 1);
        fileName[sizeof(fileName) - 1] = '\0';
        previousScene = activeScene;
    }
    hasPreviousScene = true;

    const bool editingPrefab = m_editorContext->IsEditingPrefab();
    if (editingPrefab)
    {
        ImGui::TextDisabled("Editing prefab");
    }
    else
    {
        ImGui::InputText("Scene name", fileName, sizeof(fileName));
    }

    static std::vector<std::string> sceneFiles;
    static std::string selectedScene;
    static bool hasScannedScenes = false;
    const std::filesystem::path scenesDirectory = ROOT_PATH "/GameData/Scenes/";

    if (!hasScannedScenes)
    {
        RefreshLoadedScenes(sceneFiles);
        hasScannedScenes = true;
    }

    if (ImGui::Button(editingPrefab ? "Save Prefab" : "Save Scene"))
    {
        if (activeScene)
        {
            if (!editingPrefab)
            {
                activeScene->SetName(fileName);
            }
            const std::string path = (scenesDirectory).string() + std::string(fileName) + ".json";
            m_editorContext->SaveScene(path);
        }
    }

	ImGui::SameLine();

    if (ImGui::Button("New Scene"))
    {
        std::string name = "New Scene";

		auto &sceneManager = m_editorContext->GetEngine().GetSceneManager();
        sceneManager.DeactivateScene(m_editorContext->GetActiveScene().lock()->GetName());

        m_editorContext->CreateNewScene(name);
        m_editorContext->SetActiveScene(name);

        std::strncpy(fileName, name.c_str(), sizeof(name) - 1);
        fileName[sizeof(name) - 1] = '\0';
    }

	ImGui::Separator();

    if (ImGui::BeginMenu("Loaded Scenes"))
    {
        auto loadedScenes = m_editorContext->GetEngine().GetSceneManager().GetScenes();

        for (const auto &[sceneName, scene] : loadedScenes)
        {
            if (ImGui::BeginMenu(sceneName.c_str()))
            {
                bool isActiveScene = (m_editorContext->GetActiveScene().lock() == scene);
                bool isSceneActive = scene->IsActive();

                if (isActiveScene)
                {
                    ImGui::Text("Focused Scene");
				}
                else
                {
                    ImGui::BeginDisabled(!isSceneActive);
                    if (ImGui::Button("Focus Scene"))
                    {
                        m_editorContext->SetActiveScene(sceneName);

                        std::strncpy(fileName, sceneName.c_str(), sceneName.size() - 1);
                        fileName[sceneName.size() - 1] = '\0';
                    }
                    ImGui::EndDisabled();
                }

                const bool isPrefabEditPreviousScene = m_editorContext->IsPrefabEditPreviousScene(sceneName);
                ImGui::BeginDisabled(isActiveScene || isPrefabEditPreviousScene);
                if (ImGui::Button("Unload Scene"))
                {
                    m_editorContext->GetEngine().GetSceneManager().UnloadScene(sceneName);
                }
                ImGui::EndDisabled();

                ImGui::BeginDisabled(isActiveScene);
                if (ImGui::Checkbox("Active", &isSceneActive))
                {
                    if (isSceneActive)
                    {
                        m_editorContext->GetEngine().GetSceneManager().ActivateScene(sceneName);
                    }
                    else
                    {
                        m_editorContext->GetEngine().GetSceneManager().DeactivateScene(sceneName);
					}
                }
				ImGui::EndDisabled();

                ImGui::EndMenu();
            }
        }

        ImGui::EndMenu();
    }
}


void HierarchyWindow::DrawAdvancedSearchPanel()
{
    ImGui::Separator();

    Droplet::Common::DrawLayerUtility::SetLayerMaskUI("Draw Layers", m_advancedQuery.drawLayers);
    Droplet::CollisionLayerUtility::SetLayerMaskUI("Collision Layers", m_advancedQuery.collisionLayers);

    ImGui::Text("Components");

    auto &components = m_advancedQuery.components;
    std::optional<size_t> componentToRemove;

    for (size_t i = 0; i < components.size(); ++i)
    {
        auto &criterion = components[i];
        ImGui::PushID(static_cast<int>(i));

        if (ImGui::Button(ICON_LC_X "##RemoveComponent"))
        {
            componentToRemove = i;
        }

        ImGui::SameLine();

        const char *preview = criterion.typeName.empty() ? "Select Component" : criterion.typeName.c_str();
        if (ImGui::BeginCombo("##ComponentType", preview))
        {
            for (const auto &[name, _] : Droplet::Scene::ComponentRegistry::GetRegistry())
            {
                if (ImGui::Selectable(name.c_str(), name == criterion.typeName))
                {
                    criterion.typeName = name;
                }
            }
            ImGui::EndCombo();
        }

        ImGui::Indent();

        std::optional<size_t> valueToRemove;
        for (size_t j = 0; j < criterion.values.size(); ++j)
        {
            auto &value = criterion.values[j];
            ImGui::PushID(static_cast<int>(j));

            if (ImGui::Button(ICON_LC_X "##RemoveValue"))
            {
                valueToRemove = j;
            }

            ImGui::SameLine();
            ImGui::SetNextItemWidth(120.0f);
            ImGui::InputTextWithHint("##Path", "path, e.g. position.x", &value.path);
            ImGui::SameLine();
            ImGui::InputTextWithHint("##Value", "value", &value.value);

            ImGui::PopID();
        }

        if (valueToRemove)
        {
            criterion.values.erase(criterion.values.begin() + static_cast<std::ptrdiff_t>(*valueToRemove));
        }

        if (ImGui::Button("Add Value"))
        {
            criterion.values.emplace_back();
        }

        ImGui::Unindent();
        ImGui::PopID();
    }

    if (componentToRemove)
    {
        components.erase(components.begin() + static_cast<std::ptrdiff_t>(*componentToRemove));
    }

    if (ImGui::Button(ICON_LC_CIRCLE_PLUS " Add Component"))
    {
        components.emplace_back();
    }

    if (ImGui::Button("Clear"))
    {
        m_advancedQuery = NodeSearchQuery{};
    }

    ImGui::SameLine();

    if (m_advancedSearchActive)
    {
        ImGui::Text("%zu matching node(s)", m_searchMatchCount);
    }
    else
    {
        ImGui::TextDisabled("No criteria set");
    }

    ImGui::Separator();
}

void HierarchyWindow::UpdateAdvancedSearchResults(const Droplet::Scene::Scene &p_scene)
{
    m_searchVisibleNodes.clear();
    m_searchMatchCount = 0;
    m_advancedSearchActive = !m_advancedQuery.IsEmpty();

    if (!m_advancedSearchActive)
    {
        return;
    }

    for (const auto &root : p_scene.GetRoots())
    {
        MarkSearchMatches(*root, m_advancedQuery, m_searchVisibleNodes, m_searchMatchCount);
    }
}

bool HierarchyWindow::IsVisibleInSearch(const Droplet::Scene::Node *p_node) const
{
    return !m_advancedSearchActive || m_searchVisibleNodes.contains(p_node);
}

void HierarchyWindow::DrawNode(const std::weak_ptr<Node> &p_node)
{
    if (p_node.expired())
    {
        return;
    }

    auto scrollFocus = m_editorContext->GetNodeScrollFocus();
    if (!scrollFocus.expired())
    {
        if (scrollFocus.lock() == p_node.lock())
        {
            ImGui::SetScrollHereY();
            m_editorContext->SetNodeScrollFocus({});
        }
    }

    ImGuiTreeNodeFlags flags = 
        ImGuiTreeNodeFlags_OpenOnDoubleClick | ImGuiTreeNodeFlags_OpenOnArrow | 
        ImGuiTreeNodeFlags_SpanAvailWidth | ImGuiTreeNodeFlags_AllowOverlap; // Lets the active checkbox drawn over the row receive input

    if (!EditorConfig::LoadBool("Editor.CollapseNodesOnLoad", false))
    {
        flags |= ImGuiTreeNodeFlags_DefaultOpen;
	}

    const auto children = p_node.lock()->GetChildren();
    const bool hasVisibleChildren = std::ranges::any_of(children, [this](const auto &p_child)
    {
        return IsVisibleInSearch(p_child.get());
    });

    if (!hasVisibleChildren)
    {
        flags |= ImGuiTreeNodeFlags_Leaf;
    }

    if (m_editorContext->GetInteractionState().IsNodeSelected(p_node))
    {
        flags |= ImGuiTreeNodeFlags_Selected;
    }

    const bool opened = ImGui::TreeNodeEx(p_node.lock().get(), flags, "%s", p_node.lock()->GetName().c_str());

	// Right side of the row, where the active button is drawn. Clicks there must not select or focus the node.
    const ImVec2 rowMin = ImGui::GetItemRectMin();
    const ImVec2 rowMax = ImGui::GetItemRectMax();
    const float activeButtonSize = ImGui::GetTextLineHeight();
    const ImVec2 activeButtonMin(rowMax.x - activeButtonSize, rowMin.y + (rowMax.y - rowMin.y - activeButtonSize) * 0.5f);
    const ImVec2 activeButtonMax(activeButtonMin.x + activeButtonSize, activeButtonMin.y + activeButtonSize);
    const bool overCheckbox = ImGui::IsMouseHoveringRect(activeButtonMin, activeButtonMax);

	// Detect double-click to focus camera on the node
	if (!overCheckbox && ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
	{
		m_editorContext->GetInteractionState().SelectNode(p_node);
        m_editorContext->SetFocusCameraOnSelection(true);
	}

    const bool visible = ImGui::IsItemVisible();

    m_visibleNodes.push_back(p_node);
    m_visibleNodeRects.emplace_back(ImGui::GetItemRectMin(), ImGui::GetItemRectMax());

	// Only handle interactions if the item is visible to avoid unnecessary processing for off-screen items
    if (visible)
    {
		const bool pressedOnThis = ImGui::IsMouseClicked(ImGuiMouseButton_Left) && ImGui::IsItemHovered(ImGuiHoveredFlags_None) && !overCheckbox && !ImGui::IsItemToggledOpen();
		if (pressedOnThis)
		{
			m_pressedNode = p_node;
		}

		const bool releasedOnThis = ImGui::IsMouseReleased(ImGuiMouseButton_Left) && ImGui::IsItemHovered(ImGuiHoveredFlags_None) && !overCheckbox;
		bool pressedThis = releasedOnThis && m_pressedNode.lock() == p_node.lock();
		bool hasPayload = ImGui::GetDragDropPayload() != nullptr;

        if (pressedThis && !hasPayload && !ImGui::IsItemToggledOpen())
        {
            InteractionState &interactionState = m_editorContext->GetInteractionState();
            const ImGuiIO &io = ImGui::GetIO();

            if (io.KeyShift)
            {
                // Select the range between the anchor and this node
                m_rangeSelectTarget = p_node;
                m_rangeSelectAdditive = io.KeyCtrl;
            }
            else if (io.KeyCtrl)
            {
                // Toggle this node, keeping the rest of the selection
                if (interactionState.IsNodeSelected(p_node))
                {
                    interactionState.DeselectNode(p_node);
                }
                else
                {
                    interactionState.SelectNode(p_node, false);
                }

                m_selectionAnchor = p_node;
            }
            else if (interactionState.IsNodeSelected(p_node) && interactionState.GetSelectedNodes().size() > 1)
            {
                // Keep the multi-selection so it can be dragged. It collapses to this node on release if no drag happened.
                m_pendingCollapseNode = p_node;
            }
            else
            {
                interactionState.ClearNodeSelection();
                interactionState.SelectNode(p_node);
                m_selectionAnchor = p_node;
            }
        }

        if (auto pendingCollapseNode = m_pendingCollapseNode.lock(); pendingCollapseNode == p_node.lock() && ImGui::IsMouseReleased(ImGuiMouseButton_Left))
        {
            const ImGuiIO &io = ImGui::GetIO();
            constexpr float c_dragThreshold = 4.0f;

            if (!overCheckbox && ImGui::IsItemHovered() && io.MouseDragMaxDistanceSqr[ImGuiMouseButton_Left] < c_dragThreshold * c_dragThreshold)
            {
                InteractionState &interactionState = m_editorContext->GetInteractionState();
                interactionState.ClearNodeSelection();
                interactionState.SelectNode(p_node);
                m_selectionAnchor = p_node;
            }

            m_pendingCollapseNode.reset();
        }

        if (ImGui::BeginDragDropSource())
        {
            InteractionState &interactionState = m_editorContext->GetInteractionState();

            if (interactionState.GetSelectionCount() > 1)
            {
                // Handle multi-selection drag
				auto selectedNodes = interactionState.GetSelectedNodes();

                std::vector<Node *> draggedNodes;
                for (const auto &weakNode : selectedNodes)
                {
                    if (auto node = weakNode.lock())
                    {
                        draggedNodes.push_back(node.get());
                    }
                }
                ImGui::SetDragDropPayload("SCENE_NODE_MULTI", draggedNodes.data(), draggedNodes.size() * sizeof(Node *));

                ImGui::Text("%s (+%zu more)", draggedNodes[0]->GetName().c_str(), draggedNodes.size() - 1);
            }
            else
            {
				// Handle single node drag
			    auto node = p_node.lock();
                Node *draggedNode = node.get();
                ImGui::SetDragDropPayload("SCENE_NODE", &draggedNode, sizeof(Node *));

                ImGui::Text("%s", node->GetName().c_str());
            }

            ImGui::EndDragDropSource();
        }

        if (ImGui::BeginPopupContextItem())
        {
			DrawNodeContextMenu(p_node);

            ImGui::EndPopup();
        }

        if (ImGui::BeginDragDropTarget())
        {
            if (const ImGuiPayload *payload =
                ImGui::AcceptDragDropPayload("SCENE_NODE"))
            {
                Node *draggedNode = *static_cast<Node **>(payload->Data);

                if (auto draggedNodeShared = draggedNode->weak_from_this().lock())
                {
                    if (draggedNodeShared != p_node.lock() &&
                        !p_node.lock()->IsDescendantOf(draggedNodeShared))
                    {
                        m_nodesToReparent = GetDraggedNodes(
                            m_editorContext->GetInteractionState(),
                            draggedNodeShared, 
                            true);

                        m_newParent = p_node;
                    }
                }
            }

            if (const ImGuiPayload *payload =
                ImGui::AcceptDragDropPayload("SCENE_NODE_MULTI"))
            {
                Node **draggedNodes = static_cast<Node **>(payload->Data);
                size_t count = payload->DataSize / sizeof(Node *);
                for (size_t i = 0; i < count; ++i)
                {
                    if (auto draggedNodeShared = draggedNodes[i]->weak_from_this().lock())
                    {
                        if (draggedNodeShared != p_node.lock() &&
                            !p_node.lock()->IsDescendantOf(draggedNodeShared))
                        {
                            m_nodesToReparent.push_back(draggedNodeShared);
                        }
                    }
                }

                if (!m_nodesToReparent.empty())
                {
                    m_newParent = p_node;
                }
			}

            if (const ImGuiPayload *payload =
                ImGui::AcceptDragDropPayload(PAYLOAD_COMPONENT.data()))
            {
                if (payload->DataSize == sizeof(ComponentDragDropData))
                {
                    const auto &data = *static_cast<const ComponentDragDropData *>(payload->Data);
                    auto sourceNode = data.sourceNode
                        ? data.sourceNode->weak_from_this().lock()
                        : nullptr;
                    auto destinationNode = p_node.lock();
                    if (sourceNode && destinationNode && data.component)
                    {
                        m_editorContext->GetUndoRecorder().RecordComponentBeforeChange(FindAttachedComponent(*sourceNode, data.component));
                        sourceNode->MoveComponent(data.component, *destinationNode);
                    }
                }
            }

            bool isDelivery = false;
            const ResourceDropEntries resourceEntries = AcceptResourceDrop(isDelivery);
            if (!resourceEntries.empty())
            {
                if (auto destinationNode = p_node.lock())
                {
                    const bool accepts = CanApplyResources(*destinationNode, resourceEntries);
                    DrawResourceDropHighlight(*destinationNode, accepts);

                    if (accepts && isDelivery)
                    {
                        ApplyResources(*destinationNode, resourceEntries);
                    }
                }
            }

            ImGui::EndDragDropTarget();
        }

        // Drawn after the row's interactions above, since those rely on the row being the last item
        const ImVec2 restoreCursorPos = ImGui::GetCursorScreenPos();
        ImGui::SetCursorScreenPos(activeButtonMin);
        ImGui::PushID(p_node.lock().get());

        const bool active = p_node.lock()->IsActiveSelf();

        // Styled like a checkbox frame, with the check icon shown while active
        ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_FrameBg));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImGui::GetStyleColorVec4(ImGuiCol_FrameBgHovered));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImGui::GetStyleColorVec4(ImGuiCol_FrameBgActive));

		// Reduce button inner padding to center the check icon better
		ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0.0f, 0.0f));

        if (ImGui::Button(active ? ICON_LC_CHECK "##Active" : "##Active", ImVec2(activeButtonSize, activeButtonSize)))
        {
            m_editorContext->GetUndoRecorder().RecordNodeBeforeChange(p_node.lock());
            p_node.lock()->SetActiveSelf(!active);
        }

        ImGui::PopStyleVar();
        ImGui::PopStyleColor(3);
        ImGui::PopID();
        ImGui::SetCursorScreenPos(restoreCursorPos);
        ImGui::Dummy(ImVec2(1, 1));
        ImGui::SetCursorScreenPos(restoreCursorPos);

        if (visible)
        {
            const auto node = p_node.lock();
            const auto components = node->GetAllComponents();
            const float spacing = ImGui::GetStyle().ItemSpacing.x;
            const float labelLeft = rowMin.x + ImGui::GetTreeNodeToLabelSpacing();
            const float labelRight = labelLeft + ImGui::CalcTextSize(node->GetName().c_str()).x;
            const float iconLeftLimit = labelRight + spacing;
            float iconRight = activeButtonMin.x - spacing;
            ImDrawList *drawList = ImGui::GetWindowDrawList();

            for (auto component = components.rbegin(); component != components.rend(); ++component)
            {
                if ((*component)->GetIcon().empty())
                    continue;
                
                const std::string_view icon = (*component)->GetIcon();
                const ImVec2 iconSize = ImGui::CalcTextSize(icon.data(), icon.data() + icon.size());
                const float iconLeft = iconRight - iconSize.x;
                if (iconLeft < iconLeftLimit)
                    continue;

                const ImVec2 iconMin(iconLeft, rowMin.y + (rowMax.y - rowMin.y - iconSize.y) * 0.5f);
                const ImVec2 iconMax(iconMin.x + iconSize.x, iconMin.y + iconSize.y);
                drawList->AddText(iconMin, ImGui::GetColorU32(ImGuiCol_Text), icon.data(), icon.data() + icon.size());

                if (ImGui::IsMouseHoveringRect(iconMin, iconMax))
                {
                    ImGui::BeginTooltip();
                    const std::string_view typeName = (*component)->GetTypeName();

					std::string typeNameNoComp = std::string(typeName);
					constexpr std::string_view suffix = "Component";
					if (typeNameNoComp.size() > suffix.size() && typeNameNoComp.compare(typeNameNoComp.size() - suffix.size(), suffix.size(), suffix) == 0)
					{
						typeNameNoComp.resize(typeNameNoComp.size() - suffix.size());
					}

                    ImGui::Text("%s", typeNameNoComp.c_str());
                    const std::string info = (*component)->GetHierarchyInfo();
                    if (!info.empty())
                    {
                        ImGui::Separator();
                        ImGui::Text("%s", info.c_str());
                    }
                    ImGui::EndTooltip();
                }

                iconRight = iconLeft - spacing;
            }
        }
    }

    if (opened)
    {
        for (const auto &child : children)
        {
            if (IsVisibleInSearch(child.get()))
            {
                DrawNode(child);
            }
        }
        ImGui::TreePop();
    }
}

void HierarchyWindow::DrawNodeContextMenu(const std::weak_ptr<Droplet::Scene::Node> &p_node)
{
    const auto node = p_node.lock();


    if (ImGui::MenuItem("Rename"))
    {
        m_renameTarget = p_node;
        m_renameRequested = true;
        std::strncpy(m_renameBuffer, node->GetName().c_str(), sizeof(m_renameBuffer) - 1);
        m_renameBuffer[sizeof(m_renameBuffer) - 1] = '\0';
    }

    if (ImGui::MenuItem("Copy", "Ctrl+C"))
    {
        // Copying acts on the selection, so this node is selected first if it is not already selected
        InteractionState &interactionState = m_editorContext->GetInteractionState();

        if (!interactionState.IsNodeSelected(p_node))
        {
            interactionState.ClearNodeSelection();
            interactionState.SelectNode(p_node, false);
        }

        EditorShortcuts::GetInstance().CopySelectedNodes(*m_editorContext);
    }

    if (ImGui::MenuItem("Paste", "Ctrl+V"))
    {
        m_pasteRequested = true;
        m_pasteParent = p_node;
    }

    if (ImGui::MenuItem("Duplicate"))
    {
        m_nodesToDuplicate = GetDraggedNodes(m_editorContext->GetInteractionState(), p_node, true);
    }

    if (ImGui::MenuItem("Remove"))
    {
        auto &interactionState = m_editorContext->GetInteractionState();

        if (interactionState.IsNodeSelected(p_node))
        {
            m_nodesToRemove = interactionState.GetSelectedRootNodes();
        }
        else
        {
            m_nodesToRemove.push_back(p_node);
        }
    }


    ImGui::Separator();

    if (ImGui::MenuItem("Add Child"))
    {
        m_nodeToAddChildTo = p_node;
    }

    if (ImGui::MenuItem("Move to Root", nullptr, false, !node->GetParent().expired()))
    {
        m_nodesToUnparent = GetDraggedNodes(m_editorContext->GetInteractionState(), p_node, true);
    }


    ImGui::Separator();

    if (ImGui::MenuItem("Select Children"))
    {
        InteractionState &interactionState = m_editorContext->GetInteractionState();
        interactionState.ClearNodeSelection();
        for (const auto &child : node->GetChildren())
        {
            interactionState.SelectNode(child, false);
        }
	}

    if (ImGui::MenuItem("Select Branch"))
    {
        InteractionState &interactionState = m_editorContext->GetInteractionState();
        interactionState.ClearNodeSelection();
        for (const auto &child : node->GetChildren(true))
        {
            interactionState.SelectNode(child, false);
        }
	}


    ImGui::Separator();

    if (ImGui::MenuItem("Focus Camera"))
    {
        m_editorContext->GetInteractionState().SelectNode(p_node);
        m_editorContext->SetFocusCameraOnSelection(true);
    }

    if (ImGui::MenuItem("Align Camera With Node"))
    {
        const auto &transform = node->GetTransform();
        auto &camera = m_editorContext->GetEditorCamera();
		camera.SetPosition(transform.GetPosition(Transform::Space::World));
        camera.SetPivot(camera.GetPosition() + camera.GetForward() * camera.GetPivotRadius());
		camera.SetOrientation(transform.GetRotation(Transform::Space::World));
	}

    if (ImGui::MenuItem("Move to Camera"))
    {
        m_editorContext->GetUndoRecorder().RecordNodeBeforeChange(node);

        auto &transform = node->GetTransform();
        const auto &camera = m_editorContext->GetEditorCamera();
        transform.SetPosition(camera.GetPosition(), Transform::Space::World);
		transform.SetRotation(camera.GetOrientation(), Transform::Space::World);
	}

    if (ImGui::MenuItem("Move to Pivot"))
    {
        m_editorContext->GetUndoRecorder().RecordNodeBeforeChange(node);

        auto &transform = node->GetTransform();
        const auto &camera = m_editorContext->GetEditorCamera();
		transform.SetPosition(camera.GetPivot(), Transform::Space::World);
    }

    if (ImGui::MenuItem("Move to Origin"))
    {
        m_editorContext->GetUndoRecorder().RecordNodeBeforeChange(node);
		auto &transform = node->GetTransform();
		transform.SetPosition(glm::vec3(0.0f), Transform::Space::World);
		transform.SetRotation(glm::quat(1.0f, 0.0f, 0.0f, 0.0f), Transform::Space::World);
	}

    if (ImGui::MenuItem("Reset Transform"))
    {
        m_editorContext->GetUndoRecorder().RecordNodeBeforeChange(node);
		auto &transform = node->GetTransform();
		transform.SetPosition(glm::vec3(0.0f));
		transform.SetRotation(glm::quat(1.0f, 0.0f, 0.0f, 0.0f));
		transform.SetScale(glm::vec3(1.0f));
	}

    ImGui::Separator();

    if (ImGui::MenuItem("Save as Prefab"))
    {
        const std::filesystem::path prefabDirectory = ROOT_PATH "/GameData/Prefabs";
        const std::string filePath = (prefabDirectory / (p_node.lock()->GetName() + ".json")).string();
        m_editorContext->SaveNode(filePath, *p_node.lock().get());
    }

    if (ImGui::MenuItem("Replace with Prefab"))
    {
		m_nodeToReplaceWithPrefab = p_node;
		m_replaceWithPrefabRequested = true;
	}
}

void HierarchyWindow::DuplicateNodes(Droplet::Scene::Scene &p_scene)
{
    Droplet::Scene::SceneSerializer serializer;
    InteractionState &interactionState = m_editorContext->GetInteractionState();
    std::vector<std::shared_ptr<Node>> copies;

    for (const auto &weakNode : m_nodesToDuplicate)
    {
        auto node = weakNode.lock();
        if (!node)
        {
            continue;
        }

        // The serialized node includes the components and children of the original
        auto nodeJson = serializer.SerializeNode(*node, true);
        auto copy = serializer.DeserializeLonsesomeNode(nodeJson, p_scene);
        copy->SetPrefabPath(node->GetPrefabPath());
        m_editorContext->GetUndoRecorder().RecordNodeCreated(copy);

        // Adding with keepWorldPos false keeps the local transform, so the copy matches the original within its parent
        if (auto parent = node->GetParent().lock())
        {
            parent->AddChild(copy, false);
        }

        copies.push_back(copy);
    }

    m_nodesToDuplicate.clear();

    if (copies.empty())
    {
        return;
    }

    interactionState.ClearNodeSelection();

    for (const auto &copy : copies)
    {
        interactionState.SelectNode(copy, false);
    }

    m_editorContext->SetNodeScrollFocus(copies.front());
}

void HierarchyWindow::DrawRenamePopup()
{
    constexpr const char *c_popupId = "Rename Node";

    if (m_renameRequested)
    {
        ImGui::OpenPopup(c_popupId);
        m_renameRequested = false;
    }

    if (!ImGui::BeginPopupModal(c_popupId, nullptr, ImGuiWindowFlags_AlwaysAutoResize))
    {
        return;
    }

    auto node = m_renameTarget.lock();

    if (!node)
    {
        ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
        return;
    }

    if (ImGui::IsWindowAppearing())
    {
        ImGui::SetKeyboardFocusHere();
    }

    const bool submitted = ImGui::InputText("##Name", m_renameBuffer, sizeof(m_renameBuffer), ImGuiInputTextFlags_EnterReturnsTrue);
    const bool okClicked = ImGui::Button("OK", ImVec2(120.0f, 0.0f));
    ImGui::SameLine();
    const bool cancelClicked = ImGui::Button("Cancel", ImVec2(120.0f, 0.0f));

    if (submitted || okClicked)
    {
        if (m_renameBuffer[0] != '\0')
        {
            m_editorContext->GetUndoRecorder().RecordNodeBeforeChange(node);
            node->SetName(m_renameBuffer);
        }

        ImGui::CloseCurrentPopup();
    }
    else if (cancelClicked)
    {
        ImGui::CloseCurrentPopup();
    }

    ImGui::EndPopup();
}

bool HierarchyWindow::IsOverNodeRow(const ImVec2 &p_pos) const
{
    for (const auto &[rowMin, rowMax] : m_visibleNodeRects)
    {
        if (p_pos.x >= rowMin.x && p_pos.x <= rowMax.x && p_pos.y >= rowMin.y && p_pos.y <= rowMax.y)
        {
            return true;
        }
    }

    return false;
}

void HierarchyWindow::HandleRectSelection(const ImVec2 &p_emptyAreaMin, const ImVec2 &p_emptyAreaMax)
{
    InteractionState &interactionState = m_editorContext->GetInteractionState();
    const ImGuiIO &io = ImGui::GetIO();
    const ImVec2 scroll = ImVec2(ImGui::GetScrollX(), ImGui::GetScrollY());

    // Start the drag when pressing in the empty area below the nodes
    if (!m_marqueeActive)
    {
		ImGuiHoveredFlags hoverFlags = 
            ImGuiHoveredFlags_AllowWhenBlockedByPopup | 
            ImGuiHoveredFlags_AllowWhenBlockedByActiveItem;

        if (ImGui::IsWindowHovered(hoverFlags) && ImGui::IsMouseClicked(ImGuiMouseButton_Left) 
            && ImGui::IsMouseHoveringRect(p_emptyAreaMin, p_emptyAreaMax)
            && !ImGui::IsAnyItemActive() && !IsOverNodeRow(io.MousePos))
        {
            m_marqueeActive = true;
            m_marqueeStart = io.MousePos + scroll;
        }

        return;
    }

    const ImVec2 start = m_marqueeStart - scroll;
    const ImVec2 end = io.MousePos;
    const ImVec2 rectMin = ImVec2(std::min(start.x, end.x), std::min(start.y, end.y));
    const ImVec2 rectMax = ImVec2(std::max(start.x, end.x), std::max(start.y, end.y));

    if (ImGui::IsMouseDown(ImGuiMouseButton_Left))
    {
        ImDrawList *drawList = ImGui::GetWindowDrawList();
        drawList->AddRectFilled(rectMin, rectMax, IM_COL32(60, 120, 220, 50));
        drawList->AddRect(rectMin, rectMax, IM_COL32(60, 120, 220, 200));
        return;
    }

    // Released: select all rows touched by the rectangle
    m_marqueeActive = false;

    const bool additive = io.KeyShift || io.KeyCtrl;
    constexpr float c_minDragSize = 4.0f;
    const bool isRect = (rectMax.x - rectMin.x) >= c_minDragSize || (rectMax.y - rectMin.y) >= c_minDragSize;

    if (!additive)
    {
        interactionState.ClearNodeSelection();
    }

    if (!isRect)
    {
        return;
    }

    for (size_t i = 0; i < m_visibleNodes.size() && i < m_visibleNodeRects.size(); i++)
    {
        const auto &[rowMin, rowMax] = m_visibleNodeRects[i];

        const bool overlaps = rowMin.x <= rectMax.x && rowMax.x >= rectMin.x
            && rowMin.y <= rectMax.y && rowMax.y >= rectMin.y;

        if (!overlaps)
        {
            continue;
        }

        if (io.KeyCtrl && interactionState.IsNodeSelected(m_visibleNodes[i]))
        {
            interactionState.DeselectNode(m_visibleNodes[i]);
        }
        else
        {
            interactionState.SelectNode(m_visibleNodes[i], false);
        }
    }
}
