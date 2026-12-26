#include "Octree.hpp"

#include <glm\fwd.hpp>
#include <algorithm>
#include <array>
#include <cstdint>
#include <memory>
#include <vector>
#include <string>
#include <unordered_set>
#include <Math/Bounds/Intersection.hpp>
#include <SceneSystem/Node.hpp>
#include <SceneSystem/Bounds/NodeBounds.hpp>
#include <tracy/public/tracy/Tracy.hpp>
#include <Graphics/Debug/DebugDraw.hpp>
#include <GameInput.hpp>
#include <SceneSystem/Components/Render/MeshComponent.hpp>

using namespace Droplet::Core;
using namespace Droplet::Math;
using namespace Droplet::Scene;

Octree::Octree(glm::vec3 p_center, glm::vec3 p_extents)
{
	Initialize(p_center, p_extents);
}

void Octree::Initialize(glm::vec3 p_center, glm::vec3 p_extents)
{
	ZoneScoped;

	m_root = std::make_unique<TreeNode>();
	m_root->octant = AABB(p_center, p_extents);
}

void Octree::Update()
{
	ZoneScoped;

	if (m_root == nullptr)
	{
		return;
	}

	// Collect dirty nodes into a temporary list first to avoid mutating 
	// the octree during traversal (prevents iterator invalidation crashes)
	std::vector<std::weak_ptr<Node>> dirtyNodes;
	CollectDirtyNodes(dirtyNodes);

	for (const std::weak_ptr<Node> &node : dirtyNodes)
	{
		auto nodePtr = node.lock();
		if (nodePtr == nullptr || nodePtr->GetBounds() == nullptr)
		{
			continue;
		}
			
		Math::OBB nodeBounds = nodePtr->GetBounds()->GetTransformedOBB(nodePtr->GetTransform().GetMatrix(Transform::Space::World));
			
		// If the actual world bounds remain inside the previously inserted fat AABB,
		// the tree's placements are still conservative and no reinsertion is needed.
		if (m_placements.contains(nodePtr.get()))
		{
			if (Intersects(m_placements[nodePtr.get()].fatBounds, nodeBounds) == IntersectType::Contains)
			{
				continue;
			}
		}

		const auto placement = m_placements.find(nodePtr.get());
		RemoveFromTreeNode(nodePtr.get(), placement != m_placements.end() ? &placement->second.fatBounds : nullptr, m_root);
		
		glm::vec3 corners[8];
		nodeBounds.GetCorners(corners);
		AABB fatBounds = AABB::FromPoints(corners, 8);

		fatBounds.extents += m_fatAabbMargin; // Add a margin to the fat AABB to reduce reinsertion frequency

		m_placements[nodePtr.get()].fatBounds = fatBounds;
		AddToTreeNode(node, m_root, fatBounds);
	}
}

void Octree::AddNode(const std::weak_ptr<Node> &p_node)
{
	ZoneScoped;

	if (p_node.expired())
	{
		return;
	}

	auto nodePtr = p_node.lock();
	if (m_containedSet.contains(nodePtr.get()))
	{
		return; // Node is already in the octree
	}

	Math::OBB nodeBounds = nodePtr->GetBounds()->GetTransformedOBB(nodePtr->GetTransform().GetMatrix(Transform::Space::World));

	glm::vec3 corners[8];
	nodeBounds.GetCorners(corners);
	AABB fatBounds = AABB::FromPoints(corners, 8);

	fatBounds.extents += m_fatAabbMargin; // Add a margin to the fat AABB to reduce reinsertion frequency
	
	m_containedNodes.push_back({ p_node, nodePtr.get() });
	m_containedSet.insert(nodePtr.get());
	m_placements[nodePtr.get()].fatBounds = fatBounds;
	AddToTreeNode(p_node, m_root, fatBounds);
}

void Octree::RemoveNode(const std::weak_ptr<Node> &p_node)
{
	RemoveNode(p_node.lock().get());
}
void Octree::RemoveNode(const Node *p_node)
{
	ZoneScoped;

	if (p_node == nullptr || !m_containedSet.contains(p_node))
	{
		return;
	}

	const auto placement = m_placements.find(const_cast<Node *>(p_node));
	RemoveFromTreeNode(p_node, placement != m_placements.end() ? &placement->second.fatBounds : nullptr, m_root);

	// Remove the node from the contained nodes list
	m_containedSet.erase(p_node);
	std::erase_if(m_containedNodes, [p_node](const ContainedNode &n) { return n.raw == p_node; });
}

void Octree::GetNodesFromCulling(const Frustum &p_frustum, std::vector<std::weak_ptr<Node>> &p_outNodes, CollisionLayer p_layerMask)
{
	ZoneScoped;

	std::vector<std::weak_ptr<Node>> found;
	CollectIntersected(found, p_frustum, m_root, p_layerMask);

	// A node may be stored in several octants, so only keep unique ones
	std::vector<std::weak_ptr<Node>> uniqueNodes;
	FindUniqueNodes(found, uniqueNodes);
	found = std::move(uniqueNodes);

	p_outNodes.insert(p_outNodes.end(), found.begin(), found.end());
}

