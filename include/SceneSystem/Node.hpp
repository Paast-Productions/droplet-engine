#pragma once

#include <stdexcept>
#include <utility>
#include <string>
#include <vector>
#include <memory>
#include <algorithm>
#include <cstdint>
#include <atomic>

#include <glm/glm.hpp>
#include <glm/mat4x4.hpp>
#include <glm/gtc/quaternion.hpp>

#include <Core/Transform.hpp>
#include <Common/DrawLayer.hpp>
#include <SceneSystem/Physics/CollisionLayer.hpp>
#include <json/json.hpp>

namespace Droplet
{
	struct MetaEntry;
}

namespace Droplet::Scene
{
	// TODO: (SCENE) Refactor after Material implementation
	struct NodeData
	{
		std::uint32_t meshID;
		std::uint32_t textureID;

		glm::mat4 world;
	};

	/// Forward declarations to avoid circular dependencies
	class NodeBounds;
	class Component;
	class Scene;
	class SceneSerializer;
	class ScriptComponent;
	class HealthComponent;
	class PlayerComponent;
	class HazardComponent;
	class AudioEmitterComponent;
	class AudioPlayerComponent;
	class UIElementComponent;
	class UIButtonComponent;
	/// @brief Represents a game object in a scene hierarchy.
	///
	/// A Node can contain child Nodes and Components and has a local
	/// transform relative to its parent. Its world transform is calculated
	/// from its local transform and the transform of its parent.
	///
	/// Nodes are managed using shared ownership and maintain a weak
	/// reference to their parent to avoid ownership cycles.
	class Node : public std::enable_shared_from_this<Node>
	{
	public:
		/// @brief Constructs a Node with the specified name and Scene.
		/// @param p_scene Shared pointer to the Scene that owns this Node.
		/// @param p_name Name of the Node.
		explicit Node(const std::shared_ptr<Scene> &p_scene, const std::string &p_name); // TODO: (SCENE) Make weak pointer

		~Node();

		Node() = delete;                        // Default constructor
		Node(const Node &) = delete;			// Copy constructor
		Node(Node &&) = delete;					// Move constructor
		Node &operator=(const Node &) = delete;	// Copy assignment operator
		Node &operator=(Node &&) = delete;		// Move assignment operator
		// Copy & Move is disabled to ensure pointers always remain valid
		// Copying/Moving a Node should be explicit and manual

		/// @brief Called when the Node is constructed.
		void Construct();
		
		void Destroy();

		/// @brief Starts the Node, its Components, and its children.
		///
		/// Calls OnStart() on all Components attached to this Node and then
		/// starts all child Nodes.
		///
		/// OnStart() is called at most once for each Node. Nodes that are
		/// added to an already started Node are started immediately.
		///
		/// @note The Node's Start() function can be overridden by derived Nodes.
		void Start();

		/// @brief Updates the Node, its Components, and its children.
		///
		/// Updates the Node's transforms, followed by its Components
		/// and child Nodes.
		void Update();

		/// @brief Updates the Node, its Components, and its children late.
		void LateUpdate();

		/// @brief Updates the Node, its Components, and its children in fixed time.
		void FixedUpdate();

		/// @brief Updates the Node, its Components, and its children in editor mode, regardless of wether in play mode or not.
		void EditorUpdate();

		/// @brief Notifies the scene that the node wants to be rendered this frame.
		void QueueRender();

		/// @brief Renders the Node's UI as well as all attached Components.
		void RenderUI();

		/// @brief Gets the Node's draw layer.
		///
		/// The draw layer determines which draw layer the Node and its
		/// Components will be rendered in.
		///
		/// @return The draw layer the Node belongs to.
		[[nodiscard]] Common::DrawLayer GetDrawLayer() const
		{
			return m_drawLayer;
		}

		/// @brief Sets the Node's draw layer.
		void SetDrawLayer(Common::DrawLayer p_drawLayer)
		{
			assert(
				Core::LayerUtility::IsSingleLayer(p_drawLayer) &&
				"p_drawLayer must be a single layer"
			);

			m_drawLayer = p_drawLayer;
		}

		/// @brief Gets the Node's collision layer mask.
		///
		/// The collision layer mask determines which collisions the Node and its Components will participate in.
		///
		/// @return The collision layer mask  of the collision layers the Node belongs to.
		[[nodiscard]] CollisionLayer GetCollisionLayerMask() const
		{
			return m_collisionLayerMask;
		}

