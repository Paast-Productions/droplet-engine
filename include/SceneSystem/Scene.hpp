#pragma once

#include <memory>
#include <mutex>
#include <string>
#include <unordered_set>
#include <vector>

#include <resource/GuidUtils.hpp>

#include <Math/Bounds/Intersection.hpp>
#include <SceneSystem/Octree.hpp>
#include <SceneSystem/Physics/Physics.hpp>
#include <Common/RenderData.hpp>
#include <SceneSystem/SceneManager.hpp>

namespace Droplet::Scene
{
    class SerializationContext;
}



/// @brief Scene Object ID, used to locate a component attached to a node
struct SceneObjectID 
{
    std::uint64_t nodeID = 0;
    std::uint64_t componentID = 0;
};

/// @brief Struct to be used by components to reference nodes and components in the scene
/// SetTarget makes the reference that object
/// SetSerializedID used by the serializer to save the reference
/// GetTarget returns the target the reference is referencing
/// @tparam T the type of reference. Either "Component" or "Node"
template<typename T>
struct SceneReference 
{
    SceneObjectID serializedID = {};
    std::weak_ptr<T> resolvedObject;
    

    void SetTarget(const std::shared_ptr<T>& p_target)
    {
        resolvedObject = p_target;
        serializedID = {};
    } 
    
    std::shared_ptr<T> GetTarget() const
    {
        return resolvedObject.lock();
    }

    void ResolveReferences(Droplet::Scene::SerializationContext &p_context);

    void SetSerializedID(SceneObjectID p_id)
    {
        serializedID = p_id;
        resolvedObject.reset();
    }
};

namespace Droplet::Scene
{
    // forward declaration of Node to avoid circular dependency
    class Node;
    class CameraComponent;
    class SceneManager;
    class SceneSerializer;

	/// @brief Represents a Scene containing a Node hierarchy.
    ///
    /// A Scene owns any number of root Nodes that serve as the starting
    /// points of the Scene's Node hierarchies. Scenes can be loaded,
    /// unloaded, activated, and updated independently.
    ///
    /// Nodes maintain a weak reference to their containing Scene so
    /// that they can access Scene-level functionality without creating
    /// an ownership cycle.
    class Scene : public std::enable_shared_from_this<Scene>
    {
    public:

        /// @brief Constructs a Scene with the specified name.
        /// @param p_name Name of the Scene.
        explicit Scene(const std::string &p_name);

        ~Scene();      

        /// @brief Loads the Scene.
        ///
        /// Marks the Scene as loaded and assigns the Scene reference to
        /// all root Nodes. The Scene reference is propagated through
        /// each Node hierarchy.
        ///
        /// Loading a Scene does not activate it.
        ///
        /// @throws std::runtime_error if the Scene is already loaded.
        ///
        /// Derived Scenes can override this function to perform additional
        /// loading or initialization.
        void Load();

        /// @brief Unloads the Scene.
        ///
        /// Marks the Scene as unloaded and deactivates it.
        ///
        /// The root Nodes and their hierarchies remain owned by the Scene
        /// and can be loaded again later.
        ///
        /// @throws std::runtime_error if the Scene is not loaded.
        ///
        /// Derived Scenes can override this function to perform additional
        /// cleanup.
        void Unload();

        /// @brief Updates the Scene.
        ///
        /// Updates all root Node hierarchies when the Scene is both
        /// loaded and active.
        void Update();

        /// @brief Updates the Scene but late.
        void LateUpdate();
        
        /// @brief Updates the Scene in fixed time.
        void FixedUpdate();

		/// @brief Prepares the Scene for rendering.
        void PrepareRender();

		/// @brief Performs post-rendering operations for the Scene.
		void PostRender();

		[[nodiscard]] bool IsBeingDeserialized() const { return m_beingDeserialized; }

