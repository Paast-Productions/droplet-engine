#include <EditorContext.hpp>
#include <SceneSystem/Behaviour.hpp>
#include <SceneSystem/Component.hpp>
#include <SceneSystem/Node.hpp>
#include <Debug/Logger.hpp>
#include <EditorConfig.hpp>
#include <algorithm>
#include <filesystem>
#include <string_view>

using namespace Droplet::Editor;

namespace
{
	std::string NormalizePrefabRelativePath(std::string p_path)
	{
		std::replace(p_path.begin(), p_path.end(), '\\', '/');

		constexpr std::string_view gameDataPrefix = "GameData/Prefabs/";
		const std::size_t gameDataPrefixPosition = p_path.find(gameDataPrefix);
		if (gameDataPrefixPosition != std::string::npos)
		{
			p_path.erase(0, gameDataPrefixPosition + gameDataPrefix.size());
		}
		else if (p_path.starts_with("Prefabs/"))
		{
			p_path.erase(0, std::string_view("Prefabs/").size());
		}

		return std::filesystem::path(p_path).lexically_normal().generic_string();
	}

	std::filesystem::path GetPrefabFilePath(const std::string &p_prefabPath)
	{
		return std::filesystem::path(ROOT_PATH) / "GameData" / "Prefabs" /
			NormalizePrefabRelativePath(p_prefabPath);
	}
}

EditorContext::EditorContext(Droplet::Engine &p_engine)
	: m_engine(p_engine),
	  m_interactionState(),
	  m_undoRecorder(m_undoStack, m_interactionState),
	  m_editorCameraController(m_editorCamera)
{
	auto &sceneManager = m_engine.GetSceneManager();
	if (sceneManager.GetEditorContext())
	{
		throw std::runtime_error("An editor context is already registered with this engine.");
	}
	sceneManager.SetEditorContext(this);

	try
	{
		m_editorCamera.SetFOV(75.0f);

		std::string prevScene = EditorConfig::LoadString("Editor.MainScene", "");
		std::string activeScene = "";

		if (prevScene.empty())
		{
			m_engine.GetSceneManager().LoadScene("TestScene");
			activeScene = "TestScene";
		}
		else
		{
			try
			{
				LoadFromFile(ROOT_PATH "/GameData/Scenes/" + prevScene + ".json");
				activeScene = prevScene;
			}
			catch (...)
			{
				m_engine.GetSceneManager().LoadScene("TestScene");
				activeScene = "TestScene";
			}
		}
		SetActiveScene(activeScene);

		Common::DrawLayer drawLayerMask = static_cast<Common::DrawLayer>(EditorConfig::LoadInt("Camera.DrawLayerMask", static_cast<uint16_t>(Common::DrawLayer::All)));
		m_editorCamera.SetDrawLayerMask(drawLayerMask);
	}
	catch (...)
	{
		sceneManager.SetEditorContext(nullptr);
		throw;
	}
}

EditorContext::~EditorContext()
{
	auto &sceneManager = m_engine.GetSceneManager();
	if (sceneManager.GetEditorContext() == this)
	{
		sceneManager.SetEditorContext(nullptr);
	}
	EditorConfig::StoreInt("Camera.DrawLayerMask", static_cast<uint16_t>(m_editorCamera.GetDrawLayerMask()));
}

void EditorContext::SetActiveScene(std::string p_sceneName)
{
	// Cleared first, so the nodes of scenes that are about to be unloaded are released while their scenes still exist
	m_interactionState.ClearNodeSelection();
	m_sceneViewMouseRay.reset();
	ClearUndoHistory();

	auto &sceneManager = m_engine.GetSceneManager();
	auto newScene = sceneManager.GetScene(p_sceneName);
	
	const auto prefabEditScene = m_prefabEditScene.lock();
	if (!m_prefabEditPath.empty() && (!prefabEditScene || newScene != prefabEditScene))
	{
		if (prefabEditScene && sceneManager.GetScene(prefabEditScene->GetName()) == prefabEditScene)
		{
			sceneManager.UnloadScene(prefabEditScene->GetName());
		}

		m_prefabEditScene.reset();
		m_prefabEditPreviousScene.reset();
		m_prefabEditPath.clear();
	}

	m_interactionState.ClearNodeSelection();

	newScene = sceneManager.GetScene(p_sceneName);
	sceneManager.ActivateScene(p_sceneName); // TODO: (SCENE) Set active is not set active??

	if (!newScene)
	{
		throw std::runtime_error("Could not load scene: " + p_sceneName);
	}

	if (newScene != m_prefabEditScene.lock())
	{
		EditorConfig::StoreString("Editor.MainScene", p_sceneName);
	}
	m_selectedScene = newScene;
}

