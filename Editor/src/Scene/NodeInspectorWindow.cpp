#include "NodeInspectorWindow.hpp"
#include <SceneSystem/Component.hpp>
#include <SceneSystem/ComponentFactory.hpp>
#include <algorithm>
#include <ComponentList.hpp>
#include <Editor/ImGuiUtils.hpp>
#include <EditorConfig.hpp>
#include <TransformSnapping.hpp>
#include <SceneSystem/Components/CameraComponent.hpp>
#include <SceneSystem/Components/ScriptComponent.hpp>
#include <SceneSystem/Components/AudioPlayerComponent.hpp>
#include <SceneSystem/Components/AudioEmitterComponent.hpp>
#include <Editor/DragDropFields.hpp>
#include <cmath>

using namespace Droplet::Editor;

namespace
{
	void ApplyChangedAxes(glm::vec3 &p_target, const glm::vec3 &p_before, const glm::vec3 &p_after)
	{
		for (int i = 0; i < 3; ++i)
		{
			if (p_before[i] != p_after[i])
			{
				p_target[i] = p_after[i];
			}
		}
	}

	std::shared_ptr<Droplet::Scene::Component> FindComponentOfType(const Droplet::Scene::Node &p_node, std::string_view p_typeName, std::size_t p_ordinal)
	{
		std::size_t seen = 0;
		for (const auto &component : p_node.GetAllComponents())
		{
			if (component && component->GetTypeName() == p_typeName)
			{
				if (seen == p_ordinal)
				{
					return component;
				}
				++seen;
			}
		}

		return nullptr;
	}

	// Returns the changed active, updateWhilePaused and data fields of a component. Null if nothing changed
	nlohmann::json BuildChangedFields(const nlohmann::json &p_before, const nlohmann::json &p_after)
	{
		nlohmann::json changes = nlohmann::json::object();
		bool changed = false;

		for (const char *key : { "active", "updateWhilePaused" })
		{
			if (p_after.contains(key) && (!p_before.contains(key) || p_before.at(key) != p_after.at(key)))
			{
				changes[key] = p_after.at(key);
				changed = true;
			}
		}

		const nlohmann::json &beforeData = p_before.at("data");
		const nlohmann::json &afterData = p_after.at("data");

		if (!beforeData.is_object() || !afterData.is_object())
		{
			if (beforeData != afterData)
			{
				changes["data"] = afterData;
				changed = true;
			}
		}
		else
		{
			nlohmann::json data = nlohmann::json::object();
			for (const auto &[key, value] : afterData.items())
			{
				if (!beforeData.contains(key) || beforeData.at(key) != value)
				{
					data[key] = value;
					changed = true;
				}
			}
			if (!data.empty())
			{
				changes["data"] = data;
			}
		}

		return changed ? changes : nlohmann::json();
	}

	void ApplyComponentChanges(const nlohmann::json &p_before, const nlohmann::json &p_after, std::string_view p_typeName, std::size_t p_typeOrdinal, const std::vector<std::shared_ptr<Droplet::Scene::Node>> &p_others)
	{
		const nlohmann::json changes = BuildChangedFields(p_before, p_after);
		if (changes.is_null())
		{
			return;
		}

		for (const std::shared_ptr<Droplet::Scene::Node> &other : p_others)
		{
			const std::shared_ptr<Droplet::Scene::Component> match = FindComponentOfType(*other, p_typeName, p_typeOrdinal);
			if (!match)
			{
				continue;
			}

			try
			{
				if (changes.contains("active"))
				{
					match->SetActiveSelf(changes.at("active").get<bool>());
				}
				if (changes.contains("updateWhilePaused"))
				{
					match->SetUpdateWhilePaused(changes.at("updateWhilePaused").get<bool>());
				}
				if (changes.contains("data"))
				{
					match->Deserialize({ { "data", changes.at("data") } });
				}
			}
			catch (const std::exception &p_error)
			{
				Droplet::Debug::Log(Droplet::Debug::LogType::Error, std::string("Could not apply component change: ") + p_error.what());
			}
		}
	}
}