        /// @brief Creates a Node as a root Node of the Scene.
        ///
        /// If the Scene is already active, the Node is started immediately.
        ///
        /// @param p_name Name of the Node to create.
        ///
        /// @return A shared pointer to the created Node.
        std::shared_ptr<Node> AddNode(const std::string &p_name, bool p_skipActiveChange = false); // TODO: (SCENE) Make weak pointer

		/// @brief Sets whether a Node is a root Node of the Scene.
		/// @param p_node Node to set as a root Node.
		/// @param p_makeRoot true to set the Node as a root Node, false to remove it from the root Nodes.
		void SetRoot(const std::shared_ptr<Node> &p_node, bool p_makeRoot, bool p_skipActiveChange = false); // TODO: (SCENE) Make weak pointer

		/// @brief Moves a root Node to a position among the root Nodes of the Scene.
		/// @param p_node Root Node to move.
		/// @param p_index Position to move the Node to. Clamped to the end of the root list.
		/// @throws std::runtime_error if p_node is not a root Node of this Scene.
		void SetRootIndex(const std::shared_ptr<Node> &p_node, std::size_t p_index);

        /// @brief Removes a root Node from the Scene.
        ///
        /// The Node is removed from the Scene's root Node collection.
        ///
        /// Removing a root Node does not destroy it if other shared
        /// pointers to the Node exist.
        ///
        /// @param p_node Root Node to remove.
        ///
        /// @throws std::invalid_argument if p_node is nullptr.
        /// @throws std::runtime_error if the Node is not a root of this Scene.
        void RemoveRoot(const std::shared_ptr<Node> &p_node, bool p_skipActiveChange = false); // TODO: Make weak pointer

		/// @brief Notifies the Scene that a Node is being destructed.
		/// @param p_node The Node being destructed.
		void OnDestructNode(const Node *p_node);

        /// @brief Gets the root Nodes of the Scene.
        ///
        /// Root Nodes are Nodes that do not have a parent Node and serve as
        /// the starting points of the Scene's Node hierarchies. A Scene can
        /// contain any number of root Nodes.
        ///
        /// @return A constant reference to the Scene's root Nodes.
        const std::vector<std::shared_ptr<Node>> &GetRoots() const; // TODO: (SCENE) Make weak pointer

        /// @brief Gets the Scene's name.
        ///
        /// @return A constant reference to the Scene's name.
        const std::string &GetName() const;

        /// @brief Sets the Scene's name.
        void SetName(const std::string &p_name) { m_name = p_name; }

        /// @brief Checks whether the Scene is loaded.
        ///
        /// @return true if the Scene is loaded, otherwise false.
        bool IsLoaded() const;

        /// @brief Notifies the Scene that a resource it depends on has started loading.
        ///
        /// Tracking is per guid, so repeated loads of the same guid count once. Must be paired with
        /// EndResourceLoad(). Prefer LoadTrackedResource(), which handles the pairing. Thread safe.
        /// @param p_guid The guid of the resource.
        void BeginResourceLoad(GUID p_guid);

        /// @brief Notifies the Scene that a resource it depends on has finished loading or has failed. Thread safe.
        /// @param p_guid The guid of the resource.
        void EndResourceLoad(GUID p_guid);

        /// @brief Checks whether all resources the Scene depends on have finished loading.
        ///
        /// @return true if no tracked resource loads are pending, otherwise false.
        [[nodiscard]] bool AreResourcesLoaded() const;

        /// @brief Checks whether the Scene is active.
        ///
        /// An inactive Scene does not perform its normal update or
        /// rendering operations.
        ///
        /// @return true if the Scene is active, otherwise false.
        bool IsActive() const;

        /// @brief Sets whether the Scene is active.
        ///
        /// Activating a loaded Scene starts all root Nodes and their
        /// hierarchies. An active Scene is updated and rendered by the
        /// SceneManager.
        ///
        /// Deactivating a Scene prevents its Node hierarchies from being
        /// updated or rendered.
        ///
        /// @param p_active true to activate the Scene, false to deactivate it.
        ///
        /// @throws std::runtime_error if attempting to activate a Scene
        /// that has not been loaded.
        void SetActive(bool p_active);

