#include "SceneViewWindow.hpp"
#include <Editor/ViewOverlayUI.hpp> // TODO: (BEYOND OUR PAY GRADE) Clean whatever this mess is
#include <Math/Bounds/Intersection.hpp>
#include <Math/Bounds/Conversion.hpp>
#include <SceneSystem/Scene.hpp>
#include <ImGuizmo/ImGuizmo.h>
#include <tracy/public/tracy/Tracy.hpp>
#include <EditorConfig.hpp>
#include <EditorShortcuts.hpp>
#include <TransformSnapping.hpp>
#include <Engine/EngineFlags.hpp>
#include <IconFontCppHeaders/IconsLucide.h>
#include <cmath>
#include <algorithm>
#include <chrono>
#include <iostream>
#include <Graphics/Debug/DebugDraw.hpp>
#include <ImGuiUtils.hpp>
#include <SceneSystem/Components/Render/CameraComponent.hpp>
#include <Scene/ResourceDropTarget.hpp>
#include <Common/DisplayedTargets.hpp>

using namespace Droplet;
using namespace Droplet::Editor;
using namespace Droplet::Editor::Scene;
using namespace Droplet::Common;
using namespace Droplet::Graphics::Debug;

namespace
{
	static int s_rollingFrameTimeQueueCount = 250;
	static std::vector<float> s_rollingFrameTimeQueue;
	static std::vector<float> s_frameTimes;

	float GetFPSDisplayNum()
	{
		static float s_frameTimeCollectTimer = 0.0f;
		static float s_frameTimeCollectInterval = 0.2f;
		static float s_lastFPSAvg = 0.0f;

		float dT = ImGui::GetIO().DeltaTime;

		s_frameTimeCollectTimer += dT;
		s_frameTimes.push_back(dT);

		if (s_frameTimeCollectTimer >= s_frameTimeCollectInterval)
		{
			s_frameTimeCollectTimer -= s_frameTimeCollectInterval;

			float frameTimeSum = 0.0f;
			for (float frameTime : s_frameTimes)
			{
				frameTimeSum += frameTime;
			}

			s_lastFPSAvg = s_frameTimes.empty() ? 0.0f : ((float)s_frameTimes.size() / frameTimeSum);
			s_frameTimes.clear();
		}

		if (s_rollingFrameTimeQueue.size() > (s_rollingFrameTimeQueueCount - 1))
		{
			s_rollingFrameTimeQueue.erase(s_rollingFrameTimeQueue.begin());
		}
		s_rollingFrameTimeQueue.push_back(dT);

		return s_lastFPSAvg;
	}

	using DScene = Droplet::Scene::Scene;
	using DNode = Droplet::Scene::Node;
	using DTransform = Droplet::Scene::Transform;

	std::vector<std::weak_ptr<DNode>> GetPreviewIgnoredNodes(const std::shared_ptr<DNode> &p_previewNode)
	{
		std::vector<std::weak_ptr<DNode>> ignoredNodes;
		if (p_previewNode)
		{
			auto children = p_previewNode->GetChildren(true);

			ignoredNodes.reserve(children.size() + 1);
			for (const auto &child : children)
			{
				ignoredNodes.push_back(child);
			}

			ignoredNodes.push_back(p_previewNode);
		}

		return ignoredNodes;
	}

	/// @brief Gets the selected nodes that are valid for manipulation, excluding nodes whose ancestor is also selected
	/// (those follow their ancestor, and would otherwise be transformed twice).
	std::vector<std::weak_ptr<DNode>> GetManipulatableSelection(
		const std::vector<std::weak_ptr<DNode>> &p_selected)
	{
		std::vector<std::weak_ptr<DNode>> result;

		for (const auto &weakNode : p_selected)
		{
			auto node = weakNode.lock();
			if (!node || !node->GetBounds())
			{
				continue;
			}

			bool ancestorSelected = false;

			for (auto parent = node->GetParent().lock();
				parent;
				parent = parent->GetParent().lock())
			{
				const bool selected = std::any_of(
					p_selected.begin(),
					p_selected.end(),
					[&parent](const std::weak_ptr<DNode> &p_candidate)
					{
						return p_candidate.lock() == parent;
					});

				if (selected)
				{
					ancestorSelected = true;
					break;
				}
			}

			if (!ancestorSelected)
			{
				result.push_back(node);
			}
		}

		return result;
	}

	/// @brief Computes the world-space AABB (min, max) enclosing the world-space bounds of all given nodes.
	bool ComputeWorldBounds(const std::vector<std::weak_ptr<DNode>> &p_nodes, glm::vec3 &p_min, glm::vec3 &p_max)
	{
		bool any = false;

		for (const auto &node : p_nodes)
		{
			if (!node.lock() || !node.lock()->GetBounds())
			{
				continue;
			}

			Droplet::Math::OBB obb = node.lock()->GetBounds()->GetTransformedOBB(node.lock()->GetTransform().GetMatrix(DTransform::Space::World));
			glm::vec3 corners[8];
			obb.GetCorners(corners);

			for (const glm::vec3 &corner : corners)
			{
				p_min = any ? glm::min(p_min, corner) : corner;
				p_max = any ? glm::max(p_max, corner) : corner;
				any = true;
			}
		}

		return any;
	}

	/// @brief Computes the world-space center and bounding radius of the given nodes. Nodes without bounds contribute
	/// their world position. Returns false if there are no valid nodes.
	bool ComputeFocusSphere(const std::vector<std::weak_ptr<DNode>> &p_nodes, glm::vec3 &p_center, float &p_radius)
	{
		glm::vec3 boundsMin{}, boundsMax{};
		bool any = ComputeWorldBounds(p_nodes, boundsMin, boundsMax);

		for (const auto &node : p_nodes)
		{
			if (!node.lock() || node.lock()->GetBounds())
			{
				continue;
			}

			glm::vec3 position = node.lock()->GetTransform().GetMatrix(DTransform::Space::World)[3];
			boundsMin = any ? glm::min(boundsMin, position) : position;
			boundsMax = any ? glm::max(boundsMax, position) : position;
			any = true;
		}

		if (!any)
		{
			return false;
		}

		p_center = (boundsMin + boundsMax) * 0.5f;
		p_radius = glm::length(boundsMax - boundsMin) * 0.5f;
		return std::isfinite(p_radius) && std::isfinite(p_center.x) && std::isfinite(p_center.y) && std::isfinite(p_center.z);
	}

	/// @brief Wraps the mouse cursor within the given rectangle. Returns true if the cursor was wrapped.
	bool WrapMouseWithinRect(ImVec4 p_sceneViewRect)
	{
		GameInput &input = GameInput::Get();

		ImVec2 cursorPos = ImGui::GetIO().MousePos;

		float margin = 1.0f; // Margin to prevent the cursor from being exactly on the edge

		bool isCursorOutsideLeft =		cursorPos.x < (p_sceneViewRect.x + margin);
		bool isCursorOutsideRight =		cursorPos.x > (p_sceneViewRect.z - margin);
		bool isCursorOutsideTop =		cursorPos.y < (p_sceneViewRect.y + margin);
		bool isCursorOutsideBottom =	cursorPos.y > (p_sceneViewRect.w - margin);

		if (!isCursorOutsideLeft && !isCursorOutsideRight && !isCursorOutsideTop && !isCursorOutsideBottom)
		{
			return false; // Cursor is inside the rectangle, no wrapping needed
		}

		float wrappedX = cursorPos.x;
		float wrappedY = cursorPos.y;
		
		ImGuiViewport *viewport = ImGui::GetWindowViewport();
		SDL_Window *sceneWindow = nullptr;

		if (viewport)
		{
			SDL_WindowID windowID = static_cast<SDL_WindowID>(reinterpret_cast<uintptr_t>(viewport->PlatformHandle));
			sceneWindow = SDL_GetWindowFromID(windowID);
		}
				
		if (!sceneWindow)
		{
			sceneWindow = input.GetMainWindow();
		}

		int windowX = 0, windowY = 0;

		if (sceneWindow)
		{
			// Add window position offset to the wrapped coordinates
			SDL_GetWindowPosition(sceneWindow, &windowX, &windowY);
		}

		if (isCursorOutsideLeft)
		{
			wrappedX = windowX + p_sceneViewRect.z - margin * 2;
			wrappedY = windowY + cursorPos.y;
		}
		else if (isCursorOutsideRight)
		{
			wrappedX = windowX + p_sceneViewRect.x + margin * 2;
			wrappedY = windowY + cursorPos.y;
		}

		if (isCursorOutsideTop)
		{
			wrappedY = windowY + p_sceneViewRect.w - margin * 2;
			wrappedX = windowX + cursorPos.x;
		}
		else if (isCursorOutsideBottom)
		{
			wrappedY = windowY + p_sceneViewRect.y + margin * 2;
			wrappedX = windowX + cursorPos.x;
		}

		input.SetCursorPosition(sceneWindow, false, wrappedX, wrappedY);
		return true;
	}
}

SceneViewWindow::~SceneViewWindow()
{
	RemovePrefabPreview();
}