void Octree::GetNodesFullyInFrustum(const Frustum &p_frustum, std::vector<std::weak_ptr<Node>> &p_outNodes, CollisionLayer p_layerMask)
{
	ZoneScoped;

	std::vector<std::weak_ptr<Node>> found;
	CollectContained(found, p_frustum, m_root, p_layerMask);

	// A node may be stored in several octants, so only keep unique ones
	std::vector<std::weak_ptr<Node>> uniqueNodes;
	FindUniqueNodes(found, uniqueNodes);
	found = std::move(uniqueNodes);

	p_outNodes.insert(p_outNodes.end(), found.begin(), found.end());
}

void Octree::CollectIntersected(std::vector<std::weak_ptr<Node>> &p_nodes, const Math::Frustum &p_frustum, 
	const std::unique_ptr<TreeNode> &p_treeNode, CollisionLayer p_layerMask, bool p_octantContained)
{
	ZoneScoped;

	if (p_treeNode == nullptr)
	{
		return;
	}

	// Child octants lie within their parent, so if the parent is fully inside the frustum, so are they and
	// the octant test can be skipped for the whole subtree.
	bool octantContained = p_octantContained;

	if (!octantContained)
	{
		const IntersectType octantIntersection = Intersects(p_frustum, p_treeNode->octant);

		if (octantIntersection == IntersectType::None)
		{
			return;
		}

		octantContained = octantIntersection == IntersectType::Contains;
	}

	for (const std::weak_ptr<Node> &node : p_treeNode->nodes)
	{
		auto nodePtr = node.lock();
		if (nodePtr == nullptr)
		{
			continue;
		}

		if (!LayerUtility::IsAnyLayerEnabled(p_layerMask, nodePtr->GetCollisionLayerMask()))
		{
			continue;
		}

		if (!nodePtr->IsActive())
		{
			continue;
		}

		if (octantContained)
		{
			p_nodes.push_back(node);
		}
		else
		{
			const NodeBounds *bounds = nodePtr->GetBounds();

			assert(bounds != nullptr && "Node bounds are null. This should never happen.");

			if (bounds->Intersect(p_frustum, nodePtr->GetTransform().GetMatrix(Transform::Space::World)) != IntersectType::None)
			{
				p_nodes.push_back(node);
			}
		}
	}

	if (p_treeNode->isSubdivided)
	{
		for (const std::unique_ptr<TreeNode> &child : p_treeNode->children)
		{
			CollectIntersected(p_nodes, p_frustum, child, p_layerMask, octantContained);
		}
	}
}

void Octree::CollectContained(std::vector<std::weak_ptr<Node>> &p_nodes, const Frustum &p_frustum,
	const std::unique_ptr<TreeNode> &p_treeNode, CollisionLayer p_layerMask, bool p_octantContained)
{
	ZoneScoped;

	if (p_treeNode == nullptr)
	{
		return;
	}

	// Child octants lie within their parent, so if the parent is fully inside the frustum, so are they and
	// the octant test can be skipped for the whole subtree.
	// Nodes stored in an octant may extend outside of it, so they are still tested individually, and
	// octants that are only touched must still be searched.
	bool octantContained = p_octantContained;

	if (!octantContained)
	{
		const IntersectType octantIntersection = Intersects(p_frustum, p_treeNode->octant);

		if (octantIntersection == IntersectType::None)
		{
			return;
		}

		octantContained = octantIntersection == IntersectType::Contains;
	}

	for (const std::weak_ptr<Node> &node : p_treeNode->nodes)
	{
		auto nodePtr = node.lock();
		if (nodePtr == nullptr)
		{
			continue;
		}

		if (!LayerUtility::IsAnyLayerEnabled(p_layerMask, nodePtr->GetCollisionLayerMask()))
		{
			continue;
		}

		if (!nodePtr->IsActive())
		{
			continue;
		}

		const NodeBounds *bounds = nodePtr->GetBounds();

		assert(bounds != nullptr && "Node bounds are null. This should never happen.");

		if (bounds->Intersect(p_frustum, nodePtr->GetTransform().GetMatrix(Transform::Space::World)) == IntersectType::Contains)
		{
			p_nodes.push_back(node);
		}
	}

	if (p_treeNode->isSubdivided)
	{
		for (const std::unique_ptr<TreeNode> &child : p_treeNode->children)
		{
			CollectContained(p_nodes, p_frustum, child, p_layerMask, octantContained);
		}
	}
}

// Octants containing the ray origin report distance 0. Raycast would return the exit point instead,
// which can exceed a max length and wrongly prune an octant that still holds nodes in range.
static RayHit RaycastOctant(const Ray &p_ray, const AABB &p_octant)
{
	if (Contains(p_octant, p_ray.pos))
	{
		return RayHit{
			.point = p_ray.pos,
			.normal = -p_ray.dir,
			.distance = 0.0f,
			.didHit = true
		};
	}

	return Raycast(p_ray, p_octant);
}

