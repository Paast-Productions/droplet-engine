#include <Undo/UndoCommands.hpp>
#include <SceneSystem/Scene.hpp>
#include <SceneSystem/Serialization/SerializationContext.hpp>
#include <algorithm>
#include <functional>

namespace Droplet::Editor
{
	namespace
	{
		constexpr std::size_t C_NOT_FOUND = static_cast<std::size_t>(-1);

		/// Finds where a node is: under its parent, or among the root nodes of its scene
		bool FindNodeLocation(const std::shared_ptr<Droplet::Scene::Node> &p_node, std::shared_ptr<Droplet::Scene::Node> &p_parent, std::size_t &p_index)
		{
			if (std::shared_ptr<Droplet::Scene::Node> parent = p_node->GetParent().lock())
			{
				const std::vector<std::shared_ptr<Droplet::Scene::Node>> &children = parent->GetDirectChildren();
				const auto it = std::find(children.begin(), children.end(), p_node);
				if (it == children.end())
				{
					return false;
				}

				p_parent = std::move(parent);
				p_index = static_cast<std::size_t>(it - children.begin());
				return true;
			}

			if (std::shared_ptr<Droplet::Scene::Scene> scene = p_node->GetScene())
			{
				const std::vector<std::shared_ptr<Droplet::Scene::Node>> &roots = scene->GetRoots();
				const auto it = std::find(roots.begin(), roots.end(), p_node);
				if (it != roots.end())
				{
					p_index = static_cast<std::size_t>(it - roots.begin());
					return true;
				}
			}

			return false;
		}

		std::size_t FindComponentIndex(const Droplet::Scene::Node &p_owner, const Droplet::Scene::Component *p_component)
		{
			const std::vector<std::shared_ptr<Droplet::Scene::Component>> components = p_owner.GetAllComponents();
			for (std::size_t i = 0; i < components.size(); ++i)
			{
				if (components[i].get() == p_component)
				{
					return i;
				}
			}

			return C_NOT_FOUND;
		}

		bool IsComponentAttached(const std::shared_ptr<Droplet::Scene::Component> &p_component)
		{
			const std::shared_ptr<Droplet::Scene::Node> owner = p_component->GetOwner();
			return owner && FindComponentIndex(*owner, p_component.get()) != C_NOT_FOUND;
		}

		/// Takes a node out of its parent or out of the scene roots. Deactivating also releases what the node's components hold.
		void DetachNode(const std::shared_ptr<Droplet::Scene::Node> &p_node, bool p_deactivate)
		{
			if (std::shared_ptr<Droplet::Scene::Node> parent = p_node->GetParent().lock())
			{
				parent->RemoveChild(p_node, false, false);
			}
			else if (std::shared_ptr<Droplet::Scene::Scene> scene = p_node->GetScene())
			{
				scene->RemoveRoot(p_node, true);
			}

			if (p_deactivate)
			{
				p_node->SetActiveSelf(false);
			}
		}

		void ApplyNodeState(Droplet::Scene::Node &p_node, const NodeState &p_state)
		{
			p_node.SetName(p_state.name);
			p_node.SetDrawLayer(p_state.drawLayer);
			p_node.SetCollisionLayerMask(p_state.collisionLayerMask);

			Droplet::Scene::Transform &transform = p_node.GetTransform();
			transform.SetPosition(p_state.position, Droplet::Scene::Transform::Space::Local);
			transform.SetRotation(p_state.rotation, Droplet::Scene::Transform::Space::Local);
			transform.SetScale(p_state.scale);

			p_node.SetActiveSelf(p_state.active);
		}

		void ApplyNodePlacements(const std::vector<NodePlacement> &p_placements)
		{
			// Every node is detached before any is attached, so the attach steps only ever see the final hierarchy
			for (const NodePlacement &placement : p_placements)
			{
				if (placement.node)
				{
					DetachNode(placement.node, !placement.attached);
				}
			}

			// Attaching in index order restores the exact positions of children and roots
			std::vector<const NodePlacement *> attachments;
			for (const NodePlacement &placement : p_placements)
			{
				if (placement.node && placement.attached)
				{
					attachments.push_back(&placement);
				}
			}

			std::stable_sort(attachments.begin(), attachments.end(), [](const NodePlacement *p_a, const NodePlacement *p_b)
			{
				return p_a->index < p_b->index;
			});

			for (const NodePlacement *placement : attachments)
			{
				const std::shared_ptr<Droplet::Scene::Node> &node = placement->node;

				if (placement->parent)
				{
					placement->parent->AddChild(node, false);
					placement->parent->SetChildIndex(node, placement->index);
				}
				else if (std::shared_ptr<Droplet::Scene::Scene> scene = node->GetScene())
				{
					scene->SetRoot(node, true, true);
					scene->SetRootIndex(node, placement->index);
				}

				ApplyNodeState(*node, placement->state);
			}
		}

