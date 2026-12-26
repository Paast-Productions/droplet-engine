#include "Node.hpp"

#include "Scene.hpp"
#include "Component.hpp"
#include "ComponentFactory.hpp"
#include <SceneSystem/Bounds/DefaultNodeBounds.hpp>
#include <SceneSystem/Components/HazardComponent.hpp>
#include <SceneSystem/Components/HealthComponent.hpp>
#include <SceneSystem/Components/PlayerComponent.hpp>
#include <SceneSystem/Components/Audio/AudioPlayerComponent.hpp>
#include <SceneSystem/Components/Audio/AudioEmitterComponent.hpp>
#include <SceneSystem/Components/UI/UIElementComponent.hpp>
#include <SceneSystem/Components/UI/UIButtonComponent.hpp>
#include <SceneSystem/Bounds/NodeBounds.hpp>
#include <Common/RenderData.hpp>

#include <tracy/public/tracy/Tracy.hpp>
#include <stdexcept>
#include <glm/gtc/matrix_transform.hpp>
#include <ScriptComponent.hpp>


using namespace Droplet::Scene;

Node::Node(const std::shared_ptr<Scene> &p_scene, const std::string &p_name) // TODO: (SCENE) Make weak pointer
	: m_name(p_name), m_transform(this), m_scene(p_scene), m_id(s_nextID.fetch_add(1, std::memory_order_relaxed))
{
	if (!m_scene.lock())
	{
		throw std::invalid_argument("Cannot create Node: Scene is null.");
	}

	m_bounds = std::make_shared<DefaultNodeBounds>(glm::vec3(0.0f), glm::vec3(0.5f));
}

Node::~Node()
{
	for (const auto &component : m_components)
	{
		if (component)
			component->Destroy();
	}

	// Notify the Scene that this Node is being destructed
	if (auto scene = m_scene.lock())
	{
		scene->OnDestructNode(this);
	}
}

void Node::Construct()
{
	if (m_constructed)
	{
		return;
	}

	m_constructed = true;

	ZoneScoped;
	ZoneText(m_name.c_str(), m_name.size());

	for (auto &component : m_components)
	{
		component->Construct();
	}

	for (auto &child : m_children)
	{
		child->Construct();
	}
}

void Node::Destroy()
{
	if (auto parent = m_parent.lock())
	{
		parent->RemoveChild(shared_from_this(), false, false);
		return;
	}
	
	GetScene()->RemoveRoot(shared_from_this());
}

void Node::Start()
{
	if (this == nullptr)
	{
		return;
	}

	if (!m_active || m_started)
	{
		return;
	}

	auto scene = m_scene.lock();

	if (!scene || !scene->IsActive())
	{
		return;
	}

	if (GetScene()->IsBeingDeserialized())
	{
		return;
	}

	ZoneScoped;
	ZoneText(m_name.c_str(), m_name.size());

	m_started = true;

	for (const auto &component : m_components)
	{
		component->Start();
	}

	for (const auto &child : m_children)
	{
		child->Start();
	}

}

void Node::Update()
{
	assert(m_constructed && "Node must be constructed before calling Update().");

	if (!m_active)
	{
		return;
	}

	ZoneScoped;
	ZoneText(m_name.c_str(), m_name.size());


	for (const auto &component : m_components)
	{
		component->Update();
	}

	auto childrenCopy = m_children;
	for (const auto &child : childrenCopy)
	{
		child->Update();
	}
}

void Node::LateUpdate()
{
	if (!m_active)
	{
		return;
	}

	ZoneScoped;
	ZoneText(m_name.c_str(), m_name.size());

	for (const auto &component : m_components)
	{
		component->LateUpdate();
	}

	for (const auto &child : m_children)
	{
		child->LateUpdate();
	}
}

void Node::FixedUpdate()
{
	if (!m_active)
	{
		return;
	}

	ZoneScoped;
	ZoneText(m_name.c_str(), m_name.size());

	for (const auto &component : m_components)
	{
		component->FixedUpdate();
	}

	for (const auto &child : m_children)
	{
		child->FixedUpdate();
	}
}

