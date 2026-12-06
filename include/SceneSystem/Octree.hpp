#pragma once

#include <glm\fwd.hpp>
#include <cstdint>
#include <memory>
#include <vector>
#include <array>
#include <limits>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <Math/Bounds/AABB.hpp>
#include <Math/Bounds/Frustum.hpp>
#include <SceneSystem/Node.hpp>
#include <Resource/GuidUtils.hpp>

namespace Droplet::Scene
{
	class Octree
	{
	public:
		Octree() = default;
		/// @brief Constructs the octree using Initialize()
		/// @param p_center The center position of the octree root AABB
		/// @param p_extents The cubic radius of the octree root AABB
		Octree(glm::vec3 p_center, glm::vec3 p_extents);
		~Octree() = default;

		/// @brief Initializes the octree
		/// @param p_center The center position of the octree root AABB
		/// @param p_extents The cubic radius of the octree root AABB
		void Initialize(glm::vec3 p_center, glm::vec3 p_extents);

		/// @brief Updates the octree
		void Update();

		/// @brief Adds a Node element to the octree
		/// @param p_node The Node element to be added to the octree
		void AddNode(const std::weak_ptr<Node> &p_node);

		/// @brief Removes a Node element from the octree
		/// @param p_node The Node element to be removed
		void RemoveNode(const std::weak_ptr<Node> &p_node);
		/// @copydoc RemoveNode()
		void RemoveNode(const Node *p_node);

		/// @brief Gets all Node instances intersecting with a frustum
		/// @param p_frustum The frustum to check for intersections
		/// @param[out] p_outNodes The vector with Nodes to be rendered
		void GetNodesFromCulling(const Math::Frustum &p_frustum, std::vector<std::weak_ptr<Node>> &p_outNodes, CollisionLayer p_layerMask = CollisionLayer::All);

		/// @brief Gets all Node instances whose world-space bounds are fully contained within a frustum
		/// @note Nodes spanning several octants are only reported once
		/// @param p_frustum The frustum that must fully contain the nodes
		/// @param[out] p_outNodes The vector that nodes fully contained in the frustum are appended to
		void GetNodesFullyInFrustum(const Math::Frustum &p_frustum, std::vector<std::weak_ptr<Node>> &p_outNodes, CollisionLayer p_layerMask = CollisionLayer::All);

		/// @brief Finds the first Node instance intersecting with a ray
		/// @param p_ray The ray to check for intersections
		/// @param[out] p_hit Optional pointer to a RayHit struct to store hit information
		/// @param p_ignoreNodes Optional pointer to a vector of weak pointers to Nodes to ignore during the raycast
		/// @param p_maxLength Maximum hit distance from the ray origin, in the same units as RayHit::distance. Hits beyond it are ignored
		/// @return A weak pointer to the first Node instance intersecting with the ray, or an empty weak pointer if no intersection is found
		std::weak_ptr<Node> GetNodeFromRaycast(const Math::Ray &p_ray, Math::RayHit *p_hit = nullptr, std::vector<std::weak_ptr<Node>> *p_ignoreNodes = nullptr, CollisionLayer p_layerMask = CollisionLayer::All, float p_maxLength = std::numeric_limits<float>::infinity());

		/// @brief Finds all Node instances intersecting with a ray
		/// @param p_ray The ray to check for intersections
		/// @param p_maxLength Maximum hit distance from the ray origin, in the same units as RayHit::distance. Hits beyond it are ignored
		/// @return A vector of weak pointers to all Node instances intersecting with the ray
		std::vector<std::weak_ptr<Node>> GetNodesFromRaycast(const Math::Ray &p_ray, CollisionLayer p_layerMask = CollisionLayer::All, float p_maxLength = std::numeric_limits<float>::infinity());
		
		/// @brief Finds all Node instances intersecting with an AABB
		/// @param p_aabb The AABB to check for intersections
    	/// @param[out] p_nodes The out vector containing nodes inside the shape
		void GetNodesFromAABB(const Math::AABB &p_aabb, std::vector<std::weak_ptr<Node>> &p_nodes, CollisionLayer p_layerMask = CollisionLayer::All);
		