std::weak_ptr<Droplet::Scene::Scene> EditorContext::CreateNewScene(std::string p_sceneName)
{
	return m_engine.GetSceneManager().LoadScene(p_sceneName);
}

void EditorContext::OpenPrefabForEditing(const std::string &p_prefabPath)
{
	const std::string relativePrefabPath = NormalizePrefabRelativePath(p_prefabPath);
	if (relativePrefabPath.empty() || relativePrefabPath == ".")
	{
		throw std::invalid_argument("Cannot open a prefab without a valid file path.");
	}

	auto &sceneManager = m_engine.GetSceneManager();
	auto activeScene = GetActiveScene().lock();
	if (!IsEditingPrefab())
	{
		m_prefabEditPreviousScene = activeScene;
	}

	if (activeScene && activeScene->IsActive())
	{
		sceneManager.DeactivateScene(activeScene->GetName());
	}

	std::string editSceneName;
	if (auto existingEditScene = m_prefabEditScene.lock();
		existingEditScene && sceneManager.GetScene(existingEditScene->GetName()) == existingEditScene)
	{
		editSceneName = existingEditScene->GetName();
	}

	if (editSceneName.empty())
	{
		for (std::size_t index = 0;; ++index)
		{
			editSceneName = "__PrefabEditor_" + std::to_string(index);
			if (!sceneManager.GetScene(editSceneName))
			{
				break;
			}
		}
	}

	auto editScene = CreateNewScene(editSceneName).lock();
	if (!editScene)
	{
		throw std::runtime_error("Could not create a temporary prefab-edit scene.");
	}

	const auto prefabNode = editScene->LoadNodeFromFile(relativePrefabPath);
	m_prefabEditScene = editScene;
	m_prefabEditPath = prefabNode->GetPrefabPath();
	SetActiveScene(editSceneName);
}

void EditorContext::ClosePrefabEditing()
{
	if (!IsEditingPrefab())
	{
		return;
	}

	const auto previousScene = m_prefabEditPreviousScene.lock();
	if (!previousScene)
	{
		throw std::runtime_error("Cannot close prefab editing because the previous scene is no longer loaded.");
	}

	auto &sceneManager = m_engine.GetSceneManager();
	if (sceneManager.GetScene(previousScene->GetName()) != previousScene)
	{
		throw std::runtime_error("Cannot close prefab editing because the previous scene is no longer loaded.");
	}

	SetActiveScene(previousScene->GetName());
}

void EditorContext::SavePrefab(Droplet::Scene::Node &p_node)
{
	if (!p_node.IsPrefab())
	{
		throw std::invalid_argument("Cannot overwrite a prefab file from a non-prefab node.");
	}

	SaveNode(GetPrefabFilePath(p_node.GetPrefabPath()).string(), p_node);
}

bool EditorContext::IsEditingPrefab() const
{
	const auto scene = m_selectedScene.lock();
	const auto prefabEditScene = m_prefabEditScene.lock();
	return !m_prefabEditPath.empty() &&
		scene &&
		scene == prefabEditScene &&
		scene->IsActive();
}

bool EditorContext::IsPrefabEditPreviousScene(const std::string &p_sceneName) const
{
	const auto previousScene = m_prefabEditPreviousScene.lock();
	return IsEditingPrefab() && previousScene && previousScene->GetName() == p_sceneName;
}

void EditorContext::SaveScene(const std::string &p_filepath)
{
	if (IsEditingPrefab())
	{
		const auto scene = m_selectedScene.lock();
		if (!scene || scene->GetRoots().size() != 1)
		{
			throw std::runtime_error("The temporary prefab-edit scene must contain exactly one root node.");
		}

		SaveNode(GetPrefabFilePath(m_prefabEditPath).string(), *scene->GetRoots().front());
		return;
	}

	std::string relativePath = std::filesystem::path(p_filepath).lexically_relative(ROOT_PATH "/GameData/Scenes").generic_string();

	ViewOverlayUI::QueueOverlay([=]() {
		ImGui::SetNextWindowBgAlpha(0.5f);
		ImGui::BeginChild("SceneSavedWindow", ImVec2(0, 0),
			ImGuiChildFlags_AutoResizeX | ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_AlwaysAutoResize,
			ImGuiWindowFlags_NoResize
		);
		ImGui::SetWindowFontScale(1.75f);
		ImGui::Text("Saved to '%s'", relativePath.c_str());
		ImGui::EndChild();

	}, 3.0f);

	m_engine.GetSceneManager().SerializeToFile(GetActiveScene().lock(), p_filepath);
}

