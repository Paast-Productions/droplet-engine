#include <ImGui/imgui.h>
#include <ImGui/imgui_impl_vulkan.h>
#include <ImGui/imgui_impl_sdl3.h>
#include <ImGuizmo/ImGuizmo.h>
#include "EditorShortcuts.hpp"
#include <GameInput.hpp>
#include "EditorConfig.hpp"
#include <iostream>
#include "EditorContext.hpp"
#include <SceneSystem/Node.hpp>
#include <SceneSystem/Serialization/SceneSerializer.hpp>
#include <Transform.hpp>
#include "EditorClipboard.hpp"

using namespace Droplet;

void Editor::EditorShortcuts::ProcessSceneViewKeyShortcuts(EditorContext &p_editorContext)
{
	GameInput &input = GameInput::Get();

	// If ImGui is currently capturing keyboard input, we should not process shortcuts to avoid conflicts with ImGui widgets.
	if (ImGui::GetIO().WantTextInput)
	{
		return;
	}

	ImGuizmo::OPERATION noneOperation = (ImGuizmo::OPERATION)0;
	ImGuizmo::OPERATION translationOperation = ImGuizmo::TRANSLATE;
	ImGuizmo::OPERATION rotationOperation = ImGuizmo::ROTATE_X | ImGuizmo::ROTATE_Y | ImGuizmo::ROTATE_Z;
	ImGuizmo::OPERATION scaleOperation = ImGuizmo::SCALE;
	ImGuizmo::OPERATION boundsOperation = ImGuizmo::BOUNDS;
	ImGuizmo::OPERATION universalOperation = ImGuizmo::UNIVERSAL;

	// None
	if (input.KeyPressed(Key::KeyQ))
	{
		EditorConfig::StoreBool("manipulateBounds", false);
		EditorConfig::StoreInt("manipulateOperation", noneOperation);
	}

	// Translation
	if (input.KeyPressed(Key::KeyW))
	{
		EditorConfig::StoreBool("manipulateBounds", false);
		EditorConfig::StoreInt("manipulateOperation", translationOperation);
	}

	// Rotation
	if (input.KeyPressed(Key::KeyE))
	{
		EditorConfig::StoreBool("manipulateBounds", false);
		EditorConfig::StoreInt("manipulateOperation", rotationOperation);
	}

	// Scale
	if (input.KeyPressed(Key::KeyR))
	{
		EditorConfig::StoreBool("manipulateBounds", false);
		EditorConfig::StoreInt("manipulateOperation", scaleOperation);
	}

	// Bounds
	if (input.KeyPressed(Key::KeyT))
	{
		EditorConfig::StoreBool("manipulateBounds", true);
		EditorConfig::StoreInt("manipulateOperation", boundsOperation);
	}

	// Universal
	if (input.KeyPressed(Key::KeyY))
	{
		EditorConfig::StoreBool("manipulateBounds", false);
		EditorConfig::StoreInt("manipulateOperation", universalOperation);
	}

	if (input.KeyPressed(Key::KeyDelete))
	{
		DeleteSelectedNodes(p_editorContext);
	}
  
	const bool ctrlPressed = input.KeyHeld(Key::KeyLCTRL) || input.KeyHeld(Key::KeyRCTRL);
	
	if (ctrlPressed)
	{
		if (input.KeyPressed(Key::KeyC))
		{
			CopySelectedNodes(p_editorContext);
		}

		if (input.KeyPressed(Key::KeyV))
		{
			std::weak_ptr<Droplet::Scene::Node> parentNode = p_editorContext.GetInteractionState().GetMainSelectedNode();
			if (!parentNode.expired())
			{
				parentNode = parentNode.lock()->GetParent();
			}

			PasteNodes(p_editorContext, parentNode);
		}

		if (input.KeyPressed(Key::KeyS) && !EngineFlagsOwner::IsUpdateFlagSet(UpdateFlags::InPlayMode))
		{
			auto scene = p_editorContext.GetActiveScene().lock();

			if (scene)
			{
				std::string relativePath = scene->GetName() + ".json";
				std::string path = ROOT_PATH "/GameData/Scenes/" + relativePath;
				p_editorContext.SaveScene(path);
			}
		}
	}
}