void Node::EditorUpdate()
{
	assert(m_constructed && "Node must be constructed before calling EditorUpdate().");

	ZoneScoped;
	ZoneText(m_name.c_str(), m_name.size());

	for (const auto &component : m_components)
	{
		component->EditorUpdate();
	}

	for (const auto &child : m_children)
	{
		child->EditorUpdate();
	}
}

void Node::QueueRender()
{
	if (!m_started || !m_active)
	{
		return;
	}

	ZoneScoped;
	ZoneText(m_name.c_str(), m_name.size());

	for (const auto &component : m_components)
	{
		component->QueueRender();
	}

	for (const auto &child : m_children)
	{
		child->QueueRender();
	}
}

void Node::RenderUI()
{
	// Recursively call RenderUI on components
	for (const auto &component : m_components)
	{
		component->RenderUI();
	}
}

void Node::SetActiveSelf(bool p_active)
{
	if (m_active == p_active)
	{
		return;
	}

	bool wasActive = IsActive();

	m_active = p_active;

	bool isActive = IsActive();

	if (wasActive != isActive)
	{
		ActiveChanged(isActive);
	}
}

bool Node::IsActive() const
{
	if (!m_active)
	{
		return false;
	}

	if (auto scene = m_scene.lock())
	{
		if (!scene->IsActive())
		{
			return false;
		}
	}
	else
	{
		return false;
	}

	// If the Node has a parent, it is only considered active if its parent is also active.
	if (auto parent = m_parent.lock())
	{
		return parent->IsActive();
	}

	return true;
}

bool Node::IsActiveSelf() const
{
	return m_active;
}

std::shared_ptr<Node> Node::AddChild(std::shared_ptr<Node> p_child, bool p_keepWorldPos) // TODO: (SCENE) Make weak pointer
{
	if (!p_child)
	{
		throw std::invalid_argument("Cannot add nullptr as a child Node.");
	}

	if (p_child.get() == this)
	{
		throw std::runtime_error("Cannot add Node '" + m_name + "' as a child of itself.");
	}

	bool wasActive = p_child->IsActive();

	glm::mat4 wMat{};
	if (p_keepWorldPos)
	{
		wMat = p_child->GetTransform().GetMatrix(Transform::Space::World);
	}

	// Check for cycles in the hierarchy
	if (auto parent = GetParent().lock())
	{
		while (parent)
		{
			if (parent == p_child)
			{
				throw std::runtime_error(
					"Cannot add Node '" + p_child->GetName() + "' as a child of '" + m_name + "': "
					"Adding a Node as a child of its own descendant would create a cycle."
				);
			}
			parent = parent->GetParent().lock();
		}
	}

	if (p_child->GetScene() != m_scene.lock())
	{
		throw std::runtime_error(
			"Cannot add Node '" + p_child->GetName() + "' as a child of '" + m_name + "': "
			"Nodes belong to different Scenes."
		);
	}

	if (auto prevParent = p_child->GetParent().lock())
	{
		prevParent->RemoveChild(p_child);
	}

	m_scene.lock()->SetRoot(p_child, false, true);

	p_child->m_parent = shared_from_this();

	m_children.push_back(p_child);

	p_child->GetTransform().MakeDirty();
	p_child->GetTransform().MakePhysicsDirty();
	if (p_keepWorldPos)
	{
		p_child->GetTransform().SetMatrix(wMat, Transform::Space::World);
	}

	// TODO: (SCENE) Consider if start should be called here or ex. in the Nodes constructor
	if (m_started)
	{
		p_child->Start();
	}

	if (wasActive != p_child->IsActive())
	{
		p_child->ActiveChanged(!wasActive);
	}

	return p_child;
}