		/// @brief Sets the Node's collision layer mask.
		void SetCollisionLayerMask(CollisionLayer p_collisionLayerMask)
		{
			m_collisionLayerMask = p_collisionLayerMask;
		}

		/// @brief Sets whether the Node is active.
		///
		/// An inactive Node does not update its Components or child Nodes.
		///
		/// If the Node is activated after its Scene has already started,
		/// OnStart is called automatically.
		///
		/// @param p_active true to activate the Node, false to deactivate it.
		void SetActiveSelf(bool p_active);

		/// @brief Checks whether the Node is active.
		///
		/// @return true if the Node is active, otherwise false.
		[[nodiscard]] bool IsActive() const;

		/// @brief Checks whether the Node is active.
		///
		/// @return true if the Node is active, otherwise false.
		[[nodiscard]] bool IsActiveSelf() const;

		// --------------------------------------------------
		// Transform
		// --------------------------------------------------

		/// @brief Gets the Node's Transform.
		/// @return A reference to the Node's Transform.
		[[nodiscard]] Transform &GetTransform() { return m_transform; } // TODO: (SCENE) Make weak pointer
		[[nodiscard]] const Transform &GetTransform() const { return m_transform; } // TODO: (SCENE) Make weak pointer

		// --------------------------------------------------
		// Children 
		// --------------------------------------------------

		/// @brief Adds a child Node.
		///
		/// Sets this Node as the parent of the specified child and adds
		/// the child to the Node hierarchy.
		/// @param p_child Node to add as a child.
		/// @param p_keepWorldPos If true, the child's world position is preserved when reparenting.
		/// @return A shared pointer to the added child Node.
		/// @throws std::invalid_argument if p_child is nullptr.
		/// or belongs to a Scene.
		std::shared_ptr<Node> AddChild(std::shared_ptr<Node> p_child, bool p_keepWorldPos = false); // TODO: (SCENE) Make weak pointer

		/// @brief Removes a child Node.
		///
		/// Removes the specified Node from the hierarchy and clears its
		/// parent reference.
		/// @param p_child Node to remove.
		/// @param p_keepWorldPos If true, the child's world position is preserved when reparenting.
		/// @throws std::invalid_argument if p_child is nullptr.
		/// @throws std::runtime_error if the Node is not a child of this Node.
		void RemoveChild(const std::shared_ptr<Node> &p_child, bool p_keepWorldPos = false, bool p_makeRoot = true); // TODO: (SCENE) Make weak pointer

		/// @brief Moves a child to a position in the child order.
		/// @param p_child A child of this Node.
		/// @param p_index The new index, clamped to the number of children.
		/// @throws std::runtime_error if the Node is not a child of this Node.
		void SetChildIndex(const std::shared_ptr<Node> &p_child, std::size_t p_index);
		
		/// @return The ID this prefab instance has in the scene file it was loaded from or last saved to, or 0 if it has none
		[[nodiscard]] std::uint64_t GetSceneFileID() const noexcept
		{
			return m_sceneFileID;
		}

		void SetSceneFileID(std::uint64_t p_sceneFileID) noexcept
		{
			m_sceneFileID = p_sceneFileID;
		}

		/// @return Prefab override operations that were reverted in the scene file but still apply in memory until the scene is reloaded
		[[nodiscard]] const std::vector<nlohmann::json> &GetPendingPrefabReverts() const noexcept
		{
			return m_pendingPrefabReverts;
		}

		void AddPendingPrefabRevert(const nlohmann::json &p_operation)
		{
			m_pendingPrefabReverts.push_back(p_operation);
		}
 

		/// @brief Gets the parent Node.
		///
		/// @return A shared pointer to the parent Node, or nullptr if this
		/// Node has no parent.
		[[nodiscard]] std::weak_ptr<Node> GetParent() const;

		/// @brief Gets the child Nodes.
		///
		/// @return A vector containing this Node's children.
		[[nodiscard]] const std::vector<std::shared_ptr<Node>> GetChildren(bool p_recursive = false) const; // TODO: (SCENE) Make weak pointer

		/// @brief Gets the direct child Nodes by reference, without copying.
		///
		/// @return A const reference to this Node's direct children.
		[[nodiscard]] const std::vector<std::shared_ptr<Node>> &GetDirectChildren() const noexcept { return m_children; }

