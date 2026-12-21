#include "Scene.hpp"
#include <Node.hpp>
#include <SceneSerializer.hpp>
#include <IoManager.hpp>

#include <utility>
#include <stdexcept>
#include <algorithm>
#include <string_view>
#include <tracy/public/tracy/Tracy.hpp>
#include <iostream>
#include <EngineFlags.hpp>
#include <Time.hpp>
#include <SceneSystem/Components/PhysicsComponent.hpp>
#include <SceneSystem/Components/Render/CameraComponent.hpp>

using namespace Droplet::Scene;

Scene::Scene(const std::string &p_name)
    : m_name((p_name))
{
    ZoneScoped;
    ZoneText(m_name.c_str(), m_name.size());

}

Scene::~Scene()
{
    SetActive(false);
    
    for (std::shared_ptr<Node> &node : m_roots)
    {
        if (node == nullptr)
        {
            continue;
        }
        std::vector<std::shared_ptr<PhysicsComponent>> comps = node->GetComponents<PhysicsComponent>();
        for (std::shared_ptr<PhysicsComponent> comp : comps)
        {
            node->RemoveComponent(comp.get());
        }
    }
}

void Scene::Load()
{
    ZoneScoped;
    ZoneText(m_name.c_str(), m_name.size());

    if (m_loaded)
    {
        //throw std::runtime_error("Cannot load Scene '" + m_name + "': Scene is already loaded.");
        return;
    }

    m_octree.Initialize(glm::vec3(0.0f), glm::vec3(100.0f));

    m_loaded = true;
}

void Scene::Unload()
{
    ZoneScoped;
    ZoneText(m_name.c_str(), m_name.size());

    if (!m_loaded)
    {
        //throw std::runtime_error("Cannot unload Scene '" + m_name + "': Scene is not loaded.");
        return;
    }

    m_active = false;
    m_loaded = false;
}

void Scene::BeginResourceLoad(GUID p_guid)
{
    if (p_guid == C_INVALID_GUID)
        return;

    std::scoped_lock lock(m_resourceLoadMutex);
    m_pendingResourceLoads.insert(p_guid);
}

void Scene::EndResourceLoad(GUID p_guid)
{
    if (p_guid == C_INVALID_GUID)
        return;

    std::scoped_lock lock(m_resourceLoadMutex);
	if (m_pendingResourceLoads.find(p_guid) == m_pendingResourceLoads.end())
        return;

    m_pendingResourceLoads.erase(p_guid);
}

bool Scene::AreResourcesLoaded() const
{
    std::scoped_lock lock(m_resourceLoadMutex);
    return m_pendingResourceLoads.empty();
}

void Scene::Update()
{
    if (!m_loaded || !m_active)
    {
        return;
    }

    ZoneScoped;
    ZoneText(m_name.c_str(), m_name.size());

    if (!EngineFlagsOwner::IsUpdateFlagSet(UpdateFlags::SkipNodeLogic))
    {
    	auto rootsCopy = m_roots;
        for (const auto &root : rootsCopy)
        {
            if (root == nullptr || !this->IsActive())
            {
                continue;
            }
            root->Update();
        }
    }
	
    if (EngineFlagsOwner::IsUpdateFlagSet(UpdateFlags::InEditor))
    {
        if (!EngineFlagsOwner::IsUpdateFlagSet(UpdateFlags::SkipHotReloadScripts))
            Script::ScriptSystem::Get().ReloadChangedScripts();
        
        for (const auto &root : m_roots)
        {
            if (root == nullptr || !this->IsActive())
            {
                continue;
            }
            root->EditorUpdate();
        }
    }

    m_octree.Update();
}

void Scene::LateUpdate()
{
    if (!m_loaded || !m_active)
    {
        return;
    }

    ZoneScoped;
    ZoneText(m_name.c_str(), m_name.size());

    if (!EngineFlagsOwner::IsUpdateFlagSet(UpdateFlags::SkipNodeLogic))
    {
        for (const auto &root : m_roots)
        {
            if (root == nullptr || !this->IsActive())
            {
                continue;
            }
            root->LateUpdate();
        }
    }

    for (const auto &root : m_roots)
    {
        root->GetTransform().ResetFrame();
    }
}