void NodeInspectorWindow::SetCurrentNode(std::weak_ptr<Droplet::Scene::Node> p_nodeToInspect)
{
	if (!m_isLocked)
	{
		m_editorContext->GetInteractionState().SelectNode(p_nodeToInspect);
	}

	m_currentNode = p_nodeToInspect;
}

std::vector<std::shared_ptr<Droplet::Scene::Node>> NodeInspectorWindow::GetOtherSelectedNodes() const
{
	std::vector<std::shared_ptr<Droplet::Scene::Node>> others;

	const std::shared_ptr<Droplet::Scene::Node> inspected = m_currentNode.lock();
	const auto selected = m_editorContext->GetInteractionState().GetSelectedNodes();
	const bool inspectedIsSelected = std::any_of(selected.begin(), selected.end(), [&inspected](const std::weak_ptr<Droplet::Scene::Node> &p_node)
	{
		return p_node.lock() == inspected;
	});

	if (!inspected || !inspectedIsSelected)
	{
		return others;
	}

	for (const std::weak_ptr<Droplet::Scene::Node> &weakNode : selected)
	{
		const std::shared_ptr<Droplet::Scene::Node> node = weakNode.lock();
		if (node && node != inspected)
		{
			others.push_back(node);
		}
	}

	return others;
}

void NodeInspectorWindow::InitImpl()
{
	// Initialization for the node inspector window
	SetName("Node Inspector");
	ToggleToolbar(true);
}

void NodeInspectorWindow::CloseImpl()
{
	// Cleanup for the node inspector window
}

void NodeInspectorWindow::RenderToolbar()
{
	// Unlocking is always allowed, locking needs a node to lock onto
	const bool canToggleLock = m_isLocked || !m_currentNode.expired();

	if (!canToggleLock)
	{
		ImGui::BeginDisabled();
	}

	bool wasLocked = m_isLocked;
	if (wasLocked)
	{
		ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
	}

	if (ImGui::Button(m_isLocked ? ICON_LC_LOCK : ICON_LC_LOCK_OPEN))
	{
		m_isLocked = !m_isLocked;
	}

	if (wasLocked)
	{
		ImGui::PopStyleColor();
	}

	if (ImGui::IsItemHovered())
	{
		ImGui::SetTooltip(m_isLocked ? "Unlock inspector" : "Lock inspector to the current node");
	}

	if (!canToggleLock)
	{
		ImGui::EndDisabled();
	}

	std::weak_ptr<Droplet::Scene::Node> nodeToInspect = {};

	if (auto nodeShared = m_currentNode.lock(); nodeShared && ImGui::BeginMenu("Advanced"))
	{
		auto node = nodeShared.get();

		if (ImGui::BeginMenu("Parent"))
		{
			auto parent = node->GetParent().lock();

			if (parent)
			{
				if (ImGui::Button((parent->GetName() + "##Parent").c_str()))
				{
					nodeToInspect = parent;
				}
			}
			else
			{
				ImGui::Text("No parent");
			}

			ImGui::EndMenu();
		}

		if (ImGui::BeginMenu("Children"))
		{
			auto children = node->GetChildren();

			if (!children.empty())
			{
				int i = 0;
				for (const auto &child : children)
				{
					if (ImGui::Button((child->GetName() + "##" + std::to_string(i++)).c_str()))
					{
						nodeToInspect = child;
					}
				}
			}
			else
			{
				ImGui::Text("No children");
			}

			ImGui::EndMenu();
		}
		
		ImGui::EndMenu();
	}

	if (!nodeToInspect.expired())
	{
		SetCurrentNode(nodeToInspect);
	}
}

