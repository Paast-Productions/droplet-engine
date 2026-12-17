#include <Undo/UndoRecorder.hpp>
#include <ImGui/imgui.h>
#include <ImGuizmo/ImGuizmo.h>
#include <algorithm>

namespace Droplet::Editor
{
	namespace
	{
		bool IsSameSelection(const std::vector<std::weak_ptr<Droplet::Scene::Node>> &p_a, const std::vector<std::weak_ptr<Droplet::Scene::Node>> &p_b)
		{
			if (p_a.size() != p_b.size())
			{
				return false;
			}

			for (std::size_t i = 0; i < p_a.size(); ++i)
			{
				if (p_a[i].lock() != p_b[i].lock())
				{
					return false;
				}
			}

			return true;
		}

		std::string DescribeStructureChange(const std::vector<NodePlacement> &p_before, const std::vector<NodePlacement> &p_after)
		{
			bool added = false;
			bool removed = false;
			bool moved = false;

			for (std::size_t i = 0; i < p_before.size(); ++i)
			{
				const NodePlacement &before = p_before[i];
				const NodePlacement &after = p_after[i];

				if (!before.attached && after.attached)
				{
					added = true;
				}
				else if (before.attached && !after.attached)
				{
					removed = true;
				}
				else if (before.attached && (before.parent != after.parent || before.index != after.index))
				{
					moved = true;
				}
			}

			if (added && !removed && !moved)
			{
				return "Add Node";
			}
			if (removed && !added && !moved)
			{
				return "Delete Node";
			}
			if (moved && !added && !removed)
			{
				return "Move Node";
			}
			return "Edit Node";
		}

		std::string DescribeComponentChange(const std::vector<ComponentPlacement> &p_before, const std::vector<ComponentPlacement> &p_after)
		{
			bool added = false;
			bool removed = false;
			bool moved = false;

			for (std::size_t i = 0; i < p_before.size(); ++i)
			{
				const ComponentPlacement &before = p_before[i];
				const ComponentPlacement &after = p_after[i];

				if (!before.attached && after.attached)
				{
					added = true;
				}
				else if (before.attached && !after.attached)
				{
					removed = true;
				}
				else if (before.attached && (before.owner != after.owner || before.index != after.index))
				{
					moved = true;
				}
			}

			if (added && !removed && !moved)
			{
				return "Add Component";
			}
			if (removed && !added && !moved)
			{
				return "Remove Component";
			}
			if (moved && !added && !removed)
			{
				return "Move Component";
			}
			return "Edit Component";
		}
	}

	UndoRecorder::UndoRecorder(UndoStack &p_undoStack, InteractionState &p_selection)
		: m_undoStack(p_undoStack),
		  m_selection(p_selection),
		  m_selectionBaseline(p_selection.GetSelectedNodes())
	{
	}

	bool UndoRecorder::IsInteracting()
	{
		return ImGui::IsAnyItemActive() ||
			ImGuizmo::IsUsing() ||
			ImGui::IsMouseDown(ImGuiMouseButton_Left) ||
			ImGui::IsMouseDown(ImGuiMouseButton_Right) ||
			ImGui::IsMouseDown(ImGuiMouseButton_Middle);
	}

	void UndoRecorder::RecordNodeBeforeChange(const std::shared_ptr<Droplet::Scene::Node> &p_node)
	{
		if (!p_node)
		{
			return;
		}

		const bool recorded = std::any_of(m_nodesBefore.begin(), m_nodesBefore.end(), [&p_node](const NodePlacement &p_placement)
		{
			return p_placement.node == p_node;
		});

		if (!recorded)
		{
			m_nodesBefore.push_back(CaptureNodePlacement(p_node));
		}
	}

	void UndoRecorder::RecordNodeCreated(const std::shared_ptr<Droplet::Scene::Node> &p_node)
	{
		if (!p_node)
		{
			return;
		}

		const bool recorded = std::any_of(m_nodesBefore.begin(), m_nodesBefore.end(), [&p_node](const NodePlacement &p_placement)
		{
			return p_placement.node == p_node;
		});

		if (!recorded)
		{
			// A new node was not part of the scene before the change
			NodePlacement absent;
			absent.node = p_node;
			m_nodesBefore.push_back(std::move(absent));
		}
	}

	void UndoRecorder::RecordComponentBeforeChange(const std::shared_ptr<Droplet::Scene::Component> &p_component)
	{
		if (!p_component)
		{
			return;
		}

		const bool recorded = std::any_of(m_componentsBefore.begin(), m_componentsBefore.end(), [&p_component](const ComponentPlacement &p_placement)
		{
			return p_placement.component == p_component;
		});

		if (!recorded)
		{
			m_componentsBefore.push_back(CaptureComponentPlacement(p_component));
		}
	}

	void UndoRecorder::RecordComponentCreated(const std::shared_ptr<Droplet::Scene::Component> &p_component)
	{
		if (!p_component)
		{
			return;
		}

		const bool recorded = std::any_of(m_componentsBefore.begin(), m_componentsBefore.end(), [&p_component](const ComponentPlacement &p_placement)
		{
			return p_placement.component == p_component;
		});

		if (!recorded)
		{
			ComponentPlacement absent;
			absent.component = p_component;
			m_componentsBefore.push_back(std::move(absent));
		}
	}

	void UndoRecorder::BeginFrame(const std::weak_ptr<Droplet::Scene::Node> &p_inspectedNode)
	{
		// An interaction can span several frames. The snapshot from its first frame is kept, so the whole interaction is one step
		if (m_hasSnapshots)
		{
			return;
		}

		CaptureSnapshots(p_inspectedNode);
	}