void Node::RemoveChild(const std::shared_ptr<Node> &p_child, bool p_keepWorldPos, bool p_makeRoot) // TODO: (SCENE) Make weak pointer
{
	if (!p_child)
	{
		throw std::invalid_argument("Cannot remove nullptr as a child Node.");
	}

	if (p_child->m_parent.lock() != shared_from_this())
	{
		throw std::runtime_error("Cannot remove Node '" + p_child->GetName() + "': Node is not a child of '" + m_name + "'.");
	}

	if (p_child->GetScene() != m_scene.lock())
	{
		throw std::runtime_error(
			"Cannot remove Node '" + p_child->GetName() + "' from '" + m_name + "': "
			"Nodes belong to different Scenes."
		);
	}

	auto it = std::find(m_children.begin(), m_children.end(), p_child);

	if (it == m_children.end())
	{
		throw std::runtime_error("Cannot remove Node '" + p_child->GetName() + "': Node is not a child of '" + m_name + "'.");
	}

	bool wasActive = p_child->IsActive();

	glm::mat4 wMat{};
	if (p_keepWorldPos)
	{
		wMat = p_child->GetTransform().GetMatrix(Transform::Space::World);
	}

	p_child->m_parent.reset();

	m_children.erase(it);

	// Add the removed child to the scene's root nodes
	if (p_makeRoot) m_scene.lock()->SetRoot(p_child, true);

	p_child->GetTransform().MakeDirty();
	p_child->GetTransform().MakePhysicsDirty();

	if (p_keepWorldPos)
	{
		p_child->GetTransform().SetMatrix(wMat, Transform::Space::World);
	}

	if (wasActive != p_child->IsActive())
	{
		p_child->ActiveChanged(!wasActive);
	}
}

void Node::SetChildIndex(const std::shared_ptr<Node> &p_child, std::size_t p_index)
{
	auto it = std::find(m_children.begin(), m_children.end(), p_child);
	if (it == m_children.end())
	{
		throw std::runtime_error("Cannot reorder Node '" + p_child->GetName() + "': Node is not a child of '" + m_name + "'.");
	}

	m_children.erase(it);
	m_children.insert(m_children.begin() + std::min(p_index, m_children.size()), p_child);
}

void Node::MoveChildAfter(const std::shared_ptr<Node> &p_child, const std::shared_ptr<Node> &p_after)
{
	if (!p_child)
	{
		throw std::invalid_argument("Cannot reorder nullptr as a child Node.");
	}

	if (p_after.get() == p_child.get())
	{
		throw std::invalid_argument("Cannot reorder Node '" + p_child->GetName() + "' after itself.");
	}

	if (p_after)
	{
		auto itAfter = std::find(m_children.begin(), m_children.end(), p_after);
		if (itAfter == m_children.end())
		{
			throw std::invalid_argument("Cannot reorder Node '" + p_child->GetName() + "' after Node '" + p_after->GetName() + "': Node is not a child of '" + m_name + "'.");
		}
	}

	auto itChild = std::find(m_children.begin(), m_children.end(), p_child);
	if (itChild == m_children.end())
	{
		throw std::runtime_error("Cannot reorder Node '" + p_child->GetName() + "': Node is not a child of '" + m_name + "'.");
	}

	m_children.erase(itChild);

	if (p_after)
	{
		auto itAfter = std::find(m_children.begin(), m_children.end(), p_after);
		m_children.insert(itAfter + 1, p_child);
	}
	else
	{
		m_children.insert(m_children.begin(), p_child);
	}
}

std::weak_ptr<Component> Node::AttachComponent(const std::string &p_componentType)
{
	auto component = ComponentFactory::CreateComponent(p_componentType);
	return AttachComponent(component);
}

std::weak_ptr<Component> Node::AttachComponent(std::unique_ptr<Component> &p_component)
{
	if (!p_component)
	{
		throw std::invalid_argument("Cannot add a null component");
	}

	if (m_nextComponentID == 0)
	{
		throw std::runtime_error("Invalid next component ID");
	}

	std::shared_ptr<Component> shared = std::move(p_component);
	
	return AttachComponent(shared, m_nextComponentID);
}

