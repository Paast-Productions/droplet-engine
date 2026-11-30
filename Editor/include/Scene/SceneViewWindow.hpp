#pragma once
#include <vector>
#include <memory>
#include <Ray.hpp>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <EditorWindow.hpp>
#include <EditorCamera.hpp>
#include <EditorCameraController.hpp>
#include <InteractionState.hpp>
#include <EditorContext.hpp>
#include <Common/RenderDesc.hpp>
#include <Engine.hpp>

namespace Droplet::Editor::Scene
{
	/// @brief Represents the scene view window in the editor, which displays the camera view and handles editor camera interactions.
	class SceneViewWindow : public EditorWindow
	{
	public:
		/// @brief Constructor with a pointer to the editor context
		/// @param p_editorContext is a pointer that holds information about scene, camera, interactions and renderer
		SceneViewWindow(EditorContext *p_editorContext) : EditorWindow(p_editorContext) {}
		~SceneViewWindow();

		bool IsRenderingGameView() const { return m_renderingGameView; }

	protected:

		/// @brief Initializes the scene view window and sets its name.
		void InitImpl() override;

		void RenderToolbar() override;

		/// @brief Renders the editor camera view and handles user interactions within the scene view window.
		void RenderImpl() override;

	private:
		bool m_renderingGameView = false;
		bool m_useEditorCameraInPlayMode = false;

		/// @brief Variable that controls to lock the camera or not
		bool m_cameraLookToggled = false;
		bool m_hoveringGizmo = false;
		bool m_usingGizmo = false;
		bool m_hoveringSceneView = false;
		bool m_hoveringPlayButton = false;
		std::shared_ptr<Droplet::Scene::Node> m_prefabPreviewNode;
		std::weak_ptr<Droplet::Scene::Scene> m_prefabPreviewScene;

		/// @brief Gizmo matrix for a multi-node selection, kept between frames while the gizmo is in use
		glm::mat4 m_groupGizmoMatrix = glm::mat4(1.0f);
		/// @brief Aggregate selection bounds (min, max) relative to the group gizmo matrix
		glm::vec3 m_groupGizmoBounds[2] = { glm::vec3(-0.5f), glm::vec3(0.5f) };
		bool m_groupGizmoActive = false;
		/// @brief Unsnapped gizmo matrix kept between frames while absolute snapping is in use
		glm::mat4 m_gizmoRawMatrix = glm::mat4(1.0f);
		
		/// @brief Bool indicating whether the SDL Window has been resized
		bool m_hasBeenResized = true;

		/// @brief Camera navigation drag currently in progress
		enum class CameraDrag { None, Orbit, Pan };
		CameraDrag m_cameraDrag = CameraDrag::None;
		glm::vec3 m_cameraPivot = glm::vec3(0.0f);
		float m_cameraPivotRadius = 8.0f;

		bool m_wrapMouse = false;
		int m_skipMouseDeltas = 0;

		/// @brief Camera snapping
		glm::vec3 m_cameraSnapPos = glm::vec3(0.0f);
		glm::vec3 m_cameraSnapDir = glm::vec3(0.0f, 0.0f, 1.0f);
		float m_cameraSnapRadius = 8.0f;

		glm::vec4 m_sceneViewRect = { 0,0,0,0 };

		void RenderEditorView();

		void RenderGameView();

		void RenderPlayControls(ImVec2 p_sceneViewMin, ImVec2 p_sceneViewSize);

		void RemovePrefabPreview();

		/// @brief Handles resource drags over the scene view. Hovering a node that accepts the resources highlights it, while meshes over
		/// empty space or non-accepting nodes spawn a preview node that is committed on release.
		/// @return True if the preview node should be kept this frame.
		bool HandleResourceDrop(const ImVec2 &p_imageMin, const ImVec2 &p_imageMax);

		void FocusCameraOnSelection();

		/// @brief Renders the ImGuizmo gizmo for manipulating objects in the scene view.
		/// @param p_sceneViewMin The minimum coordinates of the scene view rectangle.
		/// @param p_sceneViewMax The maximum coordinates of the scene view rectangle.
		void RenderImGuizmo(ImVec2 p_sceneViewMin, ImVec2 p_sceneViewMax);

		/// @brief Renders the overlay queue for the scene view, which may include UI elements or debug information.
		/// @note Any part of the editor may queue overlay elements to be drawn on top of the scene view, and this function handles their rendering.
		void RenderOverlayQueue();

		/// @brief Handles the editor camera controls that operate on the current selection:
		/// F focuses the selection, Alt + LMB drag orbits around it, MMB drag pans in the plane perpendicular to the
		/// camera's forward direction, and the scroll wheel moves the camera along its forward axis.
		/// Does nothing that depends on a selection when the selection is empty.
		/// @param p_viewWidth Width of the camera view in pixels, used to scale panning.
		void ProcessCameraControls(float p_viewWidth);
		
		/// @brief Updates the SceneViews render target to match the cameraSize
		/// @param p_width The width of the render target
		/// @param p_height The height of the render target
		void UpdateRenderTarget(uint32_t p_width, uint32_t p_height) const;

		void SetCameraPivot(const glm::vec3 &p_pivot, float p_radius);
		void SetCameraPivotPoint(const glm::vec3 &p_pivot); // Is it even needed?
		void ApplyCameraPivot();
		void DrawCameraPivot() const;


	};
}