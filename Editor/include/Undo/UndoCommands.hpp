#pragma once
#include <Undo/UndoStack.hpp>
#include <Scene/InteractionState.hpp>
#include <SceneSystem/Node.hpp>
#include <SceneSystem/Component.hpp>
#include <json/json.hpp>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <memory>
#include <string>
#include <vector>

namespace Droplet::Editor
{
	/// @brief The editable values of a node, not including its hierarchy or components.
	struct NodeState
	{
		std::string name;
		bool active = false;
		Common::DrawLayer drawLayer{};
		CollisionLayer collisionLayerMask{};
		glm::vec3 position{ 0.0f };
		glm::quat rotation{ 1.0f, 0.0f, 0.0f, 0.0f };
		glm::vec3 scale{ 1.0f };

		bool operator==(const NodeState &p_other) const = default;
	};

	/// @brief Where a node is placed: under a parent node, or among the root nodes of its scene.
	struct NodePlacement
	{
		std::shared_ptr<Droplet::Scene::Node> node;

		/// @brief The parent of the node, or null if the node is a root or not part of the scene.
		std::shared_ptr<Droplet::Scene::Node> parent;

		/// @brief False when the node is not part of the scene, for example after it was deleted.
		bool attached = false;

		/// @brief The position among the children of the parent, or among the root nodes.
		std::size_t index = 0;

		NodeState state{};

		bool operator==(const NodePlacement &p_other) const;
	};

	/// @brief Where a component is attached: to which node and at which position in its component list.
	struct ComponentPlacement
	{
		std::shared_ptr<Droplet::Scene::Component> component;
		std::shared_ptr<Droplet::Scene::Node> owner;
		bool attached = false;
		std::size_t index = 0;
		bool active = true;

		bool operator==(const ComponentPlacement &p_other) const;
	};

	/// @brief Captures the editable values of a node.
	[[nodiscard]] NodeState CaptureNodeState(const Droplet::Scene::Node &p_node);

	/// @brief Captures where a node currently is in its scene.
	[[nodiscard]] NodePlacement CaptureNodePlacement(const std::shared_ptr<Droplet::Scene::Node> &p_node);

	/// @brief Captures where a component is currently attached.
	[[nodiscard]] ComponentPlacement CaptureComponentPlacement(const std::shared_ptr<Droplet::Scene::Component> &p_component);

	/// @brief Finds a component that is attached to a node, by its address.
	/// @return The component, or null if the node does not have it attached.
	[[nodiscard]] std::shared_ptr<Droplet::Scene::Component> FindAttachedComponent(const Droplet::Scene::Node &p_owner, const Droplet::Scene::Component *p_component);

	/// @brief Removes a component from its node. The component is deactivated first, so it releases what it holds.
	/// Does nothing if the component is not attached.
	void DetachComponent(const std::shared_ptr<Droplet::Scene::Component> &p_component);

	/// @brief Restores the selection to the given nodes, in order.
	class SelectionCommand final : public UndoCommand
	{
	public:
		SelectionCommand(InteractionState &p_selection, std::vector<std::weak_ptr<Droplet::Scene::Node>> p_before, std::vector<std::weak_ptr<Droplet::Scene::Node>> p_after);

		void Undo() override;
		void Redo() override;
		[[nodiscard]] std::string GetName() const override { return "Selection"; }

	private:
		InteractionState &m_selection;
		std::vector<std::weak_ptr<Droplet::Scene::Node>> m_before;
		std::vector<std::weak_ptr<Droplet::Scene::Node>> m_after;
	};

	/// @brief Restores node placements (hierarchy and state) together with the selection that goes with them.
	class HierarchyCommand final : public UndoCommand
	{
	public:
		HierarchyCommand(
			InteractionState &p_selection,
			std::vector<NodePlacement> p_before,
			std::vector<NodePlacement> p_after,
			std::vector<std::weak_ptr<Droplet::Scene::Node>> p_selectionBefore,
			std::vector<std::weak_ptr<Droplet::Scene::Node>> p_selectionAfter,
			std::string p_name);

		void Undo() override;
		void Redo() override;
		[[nodiscard]] std::string GetName() const override { return m_name; }

	private:
		InteractionState &m_selection;
		std::vector<NodePlacement> m_before;
		std::vector<NodePlacement> m_after;
		std::vector<std::weak_ptr<Droplet::Scene::Node>> m_selectionBefore;
		std::vector<std::weak_ptr<Droplet::Scene::Node>> m_selectionAfter;
		std::string m_name;
	};

	/// @brief Restores component placements, used for adding, removing and moving components.
	class ComponentPlacementCommand final : public UndoCommand
	{
	public:
		ComponentPlacementCommand(std::vector<ComponentPlacement> p_before, std::vector<ComponentPlacement> p_after, std::string p_name);

		void Undo() override;
		void Redo() override;
		[[nodiscard]] std::string GetName() const override { return m_name; }

	private:
		std::vector<ComponentPlacement> m_before;
		std::vector<ComponentPlacement> m_after;
		std::string m_name;
	};

	/// @brief Restores the values of nodes, such as name, active state, layers and transform.
	class NodeStateCommand final : public UndoCommand
	{
	public:
		struct Entry
		{
			std::weak_ptr<Droplet::Scene::Node> node;
			NodeState before;
			NodeState after;
		};

		explicit NodeStateCommand(std::vector<Entry> p_entries);

		void Undo() override;
		void Redo() override;
		[[nodiscard]] std::string GetName() const override { return m_name; }

	private:
		std::vector<Entry> m_entries;
		std::string m_name;
	};

	/// @brief Restores the serialized values of components, for example after editing a field in the inspector.
	class ComponentStateCommand final : public UndoCommand
	{
	public:
		struct Entry
		{
			std::weak_ptr<Droplet::Scene::Component> component;
			nlohmann::json before;
			nlohmann::json after;
		};

		explicit ComponentStateCommand(std::vector<Entry> p_entries);

		void Undo() override;
		void Redo() override;
		[[nodiscard]] std::string GetName() const override { return "Edit Component"; }

	private:
		std::vector<Entry> m_entries;
	};
}