    	[[nodiscard]] std::weak_ptr<Node> FindNodeById(std::uint64_t p_id) const;
        [[nodiscard]] std::weak_ptr<Node> FindNodeByName(const std::string &p_name) const;

    	/// @brief Initializes the octree
    	/// @param p_extents The extent length of the octree
    	void InitializeOctree(float p_extents);
    	
    	/// @brief Rebuilds the octree
    	void RebuildOctree();
    	
    	Octree &GetOctree();
    
		/// @brief Render octree
		/// @param p_renderOctants True to render octants
		/// @param p_renderNodes True to render nodes
    	void RenderOctree(const bool p_renderOctants, const bool p_renderNodes);
    	
        /// @brief Prints graphviz code for visualizing the octree top-down
        void PrintOctree();

        /// @brief Prints graphviz code for visualizing the octree as a tree
        void PrintOctreeTree();

        /// @brief Initialize the physics engine for this scene
        /// @param p_initializer Struct contaning values to initialize the physics engine
        void InitializePhysics(const Physics::Initializer p_initializer = Physics::Initializer());
        [[nodiscard]] std::weak_ptr<Physics> GetPhysics();

		/// @brief Finds the first Node instance intersecting with a ray
		/// @param p_ray The ray to check for intersections
		/// @param[out] p_hit Optional pointer to a RayHit struct to store hit information
		/// @param p_ignoreNodes Optional pointer to a vector of weak pointers to Nodes to ignore during the raycast
		/// @param p_maxLength Maximum hit distance from the ray origin. Hits beyond it are ignored and octants past it are skipped
		/// @return A weak pointer to the first Node instance intersecting with the ray, or an empty weak pointer if no intersection is found
		[[nodiscard]] std::weak_ptr<Node> RaycastNode(const Math::Ray &p_ray, Math::RayHit *p_hit = nullptr, std::vector<std::weak_ptr<Node>> *p_ignoreNodes = nullptr, CollisionLayer p_layerMask = CollisionLayer::All, float p_maxLength = std::numeric_limits<float>::infinity());

		/// @brief Finds all Node instances intersecting with a ray
		/// @param p_ray The ray to check for intersections
		/// @param p_maxLength Maximum hit distance from the ray origin. Hits beyond it are ignored and octants past it are skipped
		/// @return A vector of weak pointers to all Node instances intersecting with the ray
		[[nodiscard]] std::vector<std::weak_ptr<Node>> RaycastNodes(const Math::Ray &p_ray, CollisionLayer p_layerMask = CollisionLayer::All, float p_maxLength = std::numeric_limits<float>::infinity());

        /// @brief Finds all Node instances whose world-space bounds intersect a frustum
        /// @param p_frustum The frustum that must intersect the nodes
        /// @return A vector of all Node instances intersecting the frustum
        [[nodiscard]] std::vector<std::weak_ptr<Node>> GetNodesIntersectingFrustum(const Math::Frustum &p_frustum, CollisionLayer p_layerMask = CollisionLayer::All);

        /// @brief Finds all Node instances whose world-space bounds are fully contained within a frustum
        /// @param p_frustum The frustum that must fully contain the nodes
        /// @return A vector of all Node instances fully contained in the frustum
        [[nodiscard]] std::vector<std::weak_ptr<Node>> GetNodesFullyInFrustum(const Math::Frustum &p_frustum, CollisionLayer p_layerMask = CollisionLayer::All);
    	
