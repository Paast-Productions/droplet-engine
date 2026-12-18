#pragma once
#include <SceneSystem/Node.hpp>
#include <vector>
#include <memory>

namespace Droplet::Editor
{
	/// @brief Represents the state of user interactions within the editor, such as tracking selected nodes.
	class InteractionState
	{
	public:
		InteractionState() = default;
		~InteractionState() = default;

        /// @brief Selects a node.
        /// @param p_node The node to select.
        /// @param p_clearFirst Whether to clear the current selection before selecting the node.
		/// @param p_selectOwningPrefabFirst Whether to select the owning prefab of the node first, if applicable.
        void SelectNode(std::weak_ptr<Droplet::Scene::Node> p_node, bool p_clearFirst = true, bool p_selectOwningPrefabFirst = false);

        /// @brief Deselects a node.
        /// @param p_node The node to deselect.
        void DeselectNode(const std::weak_ptr<Droplet::Scene::Node> &p_node);

        /// @brief Clears all selected nodes.
        void ClearNodeSelection();

        /// @brief Checks whether a node is selected.
        /// @param p_node The node to check.
        /// @return True if the node is selected.
        [[nodiscard]] bool IsNodeSelected(const std::weak_ptr<Droplet::Scene::Node> &p_node) const;

        /// @brief Gets all currently selected nodes.
        /// @return The currently selected nodes.
        [[nodiscard]] std::vector<std::weak_ptr<Droplet::Scene::Node>> GetSelectedNodes() const;

		/// @brief Gets the main selected node (the first selected node).
		/// @return The main selected node, or an empty weak_ptr if no nodes are selected.
        [[nodiscard]] std::weak_ptr<Droplet::Scene::Node> GetMainSelectedNode() const;

		/// @brief Gets the currently selected root nodes (nodes that do not have a selected ancestor).
		/// @return The currently selected root nodes.
        [[nodiscard]] std::vector<std::weak_ptr<Droplet::Scene::Node>> GetSelectedRootNodes() const;

		/// @brief Gets the currently selected nodes and their children.
		/// @return The currently selected nodes and their children.
        [[nodiscard]] std::vector<std::weak_ptr<Droplet::Scene::Node>> GetSelectedNodesAndChildren() const;

		/// @brief Checks whether there are any selected nodes.
		/// @return True if there are selected nodes, false otherwise.
		[[nodiscard]] bool HasSelection() const { return !m_selectedNodes.empty(); }

		/// @brief Gets the number of selected nodes.
		/// @return The number of selected nodes.
		[[nodiscard]] std::size_t GetSelectionCount() const { return m_selectedNodes.size(); }

	private:

		std::vector<std::weak_ptr<Droplet::Scene::Node>> m_selectedNodes{};
	};
}