void NodeInspectorWindow::RenderPrefabOverrides()
{
	const std::shared_ptr<Droplet::Scene::Node> node = m_currentNode.lock();
	if (!node || !node->IsPrefab())
	{
		return;
	}

	// The overrides are read from the prefab file, so they are refreshed regularly and after each change
	constexpr double refreshInterval = 0.5;
	const double now = ImGui::GetTime();
	if (m_prefabOverridesNode.lock() != node || now - m_prefabOverridesRefreshTime > refreshInterval)
	{
		m_prefabOverridesNode = node;
		m_prefabOverridesRefreshTime = now;
		try
		{
			m_prefabOverrides = Droplet::Scene::SceneSerializer().GetPrefabOverrides(*node);
		}
		catch (const std::exception &p_error)
		{
			m_prefabOverrides.clear();
			Droplet::Debug::Log(Droplet::Debug::LogType::Error, std::string("Could not read prefab overrides: ") + p_error.what());
		}
	}

	if (!ImGui::TreeNode(std::format("Prefab Overrides ({})", m_prefabOverrides.size()).c_str()))
	{
		return;
	}

	if (m_prefabOverrides.empty())
	{
		ImGui::TextDisabled("No overrides");
		ImGui::TreePop();
		return;
	}

	// Editing a prefab saves the prefab itself, so the instance's overrides cannot be written to a scene
	if (m_editorContext->IsEditingPrefab())
	{
		ImGui::TextDisabled("Overrides cannot be changed while editing a prefab");
		ImGui::TreePop();
		return;
	}

	// Buttons only record the request. The change runs after the list, since it replaces the node being drawn
	const int count = static_cast<int>(m_prefabOverrides.size());
	bool applyAll = false;
	bool revertAll = false;
	int applyIndex = -1;
	int revertIndex = -1;

	if (ImGui::Button("Apply All"))
	{
		applyAll = true;
	}
	if (ImGui::IsItemHovered())
	{
		ImGui::SetTooltip("Writes all overrides into the prefab file, so every instance receives them");
	}

	ImGui::SameLine();

	if (ImGui::Button("Revert All"))
	{
		revertAll = true;
	}
	if (ImGui::IsItemHovered())
	{
		ImGui::SetTooltip("Removes all overrides from the scene file. They are reverted when the scene is saved and reloaded");
	}

	for (int i = 0; i < count; ++i)
	{
		const auto &entry = m_prefabOverrides[i];

		ImGui::PushID(i);
		ImGui::Separator();

		ImGui::TextColored(ImVec4(0.85f, 0.8f, 0.0f, 1.0f), "%s: ", entry.target.c_str());

		// Color based on whether the override is pending a revert or not
		if (entry.field.empty())
		{
			ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.8f, 0.2f, 0.2f, 1.0f));
			ImGui::TextWrapped("%s", entry.change.c_str());
		}
		else
		{
			ImGui::PushStyleColor(ImGuiCol_Text, entry.isPendingRevert ? ImVec4(0.2f, 0.7f, 0.9f, 1.0f) : ImVec4(0.2f, 0.8f, 0.2f, 1.0f));
			ImGui::TextWrapped("%s %s", entry.field.c_str(), entry.change.c_str());
		}
		ImGui::PopStyleColor();

		if (entry.isPendingRevert)
		{
			ImGui::TextDisabled("Reverted in the scene file, applies when the scene is saved and reloaded");
		}
		else
		{
			if (ImGui::Button("Apply"))
			{
				applyIndex = i;
			}
			if (ImGui::IsItemHovered())
			{
				ImGui::SetTooltip("Writes this override into the prefab file");
			}

			ImGui::SameLine();

			if (ImGui::Button("Revert"))
			{
				revertIndex = i;
			}
			if (ImGui::IsItemHovered())
			{
				ImGui::SetTooltip("Removes this override from the scene file. It is reverted when the scene is saved and reloaded");
			}
		}
		ImGui::PopID();
	}

	ImGui::TreePop();

	if (!applyAll && !revertAll && applyIndex < 0 && revertIndex < 0)
	{
		return;
	}

	try
	{
		Droplet::Scene::SceneSerializer serializer;
		const std::shared_ptr<Droplet::Scene::Scene> scene = node->GetScene();
		const std::string scenePath = std::string(ROOT_PATH "/GameData/Scenes/") + (scene ? scene->GetName() : std::string()) + ".json";

		if (applyAll || applyIndex >= 0)
		{
			nlohmann::json operations = nlohmann::json::array();
			for (int i = 0; i < count; ++i)
			{
				if (!m_prefabOverrides[i].isPendingRevert && (applyAll || i == applyIndex))
				{
					operations.push_back(m_prefabOverrides[i].operation);
				}
			}

			serializer.CommitPrefabOverrides(*node, operations);
			// The prefab changed, so the scene entry's overrides are relative to it again
			serializer.UpdateSceneFileOverrides(*node, scenePath);
		}
		else
		{
			nlohmann::json reverted = nlohmann::json::array();
			for (int i = 0; i < count; ++i)
			{
				if (!m_prefabOverrides[i].isPendingRevert && (revertAll || i == revertIndex))
				{
					reverted.push_back(m_prefabOverrides[i].operation);
				}
			}

			serializer.RevertPrefabOverrides(*node, reverted, scenePath);
		}

		m_prefabOverridesRefreshTime = -1.0;
	}
	catch (const std::exception &p_error)
	{
		Droplet::Debug::Log(Droplet::Debug::LogType::Error, std::string("Prefab override failed: ") + p_error.what());
	}
}