		/// @brief Finds all Node instances intersecting with an OBB
		/// @param p_obb The OBB to check for intersections
    	/// @param[out] p_nodes The out vector containing nodes inside the shape
		void GetNodesFromOBB(const Math::OBB &p_obb, std::vector<std::weak_ptr<Node>> &p_nodes, CollisionLayer p_layerMask = CollisionLayer::All);
		
		/// @brief Finds all Node instances intersecting with a sphere
		/// @param p_sphere The sphere to check for intersections
    	/// @param[out] p_nodes The out vector containing nodes inside the shape
		void GetNodesFromSphere(const Math::Sphere &p_sphere, std::vector<std::weak_ptr<Node>> &p_nodes, CollisionLayer p_layerMask = CollisionLayer::All);
		
		float GetExtentLength() const;
		
		/// @brief Get max nodes in an octant
		/// @return The max number of nodes in an octant
		std::uint8_t GetMaxNodes() const;
		
		/// @brief Get max depth in the octree
		/// @return The max depth of the octree
		std::uint8_t GetMaxDepth() const;
		
		/// @brief Set max nodes in an octant
		/// @param p_maxNodes Number of max nodes
		void SetMaxNodes(const std::uint8_t p_maxNodes);
		
		/// @brief Set max depth in the octree
		/// @param p_maxDepth Number of max depth
		void SetMaxDepth(const std::uint8_t p_maxDepth);
		
		/// @brief Generates graphviz code for visualizing the octree from top down (xz-projected)
		/// @note It is recommended to use nop/nop2 graphviz engine for this
		/// @return The string of graphviz code generated
		std::string ToGraphviz();

		/// @brief Generates graphviz code for visualizing the octree as a tree
		/// @note It is recommended to use dot graphviz engine for this
		/// @return The string of graphviz code generated
		std::string ToGraphvizTree();
		
		/// @brief Render the octree octants and nodes 
		/// @param p_renderOctants True to render octants
		/// @param p_renderNodes True to render nodes
		void Render(const bool p_renderOctants, const bool p_renderNodes);
		
		/// @brief Clear outs the octree so that the scene can rebuild it from scratch
		void Clear();

	private:
		struct TreeNode;

		/// @brief Helper function for updating Nodes in the octree by collecting dirty Nodes
		/// @param[out] p_dirtyNodes A vector of all dirty Nodes
		void CollectDirtyNodes(std::vector<std::weak_ptr<Node>> &p_dirtyNodes);
		
		/// @brief Helper function finding unique weak pointers in a vector.
		/// @param[in] p_inNodes The in vector containing all weak pointers of Node
		/// @param[out] p_outNodes The out vector containing only unique weak pointers of Node
		void FindUniqueNodes(const std::vector<std::weak_ptr<Node>> &p_inNodes, std::vector<std::weak_ptr<Node>> &p_outNodes);

		/// @brief Helper function for adding elements to the octree
		/// @param p_node The Node to be added to the octree
		/// @param p_treeNode The TreeNode where the Node element should be set
		/// @param p_placementBounds The fat bounds of the node
		void AddToTreeNode(const std::weak_ptr<Node> &p_node, const std::unique_ptr<TreeNode> &p_treeNode, const Math::AABB &p_placementBounds);

		/// @brief Helper function for removing elements from the octree
		/// @param p_node The Node to be removed
		/// @param p_placementBounds The fat bounds the Node was inserted with, used to skip non-intersecting children. nullptr searches the whole subtree.
		/// @param p_treeNode The TreeNode where to check for the Node element
		void RemoveFromTreeNode(const Node *p_node, const Math::AABB *p_placementBounds, const std::unique_ptr<TreeNode> &p_treeNode);

		/// @brief Subdivides octants into eights
		/// @param p_parentOctant The octant to be subdivided
		/// @param[out] p_childOctants The subdivided octants
		void SubdivideOctant(const Math::AABB &p_parentOctant, std::array<Math::AABB, 8> &p_childOctants);