std::weak_ptr<Component> Node::AttachComponent(std::shared_ptr<Component> p_component, std::uint64_t p_componentID)
{
	ZoneScoped;

	if (!p_component)
	{
		throw std::invalid_argument("Cannot add a null component");
	}

	if (p_componentID == 0)
	{
		throw std::invalid_argument(
			"Component ID 0 is reserved");
	}

	for (const std::shared_ptr<Component> &itComponent : m_components)
	{
		if (itComponent->GetID() == p_componentID)
		{
			throw std::runtime_error("Duplicate component ID on node");
		}
	}

	if (p_component->GetID() != 0)
	{
		throw std::overflow_error("No component IDs remain for this node");
	}

	p_component->m_id = p_componentID;
	p_component->SetOwner(shared_from_this());
	m_components.push_back(p_component);

	// Check if the component being added provides bounds override.
	if (p_component->HasBoundsOverride())
	{
		if (m_boundsOverride.expired())
		{
			m_transform.MakeDirty();
			m_transform.MakePhysicsDirty();
			m_boundsOverride = p_component;
		}
	}

	if (p_componentID >= m_nextComponentID)
	{
		m_nextComponentID = p_componentID + 1;
	}

	p_component->Construct();

	if (m_started)
	{
		p_component->Start();
	}

	return p_component;
}

std::weak_ptr<Node> Node::GetParent() const
{
	return m_parent;
}

const std::vector<std::shared_ptr<Node>> Node::GetChildren(bool p_recursive) const // TODO: (SCENE) Make weak pointer
{
	if (!p_recursive)
	{
		return m_children;
	}

	std::vector<std::shared_ptr<Node>> recursiveChildren;
	std::function<void(const std::shared_ptr<Node> &)> collectChildren = [&](const std::shared_ptr<Node> &node) {
		for (const auto &child : node->m_children)
		{
			recursiveChildren.push_back(child);
			collectChildren(child);
		}
	};

	for (const auto &child : m_children)
	{
		recursiveChildren.push_back(child);
		collectChildren(child);
	}

	return recursiveChildren;
}

std::shared_ptr<Node> Droplet::Scene::Node::GetChildByName(const std::string &p_name, bool p_recursive) const
{
	if (!p_recursive)
	{
		for (const auto &child : m_children)
		{
			if (child->GetName() == p_name)
			{
				return child;
			}
		}
	}
	else
	{
		auto child = GetChildByName(p_name, false);
		if (child)
		{
			return child;
		}

		for (const auto &child : m_children)
		{
			auto recursiveChild = child->GetChildByName(p_name, true);
			if (recursiveChild)
			{
				return recursiveChild;
			}
		}
	}

	return nullptr;
}

std::shared_ptr<Scene> Node::GetScene() const // TODO: (SCENE) Make weak pointer
{
	return m_scene.lock();
}

const std::string &Node::GetName() const
{
	return m_name;
}

void Node::SetName(const std::string &p_name)
{
	m_name = p_name;
}

std::weak_ptr<AudioEmitterComponent> Droplet::Scene::Node::GetAudioEmitter(const std::string &p_name)
{
	const auto Emitters = GetComponents<AudioEmitterComponent>();
	for (auto emitter : Emitters)
	{
		if (emitter->GetName() == p_name)
		{
			return emitter;
		}
	}
	return {};
}

std::weak_ptr<AudioPlayerComponent> Droplet::Scene::Node::GetAudioPlayer(const std::string &p_name)
{
	const auto audioPlay = GetComponents<AudioPlayerComponent>();
	for (auto player : audioPlay)
	{
		if (player->GetName() == p_name)
		{
			return player;
		}
	}
	return {};
}

std::vector<std::shared_ptr<Component>> Node::GetAllComponents() const // TODO: (COMPONENT) Make weak pointer
{
	return m_components;
}

bool Node::CanApplyResource(const Droplet::MetaEntry &p_entry) const
{
	return std::any_of(m_components.begin(), m_components.end(),
		[&p_entry](const auto &p_component) { return p_component->CanApplyResource(p_entry); });
}

bool Node::OnResourceDropped(const Droplet::MetaEntry &p_entry)
{
	bool applied = false;
	for (const auto &component : m_components)
	{
		if (component->TryApplyResource(p_entry))
		{
			applied = true;
		}
	}
	return applied;
}