    	/// @brief Finds all Node instances whose world-space bounds are fully contained within a shape
    	/// @param p_shape The shape that contain the nodes
    	/// @param[out] p_nodes The out vector containing nodes inside the shape
    	void GetNodesInShape(const Math::AABB &p_shape, std::vector<std::weak_ptr<Node>> &p_nodes, CollisionLayer p_layerMask = CollisionLayer::All); 
    	/// @copydoc GetNodesInShape()
    	void GetNodesInShape(const Math::OBB &p_shape, std::vector<std::weak_ptr<Node>> &p_nodes, CollisionLayer p_layerMask = CollisionLayer::All); 
    	/// @copydoc GetNodesInShape()
    	void GetNodesInShape(const Math::Sphere &p_shape, std::vector<std::weak_ptr<Node>> &p_nodes, CollisionLayer p_layerMask = CollisionLayer::All); 

        std::shared_ptr<Node> LoadNodeFromFile( const std::string &p_filepath, std::optional<glm::vec3> p_overridePosition = std::nullopt);

		/// @brief Queues a component to be rendered in the next render pass
		/// @param p_comp The component to be rendered
		void QueueRenderable(std::shared_ptr<Component> p_comp);

		/// @brief Queues a camera component to be used for rendering in the next render pass
		/// @param p_node The camera component to be used for rendering
		void QueueRenderer(std::shared_ptr<CameraComponent> p_node);

    	void QueueLight(const Common::LightData &p_light);
    	
		const std::vector<std::pair<std::shared_ptr<Node>, std::shared_ptr<Component>>> &GetRenderables() { return m_renderables; }

		void SetSceneManager(SceneManager *p_sceneManager) { m_sceneManager = p_sceneManager; }

		SceneManager *GetSceneManager() { return m_sceneManager; }
        template<typename T>
        std::shared_ptr<T> GetBehaviour() const
        {
            for (const auto &behaviour : m_sceneManager->GetBehaviours())
            {
                if (auto result = std::dynamic_pointer_cast<T>(behaviour))
                {
                    return result;
                }
            }

            return nullptr;
        }

        std::vector<std::shared_ptr<Behaviour>> GetBehaviours() { return m_sceneManager->GetBehaviours(); } // TODO: (SCENE) Make weak pointer

        std::weak_ptr<Behaviour> StartBehaviour(const std::string &p_behaviourTypeName) { return m_sceneManager->StartBehaviour(p_behaviourTypeName); }

        void ShutdownBehaviour(std::weak_ptr<Behaviour> p_behaviour) { m_sceneManager->ShutdownBehaviour(p_behaviour); }

		/// @brief Gets the camera stack for the scene.
		/// @return A vector of weak pointers to CameraComponent instances representing the camera stack for the scene.
        const std::vector<std::weak_ptr<CameraComponent>> GetCameraStack();
    	
    	const std::vector<Common::LightData> &GetLights() const;

		/// @brief Moves a root Node to a position after another root Node in the Scene's root Node collection.
		/// @param p_node The root Node to move.
		/// @param p_after The root Node after which p_node should be placed. If p_after is nullptr, p_node is moved to the front of the root Node collection.
		void MoveRootAfter(const std::shared_ptr<Node> &p_node, const std::shared_ptr<Node> &p_after);

    private:
		friend class SceneManager;
		friend class SceneSerializer;
    	
    	/// @brief Re-adds all nodes in the scene to the octree
    	/// @param p_node The node to add to octree
    	void RegisterNodeRecursive(const std::shared_ptr<Node> &p_node);

        std::string m_name;
        std::vector<std::shared_ptr<Node>> m_roots;

        Octree m_octree;
        std::shared_ptr<Physics> m_physics;

        std::vector<std::pair<std::shared_ptr<Node>, std::shared_ptr<Component>>> m_renderables;
        std::vector<std::shared_ptr<CameraComponent>> m_renderers;
    	std::vector<Common::LightData> m_lights;

        bool m_loaded = false;
        bool m_active = false;
		bool m_beingDeserialized = false;

        std::unordered_set<GUID> m_pendingResourceLoads;
        mutable std::mutex m_resourceLoadMutex;

		SceneManager *m_sceneManager = nullptr;
    };     
}