		void ApplyComponentPlacements(const std::vector<ComponentPlacement> &p_placements)
		{
			for (const ComponentPlacement &placement : p_placements)
			{
				if (placement.component && IsComponentAttached(placement.component))
				{
					DetachComponent(placement.component);
				}
			}

			std::vector<const ComponentPlacement *> attachments;
			for (const ComponentPlacement &placement : p_placements)
			{
				if (placement.component && placement.attached && placement.owner)
				{
					attachments.push_back(&placement);
				}
			}

			std::stable_sort(attachments.begin(), attachments.end(), [](const ComponentPlacement *p_a, const ComponentPlacement *p_b)
			{
				return p_a->index < p_b->index;
			});

			for (const ComponentPlacement *placement : attachments)
			{
				placement->owner->ReattachComponent(placement->component, placement->index);
				placement->component->SetActiveSelf(placement->active);
			}
		}

		/// Re-resolves node and component references of a component whose values were replaced in place
		void ResolveComponentReferences(Droplet::Scene::Component &p_component)
		{
			const std::shared_ptr<Droplet::Scene::Node> owner = p_component.GetOwner();
			const std::shared_ptr<Droplet::Scene::Scene> scene = owner ? owner->GetScene() : nullptr;
			if (!scene)
			{
				return;
			}

			// Serialized references hold serialized IDs, which are unique within one file: the prefab instance the
			// component is saved in, or the scene. Only that file's nodes are registered, not nested instances' contents
			Droplet::Scene::SerializationContext context;
			std::function<void(const std::shared_ptr<Droplet::Scene::Node> &)> registerNode = [&](const std::shared_ptr<Droplet::Scene::Node> &p_node)
			{
				const std::uint64_t id = p_node->GetSerializedID();
				context.RegisterNode(id, p_node);

				for (const std::shared_ptr<Droplet::Scene::Component> &component : p_node->GetAllComponents())
				{
					context.RegisterComponent(id, component->GetID(), component);
				}

				if (!p_node->IsPrefab())
				{
					for (const std::shared_ptr<Droplet::Scene::Node> &child : p_node->GetDirectChildren())
					{
						registerNode(child);
					}
				}
			};

			const std::shared_ptr<Droplet::Scene::Node> instance = owner->IsPrefab() ? owner : owner->GetEnclosingPrefabInstance();
			for (const std::shared_ptr<Droplet::Scene::Node> &node : instance ? instance->GetDirectChildren() : scene->GetRoots())
			{
				registerNode(node);
			}

			p_component.ResolveReferences(context);
		}

		void ApplySelection(InteractionState &p_selection, const std::vector<std::weak_ptr<Droplet::Scene::Node>> &p_nodes)
		{
			p_selection.ClearNodeSelection();

			for (const std::weak_ptr<Droplet::Scene::Node> &node : p_nodes)
			{
				p_selection.SelectNode(node, false);
			}
		}

		std::string DescribeNodeStateChange(const std::vector<NodeStateCommand::Entry> &p_entries)
		{
			bool renamed = false;
			bool activeChanged = false;
			bool layersChanged = false;
			bool transformChanged = false;

			for (const NodeStateCommand::Entry &entry : p_entries)
			{
				renamed = renamed || entry.before.name != entry.after.name;
				activeChanged = activeChanged || entry.before.active != entry.after.active;
				layersChanged = layersChanged || entry.before.drawLayer != entry.after.drawLayer || entry.before.collisionLayerMask != entry.after.collisionLayerMask;
				transformChanged = transformChanged ||
					entry.before.position != entry.after.position ||
					entry.before.rotation != entry.after.rotation ||
					entry.before.scale != entry.after.scale;
			}

			const int kinds = static_cast<int>(renamed) + static_cast<int>(activeChanged) + static_cast<int>(layersChanged) + static_cast<int>(transformChanged);
			if (kinds != 1)
			{
				return "Edit Node";
			}

			if (renamed)
			{
				return "Rename Node";
			}
			if (activeChanged)
			{
				return "Set Node Active";
			}
			if (layersChanged)
			{
				return "Change Node Layers";
			}
			return "Transform Node";
		}
	}

	bool NodePlacement::operator==(const NodePlacement &p_other) const
	{
		return node == p_other.node &&
			parent == p_other.parent &&
			attached == p_other.attached &&
			index == p_other.index &&
			state == p_other.state;
	}

	bool ComponentPlacement::operator==(const ComponentPlacement &p_other) const
	{
		return component == p_other.component &&
			owner == p_other.owner &&
			attached == p_other.attached &&
			index == p_other.index &&
			active == p_other.active;
	}

	NodeState CaptureNodeState(const Droplet::Scene::Node &p_node)
	{
		NodeState state;
		state.name = p_node.GetName();
		state.active = p_node.IsActiveSelf();
		state.drawLayer = p_node.GetDrawLayer();
		state.collisionLayerMask = p_node.GetCollisionLayerMask();

		const Droplet::Scene::Transform &transform = p_node.GetTransform();
		state.position = transform.GetPosition(Droplet::Scene::Transform::Space::Local);
		state.rotation = transform.GetRotation(Droplet::Scene::Transform::Space::Local);
		state.scale = transform.GetScale();
		return state;
	}