void NodeInspectorWindow::RenderImpl()
{
	const auto &selectedNodes = m_editorContext->GetInteractionState().GetSelectedNodes();

	// A locked inspector keeps its node until that node is destroyed
	if (m_isLocked && m_currentNode.expired())
	{
		m_isLocked = false;
	}

	if (!m_isLocked)
	{
		if (selectedNodes.empty())
		{
			m_currentNode.reset();
		}
		else
		{
			m_currentNode = selectedNodes.back().lock();
		}
	}

	m_editorContext->SetInspectedNode(m_currentNode);

	// No selected node
	if (m_currentNode.expired())
	{
		ImGui::Text("Select a node");
		return;
	}

	// Push ID
	uintptr_t nodeNumber = (uintptr_t)(m_currentNode.lock().get());
	std::string nodeString = std::to_string(nodeNumber);
	ImGui::PushID(nodeString.c_str());

	const std::vector<std::shared_ptr<Droplet::Scene::Node>> otherNodes = GetOtherSelectedNodes();

	float availWidth = ImGui::GetContentRegionAvail().x;
	float iconButtonWidth = ImGui::GetFrameHeight();

	ImGui::SetNextItemWidth(availWidth - iconButtonWidth - ImGui::GetStyle().ItemSpacing.x);

	// Name, which is only edited for a single node
	if (otherNodes.empty())
	{
		std::string stringNodeName = m_currentNode.lock()->GetName();
		if (ImGui::InputText("##Node Name", &stringNodeName))
		{
			m_currentNode.lock()->SetName(stringNodeName);
		}
	}
	else
	{
		std::string selectionLabel = std::format("{} nodes selected", otherNodes.size() + 1);
		ImGui::InputText("##Node Name", &selectionLabel, ImGuiInputTextFlags_ReadOnly);
	}

	ImGui::SameLine();

	// Active
	bool active = m_currentNode.lock()->IsActiveSelf();
	if (ImGui::Checkbox("##Active", &active))
	{
		m_currentNode.lock()->SetActiveSelf(active);
		for (const std::shared_ptr<Droplet::Scene::Node> &other : otherNodes)
		{
			other->SetActiveSelf(active);
		}
	}

	Common::DrawLayer drawLayer = m_currentNode.lock()->GetDrawLayer();
	if (Common::DrawLayerUtility::SetLayerUI("Draw Layer", drawLayer))
	{
		m_currentNode.lock()->SetDrawLayer(drawLayer);
		for (const std::shared_ptr<Droplet::Scene::Node> &other : otherNodes)
		{
			other->SetDrawLayer(drawLayer);
		}
	}

	CollisionLayer collisionLayerMask = m_currentNode.lock()->GetCollisionLayerMask();
	if (CollisionLayerUtility::SetLayerMaskUI("Collision Layers", collisionLayerMask))
	{
		m_currentNode.lock()->SetCollisionLayerMask(collisionLayerMask);
		for (const std::shared_ptr<Droplet::Scene::Node> &other : otherNodes)
		{
			other->SetCollisionLayerMask(collisionLayerMask);
		}
	}

	if (otherNodes.empty() && m_currentNode.lock()->IsPrefab())
	{
		std::string prefabPath = m_currentNode.lock()->GetPrefabPath();

		float spacing = ImGui::GetStyle().ItemSpacing.x;
		float saveButtonWidth = ImGui::CalcTextSize(ICON_LC_SAVE).x + spacing;
		float undoButtonWidth = ImGui::CalcTextSize(ICON_LC_X).x + spacing;

		float undoPrefabButtonPosX = ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - undoButtonWidth;
		float savePrefabButtonPosX = undoPrefabButtonPosX - spacing - saveButtonWidth;

		std::string prefabName = std::format("Prefab: {}", prefabPath);
		float textWidth = ImGui::CalcTextSize(prefabName.c_str()).x;
		float textPosX = ImGui::GetCursorPosX();

		if (textPosX + textWidth > savePrefabButtonPosX)
		{
			// Text is too long, show as much as possible, then add ellipsis

			std::string newDisplayName = prefabName;
			while (ImGui::CalcTextSize((newDisplayName + "...").c_str()).x > savePrefabButtonPosX - textPosX && !newDisplayName.empty())
			{
				newDisplayName.pop_back();
			}
			prefabName = newDisplayName + "...";
		}

		ImGui::TextColored(ImVec4(0.7f, 0.7f, 0.1f, 1.0f), prefabName.c_str());

		ImGui::SameLine();
		ImGui::SetCursorPosX(savePrefabButtonPosX);

		if (ImGui::Button(ICON_LC_SAVE))
		{
			m_editorContext->SavePrefab(*m_currentNode.lock());
		}

		ImGui::SameLine();
		ImGui::SetCursorPosX(undoPrefabButtonPosX);

		// Make red
		ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.7f, 0.0f, 0.0f, 1.0f));
		ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.6f, 0.2f, 0.2f, 1.0f));
		ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.5f, 0.3f, 0.3f, 1.0f));
		
		if (ImGui::Button(ICON_LC_X))
		{
			// Unpacked children are no longer the prefab's children, so they must not keep its file IDs
			Droplet::Scene::SceneSerializer::UnlinkPrefabSourceIDs(*m_currentNode.lock());
			m_currentNode.lock()->SetPrefabPath("");
		}

		ImGui::PopStyleColor(3);

		RenderPrefabOverrides();
	}

	// Transform
	if (ImGui::CollapsingHeader("Transform", ImGuiTreeNodeFlags_DefaultOpen))
	{
		using namespace Droplet::Scene;
		using TSpace = Transform::Space;

		TSpace space = (TSpace)EditorConfig::LoadInt("manipulateSpace", static_cast<int>(TSpace::World));
		const TransformSnapSettings snapSettings = TransformSnapSettings::Load();
		const bool snapActive = snapSettings.IsActive(ImGui::GetIO().KeyAlt);
		const float translateSnap = snapActive ? snapSettings.translate : 0.0f;
		const float rotateSnap = snapActive ? snapSettings.rotate : 0.0f;
		const float scaleSnap = snapActive ? snapSettings.scale : 0.0f;

		Transform &transform = m_currentNode.lock()->GetTransform();
		float drag_speed = 0.005f;

		glm::vec3 pos = transform.GetPosition(space);
		const glm::vec3 prevPos = pos;
		const bool snapRelative = !snapSettings.absolute;
		if (DragFloat3Snapped("Position", pos, drag_speed, translateSnap, snapRelative))
		{
			transform.SetPosition(pos, space);
			for (const std::shared_ptr<Droplet::Scene::Node> &other : otherNodes)
			{
				glm::vec3 otherPos = other->GetTransform().GetPosition(space);
				ApplyChangedAxes(otherPos, prevPos, pos);
				other->GetTransform().SetPosition(otherPos, space);
			}
		}
		ImGui::LockToItem();

		if (ImGui::BeginPopupContextItem("Position Context Menu"))
		{
			if (ImGui::MenuItem("Reset"))
			{
				transform.SetPosition(glm::vec3(0.0f), space);
				for (const std::shared_ptr<Droplet::Scene::Node> &other : otherNodes)
				{
					other->GetTransform().SetPosition(glm::vec3(0.0f), space);
				}
			}
			ImGui::EndPopup();
		}

		glm::vec3 prevRot = glm::degrees(transform.GetEuler(space));
		glm::vec3 rot = prevRot;
		if (DragFloat3Snapped("Rotation", rot, drag_speed * 40.0f, rotateSnap, snapRelative))
		{
			/*if (rot.x != prevRot.x)
			{
				float deltaRot = glm::radians(rot.x - prevRot.x);
				transform.RotateAxis(deltaRot, glm::vec3(1.0f, 0.0f, 0.0f), space);
			}
			else if (rot.y != prevRot.y)
			{
				float deltaRot = glm::radians(rot.y - prevRot.y);
				transform.RotateAxis(deltaRot, glm::vec3(0.0f, 1.0f, 0.0f), space);
			}
			else if (rot.z != prevRot.z)
			{
				float deltaRot = glm::radians(rot.z - prevRot.z);
				transform.RotateAxis(deltaRot, glm::vec3(0.0f, 0.0f, 1.0f), space);
			}*/
			transform.SetEuler(glm::radians(rot), space);
			for (const std::shared_ptr<Droplet::Scene::Node> &other : otherNodes)
			{
				Transform &otherTransform = other->GetTransform();
				glm::vec3 otherRot = glm::degrees(otherTransform.GetEuler(space));
				ApplyChangedAxes(otherRot, prevRot, rot);
				otherTransform.SetEuler(glm::radians(otherRot), space);
			}
		}
		ImGui::LockToItem();

		// HACK: (EDITOR) Resetting rotation to zero doesn't consistently undo all rotation. 
		// Added a right-click context menu to reset rotation to alleviate issue.

		if (ImGui::BeginPopupContextItem("Rotation Context Menu"))
		{
			if (ImGui::MenuItem("Reset"))
			{
				transform.SetRotation(glm::quat(1.0f, 0.0f, 0.0f, 0.0f), space);
				for (const std::shared_ptr<Droplet::Scene::Node> &other : otherNodes)
				{
					other->GetTransform().SetRotation(glm::quat(1.0f, 0.0f, 0.0f, 0.0f), space);
				}
			}
			ImGui::EndPopup();
		}

		glm::vec3 scl = transform.GetScale();
		const glm::vec3 oldScl = scl;
		int scaleAxis = -1;
		if (DragFloat3Snapped("Scale", scl, drag_speed * 0.5f, scaleSnap, snapRelative, &scaleAxis))
		{
			if (m_lockScale && scaleAxis >= 0 && oldScl[scaleAxis] != 0.0f)
			{
				// Other axes keep their ratio to the edited axis, which is already snapped.
				const float factor = scl[scaleAxis] / oldScl[scaleAxis];
				for (int i = 0; i < 3; ++i)
				{
					if (i != scaleAxis)
					{
						scl[i] = oldScl[i] * factor;
					}
				}
			}

			transform.SetScale(scl);
			for (const std::shared_ptr<Droplet::Scene::Node> &other : otherNodes)
			{
				Transform &otherTransform = other->GetTransform();
				glm::vec3 otherScl = otherTransform.GetScale();
				ApplyChangedAxes(otherScl, oldScl, scl);
				otherTransform.SetScale(otherScl);
			}
		}
		ImGui::LockToItem();

		if (ImGui::BeginPopupContextItem("Scale Context Menu"))
		{
			if (ImGui::MenuItem("Reset"))
			{
				transform.SetScale(glm::vec3(1.0f));
				for (const std::shared_ptr<Droplet::Scene::Node> &other : otherNodes)
				{
					other->GetTransform().SetScale(glm::vec3(1.0f));
				}
			}
			ImGui::EndPopup();
		}

		// Lock scale
		ImGui::Checkbox("Lock Scale", &m_lockScale);
	}

	// Button width
	const float buttonWidth = ImGui::GetContentRegionAvail().x;
	const float buttonHeight = ImGui::GetTextLineHeight() * 1.5f;
	const float buttonMargin = buttonWidth * 0.2f;

	// Vector of components
	const std::vector<std::shared_ptr<Droplet::Scene::Component>> components = m_currentNode.lock()->GetAllComponents(); // TODO: (SCENE) Make weak pointer

	for (std::size_t componentIndex = 0; componentIndex < components.size(); ++componentIndex)
	{
		const auto &component = components[componentIndex];
		if (!component)
		{
			continue;
		}

		std::size_t typeOrdinal = 0;
		for (std::size_t i = 0; i < componentIndex; ++i)
		{
			if (components[i] && components[i]->GetTypeName() == component->GetTypeName())
			{
				++typeOrdinal;
			}
		}

		uintptr_t thisNumber = (uintptr_t)(component.get());
		std::string thisString = std::to_string(thisNumber);
		ImGui::PushID(thisString.c_str());

		// The actual header
		std::string headerLabel = "";

		if (component->GetTypeName() == "ScriptComponent")
		{
			// Set name to the script name if it has a script
			Droplet::Scene::ScriptComponent *scriptComp = dynamic_cast<Droplet::Scene::ScriptComponent *>(component.get());
			std::string scriptPath = scriptComp->GetScriptPath();

			if (!scriptPath.empty())
			{
				std::string scriptName = scriptPath.substr(scriptPath.find_last_of("/\\") + 1);
				scriptName = scriptName.substr(0, scriptName.find_last_of('.'));
				headerLabel = scriptName + " (script)";
			}
		}

		if (component->GetTypeName() == "AudioEmitterComponent")
		{
			Droplet::Scene::AudioEmitterComponent *emitterComp = dynamic_cast<Droplet::Scene::AudioEmitterComponent *>(component.get());
			std::string name = emitterComp->GetName();

			if (!name.empty())
			{
				headerLabel = name + " (audio emitter)";
			}
		}
		
		if (component->GetTypeName() == "AudioPlayerComponent")
		{
			Droplet::Scene::AudioPlayerComponent *audioplayer = dynamic_cast<Droplet::Scene::AudioPlayerComponent *>(component.get());
			std::string name = audioplayer->GetName();

			if (!name.empty())
			{
				headerLabel = name + " (audio player)";
			}
		}

		if (headerLabel.empty())
		{
			headerLabel = component->GetTypeName().data();

			// Remove "component" suffix from name if it exists
			if (headerLabel.size() >= 9 && headerLabel.compare(headerLabel.size() - 9, 9, "Component") == 0)
			{
				headerLabel = headerLabel.substr(0, headerLabel.size() - 9);
			}
		}

		bool isOpen = ImGui::CollapsingHeader(headerLabel.c_str(), ImGuiTreeNodeFlags_DefaultOpen);

		if (ImGui::BeginDragDropSource())
		{
			ComponentDragDropData payloadData{m_currentNode.lock().get(), component.get()};
			ImGui::SetDragDropPayload(PAYLOAD_COMPONENT.data(), &payloadData, sizeof(payloadData));
			ImGui::TextUnformatted(headerLabel.c_str());
			ImGui::EndDragDropSource();
		}

		if (ImGui::BeginDragDropTarget())
		{
			if (const ImGuiPayload *payload = ImGui::AcceptDragDropPayload(PAYLOAD_COMPONENT.data()))
			{
				if (payload->DataSize == sizeof(ComponentDragDropData))
				{
					const auto &data = *static_cast<const ComponentDragDropData *>(payload->Data);
					auto sourceNode = data.sourceNode
						? data.sourceNode->weak_from_this().lock()
						: nullptr;
					if (sourceNode && data.component)
					{
						m_editorContext->GetUndoRecorder().RecordComponentBeforeChange(FindAttachedComponent(*sourceNode, data.component));
						sourceNode->MoveComponent(
							data.component,
							*m_currentNode.lock(),
							componentIndex);
					}
				}
			}
			ImGui::EndDragDropTarget();
		}

		// The right click on header
		if (ImGui::BeginPopupContextItem("popup"))
		{
			if (ImGui::MenuItem("Remove Component"))
			{
				m_editorContext->GetUndoRecorder().RecordComponentBeforeChange(component);
				DetachComponent(component);

				for (const std::shared_ptr<Droplet::Scene::Node> &other : otherNodes)
				{
					if (const std::shared_ptr<Droplet::Scene::Component> match = FindComponentOfType(*other, component->GetTypeName(), typeOrdinal))
					{
						m_editorContext->GetUndoRecorder().RecordComponentBeforeChange(match);
						DetachComponent(match);
					}
				}
			}
			ImGui::EndPopup();
		}

		// Rendering the component UI if header is open
		if (isOpen)
		{
			if (otherNodes.empty())
			{
				component->RenderUI();
			}
			else
			{
				const nlohmann::json before = component->Serialize();
				component->RenderUI();
				ApplyComponentChanges(before, component->Serialize(), component->GetTypeName(), typeOrdinal, otherNodes);
			}
		}

		ImGui::PopID();
	}

	ImGui::Dummy(ImVec2(0, 18));

	ImGui::Indent(buttonMargin);
	if (ImGui::Button("+ Add Component", ImVec2(buttonWidth - buttonMargin * 2.0f, buttonHeight)))
	{
		Scene::OpenComponentList();
	}

	std::string selectedComponentName = "";
	if (Scene::ShowComponentList(&selectedComponentName))
	{
		auto newComp = Droplet::Scene::ComponentFactory::CreateComponent(selectedComponentName);
		if (const std::shared_ptr<Droplet::Scene::Component> attached = m_currentNode.lock()->AttachComponent(newComp).lock())
		{
			m_editorContext->GetUndoRecorder().RecordComponentCreated(attached);
		}

		for (const std::shared_ptr<Droplet::Scene::Node> &other : otherNodes)
		{
			auto otherComp = Droplet::Scene::ComponentFactory::CreateComponent(selectedComponentName);
			if (const std::shared_ptr<Droplet::Scene::Component> attached = other->AttachComponent(otherComp).lock())
			{
				m_editorContext->GetUndoRecorder().RecordComponentCreated(attached);
			}
		}
	}

	ImGui::PopID();
}

