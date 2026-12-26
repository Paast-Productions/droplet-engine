#pragma once
#include "InteractionState.hpp"
#include "SceneSystem/Scene.hpp"
#include <Common/Camera.hpp>
#include <Scene/EditorCamera.hpp>
#include <Scene/EditorCameraController.hpp>
#include <Engine/Engine.hpp>
#include <SceneSystem/Node.hpp>
#include <SceneSerializer.hpp>
#include <Undo/UndoStack.hpp>
#include <Undo/UndoRecorder.hpp>
#include <Math/Bounds/Ray.hpp>

#include <optional>

namespace Droplet::Scene
{
	class CameraComponent;
}

namespace Droplet::Editor
{

	struct AudioMixerEditorState
	{
		std::optional <std::uint64_t> selectedAudioBusID;
	};

	/// @brief A class that holds the information of active Scene, Renderer, EditorCamera and controller 
	class EditorContext 
	{
	public:
		/// @brief The number of undo steps kept when the config has no value, and the largest number the setting accepts.
		static constexpr int UndoStepsDefault = 100;
		static constexpr int UndoStepsMax = 1000;

		/// @brief Constructor that holds a reference to the rendering pipeline
		/// @param p_engine The renderer of the rendering pipeline
		EditorContext(Droplet::Engine &p_engine);
		~EditorContext();

		/// @brief Get the engine.
		/// @return A reference to the engine that this context is associated with.
		[[nodiscard]] Droplet::Engine &GetEngine();
		
		/// @brief Get the EditorCamera
		/// @returns The Camera of the sceneView
		[[nodiscard]] Scene::EditorCamera &GetEditorCamera();

		/// @brief Get the EditorCameraController
		/// @returns The class that controls the camera movement in sceneView
		[[nodiscard]] Scene::EditorCameraController &GetEditorCameraController();

		/// @brief Get the InteractionState
		/// @returns InteractionState
		[[nodiscard]] InteractionState &GetInteractionState();

		/// @brief Get the active scene
		/// @returns A scene from scenemanager
		[[nodiscard]] std::weak_ptr<Droplet::Scene::Scene> GetActiveScene();

		/// @brief Gets the scene currently focused by the editor.
		/// @return The focused scene, or an empty weak pointer if none is available.
		[[nodiscard]] std::weak_ptr<Droplet::Scene::Scene> GetFocusedScene() { return GetActiveScene(); }

		/// @brief Gets the nodes currently selected in the editor.
		/// @return The selected nodes.
		[[nodiscard]] std::vector<std::weak_ptr<Droplet::Scene::Node>> GetSelectedNodes() const
		{
			return m_interactionState.GetSelectedNodes();
		}

		/// @brief Gets the most recent mouse ray over the editor scene view.
		[[nodiscard]] std::optional<Math::Ray> GetSceneViewMouseRay() const { return m_sceneViewMouseRay; }
		void SetSceneViewMouseRay(std::optional<Math::Ray> p_ray) { m_sceneViewMouseRay = p_ray; }

		/// @brief Get the mixer
		/// @return the mixer
		[[nodiscard]] Audio::AudioSystem &GetAudioSystem();

		AudioMixerEditorState &GetAudioMixerState() { return m_selectedBus; }
		/// @breif Lets the context set a new active scene
		/// @param p_sceneName The name of the scene to set as active
		void SetActiveScene(std::string p_sceneName);

		/// @brief Creates a fresh new scene
		/// @param p_sceneName scene name
		std::weak_ptr<Droplet::Scene::Scene> CreateNewScene(std::string p_sceneName);

		/// @brief Opens a prefab in an isolated temporary scene for editing.
		/// @param p_prefabPath Absolute path or path relative to GameData/Prefabs.
		void OpenPrefabForEditing(const std::string &p_prefabPath);

		/// @brief Closes prefab-edit mode and returns to the scene active before the prefab was opened.
		void ClosePrefabEditing();

		/// @brief Saves changes to a node's existing prefab file.
		/// @param p_node The prefab node to overwrite.
		void SavePrefab(Droplet::Scene::Node &p_node);

		/// @brief Checks whether the active scene is the temporary prefab-edit scene.
		[[nodiscard]] bool IsEditingPrefab() const;

		/// @brief Checks whether a scene is the one to restore when closing prefab editing.
		[[nodiscard]] bool IsPrefabEditPreviousScene(const std::string &p_sceneName) const;
		
		/// @brief Serializes the scene
		/// @param filepath filepath
		void SaveScene(const std::string &filepath);

		/// @brief Loads a scene from a file
		/// @param p_filepath Filepath
		void LoadFromFile(const std::string &p_filepath);

		/// @brief Serializes a node
		/// @param filepath Filepath to save node to
		/// @param p_node The node to serialize
		void SaveNode(const std::string &filepath, Droplet::Scene::Node &p_node);