void SceneViewWindow::InitImpl()
{
	SetName("Editor View"); 
	ToggleToolbar(true);
	
	// a new id; the renderer creates the image when it first sees it
	m_editorContext->GetEditorCamera().SetTarget(RenderTargetDesc{ .id = GuidUtils::Generate(), .extent = { 720, 720 } });

	EditorCamera &camera = m_editorContext->GetEditorCamera();

	camera.SetPivotRadius(EditorConfig::LoadFloat("Editor.CameraPivotRadius", 8.0f));
	camera.SetPivot(camera.GetPosition() + camera.GetForward() * camera.GetPivotRadius());

	m_useEditorCameraInPlayMode = EditorConfig::LoadBool("Editor.UseEditorCameraInPlayMode", false);
	
	Engine& engine = m_editorContext->GetEngine();
	engine.AddEventListener([&](SDL_Event &event)
	{
		if (event.type == SDL_EVENT_WINDOW_RESIZED)
		{
			m_hasBeenResized = true;
		}
	});
			
}

void SceneViewWindow::RenderToolbar()
{
	if (ImGui::BeginMenu("Edit"))
	{
		if (ImGui::BeginMenu("Space"))
		{
			ImGuizmo::MODE currentMode = (ImGuizmo::MODE)EditorConfig::LoadInt("manipulateSpace", 0);

			if (ImGui::MenuItem("World", nullptr, currentMode == ImGuizmo::WORLD))
			{
				EditorConfig::StoreInt("manipulateSpace", ImGuizmo::WORLD);
			}

			if (ImGui::MenuItem("Local", nullptr, currentMode == ImGuizmo::LOCAL))
			{
				EditorConfig::StoreInt("manipulateSpace", ImGuizmo::LOCAL);
			}

			ImGui::EndMenu();
		}

		if (ImGui::BeginMenu("Operation"))
		{
			ImGuizmo::OPERATION currentOperation = (ImGuizmo::OPERATION)EditorConfig::LoadInt("manipulateOperation");

			ImGuizmo::OPERATION noneOperation = (ImGuizmo::OPERATION)0;
			ImGuizmo::OPERATION translationOperation = ImGuizmo::TRANSLATE;
			ImGuizmo::OPERATION rotationOperation = ImGuizmo::ROTATE_X | ImGuizmo::ROTATE_Y | ImGuizmo::ROTATE_Z;
			ImGuizmo::OPERATION scaleOperation = ImGuizmo::SCALE;
			ImGuizmo::OPERATION boundsOperation = ImGuizmo::BOUNDS;
			ImGuizmo::OPERATION universalOperation = ImGuizmo::UNIVERSAL;

			if (ImGui::MenuItem("None", nullptr, currentOperation == noneOperation))
			{
				EditorConfig::StoreBool("manipulateBounds", false);
				EditorConfig::StoreInt("manipulateOperation", noneOperation);
			}

			if (ImGui::MenuItem("Translation", nullptr, currentOperation == translationOperation))
			{
				EditorConfig::StoreBool("manipulateBounds", false);
				EditorConfig::StoreInt("manipulateOperation", translationOperation);
			}

			if (ImGui::MenuItem("Rotation", nullptr, currentOperation == rotationOperation))
			{
				EditorConfig::StoreBool("manipulateBounds", false);
				EditorConfig::StoreInt("manipulateOperation", rotationOperation);
			}

			if (ImGui::MenuItem("Scale", nullptr, currentOperation == scaleOperation))
			{
				EditorConfig::StoreBool("manipulateBounds", false);
				EditorConfig::StoreInt("manipulateOperation", scaleOperation);
			}

			if (ImGui::MenuItem("Bounds", nullptr, currentOperation == boundsOperation))
			{
				EditorConfig::StoreBool("manipulateBounds", true);
				EditorConfig::StoreInt("manipulateOperation", boundsOperation);
			}

			if (ImGui::MenuItem("Universal", nullptr, currentOperation == universalOperation))
			{
				EditorConfig::StoreBool("manipulateBounds", false);
				EditorConfig::StoreInt("manipulateOperation", universalOperation);
			}

			ImGui::EndMenu();
		}

		bool keepTransformOnCopy = EditorConfig::LoadBool("KeepTransformOnCopy", true);
		if (ImGui::Checkbox("Keep Transform On Copy-Paste", &keepTransformOnCopy))
		{
			EditorConfig::StoreBool("KeepTransformOnCopy", keepTransformOnCopy);
		}

		float gizmoSize = EditorConfig::LoadFloat("GizmoSize", 0.1f);
		ImGui::SliderFloat("Gizmo size", &gizmoSize, 0.001f, .3f);
		EditorConfig::StoreFloat("GizmoSize", gizmoSize);
		ImGuizmo::SetGizmoSizeClipSpace(gizmoSize);

		ImGui::SeparatorText("Camera");

		if (ImGui::BeginMenu("Camera Snap"))
		{
			ImGui::SeparatorText("Camera Snapping");
			ImGui::DragFloat3("Position", &m_cameraSnapPos.x, 0.02f, -FLT_MAX, FLT_MAX);

			if (ImGui::Button("Save Snap"))
			{
				m_cameraSnapDir = m_editorContext->GetEditorCamera().GetForward();
				m_cameraSnapPos = m_editorContext->GetEditorCamera().GetPivot();
				m_cameraSnapRadius = m_editorContext->GetEditorCamera().GetPivotRadius();
				EditorConfig::StoreVec3("CameraSnap.Position", m_cameraSnapPos);
				EditorConfig::StoreVec3("CameraSnap.Direction", m_cameraSnapDir);
				EditorConfig::StoreFloat("CameraSnap.Radius", m_cameraSnapRadius);
			}
			ImGui::EndMenu();
		}

		// Camera movement speed
		float movementSpeed = m_editorContext->GetEditorCameraController().GetMovementSpeed();
		ImGui::DragFloat("Camera Movement Speed", &movementSpeed, 0.01f, 0.1f);
		m_editorContext->GetEditorCameraController().SetMovementSpeed(movementSpeed);

		// Camera FOV slider
		float fov = m_editorContext->GetEditorCamera().GetFOV();
		ImGui::DragFloat("Camera FOV", &fov, 0.1f, 1.0f, 179.0f);
		m_editorContext->GetEditorCamera().SetFOV(fov);

		ImGui::EndMenu();
	}

	if (ImGui::BeginMenu("View"))
	{
		if (ImGui::Checkbox("Use Editor Camera in Play Mode", &m_useEditorCameraInPlayMode))
		{
			EditorConfig::StoreBool("Editor.UseEditorCameraInPlayMode", m_useEditorCameraInPlayMode);
		}

		Droplet::Common::DrawLayer drawLayerMask = m_editorContext->GetEditorCamera().GetDrawLayerMask();

		if (Droplet::Common::DrawLayerUtility::SetLayerMaskUI("Draw Layer Mask", drawLayerMask))
		{
			m_editorContext->GetEditorCamera().SetDrawLayerMask(drawLayerMask);
		}

		ImGui::Text(
			"Info:\n"
			"    Editor Camera rotates & zooms relative to a pivot point\n"
			"    some distance in front of it. This pivot may be moved by\n"
			"    panning or focusing a selection. The pivot can be seen \n"
			"    while using any camera controls.\n\n"

			"Controls:\n" 
			" - F:             Focus view & pivot on selection\n"
			" - MMB:           Pan along view plane\n"
			" - Alt + LMB:     Rotate around pivot\n"
			" - Scroll:        Move along view normal at constant rate\n"
			" - Alt + Scroll:  Zoom towards pivot\n"
		);

		ImGui::EndMenu();
	}

	if (ImGui::BeginMenu("Snap"))
	{
		TransformSnapSettings snap = TransformSnapSettings::Load();

		ImGui::TextDisabled(snap.enabled ? "Hold Alt to disable snapping" : "Hold Alt to enable snapping");

		bool changed = false;
		changed |= ImGui::Checkbox("Snap Enabled", &snap.enabled);


		int modeIndex = snap.absolute ? 1 : 0;
		if (ImGui::Combo("Snap Mode", &modeIndex, "Increment\0Grid\0"))
		{
			snap.absolute = modeIndex == 1;
			changed = true;
		}

		ImGui::SeparatorText("Increments");

		changed |= ImGui::DragFloat("Position", &snap.translate, 0.01f, 0.001f, FLT_MAX, "%.3f");
		changed |= ImGui::DragFloat("Angle", &snap.rotate, 0.1f, 0.001f, 360.0f, "%.2f");
		changed |= ImGui::DragFloat("Scale", &snap.scale, 0.01f, 0.001f, FLT_MAX, "%.3f");
		changed |= ImGui::DragFloat("Bounds", &snap.bounds, 0.01f, 0.001f, FLT_MAX, "%.3f");

		if (changed)
		{
			snap.Store();
		}

		ImGui::EndMenu();
	}

	ImGui::Separator();

	float fpsDisplayNum = GetFPSDisplayNum();
	static bool s_showFPSGraph = false;

	std::string fpsDisplayText = std::format("{:.0f}", fpsDisplayNum);
	ImGui::Text("FPS: %s", fpsDisplayText.c_str());

	// On click, open the FPS graph window
	if (ImGui::IsMouseHoveringRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax()))
	{
		// Draw a highlight around the FPS text to indicate it's clickable
		ImGui::GetWindowDrawList()->AddRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), IM_COL32(255, 255, 255, 100), 0.0f, 0, 1.0f);

		if (ImGui::IsItemClicked(ImGuiMouseButton_Left))
		{
			s_showFPSGraph = !s_showFPSGraph;
		}
	}

	if (s_showFPSGraph)
	{
		if (ImGui::Begin("FPS Graph", &s_showFPSGraph, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoTitleBar))
		{
			float maxFPS = 0.0f;
			for (size_t i = 0; i < s_rollingFrameTimeQueue.size(); i++)
			{
				float fps = 1.0f / s_rollingFrameTimeQueue[i];
				if (fps > maxFPS)
				{
					maxFPS = fps;
				}
			}

			char buffer[32];
			ImFormatString(buffer, sizeof(buffer), "Max: %.2f", maxFPS);

			ImGui::PlotLines("##Frame Times",
				[](void *data, int idx) -> float {
					const std::vector<float> *frameTimes = static_cast<std::vector<float> *>(data);
					if (idx < 0 || idx >= frameTimes->size())
						return 0.0f;
					return 1.0f / (*frameTimes)[idx];
				},
				static_cast<void *>(&s_rollingFrameTimeQueue),
				s_rollingFrameTimeQueue.size(),
				0,
				buffer,
				0.0f,
				maxFPS * 1.2f,
				ImVec2(0, 80)
			);
		}
		ImGui::End();
	}
}