		/// @brief Helper function for getting Node instances intersecting with frustum
		/// @param[out] p_nodes The vector that contains all Node instances intersecting the frustum
		/// @param p_frustum The frustum to check for intersections
		/// @param p_treeNode The TreeNode instance to be checked for intersection
		void CheckIntersection(std::vector<std::weak_ptr<Node>> &p_nodes, const Math::Frustum &p_frustum, 
			const std::unique_ptr<TreeNode> &p_treeNode, CollisionLayer p_layerMask);

		/// @brief Helper function for getting Node instances intersecting with a shape
		/// @param[out] p_nodes The Vector that contains all Node instances intersecting the shape
		/// @param p_shape The shape to check for intersections
		/// @param p_treeNode The TreeNode instance to be checked for intersection
		void CheckIntersecting(std::vector<std::weak_ptr<Node>> &p_nodes, const Math::AABB &p_shape, const std::unique_ptr<TreeNode> &p_treeNode, CollisionLayer p_layerMask);
		/// @copydoc CheckIntersecting()
		void CheckIntersecting(std::vector<std::weak_ptr<Node>> &p_nodes, const Math::OBB &p_shape, const std::unique_ptr<TreeNode> &p_treeNode, CollisionLayer p_layerMask);
		/// @copydoc CheckIntersecting()
		void CheckIntersecting(std::vector<std::weak_ptr<Node>> &p_nodes, const Math::Sphere &p_shape, const std::unique_ptr<TreeNode> &p_treeNode, CollisionLayer p_layerMask);
		
		/// @brief Helper function for collecting Node instances intersecting with a frustum
		/// @param[out] p_nodes The vector that contains all Node instances intersecting the frustum
		/// @param p_frustum The frustum to check for intersections
		/// @param p_treeNode The TreeNode instance to be checked for intersection
		/// @param p_octantContained True if an ancestor octant is already known to be fully inside the frustum, 
		/// which guarantees that this octant and all contained Nodes are too, so their octant intersection tests can be skipped
		void CollectIntersected(std::vector<std::weak_ptr<Node>> &p_nodes, const Math::Frustum &p_frustum,
			const std::unique_ptr<TreeNode> &p_treeNode, CollisionLayer p_layerMask, bool p_octantContained = false);

		/// @brief Helper function for collecting Node instances fully contained in a frustum
		/// @param[out] p_nodes The vector that contains all Node instances fully contained in the frustum
		/// @param p_frustum The frustum that must fully contain the nodes
		/// @param p_treeNode The TreeNode instance to be checked
		/// @param p_octantContained True if an ancestor octant is already known to be fully inside the frustum, which
		/// guarantees that this octant is too, so its octant intersection test can be skipped
		void CollectContained(std::vector<std::weak_ptr<Node>> &p_nodes, const Math::Frustum &p_frustum,
			const std::unique_ptr<TreeNode> &p_treeNode, CollisionLayer p_layerMask, bool p_octantContained = false);
		
		/// @brief Helper function for raycasting a single Node instance
		/// @param[out] p_node The weak pointer to the Node instance intersecting with the ray
		/// @param[out] p_hit The RayHit struct to store hit information
		/// @param p_ray The ray to check for intersections
		/// @param p_treeNode The TreeNode instance to be checked for intersection
		/// @param p_ignoreNodes Optional pointer to a vector of weak pointers to Nodes to ignore during the raycast
		/// @param p_maxLength Maximum hit distance from the ray origin. Octants and hits beyond it are skipped
		void RaycastNode(std::weak_ptr<Node> &p_node, Math::RayHit &p_hit, const Math::Ray &p_ray,
			const std::unique_ptr<TreeNode> &p_treeNode, CollisionLayer p_layerMask, std::vector<std::weak_ptr<Node>> *p_ignoreNodes = nullptr, float p_maxLength = std::numeric_limits<float>::infinity());