void Node::RemoveComponent(const Component *p_component) // TODO: (COMPONENT) Make weak pointer
{
	if (!p_component)
	{
		throw std::invalid_argument("Cannot remove nullptr Component.");
	}

	int index = 0;
	for (index = 0; index < m_components.size(); ++index)
	{
		if (m_components[index].get() == p_component)
		{
			break;
		}
	}

	if (index == m_components.size())
	{
		throw std::runtime_error("Cannot remove Component: Component is not attached to Node '" + m_name + "'.");
	}

	// Check if the component being removed provides the current bounds override.
	const bool isBoundsOverride = (p_component == m_boundsOverride.lock().get());

	m_components.erase(m_components.begin() + index);

	// If the removed component was the bounds override, find another one.
	if (isBoundsOverride)
	{
		m_boundsOverride.reset();
		m_transform.MakeDirty();
		m_transform.MakePhysicsDirty();

		for (const auto &component : m_components)
		{
			if (component->HasBoundsOverride())
			{
				m_boundsOverride = component;
				break;
			}
		}
	}
}

void Node::ReattachComponent(const std::shared_ptr<Component> &p_component, std::size_t p_index)
{
	if (!p_component)
	{
		throw std::invalid_argument("Cannot reattach a null component");
	}

	for (const std::shared_ptr<Component> &attached : m_components)
	{
		if (attached == p_component)
		{
			throw std::runtime_error("Cannot reattach Component: Component is already attached to Node '" + m_name + "'.");
		}
	}

	if (m_nextComponentID == 0)
	{
		throw std::runtime_error("Invalid next component ID");
	}

	p_component->m_id = m_nextComponentID++;
	p_component->SetOwner(shared_from_this());
	m_components.insert(m_components.begin() + std::min(p_index, m_components.size()), p_component);

	if (p_component->HasBoundsOverride() && m_boundsOverride.expired())
	{
		m_transform.MakeDirty();
		m_transform.MakePhysicsDirty();
		m_boundsOverride = p_component;
	}

	if (m_started)
	{
		p_component->Start();
	}
}

void Node::MoveComponent(
	const Component *p_component,
	Node &p_destination,
	std::size_t p_index)
{
	if (!p_component)
	{
		throw std::invalid_argument("Cannot move nullptr Component.");
	}

	auto it = std::find_if(
		m_components.begin(),
		m_components.end(),
		[p_component](const std::shared_ptr<Component> &p_attachedComponent)
		{
			return p_attachedComponent.get() == p_component;
		});

	if (it == m_components.end())
	{
		throw std::runtime_error("Cannot move Component: Component is not attached to Node '" + m_name + "'.");
	}

	const std::size_t sourceIndex = static_cast<std::size_t>(it - m_components.begin());
	if (&p_destination == this)
	{
		const std::size_t destinationIndex =
			p_index == static_cast<std::size_t>(-1) ? m_components.size() - 1 : p_index;

		if (destinationIndex >= m_components.size())
		{
			throw std::out_of_range("Component destination index is out of range.");
		}

		if (sourceIndex != destinationIndex)
		{
			auto component = std::move(*it);
			m_components.erase(it);
			m_components.insert(m_components.begin() + destinationIndex, std::move(component));
		}
		return;
	}

	const std::size_t destinationIndex =
		p_index == static_cast<std::size_t>(-1) ? p_destination.m_components.size() : p_index;
	if (destinationIndex > p_destination.m_components.size())
	{
		throw std::out_of_range("Component destination index is out of range.");
	}

	if (p_destination.m_nextComponentID == 0)
	{
		throw std::runtime_error("Invalid next component ID");
	}

	auto component = *it;
	const bool wasActive = component->IsActive();
	const bool wasBoundsOverride = component.get() == m_boundsOverride.lock().get();
	const auto destinationShared = p_destination.shared_from_this();

	p_destination.m_components.insert(
		p_destination.m_components.begin() + destinationIndex,
		component);
	m_components.erase(it);

	if (wasBoundsOverride)
	{
		m_boundsOverride.reset();
		m_transform.MakeDirty();
		m_transform.MakePhysicsDirty();

		for (const auto &remainingComponent : m_components)
		{
			if (remainingComponent->HasBoundsOverride())
			{
				m_boundsOverride = remainingComponent;
				break;
			}
		}
	}

	component->m_id = p_destination.m_nextComponentID++;
	component->SetOwner(destinationShared);

	if (component->HasBoundsOverride() && p_destination.m_boundsOverride.expired())
	{
		p_destination.m_transform.MakeDirty();
		p_destination.m_transform.MakePhysicsDirty();
		p_destination.m_boundsOverride = component;
	}

	const bool isActive = component->IsActive();
	if (wasActive != isActive)
	{
		component->ActiveChanged(isActive);
	}

	if (p_destination.m_started)
	{
		component->Start();
	}
}

