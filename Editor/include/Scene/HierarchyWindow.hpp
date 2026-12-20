#pragma once

#include "EditorWindow.hpp"
#include "InteractionState.hpp"
#include <Engine/Engine.hpp>
#include <memory>
#include <utility>
#include <vector>

#include "EditorContext.hpp"
#include "NodeSearchQuery.hpp"
#include <unordered_set>

namespace Droplet
{
    namespace Scene
    {
		// Forward declarations
        class Node;
        class Scene;
        class SceneManager;
    }

    namespace Editor
    {
        /// @brief Editor window used to display the scene node hierarchy.
        /// 
        /// Displays the nodes belonging to the currently viewed scene and
        /// allows nodes to be selected through the hierarchy.
        class HierarchyWindow : public EditorWindow   
        {
        public:
            /// @brief Constructs a hierarchy window.
            /// @param p_instance The instance of the engine used to access scene data.
            /// @param p_interactionState The shared interaction state used to track selections.
            explicit HierarchyWindow(EditorContext *p_editorContext) : EditorWindow(p_editorContext) {}

        protected:
            /// @brief Initializes the hierarchy window.
            /// 
            /// Creates temporary scene data used to test the hierarchy window.
            void InitImpl() override;

			void RenderToolbar() override;

            /// @brief Renders the hierarchy window.
            /// 
            /// Displays the node hierarchy of the currently viewed scene.
            void RenderImpl() override;

        private:

            void RefreshLoadedScenes(std::vector<std::string>&p_sceneFiles );

            void RefreshLoadedNodes(std::vector<std::string> &p_nodeFiles);

            void DrawSceneWindow();

            /// @brief Draws the advanced search criteria editor.
            void DrawAdvancedSearchPanel();

            /// @brief Evaluates m_advancedQuery against every node of the scene and records the matching nodes and their ancestors.
            /// @param p_scene The scene to search.
            void UpdateAdvancedSearchResults(const Droplet::Scene::Scene &p_scene);

            /// @brief Checks whether a node should be drawn in the hierarchy given the current advanced search results.
            [[nodiscard]] bool IsVisibleInSearch(const Droplet::Scene::Node *p_node) const;

            /// @brief Draws a scene node and its children.
            ///
            /// Recursively traverses the node hierarchy and creates an ImGui tree
            /// entry for each node. Handles node selection, drag-and-drop
            /// reparenting, the active checkbox, and the node context menu.
            ///
            /// @param p_node The node to draw.
            void DrawNode(const std::weak_ptr<Droplet::Scene::Node> &p_node);

			void DrawNodeContextMenu(const std::weak_ptr<Droplet::Scene::Node> &p_node);

            /// @brief Creates copies of the nodes in m_nodesToDuplicate and selects them.
            ///
            /// Each copy is placed under the same parent as its original, or stays a root if the original is a root.
            /// @param p_scene The scene the copies are added to.
            void DuplicateNodes(Droplet::Scene::Scene &p_scene);

            /// @brief Opens and draws the modal popup used to rename m_renameTarget.
            void DrawRenamePopup();

            /// @brief Handles rectangle (marquee) selection that is started in the empty area of the hierarchy.
            /// @param p_emptyAreaMin Top-left of the node area, in screen space.
            /// @param p_emptyAreaMax Bottom-right of the node area, in screen space.
            void HandleRectSelection(const ImVec2 &p_emptyAreaMin, const ImVec2 &p_emptyAreaMax);

            /// @brief Checks whether a screen-space position is over a node row drawn this frame.
            [[nodiscard]] bool IsOverNodeRow(const ImVec2 &p_pos) const;

            /// @brief Nodes drawn this frame in display order, used for shift-click range selection.
            std::vector<std::weak_ptr<Droplet::Scene::Node>> m_visibleNodes;

            /// @brief Screen-space row rectangles (min, max) matching m_visibleNodes, used for rectangle selection.
            std::vector<std::pair<ImVec2, ImVec2>> m_visibleNodeRects;