void SceneViewWindow::RenderImpl()
{
	if (m_editorContext->ShouldFocusCameraOnSelection())
	{
		FocusCameraOnSelection();
		m_editorContext->SetFocusCameraOnSelection(false);
	}

	ImVec2 contentRegion = ImGui::GetContentRegionAvail();
	ImVec2 cursorScreenPos = ImGui::GetCursorScreenPos();
	ImVec2 windowPos = ImGui::GetWindowPos();
	ImVec2 camSize = contentRegion;

	ImVec2 camViewRectMin = {
		cursorScreenPos.x + (contentRegion.x - camSize.x) * 0.5f,
		cursorScreenPos.y + (contentRegion.y - camSize.y) * 0.5f,
	};
	
	m_renderingGameView = false;

	if (EngineFlagsOwner::IsUpdateFlagSet(UpdateFlags::InPlayMode) && !m_useEditorCameraInPlayMode)
	{
		RemovePrefabPreview();
		RenderGameView();
	}
	else
	{
		RenderEditorView();
	}
}

void SceneViewWindow::RenderEditorView()
{
	GameInput &input = GameInput::Get();

	bool imGuiWantKeyboard = ImGui::GetIO().WantTextInput;

	ImVec2 contentRegion = ImGui::GetContentRegionAvail();
	ImVec2 cursorScreenPos = ImGui::GetCursorScreenPos();
	ImVec2 windowPos = ImGui::GetWindowPos();

	ImVec2 camSize = contentRegion;

	ImVec2 camViewRectMin = {
		cursorScreenPos.x + (contentRegion.x - camSize.x) * 0.5f,
		cursorScreenPos.y + (contentRegion.y - camSize.y) * 0.5f,
	};

	ImVec2 camViewRectMax = {
		camViewRectMin.x + camSize.x,
		camViewRectMin.y + camSize.y
	};

	ImVec2 camViewPos = {
		camViewRectMin.x - windowPos.x,
		camViewRectMin.y - windowPos.y
	};

	ImVec2 viewCenter = {
		(camViewRectMin.x + camViewRectMax.x) * 0.5f,
		(camViewRectMin.y + camViewRectMax.y) * 0.5f
	};

	float contentAspect = contentRegion.x / contentRegion.y;
	const Extent2D extent = m_editorContext->GetEditorCamera().GetTarget().extent;

	uint32_t width = static_cast<uint32_t>(contentRegion.x);
	uint32_t height = static_cast<uint32_t>(contentRegion.y);

	// If mouse is released and viewSize is changed, or if the SDL window has been resized, Update the camera and renderTarget
	if (input.MouseReleased(Mouse::LMB) || m_hasBeenResized)
	{
		if (width != extent.width || height != extent.height)
		{
			if (contentRegion.x <= 0.0f || contentRegion.y <= 0.0f)
			{
				return;
			}

			if (input.MouseReleased(Mouse::LMB) || m_hasBeenResized)
			{
				m_editorContext->GetEditorCamera().SetAspect(contentAspect);
				UpdateRenderTarget(width, height);
				
				m_hasBeenResized = false;
			}
		}
		else // In case the SDL resize event triggered, but the extents are unchanged, reset the resize flag.
		{
			m_hasBeenResized = false;
		}
	}

	if (m_cameraLookToggled)
	{
		ImGui::SetNextWindowFocus();
	}

	// Begin the child window that encompasses the camera view.
	ImGui::SetCursorPos(camViewPos);
	ImGui::BeginChild("CameraViewChild", camSize, ImGuiChildFlags_None, ImGuiWindowFlags_NoDecoration);

	// Process shortcut key presses
	if (ImGui::IsWindowFocused() && !m_cameraLookToggled)
	{
		EditorShortcuts::GetInstance().ProcessSceneViewKeyShortcuts(*m_editorContext);
	}

	ImTextureRef camViewTexture = ImTextureRef(Common::ImGuiTextureId(m_editorContext->GetEditorCamera().GetTarget().id));

	// Render the camera view texture to the scene view window
	ImGui::Image(camViewTexture, camSize, ImVec2(0, 0), ImVec2(1, 1));

	m_hoveringSceneView = ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenBlockedByPopup | ImGuiHoveredFlags_AllowWhenBlockedByActiveItem);

	bool isWindowFocused = ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows);

	ImVec2 imageMin = ImGui::GetItemRectMin();
	ImVec2 imageMax = ImGui::GetItemRectMax();

	EditorCamera &camera = m_editorContext->GetEditorCamera();
	const ImVec2 viewSize = { imageMax.x - imageMin.x, imageMax.y - imageMin.y };
	if (m_hoveringSceneView && viewSize.x > 0.0f && viewSize.y > 0.0f)
	{
		const ImVec2 mousePos = ImGui::GetIO().MousePos;
		const glm::vec2 mousePosInView = {
			(mousePos.x - imageMin.x) / viewSize.x,
			(mousePos.y - imageMin.y) / viewSize.y
		};
		m_editorContext->SetSceneViewMouseRay(camera.GetViewRay(mousePosInView));
	}

	bool prefabPreviewHovered = false;

	if (ImGui::BeginDragDropTarget())
	{
		if (const ImGuiPayload *payload = ImGui::AcceptDragDropPayload(
			"PREFAB_PATH",
			ImGuiDragDropFlags_AcceptBeforeDelivery))
		{
			if (payload->Data != nullptr && payload->DataSize > 0)
			{
				const ImVec2 viewSize = { imageMax.x - imageMin.x, imageMax.y - imageMin.y };
				if (viewSize.x > 0.0f && viewSize.y > 0.0f)
				{
					const ImVec2 mousePos = ImGui::GetIO().MousePos;
					const glm::vec2 mousePosInView = {
						(mousePos.x - imageMin.x) / viewSize.x,
						(mousePos.y - imageMin.y) / viewSize.y
					};

					if (auto scene = m_editorContext->GetActiveScene().lock())
					{
						std::vector<std::weak_ptr<DNode>> ignoredNodes = GetPreviewIgnoredNodes(m_prefabPreviewNode);

						const Math::Ray viewRay = camera.GetViewRay(mousePosInView);
						Math::RayHit hit{};
						scene->RaycastNode(viewRay, &hit, &ignoredNodes);

						const glm::vec3 position = hit.didHit
							? hit.point
							: viewRay.pos + viewRay.dir * m_editorContext->GetEditorCamera().GetPivotRadius();

						if (m_prefabPreviewNode && m_prefabPreviewScene.lock() != scene)
						{
							RemovePrefabPreview();
						}

						if (!m_prefabPreviewNode)
						{
							m_prefabPreviewNode = scene->LoadNodeFromFile(
								static_cast<const char *>(payload->Data),
								position
							);
							m_prefabPreviewScene = scene;
						}
						else
						{
							m_prefabPreviewNode->GetTransform().SetPosition(position);
						}

						if (payload->IsDelivery())
						{
							m_editorContext->GetUndoRecorder().RecordNodeCreated(m_prefabPreviewNode);
							m_prefabPreviewNode.reset();
							m_prefabPreviewScene.reset();
						}
						else
						{
							prefabPreviewHovered = true;
						}
					}
				}
			}
		}
		ImGui::EndDragDropTarget();
	}

	const bool resourcePreviewHovered = HandleResourceDrop(imageMin, imageMax);

	if (m_prefabPreviewNode && !prefabPreviewHovered && !resourcePreviewHovered)
	{
		RemovePrefabPreview();
	}

	if (isWindowFocused)
	{
		EditorCameraController &controller = m_editorContext->GetEditorCameraController();

		// Get the mouse position relative to the camera view rect
		ImVec2 mousePos = ImGui::GetIO().MousePos;

		ImVec2 mousePosNormalizedToCamView = {
			(mousePos.x - camViewRectMin.x) / (camViewRectMax.x - camViewRectMin.x),
			(mousePos.y - camViewRectMin.y) / (camViewRectMax.y - camViewRectMin.y)
		};

		ImGuiViewport *viewport = ImGui::GetWindowViewport();

		SDL_Window *sceneWindow = nullptr;

		if (viewport)
		{
			SDL_WindowID windowID = static_cast<SDL_WindowID>(reinterpret_cast<uintptr_t>(viewport->PlatformHandle));
			sceneWindow = SDL_GetWindowFromID(windowID);
		}

		if (m_cameraLookToggled)
		{
			controller.Update();
		}

		// Camera snaping
		bool ctrlPressed = input.KeyHeld(Key::KeyLCTRL) || input.KeyHeld(Key::KeyRCTRL);
		if (input.KeyHeld(Key::KeyZ) && !ctrlPressed && !imGuiWantKeyboard)
		{
			camera.SetOrientation(
				EditorConfig::LoadVec3("CameraSnap.Direction", glm::vec3(0.0f, 0.0f, 1.0f)), 
				glm::vec3(0.0f, 1.0f, 0.0f)
			);

			SetCameraPivot(m_cameraSnapPos, m_cameraSnapRadius);
			ApplyCameraPivot();
		}
	}

	if (m_hoveringSceneView || isWindowFocused)
	{
		if (input.KeyPressed(Key::KeyTab) && !imGuiWantKeyboard)
		{
			m_cameraLookToggled = !m_cameraLookToggled;
			m_editorContext->GetEditorCameraController().CameraLock(m_cameraLookToggled, viewCenter.x - windowPos.x, viewCenter.y - windowPos.y);

			ImGuiViewport *viewport = ImGui::GetWindowViewport();

			SDL_Window *sceneWindow = nullptr;

			if (viewport)
			{
				SDL_WindowID windowID = static_cast<SDL_WindowID>(reinterpret_cast<uintptr_t>(viewport->PlatformHandle));
				sceneWindow = SDL_GetWindowFromID(windowID);
			}

			input.SetCursorPosition(sceneWindow, false, viewCenter.x, viewCenter.y);
		}

		// If press mouse button 5 with node selected, move node to viewed surface
		if (input.MouseHeld(Mouse::MB5))
		{
			const ImVec2 viewSize = { camViewRectMax.x - camViewRectMin.x, camViewRectMax.y - camViewRectMin.y };
			const ImVec2 mousePos = ImGui::GetIO().MousePos;

			const glm::vec2 mousePosInView = glm::vec2(
				(mousePos.x - camViewRectMin.x) / viewSize.x,
				(mousePos.y - camViewRectMin.y) / viewSize.y
			);

			std::shared_ptr<Droplet::Scene::Scene> scene = m_editorContext->GetActiveScene().lock();
			InteractionState &interactionState = m_editorContext->GetInteractionState();

			std::vector<std::weak_ptr<DNode>> ignoreNodes{};
			if (interactionState.HasSelection())
			{
				ignoreNodes.reserve(interactionState.GetSelectionCount());

				for (const auto &node : interactionState.GetSelectedNodesAndChildren())
				{
					ignoreNodes.push_back(node);
				}
			}

			Math::RayHit hit{};
			Math::Ray viewRay = camera.GetViewRay(mousePosInView);
			auto hitNode = scene->RaycastNode(viewRay, &hit, &ignoreNodes);

			glm::vec3 putPos;
			if (hit.didHit)
			{
				putPos = hit.point;

				DebugDraw::DrawRay(
					hit.point,
					hit.normal * 0.5f,
					glm::vec4(1.0f, 1.0f, 1.0f, 1.0f),
					false
				);

				DebugDraw::DrawCircle(
					hit.point,
					hit.normal,
					0.075f,
					glm::vec4(1.0f, 1.0f, 0.0f, 1.0f),
					12,
					false,
					true
				);

				DebugDraw::DrawCircle(
					hit.point,
					hit.normal,
					0.1f,
					glm::vec4(1.0f, 1.0f, 0.0f, 1.0f),
					16,
					false,
					true
				);

				DebugDraw::DrawCircle(
					hit.point,
					hit.normal,
					0.125f,
					glm::vec4(1.0f, 1.0f, 0.0f, 1.0f),
					18,
					false,
					true
				);
			}
			else
			{
				putPos = viewRay.pos + viewRay.dir * m_editorContext->GetEditorCamera().GetPivotRadius(); // Arbitrary distance if no hit
			}

			for (const auto &node : interactionState.GetSelectedRootNodes())
			{
				const auto n = node.lock();
				if (!n)
				{
					continue;
				}

				n->GetTransform().SetPosition(putPos, DTransform::Space::World);

				// Rotate after snap
				if (input.KeyHeld(Key::KeyShift) && hit.didHit)
				{
					glm::vec3 newUp = glm::normalize(hit.normal);
					glm::vec3 oldForward = glm::vec3(0.0f, 0.0f, 1.0f);

					// Project old forward onto the new surface plane
					glm::vec3 newForward = oldForward - glm::dot(oldForward, newUp) * newUp;
					if (glm::length(newForward) < 0.001f)
					{
						// Edge case where forward was parallel to normal
						glm::vec3 oldRight = glm::vec3(1.0f, 0.0f, 0.0f);
						newForward = glm::cross(newUp, oldRight);
					}
					newForward = glm::normalize(newForward);

					// Calcualte the new right vector and recalculate new forwad
					glm::vec3 newRight = glm::normalize(glm::cross(newForward, newUp));
					newForward = glm::normalize(glm::cross(newUp, newRight));

					glm::mat3 rotationMatrix(newRight, newUp, -newForward);
					glm::quat newRotation = glm::quat_cast(rotationMatrix);

					// Apply rotation
					n->GetTransform().SetRotation(newRotation);

					DebugDraw::DrawRay(
						n->GetTransform().GetPosition(),
						n->GetTransform().GetUp(),
						glm::vec4(1.0f, 1.0f, 1.0f, 1.0f),
						false
					);
				}
				else if (input.KeyHeld(Key::KeyShift) && !hit.didHit)
				{
					// Apply rotation
					n->GetTransform().SetRotation(n->GetTransform().GetUp());
				}
			}
		}
	}

	// Click and rectangle (marquee) selection. A press starts a potential drag, and the selection is
	// resolved on release: a tiny drag is a click (raycast), a larger drag is a marquee selection.
	static bool isDragging = false;
	static bool allowRaycast = false;
	static ImVec2 dragStartPos;
	constexpr float c_minDragSize = 4.0f;

	// Shift or Ctrl makes the selection additive/toggling instead of replacing it
	const bool additiveSelection = input.KeyHeld(Key::KeyShift) || input.KeyHeld(Key::KeyLCTRL) || input.KeyHeld(Key::KeyRCTRL);

	if (!isDragging)
	{
		if (m_hoveringSceneView && !m_cameraLookToggled && !m_usingGizmo && !m_hoveringGizmo && !m_hoveringPlayButton
			&& !input.KeyHeld(Key::KeyLALT) && !input.MouseHeld(Mouse::MB4) && m_cameraDrag == CameraDrag::None && input.MousePressed(Mouse::LMB))
		{
			isDragging = true;
			dragStartPos = ImGui::GetIO().MousePos;
			allowRaycast = ImGui::IsWindowFocused();
		}
	}
	else if (m_cameraLookToggled || m_usingGizmo)
	{
		// Cancel the selection if the camera or gizmo took over the interaction
		isDragging = false;
	}
	else
	{
		const ImVec2 viewSize = { camViewRectMax.x - camViewRectMin.x, camViewRectMax.y - camViewRectMin.y };
		const ImVec2 mouseNow = ImGui::GetIO().MousePos;

		// Clamp the drag end to the view so the rectangle stays within the camera view
		ImVec2 dragEndPos = {
			std::clamp(mouseNow.x, camViewRectMin.x, camViewRectMax.x),
			std::clamp(mouseNow.y, camViewRectMin.y, camViewRectMax.y)
		};

		const float dragWidth = std::abs(dragEndPos.x - dragStartPos.x);
		const float dragHeight = std::abs(dragEndPos.y - dragStartPos.y);
		const bool isMarquee = dragWidth >= c_minDragSize && dragHeight >= c_minDragSize && viewSize.x > 0.0f && viewSize.y > 0.0f;

		glm::vec4 rectNormalized{
			(std::min(dragStartPos.x, dragEndPos.x) - camViewRectMin.x) / viewSize.x,
			(std::min(dragStartPos.y, dragEndPos.y) - camViewRectMin.y) / viewSize.y,
			(std::max(dragStartPos.x, dragEndPos.x) - camViewRectMin.x) / viewSize.x,
			(std::max(dragStartPos.y, dragEndPos.y) - camViewRectMin.y) / viewSize.y
		};

		Math::Frustum selectionFrustum{};

		if (isMarquee)
		{
			selectionFrustum = camera.ViewRectToWorldTile(rectNormalized);

			glm::vec3 corners[8];
			selectionFrustum.GetCorners(corners);

			glm::vec3 center = glm::vec3(0.0f);
			for (int i = 0; i < 4; ++i)
			{
				corners[i] += corners[i + 4];
				corners[i] *= 0.5f;
				center += corners[i];
			}
			center *= 0.25f;

			glm::vec3 up = (corners[0] - corners[2]) * 0.5f;
			glm::vec3 right = (corners[1] - corners[0]) * 0.5f;

			DebugDraw::DrawQuad(
				center, up, right,
				glm::vec4(0.0f, 1.0f, 1.0f, 0.1f),
				false
			);

			DebugDraw::DrawQuad(
				center, up, right,
				glm::vec4(0.0f, 0.0f, 1.0f, 0.65f),
				false, true
			);
		}

		if (input.MouseReleased(Mouse::LMB) || !input.MouseHeld(Mouse::LMB))
		{
			isDragging = false;

			std::shared_ptr<Droplet::Scene::Scene> scene = m_editorContext->GetActiveScene().lock();
			InteractionState &interactionState = m_editorContext->GetInteractionState();

			if (scene)
			{
				if (isMarquee)
				{
					// Only nodes fully inside the marquee are selected, found through the scene octree
					std::vector<std::weak_ptr<Droplet::Scene::Node>> hitNodes = scene->GetNodesFullyInFrustum(selectionFrustum);

					if (!additiveSelection)
					{
						interactionState.ClearNodeSelection();
					}

					for (const auto &node : hitNodes)
					{
						auto nodePtr = node.lock();
						if (additiveSelection && input.KeyHeld(Key::KeyLCTRL) && interactionState.IsNodeSelected(nodePtr))
						{
							interactionState.DeselectNode(nodePtr);
						}
						else
						{
							interactionState.SelectNode(nodePtr, false);
						}
					}
				}
				else if (allowRaycast)
				{
					// Treat as a click, as long as it was released over the camera view
					const bool releasedInView = mouseNow.x >= camViewRectMin.x && mouseNow.x <= camViewRectMax.x
						&& mouseNow.y >= camViewRectMin.y && mouseNow.y <= camViewRectMax.y;

					if (releasedInView && viewSize.x > 0.0f && viewSize.y > 0.0f)
					{
						glm::vec2 mousePosInView = glm::vec2(
							(mouseNow.x - camViewRectMin.x) / viewSize.x,
							(mouseNow.y - camViewRectMin.y) / viewSize.y
						);

						Math::RayHit hit{};
						auto hitNode = scene->RaycastNode(camera.GetViewRay(mousePosInView), &hit);

						if (hit.didHit && !hitNode.expired())
						{
							if (additiveSelection)
							{
								// Toggle the hit node, keeping the rest of the selection
								if (interactionState.IsNodeSelected(hitNode))
								{
									interactionState.DeselectNode(hitNode);
								}
								else
								{
									interactionState.SelectNode(hitNode, false);
								}
							}
							else if (interactionState.IsNodeSelected(hitNode) && interactionState.GetSelectedNodes().size() == 1)
							{
								// Deselect the hit node if it is the only selected node
								interactionState.DeselectNode(hitNode);
							}
							else
							{
								interactionState.SelectNode(hitNode, true, true);
								m_editorContext->SetNodeScrollFocus(hitNode);
							}
						}
						else if (!additiveSelection)
						{
							interactionState.ClearNodeSelection();
						}
					}
				}
			}
		}
	}

	if (!m_cameraLookToggled && !m_usingGizmo)
	{
		ProcessCameraControls(camSize.x);
	}
	else
	{
		auto &cam = m_editorContext->GetEditorCamera();
		cam.SetPivot(cam.GetPosition() + cam.GetForward() * cam.GetPivotRadius());

		m_cameraDrag = CameraDrag::None;
	}

	if (m_skipMouseDeltas > 0)
	{
		m_skipMouseDeltas--;
		m_wrapMouse = true;
	}

	if (m_wrapMouse)
	{
		m_wrapMouse = false;

		ImVec4 sceneViewRect = ImVec4(
			camViewRectMin.x,
			camViewRectMin.y,
			camViewRectMax.x,
			camViewRectMax.y
		);

		if (WrapMouseWithinRect(sceneViewRect))
		{
			m_skipMouseDeltas = 5;
		}
	}

	RenderImGuizmo(camViewRectMin, camViewRectMax);

	RenderPlayControls(camViewRectMin, camSize);

	RenderOverlayQueue();

	ImGui::EndChild();
}

