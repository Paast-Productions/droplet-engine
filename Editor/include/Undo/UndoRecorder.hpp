#pragma once
#include <Undo/UndoCommands.hpp>
#include <Undo/UndoStack.hpp>
#include <Scene/InteractionState.hpp>
#include <SceneSystem/Node.hpp>
#include <SceneSystem/Component.hpp>
#include <json/json.hpp>
#include <vector>

namespace Droplet::Editor
{
	/// @brief Turns editor changes into undo steps.
	///
	/// Structural changes (adding, removing, moving and reparenting nodes and components) are reported explicitly
	/// with the Record functions, before they are applied. Value edits (node state and component state of the selected nodes)
	/// and selection changes are detected by comparing snapshots taken at the start and end of each frame.
	///
	/// Changes are recorded once the user finishes an interaction, so a drag becomes a single step.
	class UndoRecorder
	{
	public:
		UndoRecorder(UndoStack &p_undoStack, InteractionState &p_selection);

		/// @brief Checks whether the user is currently interacting: an ImGui item is active, the gizmo is in use or a mouse button is held.
		[[nodiscard]] static bool IsInteracting();

		/// @brief Reports that a node is about to change its placement or state. Call this before the change.
		/// Only the first call for a node per frame captures the state before the change.
		void RecordNodeBeforeChange(const std::shared_ptr<Droplet::Scene::Node> &p_node);

		/// @brief Reports that a node was just created and is not yet part of the undo history.
		void RecordNodeCreated(const std::shared_ptr<Droplet::Scene::Node> &p_node);

		/// @brief Reports that a component is about to be moved or removed. Call this before the change.
		void RecordComponentBeforeChange(const std::shared_ptr<Droplet::Scene::Component> &p_component);

		/// @brief Reports that a component was just attached and is not yet part of the undo history.
		void RecordComponentCreated(const std::shared_ptr<Droplet::Scene::Component> &p_component);

		/// @brief Takes the snapshots of node state, components and selection used to detect changes this frame.
		/// @param p_inspectedNode The node whose components are shown in the inspector.
		void BeginFrame(const std::weak_ptr<Droplet::Scene::Node> &p_inspectedNode);

		/// @brief Commits the changes of this frame. Value and selection changes wait until no interaction is active.
		void EndFrame();

		/// @brief Commits everything recorded so far, including changes of an interaction still in progress.
		/// Used before the history is undone or redone, so that pending changes are not lost.
		void Flush();

		/// @brief Drops everything recorded and not yet committed, and resets the selection baseline to the current selection.
		void Reset();

	private:
		/// @brief Commits reported structural changes.
		/// @return True if a command was pushed.
		bool CommitStructure();

		/// @brief Commits the node and component value changes since BeginFrame.
		void CommitStates();

		/// @brief Commits a selection change since the last commit.
		void CommitSelection();

		/// @brief Captures the state of the selected nodes, the inspected node and its components.
		void CaptureSnapshots(const std::weak_ptr<Droplet::Scene::Node> &p_inspectedNode);

		UndoStack &m_undoStack;
		InteractionState &m_selection;

		std::vector<NodePlacement> m_nodesBefore;
		std::vector<ComponentPlacement> m_componentsBefore;
		std::vector<std::weak_ptr<Droplet::Scene::Node>> m_selectionBaseline;

		struct NodeSnapshot
		{
			std::weak_ptr<Droplet::Scene::Node> node;
			NodeState state;
		};

		struct ComponentSnapshot
		{
			std::weak_ptr<Droplet::Scene::Component> component;
			nlohmann::json json;
		};

		std::vector<NodeSnapshot> m_nodeSnapshots;
		std::vector<ComponentSnapshot> m_componentSnapshots;
		bool m_hasSnapshots = false;
	};
}