            /// @brief Whether a rectangle selection drag is in progress in the empty area of the hierarchy.
            bool m_marqueeActive = false;

            /// @brief Start of the rectangle selection in scroll-independent window content coordinates.
            ImVec2 m_marqueeStart{};

            /// @brief The node whose row was pressed with the left mouse button. It is only selected if the button is released over the same row.
            std::weak_ptr<Droplet::Scene::Node> m_pressedNode;

            /// @brief The node that was last clicked without shift, used as the anchor for range selection.
            std::weak_ptr<Droplet::Scene::Node> m_selectionAnchor;

            /// @brief Node that was shift-clicked this frame, resolved after all nodes are drawn.
            std::weak_ptr<Droplet::Scene::Node> m_rangeSelectTarget;

            /// @brief Already-selected node that was pressed without modifiers. The selection collapses to it on release, unless dragged.
            std::weak_ptr<Droplet::Scene::Node> m_pendingCollapseNode;

            /// @brief Whether the pending range selection should be added to the existing selection (ctrl+shift).
            bool m_rangeSelectAdditive = false;

            /// @brief Engine instance used to access engine systems.
            std::weak_ptr<Engine> m_instance;
            
			/// @brief The currently selected scene in the hierarchy window.
			std::weak_ptr<Droplet::Scene::Scene> m_selectedScene;

            /// @brief Nodes that should be reparented after hierarchy traversal.
            ///
            /// Hierarchy modifications are deferred until the hierarchy has been
            /// fully rendered to avoid modifying node containers while they are
            /// being traversed.
            std::vector<std::weak_ptr<Droplet::Scene::Node>> m_nodesToReparent;

            /// @brief New parent for the node being reparented.
            ///
            /// A null value indicates that the node should become a root node.
            std::weak_ptr<Droplet::Scene::Node> m_newParent;

            /// @brief Node that should receive a newly created child.
            ///
            /// The child is created and added after the hierarchy has been fully
            /// rendered to avoid modifying the hierarchy while it is being traversed.
            std::weak_ptr<Droplet::Scene::Node> m_nodeToAddChildTo;

            std::vector<std::weak_ptr<Droplet::Scene::Node>> m_nodesToRemove;

            /// @brief Nodes that should be duplicated after hierarchy traversal.
            std::vector<std::weak_ptr<Droplet::Scene::Node>> m_nodesToDuplicate;

            /// @brief Nodes that should be detached from their parents and become root nodes after hierarchy traversal.
            std::vector<std::weak_ptr<Droplet::Scene::Node>> m_nodesToUnparent;

            /// @brief Whether the clipboard should be pasted after hierarchy traversal.
            bool m_pasteRequested = false;
			std::weak_ptr<Droplet::Scene::Node> m_pasteParent;

            /// @brief Node that is being renamed in the rename popup.
            std::weak_ptr<Droplet::Scene::Node> m_renameTarget;

			/// @brief Node that should be replaced with a prefab after hierarchy traversal.
            std::weak_ptr<Droplet::Scene::Node> m_nodeToReplaceWithPrefab;
			bool m_replaceWithPrefabRequested = false;

            /// @brief Whether the rename popup should be opened after hierarchy traversal.
            bool m_renameRequested = false;

            /// @brief Text buffer edited by the rename popup.
            char m_renameBuffer[256] = {};

            std::string m_searchFilter = "";

            /// @brief Whether the advanced search criteria editor is open.
            bool m_advancedSearchOpen = false;

            /// @brief Criteria of the advanced search. Applied whenever they are not empty.
            NodeSearchQuery m_advancedQuery;

            /// @brief Whether m_advancedQuery has criteria, which restricts the hierarchy to m_searchVisibleNodes.
            bool m_advancedSearchActive = false;

            /// @brief Nodes that match the advanced search or have a matching descendant.
            std::unordered_set<const Droplet::Scene::Node *> m_searchVisibleNodes;

            /// @brief Number of nodes in the scene that match the advanced search.
            size_t m_searchMatchCount = 0;
        };
    }
}