void SceneViewWindow::RenderGameView()
{
	typedef Droplet::Scene::CameraComponent DCamera;

	ImVec2 contentRegion = ImGui::GetContentRegionAvail();
	ImVec2 cursorScreenPos = ImGui::GetCursorScreenPos();
	ImVec2 windowPos = ImGui::GetWindowPos();
	GameInput &input = GameInput::Get();

	bool imGuiWantKeyboard = ImGui::GetIO().WantTextInput;

	ImVec2 camSize, camViewPos, camViewRectMin, camViewRectMax;

	bool gameViewHovered = false;
	std::shared_ptr<DCamera> camera = m_editorContext->GetGameCamera().lock();

	const bool canLockCursor =  !EngineFlagsOwner::IsUpdateFlagSet(UpdateFlags::GamePaused)
								&& !m_editorContext->IsPaused()
								&& camera != nullptr
								&& input.GetGameCursorLocked();
	
	if (!canLockCursor && m_cameraLookToggled)
	{
		m_cameraLookToggled = false;
		m_editorContext->GetEditorCameraController().CameraLock(false, 0.0f, 0.0f);
	}
	
	if (m_cameraLookToggled)
	{
		ImGui::SetNextWindowFocus();
	}

	if (!camera)
	{
		camSize = contentRegion;

		camViewRectMin = {
			cursorScreenPos.x + (contentRegion.x - camSize.x) * 0.5f,
			cursorScreenPos.y + (contentRegion.y - camSize.y) * 0.5f,
		};

		camViewRectMax = {
			camViewRectMin.x + camSize.x,
			camViewRectMin.y + camSize.y
		};

		camViewPos = {
			camViewRectMin.x - windowPos.x,
			camViewRectMin.y - windowPos.y
		};

		ImGui::SetCursorPos(camViewPos);
		ImGui::BeginChild("CameraViewChild", camSize, ImGuiChildFlags_None, ImGuiWindowFlags_NoDecoration);

		std::string text = "No Game Camera found in the scene.";
		ImVec2 textSize = ImGui::CalcTextSize(text.c_str());

		ImVec2 textPos = {
			cursorScreenPos.x + (contentRegion.x - textSize.x) * 0.5f,
			cursorScreenPos.y + (contentRegion.y - textSize.y) * 0.5f
		};

		ImGui::SetCursorScreenPos(textPos);
		ImGui::Text(text.c_str());
	}
	else
	{
		m_renderingGameView = true;

		ImVec2 camRawSize = ImVec2((float)camera->GetResolution().x, (float)camera->GetResolution().y);
		ImVec2 camAspect = ImVec2(camRawSize.x / camRawSize.y, 1.0f);

		camSize = camRawSize;

		// Scale the camera view to fit within the available content region while maintaining aspect ratio
		if (contentRegion.x / contentRegion.y > camAspect.x)
		{
			camSize.y = contentRegion.y;
			camSize.x = camSize.y * camAspect.x;
		}
		else
		{
			camSize.x = contentRegion.x;
			camSize.y = camSize.x / camAspect.x;
		}

		camViewRectMin = {
			cursorScreenPos.x + (contentRegion.x - camSize.x) * 0.5f,
			cursorScreenPos.y + (contentRegion.y - camSize.y) * 0.5f,
		};

		camViewRectMax = {
			camViewRectMin.x + camSize.x,
			camViewRectMin.y + camSize.y
		};

		camViewPos = {
			camViewRectMin.x - windowPos.x,
			camViewRectMin.y - windowPos.y
		};

		// Begin the child window that encompasses the camera view.
		ImGui::SetCursorPos(camViewPos);
		ImGui::BeginChild("CameraViewChild", camSize, ImGuiChildFlags_None, ImGuiWindowFlags_NoDecoration);
		{
			ImTextureRef camViewTexture = ImTextureRef(Common::ImGuiTextureId(camera->GetTarget().id));

			// Render the camera view texture to the scene view window
			ImGui::Image(camViewTexture, camSize, ImVec2(0, 0), ImVec2(1, 1));
			gameViewHovered = ImGui::IsItemHovered();
		}
	}

	ImVec2 viewCenter = {
		(camViewRectMin.x + camViewRectMax.x) * 0.5f,
		(camViewRectMin.y + camViewRectMax.y) * 0.5f
	};

	bool isWindowFocused = ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows);

	m_hoveringSceneView = ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenBlockedByPopup | ImGuiHoveredFlags_AllowWhenBlockedByActiveItem);

	if (canLockCursor && (m_hoveringSceneView || isWindowFocused))
	{
		if (input.KeyPressed(Key::KeyTab) && !imGuiWantKeyboard)
		{
			m_cameraLookToggled = !m_cameraLookToggled;
			m_editorContext->GetEditorCameraController().CameraLock(m_cameraLookToggled, viewCenter.x - windowPos.x, viewCenter.y - windowPos.y);
		}
	}

	if (m_cameraLookToggled)
	{
		ImGuiViewport *viewport = ImGui::GetWindowViewport();
		SDL_Window *sceneWindow = nullptr;

		if (viewport)
		{
			SDL_WindowID windowID = static_cast<SDL_WindowID>(reinterpret_cast<uintptr_t>(viewport->PlatformHandle));
			sceneWindow = SDL_GetWindowFromID(windowID);
		}
	}

	RenderPlayControls(camViewRectMin, camSize);

	RenderOverlayQueue();

	ImGui::EndChild();

	// the play controls are drawn over the view, so the cursor over them is not over the view
	if (camera && gameViewHovered && !m_hoveringPlayButton)
	{
		Common::DisplayedTargets::Show(camera->GetTarget().id, {
			.min = { camViewRectMin.x, camViewRectMin.y },	
			.max = { camViewRectMax.x, camViewRectMax.y }
			});
		
		for (const auto &camOwner : camera->GetOverlayCameras())
		{
			const auto cam = camOwner.lock()->GetComponent<Droplet::Scene::CameraComponent>();
			if (!cam)
				continue;
			
			Common::DisplayedTargets::Show(cam->GetTarget().id, {
				.min = { camViewRectMin.x, camViewRectMin.y },
				.max = { camViewRectMax.x, camViewRectMax.y }
				});
		}
	}
}