std::weak_ptr<Node> Octree::GetNodeFromRaycast(const Ray &p_ray, RayHit *p_hit, 
	std::vector<std::weak_ptr<Node>> *p_ignoreNodes, CollisionLayer p_layerMask, float p_maxLength)
{
	RayHit hit{};
	std::weak_ptr<Node> node{};

	RaycastNode(node, hit, p_ray, m_root, p_layerMask, p_ignoreNodes, p_maxLength);

	if (p_hit != nullptr)
	{
		*p_hit = hit;
	}

	return node;
}

std::vector<std::weak_ptr<Node>> Octree::GetNodesFromRaycast(const Ray &p_ray, CollisionLayer p_layerMask, float p_maxLength)
{
	std::vector<std::weak_ptr<Node>> nodes{};
	RaycastNodes(nodes, p_ray, m_root, p_layerMask, p_maxLength);
	return nodes;
}

void Octree::GetNodesFromAABB(const Math::AABB &p_aabb, std::vector<std::weak_ptr<Node>> &p_nodes, CollisionLayer p_layerMask)
{
	ZoneScoped;
		
	CheckIntersecting(p_nodes, p_aabb, m_root, p_layerMask);
		
	std::vector<std::weak_ptr<Node>> uniqueNodes;
	FindUniqueNodes(p_nodes, uniqueNodes);
	p_nodes = std::move(uniqueNodes);
}

void Octree::GetNodesFromOBB(const OBB &p_obb, std::vector<std::weak_ptr<Node>> &p_nodes, CollisionLayer p_layerMask)
{
	ZoneScoped;
		
	CheckIntersecting(p_nodes, p_obb, m_root, p_layerMask);
		
	std::vector<std::weak_ptr<Node>> uniqueNodes;
	FindUniqueNodes(p_nodes, uniqueNodes);
	p_nodes = std::move(uniqueNodes);
}

void Octree::GetNodesFromSphere(const Math::Sphere &p_sphere, std::vector<std::weak_ptr<Node>> &p_nodes, CollisionLayer p_layerMask)
{
	ZoneScoped;
		
	CheckIntersecting(p_nodes, p_sphere, m_root, p_layerMask);
		
	std::vector<std::weak_ptr<Node>> uniqueNodes;
	FindUniqueNodes(p_nodes, uniqueNodes);
	p_nodes = std::move(uniqueNodes);
}

float Octree::GetExtentLength() const
{
	return m_root->octant.extents.x;
}

std::uint8_t Octree::GetMaxNodes() const
{
	 return m_maxNodes;
}

std::uint8_t Octree::GetMaxDepth() const
{
	return m_maxDepth;
}

void Octree::SetMaxNodes(const std::uint8_t p_maxNodes)
{
	m_maxNodes = p_maxNodes;
	m_mergeThreshold = m_maxNodes / 2;
}

void Octree::SetMaxDepth(const std::uint8_t p_maxDepth)
{
	m_maxDepth = p_maxDepth;
}

void Octree::CheckIntersecting(std::vector<std::weak_ptr<Node>>& p_nodes, const Math::AABB& p_shape,
                               const std::unique_ptr<TreeNode>& p_treeNode, CollisionLayer p_layerMask)
{
	ZoneScoped;
		
	if (p_treeNode == nullptr)
	{
		return;
	}
		
	const IntersectType octantIntersection = Intersects(p_shape, p_treeNode->octant);
		
	if (octantIntersection == IntersectType::None)
	{
		return;
	}
		
	for (const std::weak_ptr<Node> &node : p_treeNode->nodes)
	{
		auto nodePtr = node.lock();
			
		if (!nodePtr)
		{
			continue;
		}

		if (!LayerUtility::IsAnyLayerEnabled(p_layerMask, nodePtr->GetCollisionLayerMask()))
		{
			continue;
		}

		if (!nodePtr->IsActive())
		{
			continue;
		}
			
		const NodeBounds *bounds = nodePtr->GetBounds();
			
		if (!bounds)
		{
			continue;
		}
			
		glm::mat4 worldMatrix = nodePtr->GetTransform().GetMatrix(Transform::Space::World);
			
		const IntersectType result = bounds->Intersect(p_shape, worldMatrix);
			
		if (result != IntersectType::None)
		{
			p_nodes.push_back(node);
		}
			
	}

	if (p_treeNode->isSubdivided)
	{
		for (const std::unique_ptr<TreeNode> &child : p_treeNode->children)
		{
			CheckIntersecting(p_nodes, p_shape, child, p_layerMask);
		}
	}
}