void Scene::FixedUpdate()
{
    if (!m_loaded || !m_active)
    {
        return;
    }

    if (EngineFlagsOwner::IsUpdateFlagSet(UpdateFlags::SkipNodeLogic))
    {
		return;
    }

    ZoneScoped;
    ZoneText(m_name.c_str(), m_name.size());
    
    const bool isPaused = EngineFlagsOwner::IsUpdateFlagSet(UpdateFlags::GamePaused);
    if (m_physics != nullptr && !isPaused)
    {
        m_physics->FixedUpdate();
    }

    for (const auto &root : m_roots)
    {
        if (root == nullptr || !this->IsActive())
        {
            continue;
        }
        root->FixedUpdate();
    }
}

void Scene::PrepareRender()
{
    if (!m_loaded || !m_active)
    {
        return;
    }

    ZoneScoped;
    ZoneText(m_name.c_str(), m_name.size());

    m_renderables.clear();
    m_renderers.clear();
    m_lights.clear();

    for (const auto &root : m_roots)
    {
        root->QueueRender();
    }

	// for each renderer
	for (auto &renderer : m_renderers)
	{
		if (!renderer)
		{
			continue;
		}

		renderer->CullRenderables(m_renderables);
	}
}

void Scene::PostRender()
{
    ZoneScoped;
    ZoneText(m_name.c_str(), m_name.size());

    m_renderables.clear();

    for (const auto &renderer : m_renderers)
    {
        if (renderer)
        {
            renderer->ClearRenderData();
        }
    }

    m_renderers.clear();
    m_lights.clear();
}

std::shared_ptr<Node> Scene::AddNode(const std::string &p_name, bool p_skipActiveChange) // TODO: (SCENE) Make weak pointer
{
    ZoneScoped;
    ZoneText(m_name.c_str(), m_name.size());

    auto node = std::make_shared<Node>(shared_from_this(), p_name);

    m_roots.push_back(node);
    m_octree.AddNode(node);

    node->Construct();

    if (m_active && !p_skipActiveChange)
    {
        node->Start();
    }

    return node;
}

void Scene::SetRoot(const std::shared_ptr<Node> &p_node, bool p_makeRoot, bool p_skipActiveChange) // TODO: (SCENE) Make weak pointer
{
    if (!p_makeRoot)
    {
        RemoveRoot(p_node, p_skipActiveChange);
        return;
    }

    ZoneScoped;
    ZoneText(m_name.c_str(), m_name.size());

    // Ensure node is not already a root node
    if (std::find(m_roots.begin(), m_roots.end(), p_node) != m_roots.end())
    {
        return;
    }

    // Ensure node has no parent
    if (!p_node->GetParent().expired())
	{
		throw std::runtime_error("Cannot add Node '" + p_node->GetName() + "' as a root: Node has a parent.");
        return;
    }

    m_roots.push_back(p_node);
}
   
void Scene::SetRootIndex(const std::shared_ptr<Node> &p_node, std::size_t p_index)
{
    auto it = std::find(m_roots.begin(), m_roots.end(), p_node);

    if (it == m_roots.end())
    {
        throw std::runtime_error("Cannot reorder Node '" + p_node->GetName() + "': Node is not a root of this Scene.");
    }

    m_roots.erase(it);
    m_roots.insert(m_roots.begin() + std::min(p_index, m_roots.size()), p_node);
}

void Scene::RemoveRoot(const std::shared_ptr<Node> &p_node, bool p_skipActiveChange) // TODO: (SCENE) Make weak pointer
{
    ZoneScoped;
    ZoneText(m_name.c_str(), m_name.size());

    if (!p_node)
    {
        //throw std::invalid_argument("Cannot remove null Node from Scene.");
        return;
    }

    auto it = std::find(m_roots.begin(), m_roots.end(), p_node);

    if (it == m_roots.end())
    {
        //throw std::runtime_error( "Cannot remove Node '" + p_node->GetName() + "': Node is not a root of this Scene.");
        return;
    }

	if (!p_skipActiveChange)
	{
        p_node->SetActiveSelf(false);
	}

    m_roots.erase(it);
}

void Scene::OnDestructNode(const Node *p_node)
{
    ZoneScoped;
    ZoneText(m_name.c_str(), m_name.size());

    if (!p_node)
    {
        return;
    }

    m_octree.RemoveNode(p_node);

	if (p_node->GetParent().lock() == nullptr)
    {
        auto it = std::find_if(m_roots.begin(), m_roots.end(), [p_node](const std::shared_ptr<Node> &node) {
            return node.get() == p_node;
		});

        if (it != m_roots.end())
        {
            m_roots.erase(it);
        }
	}
}