void EditorContext::LoadFromFile( const std::string &p_filepath)
{
	ClearUndoHistory();
	m_engine.GetSceneManager().LoadFromFile(p_filepath);
}

void EditorContext::SaveNode(const std::string &p_filepath, Droplet::Scene::Node &p_node)
{
	std::string relativePath = std::filesystem::path(p_filepath).lexically_relative(ROOT_PATH "/GameData/Prefabs").generic_string();

	ViewOverlayUI::QueueOverlay([=]() {
		ImGui::SetNextWindowBgAlpha(0.5f);
		ImGui::BeginChild("PrefabSavedWindow", ImVec2(0, 0),
			ImGuiChildFlags_AutoResizeX | ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_AlwaysAutoResize,
			ImGuiWindowFlags_NoResize
		);
		ImGui::SetWindowFontScale(1.75f);
		ImGui::Text("Saved to '%s'", relativePath.c_str());
		ImGui::EndChild();

		}, 3.0f);

	m_engine.GetSceneManager().SerializeNodeToFile(p_node, p_filepath);
}

void EditorContext::LoadNodeFromFile(std::string &p_filepath, std::optional<glm::vec3> p_overridePosition)
{
	const std::shared_ptr<Droplet::Scene::Node> node = GetActiveScene().lock()->LoadNodeFromFile(p_filepath, p_overridePosition);
	m_undoRecorder.RecordNodeCreated(node);
}

Scene::EditorCamera &EditorContext::GetEditorCamera()
{
	return m_editorCamera;
}

Scene::EditorCameraController &EditorContext::GetEditorCameraController()
{
	return m_editorCameraController;
}

Droplet::Editor::EditorContext *Droplet::Scene::Component::GetEditorContext() const
{
	const auto scene = TryGetScene();
	const auto sceneManager = scene ? scene->GetSceneManager() : nullptr;
	return sceneManager ? sceneManager->GetEditorContext() : nullptr;
}

Droplet::Editor::EditorContext *Droplet::Scene::Behaviour::GetEditorContext() const
{
	return m_sceneManager ? m_sceneManager->GetEditorContext() : nullptr;
}

std::weak_ptr<Droplet::Scene::Scene> EditorContext::GetActiveScene()
{
	if (m_selectedScene.expired())
	{
		return {};
	}

	if (m_selectedScene.lock()->IsActive())
	{
		return m_selectedScene;
	}

	std::weak_ptr<Droplet::Scene::Scene> firstActiveScene = {};

	for (const auto &sceneWeak : m_engine.GetSceneManager().GetActiveScenes())
	{
		auto scene = sceneWeak.lock();
		if (!scene)
		{
			continue;
		}

		firstActiveScene = scene;
		break;
	}

	if (firstActiveScene.expired())
	{
		return m_selectedScene;
	}

	return firstActiveScene;
}

Droplet::Audio::AudioSystem& EditorContext::GetAudioSystem()
{
	return  Audio::AudioSystem::GetInstance();
}

InteractionState &EditorContext::GetInteractionState()
{
	return m_interactionState;
}

Droplet::Engine &EditorContext::GetEngine()
{
	return m_engine;
}

void EditorContext::EnterPlayMode()
{
	if (m_isInPlayMode)
	{
		return; // Already in play mode
	}

	m_isInPlayMode = true;
	ClearUndoHistory();
	m_isPaused = false;

	// Fetch list of currently loaded and active scenes
	auto &sceneManager = m_engine.GetSceneManager();
	auto &loadedScenes = sceneManager.GetScenes();

	// Store the current state of each loaded scene
	m_sceneStatesOnPlay.clear();
	for (const auto &[name, scene] : loadedScenes)
	{
		SceneState &state = m_sceneStatesOnPlay[name];

		state.isActive = scene->IsActive();
		state.isMain = (scene == GetActiveScene().lock());

		state.json = state.serializer.SerializeScene(scene);
	}

	EngineFlagsOwner::SetUpdateFlags(UpdateFlags::PlayModeFlags);

	Audio::AudioSystem::GetInstance().SetMode(true); // Notify AudioSystem
}