void SceneViewWindow::RenderPlayControls(ImVec2 p_sceneViewMin, ImVec2 p_sceneViewSize)
{
	ImVec2 buttonSize = ImVec2(30, 30);
	ImVec2 buttonPos = ImVec2(
		p_sceneViewMin.x + p_sceneViewSize.x * 0.5f - buttonSize.x - 10,
		p_sceneViewMin.y + 10
	);
	ImVec2 stopButtonPos = ImVec2(
		p_sceneViewMin.x + p_sceneViewSize.x * 0.5f - buttonSize.x + 30,
		p_sceneViewMin.y + 10
	);

	if (!EngineFlagsOwner::IsUpdateFlagSet(UpdateFlags::InPlayMode))
	{
		//ImGui::BeginDisabled(!m_editorContext->GetActiveScene().lock()->AreResourcesLoaded());

		ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.0f, 0.7f, 0.0f, 1.0f));
		ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.2f, 0.6f, 0.2f, 1.0f));
		ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.4f, 0.7f, 0.4f, 1.0f));
		ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.0f, 0.0f, 0.0f, 1.0f));

		ImGui::SetCursorScreenPos(buttonPos);

		if (ImGui::Button(ICON_LC_PLAY "##PlayButton", buttonSize))
		{
			/*if (m_editorContext->GetActiveScene().lock()->AreResourcesLoaded())
				m_editorContext->EnterPlayMode();*/
			m_editorContext->EnterPlayMode();
		}

		ImGui::PopStyleColor(4);
		m_hoveringPlayButton = ImGui::IsItemHovered();
		//ImGui::EndDisabled();
		return;
	}

	ImGui::BeginGroup();

	std::string icon = "";
	if (m_editorContext->IsPaused())
	{
		ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.0f, 0.7f, 0.0f, 1.0f));
		ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.2f, 0.6f, 0.2f, 1.0f));
		ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.4f, 0.7f, 0.4f, 1.0f));
		ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.0f, 0.0f, 0.0f, 1.0f));
		icon = ICON_LC_PLAY;
	}
	else
	{
		ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.8f, 0.48f, 0.0f, 1.0f));
		ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.7f, 0.42f, 0.0f, 1.0f));
		ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.49f, 0.34f, 0.31f, 1.0f));
		ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.0f, 0.0f, 0.0f, 1.0f));
		icon = ICON_LC_PAUSE;
	}

	ImGui::SetCursorScreenPos(buttonPos);
	if (ImGui::Button((icon + "##PauseButton").c_str(), buttonSize))
	{
		m_editorContext->PausePlayMode();
	}

	ImGui::PopStyleColor(4);

	ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.7f, 0.0f, 0.0f, 1.0f));
	ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.6f, 0.2f, 0.2f, 1.0f));
	ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.5f, 0.3f, 0.3f, 1.0f));
	ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.0f, 0.0f, 0.0f, 1.0f));

	ImGui::SetCursorScreenPos(stopButtonPos);
	if (ImGui::Button(ICON_LC_SQUARE_X "##StopButton", buttonSize))
	{
		m_editorContext->ExitPlayMode();
	}

	ImGui::PopStyleColor(4);

	ImGui::EndGroup();

	m_hoveringPlayButton = ImGui::IsItemHovered();
}

