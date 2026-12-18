#include "Component.hpp"
#include <Scene.hpp>
#include <Node.hpp>
#include <ImGui/imgui.h>
#include <stdexcept>
#include <tracy/public/tracy/Tracy.hpp>
#include <SerializationContext.hpp>
#include <Engine/EngineFlags.hpp>
#include <SceneSystem/ComponentRegistry.hpp>

using namespace Droplet::Scene;

void Component::Construct()
{
	if (m_constructed)
	{
		return;
	}
	m_constructed = true;

	ZoneScoped;
	ZoneText(GetTypeName().data(), GetTypeName().size());

	ConstructImpl();
}

void Component::Start()
{
	if (GetScene()->IsBeingDeserialized())
	{
		return;
	}

	[[unlikely]]
	if (EngineFlagsOwner::IsUpdateFlagSet(UpdateFlags::InEditor))
	{
		assert(ComponentRegistry::HasComponent(GetTypeName()), "Cannot construct a component that has not been registered.");
	}

	if (!IsActive() || m_started)
	{
		return;
	}

	ZoneScoped;
	ZoneText(GetTypeName().data(), GetTypeName().size()); 
	
	StartImpl();

	m_started = true;
}

void Component::Update()
{
	assert(m_constructed && "Component must be constructed before calling Update().");

	if (ShouldSkipUpdate())
		return;

	ZoneScoped;
	ZoneText(GetTypeName().data(), GetTypeName().size()); 

	UpdateImpl();
}

void Component::LateUpdate()
{
	if (ShouldSkipUpdate())
		return;

	ZoneScoped;
	ZoneText(GetTypeName().data(), GetTypeName().size()); 

	LateUpdateImpl();
}

void Component::FixedUpdate()
{
	if (ShouldSkipUpdate())
		return;

	ZoneScoped;
	ZoneText(GetTypeName().data(), GetTypeName().size());

	FixedUpdateImpl();
}

void Component::EditorUpdate()
{
	assert(m_constructed && "Component must be constructed before calling EditorUpdate().");

	if (!m_started)
	{
		return;
	}

	ZoneScoped;
	ZoneText(GetTypeName().data(), GetTypeName().size());

	EditorUpdateImpl();
}

void Component::QueueRender()
{
	if (!IsActiveSelf() || !m_started)
	{
		return;
	}

	ZoneScoped;
	ZoneText(GetTypeName().data(), GetTypeName().size());

	QueueRenderImpl();
}

Droplet::Common::RenderData Component::GetRenderData()
{
	if (!IsActiveSelf() || !m_started)
	{
		return {};
	}

	Droplet::Common::RenderData rData = GetRenderDataImpl();
	rData.transform = GetOwner()->GetTransform().GetMatrix(Transform::Space::World);

	return rData;
}

void Component::RenderUI()
{
#ifdef _EDITOR
	ZoneScoped;
	ZoneText(GetTypeName().data(), GetTypeName().size());

	ImGuiChildFlags childFlags = ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY;
	if (ImGui::BeginChild("ComponentUI", ImVec2(0,0), childFlags))
	{
		bool active = IsActiveSelf();
		if (ImGui::Checkbox("Active", &active))
		{
			SetActiveSelf(active);
		}
		
		ImGui::SameLine();
		
		ImGui::Checkbox("Update while paused", &m_updateWhilePaused);
		if (ImGui::IsItemHovered())
		{
			ImGui::SetTooltip("Allows runtime updates to execute while the game is paused.");
		}

		ImGui::Dummy(ImVec2(0, 8.0f));

		ImGui::Separator();

		RenderUIImpl();
	}

	ImGui::EndChild();
#endif
}

void Droplet::Scene::Component::Destroy()
{
    // NOTE: Make sure you do not call GetOwner() anywhere in this function or within DestroyImpl as the shared pointer
    // it returns will have 0 references and the lock will fail. This is due to nodes using shared pointers instead
    // of unique pointers (which should hopefully get fixed at some point) /Arvid
    
	if (!m_started)
	{
		return;
	}

	ZoneScoped;
	ZoneText(GetTypeName().data(), GetTypeName().size());
	DestroyImpl();
}

std::shared_ptr<Node> Component::GetOwner() const // TODO: (COMPONENT Make weak pointer
{
    return m_owner.lock();
}

void Component::SetOwner(std::shared_ptr<Node> p_owner) // TODO: (COMPONENT) Make weak pointer
{
    m_owner = p_owner;
}

bool Component::ShouldSkipUpdate() const
{
	if (!IsActiveSelf() || !m_started)
		return true;
	
	return EngineFlagsOwner::IsUpdateFlagSet(UpdateFlags::GamePaused) && !GetUpdateWhilePaused();
}


bool Component::IsActive() const
{
	auto owner = m_owner.lock();
	if (!owner)
	{
		throw std::runtime_error("Component has no owner.");
	}

	return m_active && owner->IsActive();
}

void Component::SetActiveSelf(bool p_active)
{
	bool wasActive = IsActive();

	m_active = p_active;

	bool isActive = IsActive();

	if (wasActive != isActive)
	{
		ActiveChanged(isActive);
	}
}

void Component::ActiveChanged(const bool p_active)
{
	if (GetScene()->IsBeingDeserialized())
	{
		return;
	}

	if (p_active && !m_started)
	{
		Start();
	}

	ActiveChangedImpl(p_active);
}

nlohmann::json Component::Serialize()
{
	ZoneScoped;
	ZoneText(GetTypeName().data(), GetTypeName().size());

	nlohmann::json compJson;

    // TODO: (COMPONENT) Insert component type name.
	// This is how we know what type of component to create when deserializing.
    // Must be an exact match to the type name used in the ComponentRegistry.
    compJson["type"] = GetTypeName(); 
	compJson["id"] = GetID();
	compJson["data"] = SerializeImpl();
	compJson["active"] = IsActiveSelf();
	compJson["updateWhilePaused"] = m_updateWhilePaused;

    return compJson;
}

void Component::Deserialize(const nlohmann::json p_compJson)
{
	ZoneScoped;
	ZoneText(GetTypeName().data(), GetTypeName().size());

	if (p_compJson.contains("active"))
	{
		SetActiveSelf(p_compJson["active"].get<bool>());
	}

	if (!p_compJson.contains("data"))
	{
		throw std::runtime_error("Component is missing field 'data'");
	}
	nlohmann::json dataJson = p_compJson["data"];
	
	if (p_compJson.contains("updateWhilePaused"))
	{
		m_updateWhilePaused = p_compJson["updateWhilePaused"].get<bool>();
	}

	DeserializeImpl(dataJson);
}

void Component::ResolveReferences(SerializationContext &p_context)
{

}

Transform &Component::GetTransform()
{
	auto owner = m_owner.lock();
	if (!owner)
	{
		throw std::runtime_error("Component has no owner.");
	}
	return owner->GetTransform();
}

std::shared_ptr<Scene> Component::TryGetScene() const
{
	auto owner = m_owner.lock();
	return owner ? owner->GetScene() : nullptr;
}

void Component::SetUpdateWhilePaused(const bool p_updateWhilePaused)
{
	m_updateWhilePaused = p_updateWhilePaused;
}

std::shared_ptr<Scene> Component::GetScene() const
{
	auto owner = m_owner.lock();
	if (!owner)
	{
		throw std::runtime_error("Component has no owner.");
	}
	return owner->GetScene();
}