void EditorContext::PausePlayMode()
{
	if (!m_isInPlayMode)
	{
		return; // Not in play mode
	}

	if (m_isPaused)
	{
		bool gameIsPaused = EngineFlagsOwner::IsUpdateFlagSet(UpdateFlags::GamePaused);
		
		const UpdateFlags flags = gameIsPaused ? UpdateFlags::PlayModeFlags | UpdateFlags::GamePaused : UpdateFlags::PlayModeFlags; // Restore the GamePaused flag
		
		EngineFlagsOwner::SetUpdateFlags(flags);
		m_isPaused = false;
	}
	else
	{
		const bool gameIsPaused = EngineFlagsOwner::IsUpdateFlagSet(UpdateFlags::GamePaused);

		auto flags = UpdateFlags::EditorFlags;
		flags |= UpdateFlags::InPlayMode;		// Enable InPlayMode flag so that the game state is preserved when paused
		flags &= ~UpdateFlags::SkipAutoRender;	// Disable SkipAutoRender flag so that the game state is still rendered while paused
		flags |= gameIsPaused ? UpdateFlags::GamePaused : UpdateFlags::None; // Restore the GamePaused flag

		EngineFlagsOwner::SetUpdateFlags(flags);
		m_isPaused = true;
	}

	Audio::AudioSystem::GetInstance().SetGamePaused(m_isPaused);
}

void EditorContext::ExitPlayMode()
{
	if (!m_isInPlayMode)
	{
		return; // Not in play mode
	}

	ClearUndoHistory();
	EngineFlagsOwner::SetUpdateFlags(UpdateFlags::EditorFlags);
	m_isInPlayMode = false;
	m_isPaused = false;

	auto &sceneManager = m_engine.GetSceneManager();

	// Unload all scenes
	std::unordered_map<std::string, std::shared_ptr<Droplet::Scene::Scene>> loadedScenes = sceneManager.GetScenes();
	if (!loadedScenes.empty())
	{
		for (const auto &[name, scene] : loadedScenes)
		{
			sceneManager.UnloadScene(name);
		}
	}

	// Restore to the state of each scene before entering play mode
	for (auto &[name, state] : m_sceneStatesOnPlay)
	{
		auto scene = CreateNewScene(name);
		state.serializer.DeserializeScene(state.json, scene.lock());

		if (state.isActive != scene.lock()->IsActive())
		{
			if (state.isActive)
			{
				sceneManager.ActivateScene(name);
			}
			else
			{
				sceneManager.DeactivateScene(name);
			}
		}

		if (state.isMain)
		{
			SetActiveScene(name);
		}
	}

	m_sceneStatesOnPlay.clear();

	Audio::AudioSystem::GetInstance().SetMode(false); // Notify AudioSystem
}

bool EditorContext::Undo()
{
	if (m_isInPlayMode)
	{
		return false;
	}

	// Changes still in progress become a step first, so the undo reverts them and not an older change
	m_undoRecorder.Flush();

	if (!m_undoStack.CanUndo())
	{
		m_undoRecorder.Reset();
		return false;
	}

	try
	{
		m_undoStack.Undo();
	}
	catch (const std::exception &p_error)
	{
		m_undoStack.Clear();
		Droplet::Debug::Log(Droplet::Debug::LogType::Error, std::string("Undo failed, the undo history was cleared: ") + p_error.what());
	}

	// Snapshots taken before the undo describe the old state, so they must not be committed afterwards
	m_undoRecorder.Reset();
	return true;
}

bool EditorContext::Redo()
{
	if (m_isInPlayMode)
	{
		return false;
	}

	// A change still in progress is a new change, which clears the redo history
	m_undoRecorder.Flush();

	if (!m_undoStack.CanRedo())
	{
		m_undoRecorder.Reset();
		return false;
	}

	try
	{
		m_undoStack.Redo();
	}
	catch (const std::exception &p_error)
	{
		m_undoStack.Clear();
		Droplet::Debug::Log(Droplet::Debug::LogType::Error, std::string("Redo failed, the undo history was cleared: ") + p_error.what());
	}

	m_undoRecorder.Reset();
	return true;
}

void EditorContext::ClearUndoHistory()
{
	m_undoStack.Clear();
	m_undoRecorder.Reset();
}

void EditorContext::BeginEditFrame()
{
	m_undoStack.SetMaxSteps(static_cast<std::size_t>(std::clamp(
		EditorConfig::LoadInt("Editor.UndoSteps", UndoStepsDefault), 1, UndoStepsMax)));

	if (m_isInPlayMode)
	{
		m_undoRecorder.Reset();
		return;
	}

	m_undoRecorder.BeginFrame(m_inspectedNode);
}

void EditorContext::EndEditFrame()
{
	if (m_isInPlayMode)
	{
		m_undoRecorder.Reset();
		return;
	}

	m_undoRecorder.EndFrame();
}