	NodePlacement CaptureNodePlacement(const std::shared_ptr<Droplet::Scene::Node> &p_node)
	{
		NodePlacement placement;
		placement.node = p_node;
		placement.attached = FindNodeLocation(p_node, placement.parent, placement.index);
		placement.state = CaptureNodeState(*p_node);
		return placement;
	}

	ComponentPlacement CaptureComponentPlacement(const std::shared_ptr<Droplet::Scene::Component> &p_component)
	{
		ComponentPlacement placement;
		placement.component = p_component;
		placement.active = p_component->IsActiveSelf();

		if (const std::shared_ptr<Droplet::Scene::Node> owner = p_component->GetOwner())
		{
			const std::size_t index = FindComponentIndex(*owner, p_component.get());
			if (index != C_NOT_FOUND)
			{
				placement.owner = owner;
				placement.index = index;
				placement.attached = true;
			}
		}

		return placement;
	}

	std::shared_ptr<Droplet::Scene::Component> FindAttachedComponent(const Droplet::Scene::Node &p_owner, const Droplet::Scene::Component *p_component)
	{
		for (const std::shared_ptr<Droplet::Scene::Component> &component : p_owner.GetAllComponents())
		{
			if (component.get() == p_component)
			{
				return component;
			}
		}

		return nullptr;
	}

	void DetachComponent(const std::shared_ptr<Droplet::Scene::Component> &p_component)
	{
		if (!IsComponentAttached(p_component))
		{
			return;
		}

		const std::shared_ptr<Droplet::Scene::Node> owner = p_component->GetOwner();
		p_component->SetActiveSelf(false);
		owner->RemoveComponent(p_component.get());
	}

	SelectionCommand::SelectionCommand(InteractionState &p_selection, std::vector<std::weak_ptr<Droplet::Scene::Node>> p_before, std::vector<std::weak_ptr<Droplet::Scene::Node>> p_after)
		: m_selection(p_selection), m_before(std::move(p_before)), m_after(std::move(p_after))
	{
	}

	void SelectionCommand::Undo()
	{
		ApplySelection(m_selection, m_before);
	}

	void SelectionCommand::Redo()
	{
		ApplySelection(m_selection, m_after);
	}

	HierarchyCommand::HierarchyCommand(
		InteractionState &p_selection,
		std::vector<NodePlacement> p_before,
		std::vector<NodePlacement> p_after,
		std::vector<std::weak_ptr<Droplet::Scene::Node>> p_selectionBefore,
		std::vector<std::weak_ptr<Droplet::Scene::Node>> p_selectionAfter,
		std::string p_name)
		: m_selection(p_selection),
		  m_before(std::move(p_before)),
		  m_after(std::move(p_after)),
		  m_selectionBefore(std::move(p_selectionBefore)),
		  m_selectionAfter(std::move(p_selectionAfter)),
		  m_name(std::move(p_name))
	{
	}

	void HierarchyCommand::Undo()
	{
		ApplyNodePlacements(m_before);
		ApplySelection(m_selection, m_selectionBefore);
	}

	void HierarchyCommand::Redo()
	{
		ApplyNodePlacements(m_after);
		ApplySelection(m_selection, m_selectionAfter);
	}

	ComponentPlacementCommand::ComponentPlacementCommand(std::vector<ComponentPlacement> p_before, std::vector<ComponentPlacement> p_after, std::string p_name)
		: m_before(std::move(p_before)), m_after(std::move(p_after)), m_name(std::move(p_name))
	{
	}

	void ComponentPlacementCommand::Undo()
	{
		ApplyComponentPlacements(m_before);
	}

	void ComponentPlacementCommand::Redo()
	{
		ApplyComponentPlacements(m_after);
	}

	NodeStateCommand::NodeStateCommand(std::vector<Entry> p_entries)
		: m_entries(std::move(p_entries)), m_name(DescribeNodeStateChange(m_entries))
	{
	}

	void NodeStateCommand::Undo()
	{
		for (const Entry &entry : m_entries)
		{
			if (const std::shared_ptr<Droplet::Scene::Node> node = entry.node.lock())
			{
				ApplyNodeState(*node, entry.before);
			}
		}
	}

	void NodeStateCommand::Redo()
	{
		for (const Entry &entry : m_entries)
		{
			if (const std::shared_ptr<Droplet::Scene::Node> node = entry.node.lock())
			{
				ApplyNodeState(*node, entry.after);
			}
		}
	}

	ComponentStateCommand::ComponentStateCommand(std::vector<Entry> p_entries)
		: m_entries(std::move(p_entries))
	{
	}

	void ComponentStateCommand::Undo()
	{
		for (const Entry &entry : m_entries)
		{
			if (const std::shared_ptr<Droplet::Scene::Component> component = entry.component.lock())
			{
				component->Deserialize(entry.before);
				ResolveComponentReferences(*component);
			}
		}
	}

	void ComponentStateCommand::Redo()
	{
		for (const Entry &entry : m_entries)
		{
			if (const std::shared_ptr<Droplet::Scene::Component> component = entry.component.lock())
			{
				component->Deserialize(entry.after);
				ResolveComponentReferences(*component);
			}
		}
	}
}