		/// @brief Helper function for raycasting all Node instances intersecting with a ray
		/// @param[out] p_nodes The vector that contains all Node instances intersecting the ray
		/// @param p_ray The ray to check for intersections
		/// @param p_treeNode The TreeNode instance to be checked for intersection
		/// @param p_maxLength Maximum hit distance from the ray origin. Octants and hits beyond it are skipped
		void RaycastNodes(std::vector<std::weak_ptr<Node>> &p_nodes, const Math::Ray &p_ray, 
			const std::unique_ptr<TreeNode> &p_treeNode, CollisionLayer p_layerMask, float p_maxLength = std::numeric_limits<float>::infinity());

		/// @brief Helper function for checking frustum culling
		/// @param[out] p_nodes The vector that contains all Node instances intersecting the frustum 
		/// @param p_treeNode The TreeNode instance to be checked for intersection
		void AddAllNodeElements(std::vector<std::weak_ptr<Node>> &p_nodes, const std::unique_ptr<TreeNode> &p_treeNode, CollisionLayer p_layerMask);
		
		/// @brief Recursive function trying to merge octants
		/// @param p_treeNode The TreeNode trying to merge
		void TryMerge(const std::unique_ptr<TreeNode> &p_treeNode);

		/// @brief Recursive helper function for generating graphviz code visualizing the octree from top down
		/// @param[in/out] p_data String of graphviz code
		/// @param p_treeNode The TreeNode to generate graphviz code for
		/// @param[in/out] p_nodeCounter A counter to name the graphviz elements
		void GenerateGraphvizLinks(std::string &p_data, std::unique_ptr<TreeNode> &p_treeNode, std::size_t &p_nodeCounter);

		/// @brief Recursive helper function for generating graphviz code visualizing the octree as a tree
		/// @param[in/out] p_data String of graphviz code
		/// @param p_treeNode The TreeNode to generate graphviz code for
		/// @param[in/out] p_nodeCounter A counter to name the graphviz elements
		/// @return The ID of the child node of the current p_treeNode
		std::size_t GenerateGraphvizLinksTree(std::string &p_data, const std::unique_ptr<TreeNode> &p_treeNode, std::size_t &p_nodeCounter);

		/// @brief Helper function for generating graphvis code of an AABB
		/// @param p_aabb The AABB to turn into graphviz code
		/// @param p_nodeName The name of the graphviz element
		/// @param p_label The label printed in the visualization for the graphviz element
		/// @param p_color The color of the graphviz element
		/// @return A string of graphviz code representing the AABB
		std::string BoundingBoxToGraphviz(const Math::AABB &p_aabb, const std::string &p_nodeName,
			const std::string &p_label, const std::string &p_color);
		
		/// @brief Helper function for rendering every octant and node
		/// @param p_treeNode The TreeNode to be rendered
		/// @param p_renderOctants True to render octants
		/// @param p_renderNodes True to render nodes
		void RenderOctant(const std::unique_ptr<TreeNode> &p_treeNode, const bool p_renderOctants, const bool p_renderNodes);

		std::uint8_t m_maxNodes = 32;
		std::uint8_t m_maxDepth = 6;
		std::uint8_t m_mergeThreshold = 16;
		float m_fatAabbMargin = 0.5f;

		struct TreeNode
		{
			Math::AABB octant;
			std::uint8_t level = 0;

			std::vector<std::weak_ptr<Node>> nodes;
			std::array<std::unique_ptr<TreeNode>, 8> children;
			bool isSubdivided = false;
		};
		
		struct FatBounds
		{
			Math::AABB fatBounds;
			bool hasUpdated = false;
			GUID meshGuid = C_INVALID_GUID;
		};

		std::unique_ptr<TreeNode> m_root;
		
		struct ContainedNode
		{
			std::weak_ptr<Node> node;
			const Node *raw = nullptr; // Kept so the set entry can be erased after the Node expires
		};

		std::vector<ContainedNode> m_containedNodes;
		std::unordered_set<const Node *> m_containedSet; // Mirrors m_containedNodes for O(1) containment checks
		std::unordered_map<Node *, FatBounds> m_placements; // Contains fat bounds
	};
}