void Droplet::Editor::EditorShortcuts::ProcessUndoShortcuts(EditorContext &p_editorContext)
{
	GameInput &input = GameInput::Get();

	// Text fields keep their own undo, and an interaction in progress must finish before the history changes
	if (ImGui::GetIO().WantTextInput || UndoRecorder::IsInteracting())
	{
		return;
	}

	const bool ctrlPressed = input.KeyHeld(Key::KeyLCTRL) || input.KeyHeld(Key::KeyRCTRL);
	if (!ctrlPressed)
	{
		return;
	}

	if (input.KeyPressed(Key::KeyZ))
	{
		if (input.KeyHeld(Key::KeyShift) || input.KeyHeld(Key::KeyRShift))
		{
			p_editorContext.Redo();
		}
		else
		{
			p_editorContext.Undo();
		}
	}
}

void Droplet::Editor::EditorShortcuts::DeleteSelectedNodes(EditorContext &p_editorContext)
{
	const std::shared_ptr<Droplet::Scene::Scene> scene = p_editorContext.GetActiveScene().lock();
	InteractionState &selection = p_editorContext.GetInteractionState();
	UndoRecorder &recorder = p_editorContext.GetUndoRecorder();

	for (const std::weak_ptr<Droplet::Scene::Node> &weakNode : selection.GetSelectedNodes())
	{
		const std::shared_ptr<Droplet::Scene::Node> node = weakNode.lock();
		if (!node)
		{
			continue;
		}

		recorder.RecordNodeBeforeChange(node);

		if (std::shared_ptr<Droplet::Scene::Node> oldParent = node->GetParent().lock())
		{
			oldParent->RemoveChild(node);
		}

		if (scene)
		{
			scene->RemoveRoot(node);
		}
	}

	selection.ClearNodeSelection();
}

void Droplet::Editor::EditorShortcuts::CopySelectedNodes(EditorContext &p_editorContext)
{
	Droplet::Scene::SceneSerializer serializer;

	std::vector<nlohmann::json> serializedNodes;
	serializedNodes.reserve(p_editorContext.GetInteractionState().GetSelectedNodes().size());

	for (const std::weak_ptr<Droplet::Scene::Node>& node : p_editorContext.GetInteractionState().GetSelectedNodes())
	{
		if (node.expired())
		{
			continue;
		}
		nlohmann::json nodeJson = serializer.SerializeNode(*node.lock(), true, false, true);

		if (node.lock()->IsPrefab())
		{
			nodeJson["prefab"] = node.lock()->GetPrefabPath();
		}

		serializedNodes.push_back(std::move(nodeJson));
	}
	Editor::EditorClipboard::CopyNodes(serializedNodes);
}

void Droplet::Editor::EditorShortcuts::PasteNodes(EditorContext &p_editorContext, std::weak_ptr<Droplet::Scene::Node> p_parent)
{
	Droplet::Scene::SceneSerializer serializer;
	const std::optional<std::vector<nlohmann::json>> clipboardNodes = Editor::EditorClipboard::PasteNodes();

	if (!clipboardNodes.has_value())
	{
		return;
	}

	auto scene = p_editorContext.GetActiveScene().lock();

	bool keepTransformOnCopy = EditorConfig::LoadBool("KeepTransformOnCopy", true);

	std::optional<glm::vec3> objectPos = std::nullopt;
	if (!keepTransformOnCopy)
	{
		objectPos = p_editorContext.GetEditorCamera().GetPosition() + 
			p_editorContext.GetEditorCamera().GetForward() * 
			EditorConfig::LoadFloat("Editor.CameraPivotRadius", 8.0f);
	}

	p_editorContext.GetInteractionState().ClearNodeSelection();

	for (const nlohmann::json &nodeJson : *clipboardNodes)
	{
		std::shared_ptr<Droplet::Scene::Node> node;

		if (keepTransformOnCopy)
		{
			node = serializer.DeserializeLonsesomeNode(nodeJson, *scene);
		}
		else
		{
			node = serializer.DeserializeLonsesomeNode(nodeJson, *scene, objectPos);
		}

		std::string prefabPath = "";
		if (nodeJson.contains("prefab"))
		{
			prefabPath = nodeJson["prefab"];
		}
		node->SetPrefabPath(prefabPath);

		p_editorContext.GetUndoRecorder().RecordNodeCreated(node);
		p_editorContext.GetInteractionState().SelectNode(node, false);

		if (!p_parent.expired())
		{
			p_parent.lock()->AddChild(node, true);
		}
	}
}