void Octree::CheckIntersecting(std::vector<std::weak_ptr<Node>> &p_nodes, const OBB &p_shape, 
	const std::unique_ptr<TreeNode> &p_treeNode, CollisionLayer p_layerMask)
{
	ZoneScoped;
		
	if (p_treeNode == nullptr)
	{
		return;
	}
		
	const IntersectType octantIntersection = Intersects(p_shape, p_treeNode->octant);
		
	if (octantIntersection == IntersectType::None)
	{
		return;
	}
		
	for (const std::weak_ptr<Node> &node : p_treeNode->nodes)
	{
		auto nodePtr = node.lock();
			
		if (!nodePtr)
		{
			continue;
		}

		if (!LayerUtility::IsAnyLayerEnabled(p_layerMask, nodePtr->GetCollisionLayerMask()))
		{
			continue;
		}

		if (!nodePtr->IsActive())
		{
			continue;
		}
			
		const NodeBounds *bounds = nodePtr->GetBounds();
			
		if (!bounds)
		{
			continue;
		}
			
		glm::mat4 worldMatrix = nodePtr->GetTransform().GetMatrix(Transform::Space::World);
			
		const IntersectType result = bounds->Intersect(p_shape, worldMatrix);
			
		if (result != IntersectType::None)
		{
			p_nodes.push_back(node);
		}
			
	}

	if (p_treeNode->isSubdivided)
	{
		for (const std::unique_ptr<TreeNode> &child : p_treeNode->children)
		{
			CheckIntersecting(p_nodes, p_shape, child, p_layerMask);
		}
	}
}

void Octree::CheckIntersecting(std::vector<std::weak_ptr<Node>>& p_nodes, const Math::Sphere& p_shape,
	const std::unique_ptr<TreeNode>& p_treeNode, CollisionLayer p_layerMask)
{
	ZoneScoped;
		
	if (p_treeNode == nullptr)
	{
		return;
	}
		
	const IntersectType octantIntersection = Intersects(p_shape, p_treeNode->octant);
		
	if (octantIntersection == IntersectType::None)
	{
		return;
	}
		
	for (const std::weak_ptr<Node> &node : p_treeNode->nodes)
	{
		auto nodePtr = node.lock();
			
		if (!nodePtr)
		{
			continue;
		}

		if (!LayerUtility::IsAnyLayerEnabled(p_layerMask, nodePtr->GetCollisionLayerMask()))
		{
			continue;
		}

		if (!nodePtr->IsActive())
		{
			continue;
		}
			
		const NodeBounds *bounds = nodePtr->GetBounds();
			
		if (!bounds)
		{
			continue;
		}
			
		glm::mat4 worldMatrix = nodePtr->GetTransform().GetMatrix(Transform::Space::World);
			
		const IntersectType result = bounds->Intersect(p_shape, worldMatrix);
			
		if (result != IntersectType::None)
		{
			p_nodes.push_back(node);
		}
			
	}

	if (p_treeNode->isSubdivided)
	{
		for (const std::unique_ptr<TreeNode> &child : p_treeNode->children)
		{
			CheckIntersecting(p_nodes, p_shape, child, p_layerMask);
		}
	}
}

std::string Octree::ToGraphviz()
{
	ZoneScoped;

	std::string toReturn = "digraph D{\n";

	size_t counter = 0;
	GenerateGraphvizLinks(toReturn, m_root, counter);

	return toReturn + "}\n";
}

std::string Octree::ToGraphvizTree()
{
	ZoneScoped;

	std::string toReturn = "digraph D{\n";

	size_t counter = 0;
	toReturn += std::to_string(counter) + "[label = \"Root\"]\n";
	GenerateGraphvizLinksTree(toReturn, m_root, counter);

	return toReturn + "}\n";
}
	
void Octree::Render(const bool p_renderOctants, const bool p_renderNodes)
{
	if (!p_renderOctants && !p_renderNodes)
	{
		return;
	}
	
	RenderOctant(m_root, p_renderOctants, p_renderNodes);
}

void Octree::Clear()
{
	m_placements.clear();
	
	if (!m_root)
	{
		return;
	}
	
	const AABB rootBounds = m_root->octant;
	
	m_root = std::make_unique<TreeNode>(rootBounds);
	m_root->level = 0;
}

void Octree::CollectDirtyNodes(std::vector<std::weak_ptr<Node>> &p_dirtyNodes)
{
	ZoneScoped;

	p_dirtyNodes.clear();
	p_dirtyNodes.reserve(m_containedNodes.size());

	std::erase_if(m_containedNodes, [this](const ContainedNode &n)
		{
			if (!n.node.expired())
			{
				return false;
			}

			m_containedSet.erase(n.raw);
			return true;
		});

	for (const ContainedNode &entry : m_containedNodes)
	{
		auto nodePtr = entry.node.lock();
		if (nodePtr == nullptr)
		{
			continue;
		}

		Transform &t = nodePtr->GetTransform();

		if (t.HasBeenChanged() || t.HasPhysicsChanged())
		{
			p_dirtyNodes.push_back(entry.node);
			t.ResetPhysicsDirty();
			continue;
		}

		std::shared_ptr<MeshComponent> meshComp = nodePtr->GetComponent<MeshComponent>();

		if (meshComp != nullptr && !m_placements[nodePtr.get()].hasUpdated && meshComp->GetMeshResource().IsReady())
		{
			p_dirtyNodes.push_back(entry.node);
			m_placements[nodePtr.get()].hasUpdated = true;
			m_placements[nodePtr.get()].meshGuid = meshComp->GetMeshResource().GetGUID();
			continue;
		}
	}
}