		[[nodiscard]] std::shared_ptr<Node> GetChildByName(const std::string &p_name, bool p_recursive = false) const;

		/// @brief Gets the Scene that owns this Node.
		///
		/// @return A shared pointer to the Scene, or nullptr if the Node
		/// does not currently belong to a Scene.
		[[nodiscard]] std::shared_ptr<Scene> GetScene() const; // TODO: (SCENE) Make weak pointer

		// --------------------------------------------------
		// Name
		// --------------------------------------------------

		/// @brief Gets the Node's name.
		///
		/// @return A constant reference to the Node's name.
		[[nodiscard]] const std::string &GetName() const;

		/// @brief Sets the Node's name.
		void SetName(const std::string &p_name);

		// --------------------------------------------------
		// ID
		// --------------------------------------------------

		[[nodiscard]] std::uint64_t GetID() const noexcept
		{
			return m_id;
		}

		/// @brief The ID this Node is saved and referenced by.
		///
		/// Inside a prefab instance this is the Node's prefab file ID, which is the same on every load and in
		/// every instance. Anywhere else it is the runtime ID. Saved node IDs and saved references must both use it.
		/// @return The prefab source ID if the Node is inside a prefab instance and has one, otherwise GetID()
		[[nodiscard]] std::uint64_t GetSerializedID() const;

		// --------------------------------------------------
		// Components
		// --------------------------------------------------

		/// @brief Adds a Component of the specified type to the Node.
		/// @param p_componentType The type of Component to add, specified as a string.
		/// @return A weak pointer to the added Component.
		std::weak_ptr<Component> AttachComponent(const std::string &p_componentType);

		/// @brief Adds an exisiting component to the node
		/// 
		/// Attached an already created comoponent of any type
		/// adds it to the member vector of component the node owns.
		/// It assigns a freshly new component id
		/// The overloaded function uses id from serialization
		///       
		/// @param p_component The component to be attached
		std::weak_ptr<Component> AttachComponent(std::unique_ptr<Component> &p_component);
		std::weak_ptr<Component> AttachComponent(std::shared_ptr<Component> p_component, std::uint64_t p_componentID);

		/// @brief Gets all Components of the specified type.
		///
		/// Searches the Components attached to this Node and returns all
		/// Components that can be cast to the requested type.
		///
		/// @tparam T Type of Component to search for.
		///
		/// @return A vector of shared pointers to the Components, or an empty
		/// vector if no Components of the requested type were found.
		template<typename T>
		[[nodiscard]] std::vector<std::shared_ptr<T>> GetComponents() const // TODO: (COMPONENTS) Make weak pointer
		{
			// Ensure that T is derived from Component
			static_assert(std::is_base_of<Component, T>::value, "T must be derived from Component.");

			std::vector<std::shared_ptr<T>> components; // TODO: (COMPONENTS) Make weak pointer

			for (const auto &component : m_components)
			{
				auto result = std::dynamic_pointer_cast<T>(component);

				if (result)
				{
					components.push_back(result);
				}
			}

			return components;
		}

        /// @brief Finds the desired audio emitter, based on the file name that the emitter has
        /// @param p_name Name of the emitter
        /// @return A weakptr to the audioemitter
        std::weak_ptr<AudioEmitterComponent> GetAudioEmitter(const std::string &p_name);

        std::weak_ptr<AudioPlayerComponent> GetAudioPlayer(const std::string &p_name);

        /// @brief Gets all components 
        /// 
        /// @return A vector of shared pointers to the components, the member variable of this class
        [[nodiscard]] std::vector<std::shared_ptr<Component>> GetAllComponents() const; // TODO: (COMPONENTS) Make weak pointer

		/// @brief Checks whether any Component of this Node would accept the resource.
		/// @param p_entry The metadata of the dragged resource.
		/// @return True if at least one Component can apply the resource.
		[[nodiscard]] bool CanApplyResource(const Droplet::MetaEntry &p_entry) const;

		/// @brief Offers a dropped resource to every Component of this Node.
		/// @param p_entry The metadata of the dropped resource.
		/// @return True if at least one Component applied the resource.
		bool OnResourceDropped(const Droplet::MetaEntry &p_entry);