const std::vector<std::shared_ptr<Node>> &Scene::GetRoots() const // TODO: (SCENE) Make weak pointer
{
    return m_roots;
}

const std::string &Scene::GetName() const
{
    return m_name;
}

bool Scene::IsLoaded() const
{
    return m_loaded;
}

bool Scene::IsActive() const
{
    return m_active;
}


void Scene::SetActive(bool p_active)
{
    ZoneScoped;
    ZoneText(m_name.c_str(), m_name.size());

    if (m_active == p_active)
    {
        return;
    }

    if (p_active && !m_loaded)
    {
        throw std::runtime_error("Cannot activate Scene '" + m_name + "': Scene is not loaded.");
    }

    m_active = p_active;

    for (const auto &root : m_roots)
    {
        if (root == nullptr)
        {
            continue;
        }
		root->ActiveChanged(m_active);
    }
}

std::weak_ptr<Node> Scene::FindNodeById(std::uint64_t p_id) const 
{
    std::vector<std::shared_ptr<Node>> pendingNodes(m_roots.begin(), m_roots.end());

    while (!pendingNodes.empty())
    {
        std::shared_ptr<Node> node = std::move(pendingNodes.back());
        pendingNodes.pop_back();

        if (!node)
        {
            continue;
        }

        if (node->GetID() == p_id)
        {
            return node;
        }

        const auto &children = node->GetChildren();
        pendingNodes.insert(pendingNodes.end(), children.begin(), children.end());
    }

    return {};
}

std::weak_ptr<Node> Scene::FindNodeByName(const std::string &p_name) const
{
    std::vector<std::shared_ptr<Node>> pendingNodes(m_roots.begin(), m_roots.end());

    while (!pendingNodes.empty())
    {
        std::shared_ptr<Node> node = std::move(pendingNodes.back());
        pendingNodes.pop_back();

        if (!node)
        {
            continue;
        }

        if (node->GetName() == p_name)
        {
            return node;
        }

        const auto &children = node->GetChildren();
        pendingNodes.insert(pendingNodes.end(), children.begin(), children.end());
    }

    return {};
}

void Scene::InitializeOctree(float p_extents)
{
    m_octree.Initialize(glm::vec3(0.0f), glm::vec3(p_extents));
    RebuildOctree();
}

void Scene::RebuildOctree()
{
    m_octree.Clear();
    
    for (const auto &root : m_roots)
    {
        RegisterNodeRecursive(root);
    }
}

Octree &Scene::GetOctree()
{
    return m_octree;
}

void Scene::RenderOctree(const bool p_renderOctants, const bool p_renderNodes)
{
    m_octree.Render(p_renderOctants, p_renderNodes);
}

void Scene::PrintOctree()
{
    std::cout << m_octree.ToGraphviz();
}

void Scene::PrintOctreeTree()
{
    std::cout << m_octree.ToGraphvizTree();
}

std::weak_ptr<Node> Scene::RaycastNode(const Math::Ray &p_ray, Math::RayHit *p_hit, std::vector<std::weak_ptr<Node>> *p_ignoreNodes, CollisionLayer p_layerMask, float p_maxLength)
{
	return m_octree.GetNodeFromRaycast(p_ray, p_hit, p_ignoreNodes, p_layerMask, p_maxLength);
}

std::vector<std::weak_ptr<Node>> Scene::RaycastNodes(const Math::Ray &p_ray, CollisionLayer p_layerMask, float p_maxLength)
{
    return m_octree.GetNodesFromRaycast(p_ray, p_layerMask, p_maxLength);
}

std::vector<std::weak_ptr<Node>> Scene::GetNodesIntersectingFrustum(const Math::Frustum &p_frustum, CollisionLayer p_layerMask)
{
    std::vector<std::weak_ptr<Node>> nodes;
    m_octree.GetNodesFromCulling(p_frustum, nodes, p_layerMask);
    return nodes;
}

std::vector<std::weak_ptr<Node>> Scene::GetNodesFullyInFrustum(const Math::Frustum &p_frustum, CollisionLayer p_layerMask)
{
    std::vector<std::weak_ptr<Node>> nodes;
    m_octree.GetNodesFullyInFrustum(p_frustum, nodes, p_layerMask);
    return nodes;
}