void Octree::FindUniqueNodes(const std::vector<std::weak_ptr<Node>> &p_inNodes, std::vector<std::weak_ptr<Node>> &p_outNodes)
{
	// Hash set of Nodes already present in the output, so each input is checked in O(1) while keeping first-occurrence order.
	std::unordered_set<const Node *> seen;
	seen.reserve(p_inNodes.size() + p_outNodes.size());

	for (const std::weak_ptr<Node> &existing : p_outNodes)
	{
		if (auto existingPtr = existing.lock())
		{
			seen.insert(existingPtr.get());
		}
	}

	for (const std::weak_ptr<Node> &node : p_inNodes)
	{
		auto nodePtr = node.lock();
		if (nodePtr == nullptr)
		{
			continue;
		}

		if (seen.insert(nodePtr.get()).second)
		{
			p_outNodes.push_back(node);
		}
	}
}

void Octree::AddToTreeNode(const std::weak_ptr<Node> &p_node, const std::unique_ptr<TreeNode> &p_treeNode, const AABB &p_placementBounds)
{
	ZoneScoped;

	// Early outs
	auto nodePtr = p_node.lock();
	if (nodePtr == nullptr)
	{
		return;
	}

	if (!nodePtr->IsActive())
	{
		return;
	}

	if (p_treeNode == nullptr)
	{
		return;
	}

	if (p_treeNode->level > m_maxDepth)
	{
		return;
	}

	const IntersectType intersection = nodePtr->GetBounds()->Intersect(
		p_treeNode->octant, 
		nodePtr->GetTransform().GetMatrix(Transform::Space::World)
	);
	if (intersection == IntersectType::None)
	{
		return;
	}

	// If already subdivided, pass directly to matching child octants
	if (p_treeNode->isSubdivided)
	{
		for (std::unique_ptr<TreeNode> &child : p_treeNode->children)
		{
			if (child == nullptr)
			{
				continue;
			}
				
			if (Intersects(p_placementBounds, child->octant) != IntersectType::None)
			{
				AddToTreeNode(p_node, child, p_placementBounds);
			}
		}
		return;
	}

	// Otherwise, store the node in this leaf
	p_treeNode->nodes.push_back(p_node);

	// Subdivide if capacity is exceeded and max depth is not reached
	if (p_treeNode->nodes.size() > m_maxNodes && p_treeNode->level < m_maxDepth)
	{
		std::array<AABB, 8> octants;
		SubdivideOctant(p_treeNode->octant, octants);

		for (std::uint8_t i = 0; i < 8; i++)
		{
			p_treeNode->children[i] = std::make_unique<TreeNode>();
			p_treeNode->children[i]->octant = octants[i];
			p_treeNode->children[i]->level = p_treeNode->level + 1;
		}

		p_treeNode->isSubdivided = true;

		// Re-distribute every stored node using its own cached placement bounds
		const std::vector<std::weak_ptr<Node>> existingNodes = p_treeNode->nodes;
		p_treeNode->nodes.clear();
			
		for (const std::weak_ptr<Node> &node : existingNodes)
		{
			auto existingNodePtr = node.lock();
			if (existingNodePtr == nullptr)
			{
				continue;
			}
				
			auto placement = m_placements.find(existingNodePtr.get());
			const AABB nodePlacement = placement != m_placements.end() ? placement->second.fatBounds : 
				AABB::Transform(existingNodePtr->GetBounds()->GetAABB(), existingNodePtr->GetTransform().GetMatrix(Transform::Space::World));
				
			for (std::unique_ptr<TreeNode> &child : p_treeNode->children)
			{
				if (child == nullptr)
				{
					continue;
				}
					
				if (Intersects(nodePlacement, child->octant) != IntersectType::None)
				{
					AddToTreeNode(node, child, nodePlacement);
				}
			}
		}
	}
}

void Octree::RemoveFromTreeNode(const Node *p_node, const Math::AABB *p_placementBounds, const std::unique_ptr<TreeNode> &p_treeNode)
{
	ZoneScoped;

	if (p_node == nullptr || p_treeNode == nullptr)
	{
		return;
	}

	// AddToTreeNode only routes a node into children that intersect its fat placement, and that placement
	// is overwritten only after removal, so children it doesn't touch can be skipped
	const auto placementIt = m_placements.find(const_cast<Node *>(p_node));
	const AABB *placement = placementIt != m_placements.end() ? &placementIt->second.fatBounds : nullptr;

	// Recursive lambda; one Tracy zone per removal instead of one per octant
	const auto removeRecursive = [&](const auto &self, const std::unique_ptr<TreeNode> &treeNode) {
		std::erase_if(treeNode->nodes, [p_node](const std::weak_ptr<Node> &node) {
			// Also drops expired entries, which would otherwise linger until the next merge
			const auto locked = node.lock();
			return locked == nullptr || locked.get() == p_node;
		});

		if (!treeNode->isSubdivided)
		{
			return;
		}

		for (const std::unique_ptr<TreeNode> &child : treeNode->children)
		{
			if (child == nullptr)
			{
				continue;
			}

			if (placement != nullptr && Intersects(*placement, child->octant) == IntersectType::None)
			{
				continue;
			}

			self(self, child);
		}

		TryMerge(treeNode);
	};

	removeRecursive(removeRecursive, p_treeNode);
}

