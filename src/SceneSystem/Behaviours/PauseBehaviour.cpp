#include "PauseBehaviour.hpp"

#include "GameInput.hpp"
#include "Scene.hpp"
#include "SceneSerializer.hpp"

void Droplet::Scene::PauseBehaviour::PreUpdateImpl()
{
	if (!m_pausingEnabled)
		return;
	
	GameInput &gameInput = GameInput::Get();
	if (!gameInput.KeyPressed(Key::KeyEscape))
		return;
	
	if (IsPaused())
	{
		SetPaused(false);
		return;
	}
	
	if (CanPause())
	{
		SetPaused(true);
	}
}

void Droplet::Scene::PauseBehaviour::RenderUIImpl()
{
#ifdef _EDITOR
	ImGui::TextUnformatted("Pausing is only possible if the prefab is present in the scene.\nUse this to disable this check completely.");
		
	ImGui::Checkbox("Enable pausing", &m_pausingEnabled);
	
	ImGui::Separator();
	
	ImGui::TextUnformatted("Pause Menu Prefab");
	
	ImGui::PushID("PauseMenuPrefab");
	
	const std::string label = m_pauseMenuPrefab.empty()
		? "Drop prefab here"
		: std::filesystem::path(m_pauseMenuPrefab).filename().string();
	
	ImGui::Button(label.c_str(), ImVec2(ImGui::GetContentRegionAvail().x, 0.0f));
	
	if (ImGui::BeginDragDropTarget())
	{
		if (const ImGuiPayload *payload = ImGui::AcceptDragDropPayload("PREFAB_PATH"))
		{
			if (payload->Data && payload->DataSize > 0)
			{
				m_pauseMenuPrefab = SceneSerializer::NormalizePrefabPath(static_cast<const char *>(payload->Data));
			}
		}
		ImGui::EndDragDropTarget();
	}
	
	if (ImGui::BeginPopupContextItem("PrefabItem"))
	{
		if (ImGui::MenuItem("Clear"))
		{
			m_pauseMenuPrefab.clear();
		}
		ImGui::EndPopup();
	}
	
	ImGui::PopID();
#endif
}

nlohmann::json Droplet::Scene::PauseBehaviour::SerializeImpl()
{
	nlohmann::json json;
	json["pauseMenuPrefab"] = m_pauseMenuPrefab;
	return json;
}

void Droplet::Scene::PauseBehaviour::DeserializeImpl(const nlohmann::json p_behJson)
{
	if (p_behJson.contains("pauseMenuPrefab"))
	{
		m_pauseMenuPrefab = SceneSerializer::NormalizePrefabPath(p_behJson["pauseMenuPrefab"].get<std::string>());
	}
}

std::shared_ptr<Droplet::Scene::Node> Droplet::Scene::PauseBehaviour::FindPauseMenu() const
{
	if (m_pauseMenuPrefab.empty())
		return nullptr;
	
	const auto prefabName = std::filesystem::path(m_pauseMenuPrefab).filename();
	
	const auto MatchesPrefab = [&](const Node &p_node)
	{
		return p_node.IsPrefab() && p_node.GetPrefabPath() == m_pauseMenuPrefab;
	};
	
	for (const auto &weakScene : GetSceneManager()->GetActiveScenes())
	{
		auto scene = weakScene.lock();
		if (!scene)
			continue;
		
		for (const auto &root : scene->GetRoots())
		{
			if (MatchesPrefab(*root))
				return root;
			
			for (const auto &child : root->GetChildren(true))
			{
				if (MatchesPrefab(*child))
					return child;
			}
		}
	}
	return nullptr;
}

void Droplet::Scene::PauseBehaviour::EnablePausing(bool p_enable)
{
	m_pausingEnabled = p_enable;
}

void Droplet::Scene::PauseBehaviour::SetPaused(bool p_paused)
{
	auto menu = FindPauseMenu();
	
	if (p_paused && !menu)
		return;
	
	EngineFlagsOwner::SetUpdateFlagBits(UpdateFlags::GamePaused, p_paused);

	Audio::AudioSystem::GetInstance().SetGamePaused(p_paused);
	
	// We've already checked if the menu is not null, safe to call.
	if (menu)
		menu->SetActiveSelf(p_paused);
	
	GameInput &gameInput = GameInput::Get();
	if (p_paused)
	{
		gameInput.LockCursor(false, 0.0f, 0.0f);
		gameInput.HideCursor(false);
	}
	else
	{
		gameInput.SetGameCursorLocked(gameInput.GetGameCursorLocked());
	}
}