		/// @brief Removes a specific Component from the Node.
		///
		/// Removes the specified Component from the Node's list of Components.
		/// Components are removed by instance, allowing multiple Components
		/// of the same type to exist on the same Node.
		///
		/// @param p_component Component to remove.
		///
		/// @throws std::invalid_argument if p_component is nullptr.
		/// @throws std::runtime_error if the Component is not attached to this Node.
		void RemoveComponent(const Component *p_component);

		/// @brief Attaches a Component that was previously removed from a Node, keeping the same instance.
		///
		/// The Component receives a new ID on this Node. Its active state is not changed.
		///
		/// @param p_component The Component to attach.
		/// @param p_index The position in the component list to insert the Component at. Clamped to the end of the list.
		///
		/// @throws std::invalid_argument if p_component is nullptr.
		/// @throws std::runtime_error if the Component is already attached to this Node.
		void ReattachComponent(const std::shared_ptr<Component> &p_component, std::size_t p_index);

		/// @brief Moves a Component to a position on this Node or another Node.
		///
		/// When moving to another Node, the Component receives a new ID unique
		/// to that Node.
		/// @param p_component Component to move.
		/// @param p_destination Node that will own the Component.
		/// @param p_index Position to insert the Component at. By default, it is appended.
		void MoveComponent(
			const Component *p_component,
			Node &p_destination,
			std::size_t p_index = static_cast<std::size_t>(-1));

		// --------------------------------------------------
		// Bounds
		// --------------------------------------------------

		/// @brief Gets the Node's effective local-space bounding box.
		///
		/// Returns the bounds provided by a Component if a bounds override is
		/// registered. Otherwise, returns the Node's default bounding box.
		///
		/// @return A constant reference to the effective local-space bounding box.
		[[nodiscard]] const NodeBounds *GetBounds() const;

		/// @brief Sets the Node's default local-space bounding box.
		///
		/// The specified bounds are used when no Component provides a bounds
		/// override.
		///
		/// @param p_bounds Local-space bounding box to use as the Node's default.
		void SetBounds(std::shared_ptr<NodeBounds> p_bounds); // TODO: Make weak pointer

		/// @brief Checks whether bounds checks are enabled for the Node.
		///
		/// @return true if the Node should participate in bounds checks, otherwise false.
		[[nodiscard]] bool IsBoundsEnabled() const;

		/// @brief Enables or disables bounds checks for the Node.
		///
		/// When disabled, the Node is ignored by systems that use Node bounds for
		/// collision or raycast checks.
		///
		/// @param p_enabled true to enable bounds checks, false to disable them.
		void SetBoundsEnabled(bool p_enabled);

		/// @brief Checks if this Node is a descendant of the specified Node.
		///
		/// @param p_node Node to check against.
		/// 
		/// @return true if this Node is a descendant of p_node, otherwise false.
		[[nodiscard]] bool IsDescendantOf(const std::shared_ptr<Node> &p_node) const; // TODO: Make weak pointer

		/// @brief Gets the first Component of the specified type attached to this Node.
		/// @return The first Component of the specified type, or nullptr if none is attached.
		template<typename T>
		[[nodiscard]] std::shared_ptr<T> GetComponent()
		{
			static_assert(std::is_base_of<Component, T>::value, "T must be derived from Component.");

			for (const auto &component : m_components)
			{
				if (auto result = std::dynamic_pointer_cast<T>(component))
				{
					return result;
				}
			}

			return nullptr;
		}

		template<typename T>
		[[nodiscard]] std::shared_ptr<T> GetComponentInChildren(bool p_recursive, bool p_skipThis = false)
		{
			if (!p_skipThis)
			{
				if (auto component = GetComponent<T>())
				{
					return component;
				}
			}

			for (const auto &child : m_children)
			{
				if (auto component = child->GetComponent<T>())
				{
					return component;
				}
			}

			if (p_recursive)
			{
				for (const auto &child : m_children)
				{
					if (auto component = child->GetComponentInChildren<T>(true, false))
					{
						return component;
					}
				}
			}

			return nullptr;
		}

		[[nodiscard]] std::shared_ptr<ScriptComponent> GetScriptComponent(const std::string &p_scriptName);

		/// @brief Gets the HealthComponent attached to this Node.
		/// @return The HealthComponent, or nullptr if none is attached.
		[[nodiscard]] std::shared_ptr<HealthComponent> GetHealthComponent();


		/// @brief Gets the PlayerComponent attached to this Node.
		/// @return The PlayerComponent, or nullptr if none is attached.
		[[nodiscard]] std::shared_ptr<PlayerComponent> GetPlayerComponent();
		