const NodeBounds *Node::GetBounds() const
{
	if (!m_boundsOverride.expired())
	{
		Component *overrideComponent = m_boundsOverride.lock().get();

		assert(overrideComponent != nullptr && "Bounds override component is null.");

		const NodeBounds *boundsOverride = overrideComponent->GetBounds();

		assert(boundsOverride != nullptr && "Bounds override is null.");

		return boundsOverride;
	}

	return m_bounds.get();
}

void Node::SetBounds(std::shared_ptr<NodeBounds> p_bounds)
{
	if (!p_bounds)
	{
		throw std::invalid_argument("Node bounds cannot be null.");
	}

	m_transform.MakeDirty();
	m_transform.MakePhysicsDirty();
	m_bounds = std::move(p_bounds);
}

bool Node::IsBoundsEnabled() const
{
	return m_boundsEnabled;
}

void Node::SetBoundsEnabled(bool p_enabled)
{
	m_boundsEnabled = p_enabled;
}

void Node::SetScene(std::shared_ptr<Scene> p_scene) // TODO: (SCENE) Make weak pointer
{
	m_scene = p_scene;

	for (const auto &child : m_children)
	{
		child->SetScene(p_scene);
	}
}

void Node::ActiveChanged(bool p_active)
{
	if (!GetScene() || GetScene()->IsBeingDeserialized())
	{
		return;
	}

	if (p_active && !m_started)
	{
		Start();
	}

	m_transform.MakePhysicsDirty();

	for (const auto &component : m_components)
	{
		if (component->IsActiveSelf())
		{
			component->ActiveChanged(p_active);
		}
	}

	for (const auto &child : m_children)
	{
		if (child->IsActiveSelf())
		{
			child->ActiveChanged(p_active);
		}
	}
}

bool Node::IsDescendantOf(const std::shared_ptr<Node> &p_node) const // TODO: (SCENE) Make weak pointer
{
	auto parent = m_parent.lock();

	while (parent)
	{
		if (parent == p_node)
		{
			return true;
		}

		parent = parent->GetParent().lock();
	}

	return false;
}

std::shared_ptr<ScriptComponent> Node::GetScriptComponent(const std::string &p_scriptName)
{
	std::string scriptName = p_scriptName;

	if (!scriptName.ends_with(".lua"))
	{
		scriptName += ".lua";
	}

	const auto components = GetComponents<ScriptComponent>();
	for (const auto &component : components)
	{
		if (component->GetScriptPath() == scriptName)
		{
			return component;
		}
	}
	return nullptr;
}

std::shared_ptr<HealthComponent> Node::GetHealthComponent()
{
	const auto components = GetComponents<HealthComponent>();
	return components.empty() ? nullptr : components.front();
}

std::shared_ptr<PlayerComponent> Node::GetPlayerComponent()
{
	const auto components = GetComponents<PlayerComponent>();
	return components.empty() ? nullptr : components.front();
}

std::shared_ptr<HazardComponent> Node::GetHazardComponent()
{
	const auto components = GetComponents<HazardComponent>();
	return components.empty() ? nullptr : components.front();
}

std::shared_ptr<UIElementComponent> Droplet::Scene::Node::GetUIElementComponent()
{
	const auto components = GetComponents<UIElementComponent>();
	return components.empty() ? nullptr : components.front();
}

std::shared_ptr<UIButtonComponent> Droplet::Scene::Node::GetUIButtonComponent()
{
	const auto components = GetComponents<UIButtonComponent>();
	return components.empty() ? nullptr : components.front();
}