void Octree::SubdivideOctant(const AABB &p_parentOctant, std::array<AABB, 8> &p_childOctants)
{
	ZoneScoped;

	glm::vec3 c = p_parentOctant.center;
	glm::vec3 h = p_parentOctant.extents / glm::vec3(2.0f);

	p_childOctants[0] = AABB(glm::vec3(c.x + h.x, c.y + h.y, c.z + h.z), h); // +x +y +z
	p_childOctants[1] = AABB(glm::vec3(c.x - h.x, c.y + h.y, c.z + h.z), h); // -x +y +z
	p_childOctants[2] = AABB(glm::vec3(c.x + h.x, c.y - h.y, c.z + h.z), h); // +x -y +z 
	p_childOctants[3] = AABB(glm::vec3(c.x - h.x, c.y - h.y, c.z + h.z), h); // -x -y +z 
	p_childOctants[4] = AABB(glm::vec3(c.x + h.x, c.y + h.y, c.z - h.z), h); // +x +y -z 
	p_childOctants[5] = AABB(glm::vec3(c.x - h.x, c.y + h.y, c.z - h.z), h); // -x +y -z 
	p_childOctants[6] = AABB(glm::vec3(c.x + h.x, c.y - h.y, c.z - h.z), h); // +x -y -z 
	p_childOctants[7] = AABB(glm::vec3(c.x - h.x, c.y - h.y, c.z - h.z), h); // -x -y -z 
}

void Octree::CheckIntersection(std::vector<std::weak_ptr<Node>> &p_nodes, const Frustum &p_frustum, 
	const std::unique_ptr<TreeNode> &p_treeNode, CollisionLayer p_layerMask)
{
	ZoneScoped;

	if (p_treeNode == nullptr)
	{
		return;
	}

	switch (Intersects(p_frustum, p_treeNode->octant))
	{
	case IntersectType::None:
		return;
	case IntersectType::Intersects:
		// Check individual nodes stored in this leaf
		for (const std::weak_ptr<Node> &node : p_treeNode->nodes)
		{
			auto nodePtr = node.lock();
			if (nodePtr == nullptr)
			{
				continue;
			}

			if (!LayerUtility::IsAnyLayerEnabled(p_layerMask, nodePtr->GetCollisionLayerMask()))
			{
				continue;
			}

			if (!nodePtr->IsActive())
			{
				continue;
			}

			if (nodePtr->GetBounds()->Intersect(p_frustum, nodePtr->GetTransform().GetMatrix(Transform::Space::World)) != IntersectType::None)
			{
				p_nodes.push_back(node);
			}
		}

		// Recurse into child octants
		if (p_treeNode->isSubdivided)
		{
			for (const std::unique_ptr<TreeNode> &child : p_treeNode->children)
			{
				if (child != nullptr)
				{
					CheckIntersection(p_nodes, p_frustum, child, p_layerMask);
				}
			}
		}
		break;
	case IntersectType::Contains:
		AddAllNodeElements(p_nodes, p_treeNode, p_layerMask);
		break;
	}
}

void Octree::RaycastNode(std::weak_ptr<Node> &p_node, Math::RayHit &p_hit, const Math::Ray &p_ray, 
	const std::unique_ptr<TreeNode> &p_treeNode, CollisionLayer p_layerMask, std::vector<std::weak_ptr<Node>> *p_ignoreNodes, float p_maxLength)
{
	if (p_treeNode == nullptr)
	{
		return;
	}

	if (p_treeNode->isSubdivided)
	{
		// Recurse into child octants

		std::vector<std::pair<RayHit, const std::unique_ptr<TreeNode> *>> octantHits{};
		octantHits.reserve(8);

		for (const std::unique_ptr<TreeNode> &child : p_treeNode->children)
		{
			if (child == nullptr)
			{
				continue;
			}

			RayHit octantHit = RaycastOctant(p_ray, child->octant);
			if (!octantHit.didHit || octantHit.distance > p_maxLength)
			{
				continue;
			}

			octantHits.emplace_back(octantHit, &child);
		}

		// Sort the octant hits by distance to ensure we check the closest octants first
		std::sort(octantHits.begin(), octantHits.end(),
			[](const auto &a, const auto &b) {
				return a.first.distance < b.first.distance;
			});

		for (const auto &[octantHit, child] : octantHits)
		{
			// Octants are sorted by entry distance, so once one starts past the closest hit or max length, the rest do too
			if (octantHit.distance > std::min(p_maxLength, p_hit.distance))
			{
				break;
			}

			RaycastNode(p_node, p_hit, p_ray, *child, p_layerMask, p_ignoreNodes, p_maxLength);
		}

		return;
	}

	// Check individual nodes stored in this leaf
	for (const std::weak_ptr<Node> &node : p_treeNode->nodes)
	{
		auto nodePtr = node.lock();
		if (nodePtr == nullptr)
		{
			continue;
		}

		if (!LayerUtility::IsAnyLayerEnabled(p_layerMask, nodePtr->GetCollisionLayerMask()))
		{
			continue;
		}

		if (!nodePtr->IsActive())
		{
			continue;
		}

		if (p_ignoreNodes)
		{
			// Check if the node is in the ignore list
			auto it = std::find_if(p_ignoreNodes->begin(), p_ignoreNodes->end(),
				[&nodePtr](const std::weak_ptr<Node> &weakNode) {
					return !weakNode.expired() && weakNode.lock() == nodePtr;
				});

			if (it != p_ignoreNodes->end())
			{
				continue; // Skip this node as it's in the ignore list
			}
		}

		RayHit nodeHit = nodePtr->GetBounds()->Raycast(p_ray, nodePtr->GetTransform().GetMatrix(Transform::Space::World));

		if (!nodeHit.didHit || nodeHit.distance > p_maxLength)
		{
			continue;
		}

		if (nodeHit.distance < p_hit.distance)
		{
			p_hit = nodeHit;
			p_node = node;
		}
	}
}