void SceneViewWindow::RenderImGuizmo(ImVec2 p_sceneViewMin, ImVec2 p_sceneViewMax)
{
	ZoneScoped;
		
	using DScene = Droplet::Scene::Scene;

	bool imGuiWantKeyboard = ImGui::GetIO().WantTextInput;

	// Setup
	ImVec2 rectPos = p_sceneViewMin;
	ImVec2 rectSize = p_sceneViewMax - p_sceneViewMin;

	ImGuizmo::SetRect(rectPos.x, rectPos.y, rectSize.x, rectSize.y);
	ImGuizmo::SetDrawlist(ImGui::GetWindowDrawList());

	// Pre-fetch data
	InteractionState &interactionState = m_editorContext->GetInteractionState();

	EditorCamera &camera = m_editorContext->GetEditorCamera();
	glm::mat4 camViewMat = camera.GetViewMatrix();
	glm::mat4 camProjMat = camera.GetProjectionMatrix();

	std::weak_ptr<Droplet::Scene::Scene> selectedScene = m_editorContext->GetActiveScene();
	if (selectedScene.lock() == nullptr)
	{
		return;
	}
	std::vector<std::shared_ptr<Droplet::Scene::Node>> nodes = selectedScene.lock()->GetRoots();

	// DebugDraw wireframe around selected nodes by their bounds
	{
		auto selectedNodes = interactionState.GetSelectedNodes();

		for (const auto &node : selectedNodes)
		{
			if (node.expired())
			{
				continue;
			}

			glm::mat4 nodeMat = node.lock()->GetTransform().GetMatrix(DTransform::Space::World);
			Math::OBB nodeOBB = node.lock()->GetBounds()->GetTransformedOBB(nodeMat);


			DebugDraw::DrawBox(
				nodeOBB,
				glm::vec4(1.0f, 1.0f, 1.0f, 0.25f),
				false, true
			);

			DebugDraw::DrawBox(
				nodeOBB,
				glm::vec4(1.0f, 1.0f, 1.0f, 1.0f),
				true, true
			);
		}
	}

	bool didUse = false;

	// Render transform gizmo for the selected nodes
	{
		// Nodes whose ancestor is also selected follow that ancestor, so they are excluded to avoid double transforms
		const auto &allSelected = interactionState.GetSelectedNodes();
		std::vector<std::weak_ptr<DNode>> manipulated = GetManipulatableSelection(allSelected);

		ImGuizmo::OPERATION currentOperation = static_cast<ImGuizmo::OPERATION>(EditorConfig::LoadInt("manipulateOperation", 0));
		ImGuizmo::MODE manipulateSpace = (ImGuizmo::MODE)EditorConfig::LoadInt("manipulateSpace", 0);
		bool useBounds = EditorConfig::LoadBool("manipulateBounds", false);

		// Snapping follows the "Snap Enabled" setting, inverted while Alt is held. ImGuizmo takes a single snap array
		// per call, so the increment is chosen by the handle being dragged (or hovered, before the drag starts) to support Universal mode.
		const TransformSnapSettings snapSettings = TransformSnapSettings::Load();
		const bool snapActive = snapSettings.IsActive(ImGui::GetIO().KeyAlt);

		SnapCategory snapCategory = SnapCategory::None;
		float snapValues[3] = { 0.0f, 0.0f, 0.0f };
		if (snapActive)
		{
			const ImGuizmo::MOVETYPE moveType = ImGuizmo::IsUsing() ? ImGuizmo::GetActiveMoveType() : ImGuizmo::GetHoveredMoveType();

			float increment = 0.0f;
			switch (moveType)
			{
			case ImGuizmo::MT_MOVE_X:
			case ImGuizmo::MT_MOVE_Y:
			case ImGuizmo::MT_MOVE_Z:
			case ImGuizmo::MT_MOVE_YZ:
			case ImGuizmo::MT_MOVE_ZX:
			case ImGuizmo::MT_MOVE_XY:
			case ImGuizmo::MT_MOVE_SCREEN:
				snapCategory = SnapCategory::Translate;
				increment = snapSettings.translate;
				break;

			case ImGuizmo::MT_ROTATE_X:
			case ImGuizmo::MT_ROTATE_Y:
			case ImGuizmo::MT_ROTATE_Z:
			case ImGuizmo::MT_ROTATE_SCREEN:
				snapCategory = SnapCategory::Rotate;
				increment = snapSettings.rotate;
				break;

			case ImGuizmo::MT_SCALE_X:
			case ImGuizmo::MT_SCALE_Y:
			case ImGuizmo::MT_SCALE_Z:
			case ImGuizmo::MT_SCALE_XYZ:
				snapCategory = SnapCategory::Scale;
				increment = snapSettings.scale;
				break;

			default:
				break;
			}

			snapValues[0] = snapValues[1] = snapValues[2] = increment;
		}

		// Relative snapping is applied by ImGuizmo itself, measured from the transform at the start of the drag.
		// Absolute snapping snaps the result after each frame. The gizmo then works on an unsnapped copy of the
		// matrix, so small drags accumulate instead of stalling on the grid.
		const bool absoluteMode = snapSettings.absolute;
		const bool absoluteSnap = snapActive && absoluteMode && snapCategory != SnapCategory::None;
		const float *snap = (snapActive && !absoluteMode && snapCategory != SnapCategory::None) ? snapValues : nullptr;

		float boundsSnapValues[3] = { snapSettings.bounds, snapSettings.bounds, snapSettings.bounds };
		const float *boundsSnap = (snapActive && snapSettings.bounds > 0.0f) ? boundsSnapValues : nullptr;

		if (manipulated.size() == 1)
		{
			const std::shared_ptr<DNode> &selectedNode = manipulated[0].lock();

			Math::AABB nodeAABB = selectedNode->GetBounds()->GetAABB();
			glm::vec3 aabb[2] = { nodeAABB.GetMin(), nodeAABB.GetMax() };

			// If bounds should be active
			float *bounds = useBounds ? &(aabb[0].x) : nullptr;

			glm::mat4 nodeMatrix = (absoluteMode && ImGuizmo::IsUsing()) ? m_gizmoRawMatrix : selectedNode->GetTransform().GetMatrix(DTransform::Space::World);
			glm::mat4 deltaMatrix = glm::mat4(1.0f);

			ImGuizmo::AllowAxisFlip(false);

			bool result = ImGuizmo::Manipulate(
				&(camViewMat[0][0]),	// View matrix
				&(camProjMat[0][0]),	// Projection matrix
				currentOperation,		// Operation
				manipulateSpace,		// Space
				&(nodeMatrix[0][0]),	// Matrix to manipulate
				&(deltaMatrix[0][0]),	// Output delta matrix
				snap,					// Optional snap values
				bounds,					// Optional bounds
				boundsSnap				// Optional bounds snap values
			);

			if (absoluteMode)
			{
				m_gizmoRawMatrix = nodeMatrix;
				if (result && absoluteSnap)
				{
					SnapMatrixAbsolute(nodeMatrix, snapCategory, snapSettings);
				}
			}

			if (result)
			{
				selectedNode->GetTransform().SetMatrix(nodeMatrix, DTransform::Space::World);
				didUse = true;
			}
		}
		else if (manipulated.size() > 1)
		{
			// The group gizmo is placed at the center of the aggregate world-space bounds of every selected node (including
			// selected descendants of selected nodes), axis-aligned.
			// While the gizmo is in use, the matrix is kept between frames so the pivot does not drift as nodes move.
			glm::vec3 boundsMin{}, boundsMax{};
			if (!m_groupGizmoActive || !ImGuizmo::IsUsing())
			{
				if (ComputeWorldBounds(allSelected, boundsMin, boundsMax))
				{
					m_groupGizmoMatrix = glm::translate(glm::mat4(1.0f), (boundsMin + boundsMax) * 0.5f);
					m_groupGizmoBounds[0] = boundsMin - (boundsMin + boundsMax) * 0.5f;
					m_groupGizmoBounds[1] = boundsMax - (boundsMin + boundsMax) * 0.5f;
					m_groupGizmoActive = true;
				}
				else
				{
					m_groupGizmoActive = false;
				}
			}

			if (m_groupGizmoActive)
			{
				// Draw the aggregate selection bounds
				glm::vec3 pivot = glm::vec3(m_groupGizmoMatrix[3]);
				if (!ImGuizmo::IsUsing())
				{
					Math::AABB fulSelectBox{ 
						pivot + (m_groupGizmoBounds[0] + m_groupGizmoBounds[1]) * 0.5f, 
						(m_groupGizmoBounds[1] - m_groupGizmoBounds[0]) * 0.5f
					};

					DebugDraw::DrawBox(
						fulSelectBox,
						glm::vec4(1.0f, 0.8f, 0.2f, 0.5f),
						true, true
					);

					DebugDraw::DrawBox(
						fulSelectBox,
						glm::vec4(1.0f, 0.8f, 0.2f, 0.15f),
						false, true
					);
				}

				float *bounds = useBounds ? &(m_groupGizmoBounds[0].x) : nullptr;

				glm::mat4 oldMatrix = m_groupGizmoMatrix;
				glm::mat4 gizmoMatrix = (absoluteMode && ImGuizmo::IsUsing()) ? m_gizmoRawMatrix : m_groupGizmoMatrix;
				glm::mat4 deltaMatrix = glm::mat4(1.0f);

				bool result = ImGuizmo::Manipulate(
					&(camViewMat[0][0]),
					&(camProjMat[0][0]),
					currentOperation,
					manipulateSpace,
					&(gizmoMatrix[0][0]),
					&(deltaMatrix[0][0]),
					snap,
					bounds,
					boundsSnap
				);

				if (absoluteMode)
				{
					m_gizmoRawMatrix = gizmoMatrix;
					if (result && absoluteSnap)
					{
						SnapMatrixAbsolute(gizmoMatrix, snapCategory, snapSettings);
					}
				}
				m_groupGizmoMatrix = gizmoMatrix;

				if (result)
				{
					// World-space delta of the group transform, applied around the group pivot to every node
					glm::mat4 groupDelta = m_groupGizmoMatrix * glm::inverse(oldMatrix);

					// Compute all new matrices before applying any, so no node is affected by another's update
					std::vector<glm::mat4> newMatrices;
					newMatrices.reserve(manipulated.size());
					for (const auto &node : manipulated)
					{
						newMatrices.push_back(groupDelta * node.lock()->GetTransform().GetMatrix(DTransform::Space::World));
					}

					for (size_t i = 0; i < manipulated.size(); i++)
					{
						// SetMatrix in world space accounts for the parent transform
						manipulated[i].lock()->GetTransform().SetMatrix(newMatrices[i], DTransform::Space::World);
					}

					didUse = true;
				}
			}
		}
		else
		{
			m_groupGizmoActive = false;
		}
	}

	// Render view manipulation gizmo in the top-right corner of the scene view
	{
		static float viewGizmoSize = 96.0f;
		static float viewGizmoMargin = 8.0f;
		static float drawPivotTimer = 0.0f;

		ImVec2 viewGizmoPos(p_sceneViewMax.x - viewGizmoSize - viewGizmoMargin, p_sceneViewMin.y + viewGizmoMargin);

		glm::mat4 editedView = camViewMat;
		ImGuizmo::ViewManipulate(
			&editedView[0][0],
			m_editorContext->GetEditorCamera().GetPivotRadius(),
			viewGizmoPos, 
			ImVec2(viewGizmoSize, viewGizmoSize), 
			0x10101010
		);
		ImGui::LockToItem();

		if (ImGuizmo::IsUsingViewManipulate() && editedView != camViewMat)
		{
			// The view matrix is the inverse of the camera's world matrix, so the camera's basis and position are in its inverse
			glm::mat4 world = glm::inverse(editedView);
			glm::vec3 forward = glm::normalize(-glm::vec3(world[2]));
			glm::vec3 up = glm::vec3(0,1,0);
			glm::vec3 right = glm::normalize(glm::cross(up, forward));
			up = glm::normalize(glm::cross(forward, right));

			camera.SetPosition(glm::vec3(world[3]));
			camera.SetOrientation(forward, up);

			ApplyCameraPivot();
		}

		if (ImGuizmo::IsViewManipulateHovered() || ImGuizmo::IsUsingViewManipulate())
		{
			DrawCameraPivot();
		}
	}

	m_usingGizmo = ImGuizmo::IsUsingAny() || ImGuizmo::IsUsingViewManipulate() || didUse;
	m_hoveringGizmo = ImGuizmo::IsOver() || ImGuizmo::IsOverBounds() || ImGuizmo::IsViewManipulateHovered();
}