bool NodeInspectorWindow::DragFloat3Snapped(const char *p_label, glm::vec3 &p_value, float p_speed, float p_snapIncrement, bool p_relative, int *p_changedAxis)
{
	if (p_changedAxis)
	{
		*p_changedAxis = -1;
	}

	const ImGuiID id = ImGui::GetID(p_label);
	const bool dragging = m_snapDrag.id == id;
	glm::vec3 raw = dragging ? m_snapDrag.value : p_value;
	const glm::vec3 start = dragging ? m_snapDrag.start : p_value;

	const glm::vec3 previousRaw = raw;
	const bool changed = ImGui::DragFloat3(p_label, &raw.x, p_speed);

	if (ImGui::IsAnyItemActive())
	{
		if (changed || dragging)
		{
			m_snapDrag = { id, raw, start };
		}
	}
	else
	{
		m_snapDrag.id = 0;
	}

	if (!changed)
	{
		return false;
	}

	// Only the axis being edited is written, so untouched axes keep their values.
	const bool snap = p_snapIncrement > 0.0f;
	for (int i = 0; i < 3; ++i)
	{
		if (raw[i] == previousRaw[i])
		{
			continue;
		}
		if (p_changedAxis && *p_changedAxis < 0)
		{
			*p_changedAxis = i;
		}
		const float origin = p_relative ? start[i] : 0.0f;
		p_value[i] = snap ? SnapToIncrement(raw[i], p_snapIncrement, origin) : raw[i];
	}
	return true;
}