void Octree::RaycastNodes(std::vector<std::weak_ptr<Node>> &p_nodes, const Math::Ray &p_ray, 
	const std::unique_ptr<TreeNode> &p_treeNode, CollisionLayer p_layerMask, float p_maxLength)
{
	if (p_treeNode == nullptr)
	{
		return;
	}

	RayHit octantHit = RaycastOctant(p_ray, p_treeNode->octant);
	if (!octantHit.didHit || octantHit.distance > p_maxLength)
	{
		return;
	}

	if (p_treeNode->isSubdivided)
	{
		// Recurse into child octants

		for (const std::unique_ptr<TreeNode> &child : p_treeNode->children)
		{
			if (child == nullptr)
			{
				continue;
			}

			RaycastNodes(p_nodes, p_ray, child, p_layerMask, p_maxLength);
		}

		return;
	}

	// Check individual nodes stored in this leaf
	for (const std::weak_ptr<Node> &node : p_treeNode->nodes)
	{
		auto nodePtr = node.lock();
		if (nodePtr == nullptr)
		{
			continue;
		}

		if (!LayerUtility::IsAnyLayerEnabled(p_layerMask, nodePtr->GetCollisionLayerMask()))
		{
			continue;
		}

		if (!nodePtr->IsActive())
		{
			continue;
		}

		RayHit nodeHit = nodePtr->GetBounds()->Raycast(p_ray, nodePtr->GetTransform().GetMatrix(Transform::Space::World));

		if (!nodeHit.didHit || nodeHit.distance > p_maxLength)
		{
			continue;
		}

		p_nodes.push_back(node);
	}
}

void Octree::AddAllNodeElements(std::vector<std::weak_ptr<Node>> &p_nodes, 
	const std::unique_ptr<TreeNode> &p_treeNode, CollisionLayer p_layerMask)
{
	ZoneScoped;

	if (p_treeNode == nullptr)
	{
		return;
	}

	for (const std::weak_ptr<Node> &node : p_treeNode->nodes)
	{
		auto nodePtr = node.lock();
		if (nodePtr == nullptr)
		{
			continue;
		}

		if (!LayerUtility::IsAnyLayerEnabled(p_layerMask, nodePtr->GetCollisionLayerMask()))
		{
			continue;
		}

		if (!nodePtr->IsActive())
		{
			continue;
		}

		p_nodes.push_back(node);
	}

	if (p_treeNode->isSubdivided)
	{
		for (const std::unique_ptr<TreeNode> &child : p_treeNode->children)
		{
			if (child != nullptr)
			{
				AddAllNodeElements(p_nodes, child, p_layerMask);
			}
		}
	}
}

void Octree::TryMerge(const std::unique_ptr<TreeNode> &p_treeNode)
{
	ZoneScoped;
		
	if (!p_treeNode->isSubdivided)
	{
		return;
	}
		
	std::vector<std::weak_ptr<Node>> uniqueNodes;
	std::unordered_set<Node *> seenNodes;
		
	// We only need to know whether the count exceeds the merge threshold
	bool exceedsThreshold = false;
		
	const auto collectNodes = [&](const auto &self, const std::unique_ptr<TreeNode> &treeNode) -> void
	{
		if (exceedsThreshold)
		{
			return;
		}

		for (const std::weak_ptr<Node> &node : treeNode->nodes)
		{
			auto nodePtr = node.lock();
			if (nodePtr == nullptr)
			{
				continue;
			}

			if (seenNodes.insert(nodePtr.get()).second)
			{
				uniqueNodes.push_back(node);

				if (uniqueNodes.size() > m_mergeThreshold)
				{
					exceedsThreshold = true;
					return;
				}
			}
		}

		if (treeNode->isSubdivided)
		{
			for (const std::unique_ptr<TreeNode> &child : treeNode->children)
			{
				if (child != nullptr)
				{
					self(self, child);

					if (exceedsThreshold)
					{
						return;
					}
				}
			}
		}
	};

	for (const std::unique_ptr<TreeNode> &child : p_treeNode->children)
	{
		if (child != nullptr)
		{
			collectNodes(collectNodes, child);

			if (exceedsThreshold)
			{
				return;
			}
		}
	}
		
	// Too many unique nodes remain, keep the subdivision
	if (uniqueNodes.size() > m_mergeThreshold)
	{
		return;
	}

	// Collapse all children into this parent
	p_treeNode->nodes = std::move(uniqueNodes);

	for (std::unique_ptr<TreeNode> &child : p_treeNode->children)
	{
		child.reset();
	}

	p_treeNode->isSubdivided = false;
}