	void UndoRecorder::EndFrame()
	{
		if (CommitStructure())
		{
			// The structural command already holds the state of these nodes, so the snapshots are stale
			m_nodeSnapshots.clear();
			m_componentSnapshots.clear();
			m_hasSnapshots = false;
		}

		if (IsInteracting())
		{
			return;
		}

		CommitStates();
		CommitSelection();
	}

	void UndoRecorder::Flush()
	{
		if (CommitStructure())
		{
			m_nodeSnapshots.clear();
			m_componentSnapshots.clear();
			m_hasSnapshots = false;
		}

		CommitStates();
		CommitSelection();
	}

	void UndoRecorder::Reset()
	{
		m_nodesBefore.clear();
		m_componentsBefore.clear();
		m_nodeSnapshots.clear();
		m_componentSnapshots.clear();
		m_hasSnapshots = false;
		m_selectionBaseline = m_selection.GetSelectedNodes();
	}

	bool UndoRecorder::CommitStructure()
	{
		bool pushed = false;

		if (!m_nodesBefore.empty())
		{
			std::vector<NodePlacement> after;
			after.reserve(m_nodesBefore.size());

			bool changed = false;
			for (const NodePlacement &before : m_nodesBefore)
			{
				after.push_back(CaptureNodePlacement(before.node));
				changed = changed || !(after.back() == before);
			}

			if (changed)
			{
				std::string name = DescribeStructureChange(m_nodesBefore, after);
				m_undoStack.Push(std::make_unique<HierarchyCommand>(
					m_selection,
					m_nodesBefore,
					std::move(after),
					m_selectionBaseline,
					m_selection.GetSelectedNodes(),
					std::move(name)));
				pushed = true;
			}

			m_nodesBefore.clear();
		}

		if (!m_componentsBefore.empty())
		{
			std::vector<ComponentPlacement> after;
			after.reserve(m_componentsBefore.size());

			bool changed = false;
			for (const ComponentPlacement &before : m_componentsBefore)
			{
				after.push_back(CaptureComponentPlacement(before.component));
				changed = changed || !(after.back() == before);
			}

			if (changed)
			{
				std::string name = DescribeComponentChange(m_componentsBefore, after);
				m_undoStack.Push(std::make_unique<ComponentPlacementCommand>(m_componentsBefore, std::move(after), std::move(name)));
				pushed = true;
			}

			m_componentsBefore.clear();
		}

		if (pushed)
		{
			m_selectionBaseline = m_selection.GetSelectedNodes();
		}

		return pushed;
	}

	void UndoRecorder::CommitStates()
	{
		if (!m_hasSnapshots)
		{
			return;
		}

		std::vector<NodeStateCommand::Entry> nodeEdits;
		for (const NodeSnapshot &snapshot : m_nodeSnapshots)
		{
			const std::shared_ptr<Droplet::Scene::Node> node = snapshot.node.lock();
			if (!node)
			{
				continue;
			}

			const NodeState after = CaptureNodeState(*node);
			if (after != snapshot.state)
			{
				nodeEdits.push_back({ snapshot.node, snapshot.state, after });
			}
		}

		if (!nodeEdits.empty())
		{
			m_undoStack.Push(std::make_unique<NodeStateCommand>(std::move(nodeEdits)));
		}

		std::vector<ComponentStateCommand::Entry> componentEdits;
		for (const ComponentSnapshot &snapshot : m_componentSnapshots)
		{
			const std::shared_ptr<Droplet::Scene::Component> component = snapshot.component.lock();
			if (!component)
			{
				continue;
			}

			nlohmann::json after = component->Serialize();
			if (after != snapshot.json)
			{
				componentEdits.push_back({ snapshot.component, snapshot.json, std::move(after) });
			}
		}

		if (!componentEdits.empty())
		{
			m_undoStack.Push(std::make_unique<ComponentStateCommand>(std::move(componentEdits)));
		}

		m_nodeSnapshots.clear();
		m_componentSnapshots.clear();
		m_hasSnapshots = false;
	}

	void UndoRecorder::CommitSelection()
	{
		std::vector<std::weak_ptr<Droplet::Scene::Node>> current = m_selection.GetSelectedNodes();
		if (IsSameSelection(current, m_selectionBaseline))
		{
			return;
		}

		m_undoStack.Push(std::make_unique<SelectionCommand>(m_selection, m_selectionBaseline, current));
		m_selectionBaseline = std::move(current);
	}

	void UndoRecorder::CaptureSnapshots(const std::weak_ptr<Droplet::Scene::Node> &p_inspectedNode)
	{
		m_nodeSnapshots.clear();
		m_componentSnapshots.clear();

		std::vector<std::shared_ptr<Droplet::Scene::Node>> nodes;
		for (const std::weak_ptr<Droplet::Scene::Node> &weakNode : m_selection.GetSelectedNodes())
		{
			if (std::shared_ptr<Droplet::Scene::Node> node = weakNode.lock())
			{
				nodes.push_back(std::move(node));
			}
		}

		// The inspected node can be locked, so it may not be part of the selection
		const std::shared_ptr<Droplet::Scene::Node> inspected = p_inspectedNode.lock();
		if (inspected && std::find(nodes.begin(), nodes.end(), inspected) == nodes.end())
		{
			nodes.push_back(inspected);
		}

		for (const std::shared_ptr<Droplet::Scene::Node> &node : nodes)
		{
			m_nodeSnapshots.push_back({ node, CaptureNodeState(*node) });

			for (const std::shared_ptr<Droplet::Scene::Component> &component : node->GetAllComponents())
			{
				if (component)
				{
					m_componentSnapshots.push_back({ component, component->Serialize() });
				}
			}
		}

		m_hasSnapshots = true;
	}
}