		/// @brief Gets the HazardComponent attached to this Node.
		/// @return The HazardComponent, or nullptr if none is attached.
		[[nodiscard]] std::shared_ptr<HazardComponent> GetHazardComponent();

		[[nodiscard]] std::shared_ptr<UIElementComponent> GetUIElementComponent();

		[[nodiscard]] std::shared_ptr<UIButtonComponent> GetUIButtonComponent();

		[[nodiscard]] bool IsPrefab() const
		{
			return !m_prefabPath.empty();
		}

		[[nodiscard]] const std::string &GetPrefabPath() const
		{
			return m_prefabPath;
		}

		void SetPrefabPath(const std::string &p_prefabPath)
		{
			m_prefabPath = p_prefabPath;
		}

		/// @return The ID this node had in its prefab file, or 0 if it did not come from one
		[[nodiscard]] std::uint64_t GetPrefabSourceID() const noexcept
		{
			return m_prefabSourceID;
		}

		void SetPrefabSourceID(std::uint64_t p_sourceID) noexcept
		{
			m_prefabSourceID = p_sourceID;

			// Nodes created from now on get runtime IDs past every file ID seen. A node added to a prefab instance
			// never has the same serialized ID as one of the instance's prefab children.
			// Raises s_nextID to at least p_sourceID + 1 without ever lowering it, even when other threads create nodes
			// This needs to be done because ids change every time we run for some reason.
			std::uint64_t next = s_nextID.load(std::memory_order_relaxed);
			while (next <= p_sourceID)
			{
				// on failure, next is updated to the current value and checked again
				if (s_nextID.compare_exchange_weak(next, p_sourceID + 1, std::memory_order_relaxed))
				{
					break;
				}
			}
		}

		/// @return The closest ancestor that is a prefab instance, or nullptr if the Node is not inside one
		[[nodiscard]] std::shared_ptr<Node> GetEnclosingPrefabInstance() const;

	private:
		std::string m_name;
		std::string m_prefabPath = "";
		std::uint64_t m_prefabSourceID = 0;
		std::uint64_t m_sceneFileID = 0;
		std::vector<nlohmann::json> m_pendingPrefabReverts;
		
		inline static std::atomic<std::uint64_t> s_nextID{1};
		const std::uint64_t m_id;

		std::uint64_t m_nextComponentID = 1;

		/// @brief Indicates whether the Node is active.
		bool m_active = true;

		/// @brief Draw layer mask for the Node.
		///
		/// The draw layer mask determines which draw layers the Node and its
		/// Components will be rendered in.
		Common::DrawLayer m_drawLayer = Common::DrawLayer::Layer1;

		/// @brief Collision layer mask for the Node.
		///
		/// The collision layer mask determines which collisions the Node and its
		/// Components will participate in.
		CollisionLayer m_collisionLayerMask = CollisionLayer::Layer1;

		bool m_constructed = false;
		bool m_started = false;

		// Transform
		Transform m_transform;

		// Hierarchy

		std::weak_ptr<Node> m_parent;
		std::vector<std::shared_ptr<Node>> m_children;

		// Scene
		  
		friend class Scene;
		friend class SceneSerializer;

		/// @brief Weak reference to the Scene containing this Node.
		///
		/// The Scene owns the Node hierarchy, so the Node stores only a
		/// weak reference to avoid creating an ownership cycle.
		std::weak_ptr<Scene> m_scene{};

		/// @brief Sets the Scene that this Node belongs to.
		///
		/// The Scene reference is also propagated to all child Nodes.
		///
		/// @param p_scene Scene that owns this Node.
		void SetScene(std::shared_ptr<Scene> p_scene); // TODO: (SCENE) Make weak pointer

		// Components

		std::vector<std::shared_ptr<Component>> m_components{};

		// Bounds

		/// @brief Default local-space bounding box for this Node.
		///
		/// Used when no Component provides a bounds override.
		std::shared_ptr<NodeBounds> m_bounds{};

		/// @brief Indicates whether this Node participates in bounds checks.
		bool m_boundsEnabled = true;

		/// @brief Component currently providing the Node's bounds override.
		///
		/// Only one Component can provide a bounds override at a time.
		std::weak_ptr<Component> m_boundsOverride{};

		void ActiveChanged(bool p_active);
	};
}