void Octree::GenerateGraphvizLinks(std::string &p_data, std::unique_ptr<TreeNode> &p_treeNode, std::size_t &p_nodeCounter)
{
	if (p_treeNode == nullptr)
	{
		return;
	}

	std::string octantName = "Octant" + std::to_string(p_nodeCounter++);
	p_data += BoundingBoxToGraphviz(p_treeNode->octant, octantName, "", "black");

	if (!p_treeNode->nodes.empty())
	{
		for (std::weak_ptr<Node> &node : p_treeNode->nodes)
		{
			std::string nodeName = "Node" + std::to_string(p_nodeCounter++);

			auto nodePtr = node.lock();
			p_data += BoundingBoxToGraphviz(
				AABB::Transform(
					nodePtr->GetBounds()->GetAABB(), 
					nodePtr->GetTransform().GetMatrix(Transform::Space::World)
				),
				nodeName, 
				nodePtr->GetName(), 
				"blue"
			);
		}
	}

	if (p_treeNode->children[0] != nullptr || p_treeNode->nodes.empty())
	{
		for (std::unique_ptr<TreeNode> &child : p_treeNode->children)
		{
			GenerateGraphvizLinks(p_data, child, p_nodeCounter);
		}
	}
}

std::size_t Octree::GenerateGraphvizLinksTree(std::string &p_data, const std::unique_ptr<TreeNode> &p_treeNode, std::size_t &p_nodeCounter)
{
	std::size_t myID = p_nodeCounter + 1;

	if (p_treeNode == nullptr)
	{
		return myID;
	}

	for (std::weak_ptr<Node> &node : p_treeNode->nodes)
	{
		auto nodePtr = node.lock();
		p_data += std::to_string(myID) + "[label = \"" + nodePtr->GetName() + "\"]\n";
		p_data += std::to_string(p_nodeCounter) + " -> " + std::to_string(myID) + "\n";
		myID++;
	}
	p_nodeCounter += p_treeNode->nodes.size();

	if (p_treeNode->children[0] != nullptr)
	{
		for (std::unique_ptr<TreeNode> &child : p_treeNode->children)
		{
			std::string childID = std::to_string(GenerateGraphvizLinksTree(p_data, child, ++p_nodeCounter));
			p_data += std::to_string(myID) + " -> " + childID + '\n';
		}
	}

	return myID;
}

std::string Octree::BoundingBoxToGraphviz(const Droplet::Math::AABB &p_aabb, const std::string &p_nodeName, 
	const std::string &p_label, const std::string &p_color)
{
	float scale = 1.0f / 10.0f;
	float width = p_aabb.extents.x * 2 * scale;
	float height = p_aabb.extents.z * 2 * scale;
	float centerX = p_aabb.center.x * scale;
	float centerY = p_aabb.center.z * scale;

	// Points per inch. Graphviz uses inches for node width and height attributes, 
	// but points (72 points per inch) for layout pos coordinates.
	const std::uint32_t ppi = 72; 
	std::string toReturn = p_nodeName + " [label=\"" + p_label + "\", color=\"" + p_color + "\", fixedsize=true, shape=box, width="
		+ std::to_string(width) + ", height=" + std::to_string(height) +
		", pos=\"" + std::to_string(centerX * ppi) + ',' + std::to_string(centerY * ppi) + "!\"]\n";

	return toReturn;
}
	
void Octree::RenderOctant(const std::unique_ptr<TreeNode>& p_treeNode, const bool p_renderOctants, const bool p_renderNodes)
{
	if (p_treeNode == nullptr)
	{
		return;
	}
		
	if (p_renderOctants)
	{
		Graphics::Debug::DebugDraw::DrawBox(p_treeNode->octant, glm::vec4(1.0f, 0.0f, 0.0f, 1.0f), true, true);
	}
		
	if (p_renderNodes)
	{
		for (const std::weak_ptr<Node> &node : p_treeNode->nodes)
		{
			auto nodePtr = node.lock();
			if (nodePtr != nullptr)
			{
				OBB obb = nodePtr->GetBounds()->GetTransformedOBB(nodePtr->GetTransform().GetMatrix(Transform::Space::World));
				Graphics::Debug::DebugDraw::DrawBox(obb, glm::vec4(0.0f, 1.0f, 0.0f, 1.0f), true, true);
				
				if (m_placements.contains(nodePtr.get()))
				{
					Graphics::Debug::DebugDraw::DrawBox(m_placements[nodePtr.get()].fatBounds, glm::vec4(0.0f, 0.0f, 1.0f, 1.0f), true, true);
				}
			}
		}
	}
		
	for (const std::unique_ptr<TreeNode> &treeNode : p_treeNode->children)
	{
		RenderOctant(treeNode, p_renderOctants, p_renderNodes);
	}
}