void SceneViewWindow::RenderOverlayQueue()
{
	auto cPos = ImGui::GetCursorPos();

	constexpr float c_overlayIndent = 100.0f;

	ImGui::SetCursorPos(ImVec2(0, c_overlayIndent));
	ImGui::Indent(c_overlayIndent);

	ImGui::PushID("SceneViewOverlay");
	ImGui::BeginGroup();

	auto &overlay = ViewOverlayUI::Get();
	auto &queue = overlay.GetQueue();

	int index = 0;
	for (const auto &[duration, item] : queue)
	{
		ImGui::PushID(index++);
		item();
		ImGui::PopID();
	}

	overlay.UpdateQueue();

	ImGui::EndGroup();
	ImGui::PopID();

	ImGui::Unindent(c_overlayIndent);
}

void SceneViewWindow::ProcessCameraControls(float p_viewWidth)
{
	ZoneScoped;

	GameInput &input = GameInput::Get();
	ImGuiIO &io = ImGui::GetIO();
	EditorCamera &camera = m_editorContext->GetEditorCamera();
	InteractionState &interactionState = m_editorContext->GetInteractionState();
	bool imGuiWantKeyboard = io.WantTextInput;

	const bool active = m_hoveringSceneView || ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows);

	bool hasSelection = interactionState.HasSelection();

	// Focus: frame the selection while keeping the camera orientation
	if (active && hasSelection && input.KeyPressed(Key::KeyF) && !imGuiWantKeyboard)
	{
		m_editorContext->SetFocusCameraOnSelection(true);
		m_cameraDrag = CameraDrag::None;
		return;
	}

	// Select the drag mode on press, and end it when the button is released
	if (m_cameraDrag == CameraDrag::None)
	{
		if (active && m_hoveringSceneView)
		{
			if ((input.KeyHeld(Key::KeyLALT) || input.MouseHeld(Mouse::MB4)) && input.MousePressed(Mouse::LMB))
			{
				m_cameraDrag = CameraDrag::Orbit;
			}
			else if (ImGui::IsMouseClicked(ImGuiMouseButton_Middle))
			{
				m_cameraDrag = CameraDrag::Pan;
			}
		}
	}
	else if ((m_cameraDrag == CameraDrag::Orbit && !input.MouseHeld(Mouse::LMB)) || 
		(m_cameraDrag == CameraDrag::Pan && !ImGui::IsMouseDown(ImGuiMouseButton_Middle)))
	{
		m_cameraDrag = CameraDrag::None;
	}

	static float s_drawPivotTimer = 0.0f;

	if (m_cameraDrag == CameraDrag::Orbit && m_skipMouseDeltas == 0)
	{
		// Rotate around the pivot, keeping the distance to it
		constexpr float C_ORBIT_SENSITIVITY = 0.15f; // TODO: (EDITOR) Make configurable

		camera.Rotate(
			-input.GetDeltaMouseX() * C_ORBIT_SENSITIVITY, 
			-input.GetDeltaMouseY() * C_ORBIT_SENSITIVITY
		);

		ApplyCameraPivot();
		s_drawPivotTimer = 0.5f;
		m_wrapMouse = true;
	}
	else if (m_cameraDrag == CameraDrag::Pan)
	{
		constexpr float C_PAN_SENSITIVITY = 1.0f; // TODO: (EDITOR) Make configurable

		// Pan in the plane perpendicular to the camera's forward direction
		if (p_viewWidth > 0.0f && m_skipMouseDeltas == 0)
		{
			const float worldPerPixel = 2.0f *camera.GetPivotRadius() * std::tan(glm::radians(camera.GetFOV()) * 0.5f) / p_viewWidth;
			const glm::vec3 offset = (-camera.GetRight() * io.MouseDelta.x + camera.GetUp() * io.MouseDelta.y) * (worldPerPixel * C_PAN_SENSITIVITY);

			SetCameraPivot(camera.GetPivot() + offset, camera.GetPivotRadius());
			ApplyCameraPivot();
			s_drawPivotTimer = 0.5f;
			m_wrapMouse = true;
		}
	}
	else if (m_hoveringSceneView && io.MouseWheel != 0.0f)
	{
		constexpr float C_SCROLL_STEP = 0.1f; // TODO: (EDITOR) Make configurable

		if (input.KeyHeld(Key::KeyLALT) || input.MouseHeld(Mouse::MB4))
		{
			// Move along camera view direction, leaving the pivot radius unchanged.
			float step = io.MouseWheel * camera.GetPivotRadius() * C_SCROLL_STEP;
			SetCameraPivot(camera.GetPivot() + (camera.GetForward() * step), camera.GetPivotRadius());
			ApplyCameraPivot();
		}
		else
		{
			// Zoom towards the pivot by changing the pivot radius
			float step = 1.0f - (io.MouseWheel * C_SCROLL_STEP);
			SetCameraPivot(camera.GetPivot(), camera.GetPivotRadius() * step);
			ApplyCameraPivot();
		}

		s_drawPivotTimer = 0.5f;
	}

	if (s_drawPivotTimer > 0.0f)
	{
		DrawCameraPivot();
		s_drawPivotTimer -= ImGui::GetIO().DeltaTime;
	}
}