void Scene::GetNodesInShape(const Math::AABB& p_shape, std::vector<std::weak_ptr<Node>>& p_nodes, CollisionLayer p_layerMask)
{       
    m_octree.GetNodesFromAABB(p_shape, p_nodes, p_layerMask);
}

void Scene::GetNodesInShape(const Math::OBB &p_shape, std::vector<std::weak_ptr<Node>> &p_nodes, CollisionLayer p_layerMask)
{
    m_octree.GetNodesFromOBB(p_shape, p_nodes, p_layerMask);
}

void Scene::GetNodesInShape(const Math::Sphere& p_shape, std::vector<std::weak_ptr<Node>>& p_nodes, CollisionLayer p_layerMask)
{
    m_octree.GetNodesFromSphere(p_shape, p_nodes, p_layerMask);
}

void Scene::InitializePhysics(const Physics::Initializer p_initializer)
{
    if (m_physics != nullptr)
    {
        return;
    }

    m_physics = std::make_unique<Physics>(p_initializer);
}

std::weak_ptr<Droplet::Physics> Scene::GetPhysics()
{
    if (m_physics == nullptr) return {};
    return std::weak_ptr<Droplet::Physics>(m_physics);
}

std::shared_ptr<Node> Scene::LoadNodeFromFile(const std::string& p_filepath, std::optional<glm::vec3> p_overridePosition)
{
	const std::string relativePath = SceneSerializer::NormalizePrefabPath(p_filepath);
	const nlohmann::json json = SceneSerializer::ReadPrefabInstanceJson(relativePath, nlohmann::json::array());

    SceneSerializer serializer;
	auto node = serializer.DeserializeLonsesomeNode(json, *this, p_overridePosition);

	node->SetPrefabPath(relativePath);

    return node;
}

void Scene::QueueRenderable(std::shared_ptr<Component> p_comp)
{
	if (!p_comp)
	{
		throw std::invalid_argument("Cannot queue null Component for rendering.");
	}

	m_renderables.emplace_back(p_comp->GetOwner(), p_comp);
}

void Scene::QueueRenderer(std::shared_ptr<CameraComponent> p_node)
{
	if (!p_node)
	{
		throw std::invalid_argument("Cannot queue null CameraComponent for rendering.");
	}

	m_renderers.push_back(p_node);
}

void Scene::QueueLight(const Common::LightData &p_light)
{
    m_lights.push_back(p_light);
}

const std::vector<std::weak_ptr<CameraComponent>> Scene::GetCameraStack()
{
	std::vector<std::weak_ptr<CameraComponent>> cameraStack;
	for (const auto &renderer : m_renderers)
	{
		if (renderer)
		{
			cameraStack.emplace_back(renderer);
		}
	}
	return cameraStack;
}

const std::vector<Droplet::Common::LightData> &Scene::GetLights() const
{
    return m_lights;
}

void Scene::MoveRootAfter(const std::shared_ptr<Node> &p_node, const std::shared_ptr<Node> &p_after)
{
    auto itNode = std::find(m_roots.begin(), m_roots.end(), p_node);
    if (itNode == m_roots.end())
    {
        throw std::runtime_error("Cannot move Node '" + p_node->GetName() + "': Node is not a root of this Scene.");
    }

    if (p_after == nullptr)
    {
        m_roots.erase(itNode);
        m_roots.insert(m_roots.begin(), p_node);
        return;
	}

    auto itAfter = std::find(m_roots.begin(), m_roots.end(), p_after);
    if (itAfter == m_roots.end())
    {
        throw std::runtime_error("Cannot move Node '" + p_node->GetName() + "': After node is not a root of this Scene.");
    }

	m_roots.erase(itNode);
    // If the node being moved was before the "after" node, we need to adjust the iterator to account for the removal
    if (itNode < itAfter)
        --itAfter;
	m_roots.insert(itAfter + 1, p_node);
}

void Scene::RegisterNodeRecursive(const std::shared_ptr<Node> &p_node)
{
    if (!p_node)
    {
        return;
    }
    
    m_octree.AddNode(p_node);
    
    for (const auto &child : p_node->GetChildren())
    {
        RegisterNodeRecursive(child);
    }
}
