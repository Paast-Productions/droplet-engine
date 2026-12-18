#include "Behaviour.hpp"

#include <ImGui/imgui.h>
#include <stdexcept>
#include <tracy/public/tracy/Tracy.hpp>

using namespace Droplet::Scene;

void Behaviour::Construct()
{
	ZoneScoped;
	ZoneText(GetTypeName().data(), GetTypeName().size());

	ConstructImpl();
}

void Behaviour::Start()
{
	if (IsSingleton())
	{
		// Ensure this is the only instance of this behaviour type in the scene.
		auto behaviours = m_sceneManager->GetBehaviours();

		for (const auto &behaviour : behaviours)
		{
			if (behaviour->GetTypeName() != GetTypeName())
			{
				continue;
			}

			if (behaviour.get() != this)
			{
				m_sceneManager->ShutdownBehaviour(weak_from_this());
				return;
			}
		}
	}

	ZoneScoped;
	ZoneText(GetTypeName().data(), GetTypeName().size());

	if (m_isStarted)
	{
		return;
	}

	if (!m_isActive)
	{
		return;
	}

	StartImpl();

	m_isStarted = true;
}

void Behaviour::PreUpdate()
{
	if (ShouldSkipUpdate())
		return;

	ZoneScoped;
	ZoneText(GetTypeName().data(), GetTypeName().size());

	PreUpdateImpl();
}

void Behaviour::PostUpdate()
{
	if (ShouldSkipUpdate())
		return;

	ZoneScoped;
	ZoneText(GetTypeName().data(), GetTypeName().size());

	PostUpdateImpl();
}

void Behaviour::RenderUI()
{
#ifdef _EDITOR
	ZoneScoped;
	ZoneText(GetTypeName().data(), GetTypeName().size());

	// TODO: (BEHAVIOR) Set active, delete

	ImGuiChildFlags childFlags = ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY;
	if (ImGui::BeginChild("ComponentUI", ImVec2(0, 0), childFlags))
	{	
		// The pause behavior should always run
		if (GetTypeName() != "PauseBehaviour")
		{
			ImGui::Checkbox("Update while paused", &m_updateWhilePaused);
			if (ImGui::IsItemHovered())
			{
				ImGui::SetTooltip("Allows runtime updates to execute while the game is paused.");
			}
		}
		
		ImGui::Dummy(ImVec2(0, 8.0f));

		ImGui::Separator();

		RenderUIImpl();
	}

	ImGui::EndChild();
#endif
}

void Behaviour::SetSceneManager(SceneManager *sceneManager)
{
	m_sceneManager = sceneManager;
}

nlohmann::json Behaviour::Serialize()
{
	nlohmann::json behJson;

	behJson["type"] = GetTypeName();

	behJson["data"] = SerializeImpl();
	
	behJson["updateWhilePaused"] = m_updateWhilePaused;

	return behJson;
}

void Behaviour::Deserialize(const nlohmann::json p_behJson)
{
	if (p_behJson.contains("updateWhilePaused"))
	{
		m_updateWhilePaused = p_behJson["updateWhilePaused"].get<bool>();
	}
	
	DeserializeImpl(p_behJson["data"]);
}

void Behaviour::SetUpdateWhilePaused(const bool p_updateWhilePaused)
{
	m_updateWhilePaused = p_updateWhilePaused;
}

bool Behaviour::ShouldSkipUpdate() const
{
	if (!m_isActive || !m_isStarted)
		return true;
	
	return EngineFlagsOwner::IsUpdateFlagSet(UpdateFlags::GamePaused) && !GetUpdateWhilePaused();
}