void SceneViewWindow::SetCameraPivot(const glm::vec3 &p_pivot, float p_radius)
{
	auto &camera = m_editorContext->GetEditorCamera();

	camera.SetPivot(p_pivot);
	camera.SetPivotRadius(p_radius);

	// Save camera pivot radius
	EditorConfig::StoreFloat("Editor.CameraPivotRadius", p_radius);
}

void SceneViewWindow::SetCameraPivotPoint(const glm::vec3 &p_pivot)
{
	auto &camera = m_editorContext->GetEditorCamera();
	SetCameraPivot(p_pivot, camera.GetPivotRadius());
}

void SceneViewWindow::ApplyCameraPivot()
{
	// Update the camera position to maintain the same distance from the pivot point
	auto &camera = m_editorContext->GetEditorCamera();
	camera.SetPosition(camera.GetPivot() - camera.GetForward() * camera.GetPivotRadius());
}

void SceneViewWindow::DrawCameraPivot() const
{
	glm::vec3 pivot = m_editorContext->GetEditorCamera().GetPivot();

	Math::Sphere pivotSphere(pivot, 0.03f);
	DebugDraw::DrawSphere(pivotSphere, glm::vec4(1), 2);
	DebugDraw::DrawLine(pivot - glm::vec3(0.1f, 0.0f, 0.0f), pivot + glm::vec3(0.1f, 0.0f, 0.0f), glm::vec4(1, 0, 0, 1), false);
	DebugDraw::DrawLine(pivot - glm::vec3(0.0f, 0.1f, 0.0f), pivot + glm::vec3(0.0f, 0.1f, 0.0f), glm::vec4(0, 1, 0, 1), false);
	DebugDraw::DrawLine(pivot - glm::vec3(0.0f, 0.0f, 0.1f), pivot + glm::vec3(0.0f, 0.0f, 0.1f), glm::vec4(0, 0, 1, 1), false);
}

bool SceneViewWindow::HandleResourceDrop(const ImVec2 &p_imageMin, const ImVec2 &p_imageMax)
{
	bool previewHovered = false;

	if (ImGui::BeginDragDropTarget())
	{
		bool isDelivery = false;
		const Droplet::Editor::ResourceDropEntries entries = Droplet::Editor::AcceptResourceDrop(isDelivery);
		const ImVec2 viewSize = { p_imageMax.x - p_imageMin.x, p_imageMax.y - p_imageMin.y };

		if (!entries.empty() && viewSize.x > 0.0f && viewSize.y > 0.0f)
		{
			if (auto scene = m_editorContext->GetActiveScene().lock())
			{
				if (m_prefabPreviewNode && m_prefabPreviewScene.lock() != scene)
				{
					RemovePrefabPreview();
				}

				const ImVec2 mousePos = ImGui::GetIO().MousePos;
				const glm::vec2 mousePosInView = {
					(mousePos.x - p_imageMin.x) / viewSize.x,
					(mousePos.y - p_imageMin.y) / viewSize.y
				};

				auto ignoredNodes = GetPreviewIgnoredNodes(m_prefabPreviewNode);
				const Math::Ray viewRay = m_editorContext->GetEditorCamera().GetViewRay(mousePosInView);
				Math::RayHit hit{};
				const std::shared_ptr<DNode> hitNode = scene->RaycastNode(viewRay, &hit, &ignoredNodes).lock();

				// Meshes never replace an existing node's mesh here; they always spawn a new node
				const bool hasMesh = std::any_of(entries.begin(), entries.end(),
					[](const MetaEntry *p_entry) { return p_entry->type == StaticResourceType::Mesh; });

				if (hitNode && !hasMesh && Droplet::Editor::CanApplyResources(*hitNode, entries))
				{
					// Applied only on release; hovering just highlights the target
					Droplet::Editor::DrawResourceDropHighlight(*hitNode, true);
					if (isDelivery)
					{
						Droplet::Editor::ApplyResources(*hitNode, entries);
					}
				}
				else
				{
					// The first mesh spawns a preview node that follows the cursor, as prefabs do; other resources are applied to it
					const MetaEntry *meshEntry = nullptr;
					Droplet::Editor::ResourceDropEntries spawnEntries;
					for (const MetaEntry *entry : entries)
					{
						if (entry->type == StaticResourceType::Mesh)
						{
							if (meshEntry)
							{
								continue;
							}
							meshEntry = entry;
						}
						spawnEntries.push_back(entry);
					}

					if (meshEntry)
					{
						const glm::vec3 position = hit.didHit
							? hit.point
							: viewRay.pos + viewRay.dir * m_editorContext->GetEditorCamera().GetPivotRadius();

						if (!m_prefabPreviewNode)
						{
							m_prefabPreviewNode = scene->AddNode(meshEntry->displayName);
							m_prefabPreviewScene = scene;
							m_prefabPreviewNode->AttachComponent("MeshComponent");
							Droplet::Editor::ApplyResources(*m_prefabPreviewNode, spawnEntries);
						}

						m_prefabPreviewNode->GetTransform().SetPosition(position);

						if (isDelivery)
						{
							m_editorContext->GetUndoRecorder().RecordNodeCreated(m_prefabPreviewNode);
							m_prefabPreviewNode.reset();
							m_prefabPreviewScene.reset();
						}
						else
						{
							previewHovered = true;
						}
					}
					else if (hitNode)
					{
						Droplet::Editor::DrawResourceDropHighlight(*hitNode, false);
					}
				}
			}
		}

		ImGui::EndDragDropTarget();
	}

	return previewHovered;
}

void SceneViewWindow::RemovePrefabPreview()
{
	if (m_prefabPreviewNode)
	{
		if (auto scene = m_prefabPreviewScene.lock())
		{
			const auto &roots = scene->GetRoots();
			if (std::find(roots.begin(), roots.end(), m_prefabPreviewNode) != roots.end())
			{
				scene->RemoveRoot(m_prefabPreviewNode);
			}
		}

		m_prefabPreviewNode.reset();
	}

	m_prefabPreviewScene.reset();
}

void SceneViewWindow::FocusCameraOnSelection()
{
	auto &camera = m_editorContext->GetEditorCamera();
	auto &interactionState = m_editorContext->GetInteractionState();

	glm::vec3 center = glm::vec3(0.0f);
	float selectionRadius = 0.0f;
	ComputeFocusSphere(interactionState.GetSelectedNodes(), center, selectionRadius);

	// Distance used to scale panning and zooming, so they feel the same regardless of scene scale
	constexpr float c_defaultDistance = 8.0f;
	float distance = interactionState.HasSelection() ? glm::length(center - camera.GetPosition()) : c_defaultDistance;
	distance = std::max(distance, 0.1f);

	const float halfFovH = glm::radians(camera.GetFOV()) * 0.5f;
	const float aspect = std::max(camera.GetAspect(), 0.001f);
	const float halfFovV = std::atan(std::tan(halfFovH) / aspect);
	const float halfFov = std::max(std::min(halfFovH, halfFovV), 0.01f);

	const float focusRadius = std::max(selectionRadius, 0.5f);
	const float focusDistance = focusRadius / std::sin(halfFov) * 1.1f;

	SetCameraPivot(center, focusDistance);
	ApplyCameraPivot();
}

void SceneViewWindow::UpdateRenderTarget(uint32_t width, uint32_t height) const
{
	// same id, new size: the renderer replaces the image on the next frame
	RenderTargetDesc target = m_editorContext->GetEditorCamera().GetTarget();
	target.extent = { width, height };
	m_editorContext->GetEditorCamera().SetTarget(target);
}