		/// @brief Loads a node from a pre-existing file
		/// @param filepath File
		void LoadNodeFromFile(std::string &filepath, std::optional<glm::vec3> p_overridePosition = std::nullopt);

		/// @brief Sets the game camera for the editor context.
		/// This determines which camera is used for rendering the game view within the editor.
		/// @param p_gameCamera A weak pointer to the CameraComponent that should be used as the game camera.
		void SetGameCamera(std::weak_ptr<Droplet::Scene::CameraComponent> p_gameCamera) { m_gameCamera = p_gameCamera; }

		/// @brief Gets the current game camera for the editor context.
		/// @return A weak pointer to the CameraComponent that is currently set as the game camera.
		[[nodiscard]] std::weak_ptr<Droplet::Scene::CameraComponent> GetGameCamera() { return m_gameCamera; }

		void QueueEditorCamera(const Common::CameraRenderData &p_camRenderData) { m_camsToRender.push_back(p_camRenderData); }
		[[nodiscard]] const std::vector<Common::CameraRenderData> &GetQueuedEditorCameras() const { return m_camsToRender; }
		void ClearQueuedEditorCameras() { m_camsToRender.clear(); }

		void SetNodeScrollFocus(const std::weak_ptr<Droplet::Scene::Node> &p_node) { m_scrollFocusNode = p_node; }
		[[nodiscard]] std::weak_ptr<Droplet::Scene::Node> GetNodeScrollFocus() const { return m_scrollFocusNode; }

		void SetFocusCameraOnSelection(bool p_focus) { m_focusCameraOnSelection = p_focus; }
		[[nodiscard]] bool ShouldFocusCameraOnSelection() const { return m_focusCameraOnSelection; }

		void EnterPlayMode();
		void PausePlayMode();
		void ExitPlayMode();

		bool IsInPlayMode() const { return m_isInPlayMode; }
		bool IsPaused() const { return m_isPaused; }

		/// @brief Gets the undo history of the editor.
		[[nodiscard]] UndoStack &GetUndoStack() { return m_undoStack; }

		/// @brief Gets the recorder that turns editor changes into undo steps.
		/// Structural changes must be reported to it before they are applied.
		[[nodiscard]] UndoRecorder &GetUndoRecorder() { return m_undoRecorder; }

		/// @brief Checks whether there is a change to undo. Changes are not recorded in play mode.
		[[nodiscard]] bool CanUndo() const { return !m_isInPlayMode && m_undoStack.CanUndo(); }

		/// @brief Checks whether there is a change to redo. Changes are not recorded in play mode.
		[[nodiscard]] bool CanRedo() const { return !m_isInPlayMode && m_undoStack.CanRedo(); }

		/// @brief Undoes the most recent change.
		/// @return True if a change was undone.
		bool Undo();

		/// @brief Redoes the most recently undone change.
		/// @return True if a change was redone.
		bool Redo();

		/// @brief Removes all undo and redo steps. Called whenever the scenes are replaced, since the steps refer to their nodes.
		void ClearUndoHistory();

		/// @brief Sets the node shown in the node inspector. Its components are tracked for undo.
		void SetInspectedNode(const std::weak_ptr<Droplet::Scene::Node> &p_node) { m_inspectedNode = p_node; }

		/// @brief Starts tracking the changes of the frame. Call after the ImGui frame has started and before the windows are rendered.
		void BeginEditFrame();

		/// @brief Records the changes of the frame. Call after the windows are rendered.
		void EndEditFrame();


	private:
		Droplet::Engine &m_engine;
		InteractionState m_interactionState;
		UndoStack m_undoStack;
		UndoRecorder m_undoRecorder;
		Scene::EditorCamera m_editorCamera;
		Scene::EditorCameraController m_editorCameraController;
		std::weak_ptr<Droplet::Scene::Scene> m_selectedScene;
		std::weak_ptr<Droplet::Scene::Scene> m_prefabEditScene;
		std::weak_ptr<Droplet::Scene::Scene> m_prefabEditPreviousScene;
		std::string m_prefabEditPath;

		std::weak_ptr<Droplet::Scene::CameraComponent> m_gameCamera{};

		std::vector<Common::CameraRenderData> m_camsToRender;
		std::optional<Math::Ray> m_sceneViewMouseRay;

		std::weak_ptr<Droplet::Scene::Node> m_scrollFocusNode;
		std::weak_ptr<Droplet::Scene::Node> m_inspectedNode;
		bool m_focusCameraOnSelection{ false };
		
		//Audio::AudioSystem m_audioSystem;
		AudioMixerEditorState m_selectedBus;

		struct SceneState
		{
			Droplet::Scene::SceneSerializer serializer;
			nlohmann::json json;
			bool isActive;
			bool isMain;
		};

		std::unordered_map<std::string, SceneState> m_sceneStatesOnPlay;
		bool m_isInPlayMode{ false };
		bool m_isPaused{ false };
	};
}