#ifndef _GAME
#include <Editor/ComponentSlot.hpp>

#include <Editor/DragDropFields.hpp>
#include <SceneSystem/Node.hpp>

#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace
{
	struct ComponentChoice
	{
		std::weak_ptr<Droplet::Scene::Component> component;
		std::string label;
	};

	std::string GetComponentLabel(const std::shared_ptr<Droplet::Scene::Component> &component)
	{
		const auto owner = component->GetOwner();
		std::string label = owner ? owner->GetName() + " / " : std::string{};
		label += component->GetTypeName();
		return label;
	}

	void FindMatchingComponents(
		const std::shared_ptr<Droplet::Scene::Node> &node,
		const std::function<bool(const std::shared_ptr<Droplet::Scene::Component> &)> &acceptComponent,
		std::vector<ComponentChoice> &choices)
	{
		const auto addFromNode = [&](const std::shared_ptr<Droplet::Scene::Node> &currentNode)
		{
			const auto components = currentNode->GetAllComponents();
			for (const auto &component : components)
			{
				if (acceptComponent(component))
				{
					std::string label = GetComponentLabel(component);
					label += " [node " + std::to_string(currentNode->GetID()) +
						", component " + std::to_string(component->GetID()) + "]";
					choices.push_back({ component, std::move(label) });
				}
			}
		};

		addFromNode(node);
		for (const auto &child : node->GetChildren(true))
		{
			addFromNode(child);
		}
	}

	std::unordered_map<ImGuiID, std::vector<ComponentChoice>> s_componentChoices;
}

bool Droplet::Editor::ComponentSlotImpl(
	const char *p_label,
	std::weak_ptr<Droplet::Scene::Component> &p_component,
	ImVec2 p_buttonSize,
	const std::function<bool(const std::shared_ptr<Droplet::Scene::Component> &)> &p_acceptComponent)
{
	using namespace ImGui;
	using namespace Droplet::Editor;
	using Droplet::Scene::Node;

	bool changed = false;
	PushID(p_label);
	BeginGroup();
	TextUnformatted(p_label);
	SameLine();

	std::string displayName = "None";
	if (const auto current = p_component.lock())
	{
		displayName = GetComponentLabel(current);
	}

	Button(displayName.c_str(), p_buttonSize);
	const ImGuiID popupID = GetID("ComponentSlotPopup");
	auto &choices = s_componentChoices[popupID];

	if (BeginDragDropTarget())
	{
		if (const ImGuiPayload *payload = AcceptDragDropPayload(PAYLOAD_COMPONENT.data()))
		{
			if (payload->DataSize == sizeof(ComponentDragDropData))
			{
				const auto &data = *static_cast<const ComponentDragDropData *>(payload->Data);
				if (data.component)
				{
					if (auto component = data.component->weak_from_this().lock();
						component && p_acceptComponent(component))
					{
						p_component = component;
						changed = true;
					}
				}
			}
		}

		const ImGuiPayload *nodePayload = AcceptDragDropPayload("SCENE_NODE");
		if (!nodePayload)
		{
			nodePayload = AcceptDragDropPayload(PAYLOAD_NODE.data());
		}
		if (nodePayload && nodePayload->DataSize == sizeof(Node *))
		{
			Node *nodePointer = *static_cast<Node *const *>(nodePayload->Data);
			const auto node = nodePointer ? nodePointer->weak_from_this().lock() : nullptr;
			if (node)
			{
				choices.clear();
				FindMatchingComponents(node, p_acceptComponent, choices);
				if (choices.size() == 1)
				{
					p_component = choices.front().component;
					changed = true;
					choices.clear();
				}
				else if (choices.size() > 1)
				{
					OpenPopup("ComponentSlotPopup");
				}
			}
		}
		EndDragDropTarget();
	}

	if (BeginPopup("ComponentSlotPopup"))
	{
		bool hasAvailableComponent = false;
		for (const ComponentChoice &choice : choices)
		{
			if (choice.component.expired())
			{
				continue;
			}

			hasAvailableComponent = true;
			if (Selectable(choice.label.c_str()))
			{
				if (auto component = choice.component.lock())
				{
					p_component = component;
					changed = true;
				}
				CloseCurrentPopup();
			}
		}
		if (!hasAvailableComponent)
		{
			TextDisabled("No matching components remain");
		}
		EndPopup();
	}

	EndGroup();
	PopID();
	return changed;
}

bool Droplet::Editor::ComponentSlotByType(
	const char *p_label,
	std::weak_ptr<Droplet::Scene::Component> &p_component,
	const std::string &p_componentType,
	ImVec2 p_buttonSize)
{
	return ComponentSlotImpl(
		p_label,
		p_component,
		p_buttonSize,
		[&p_componentType](const std::shared_ptr<Droplet::Scene::Component> &candidate)
		{
			return p_componentType.empty() || p_componentType == "Component" ||
				candidate->GetTypeName() == p_componentType;
		});
}

#endif
