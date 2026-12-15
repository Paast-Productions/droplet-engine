#include <UIButtonComponent.hpp>
#include "GameInput.hpp"
#include <Resource/StaticResourceHandle.hpp>
#include <Resource/Types/Texture2DResource.hpp>
#include "RenderData.hpp"
#include <SceneSystem/Node.hpp>
#include <SceneSystem/Scene.hpp>
#include <SceneSystem/SceneResourceLoad.hpp>
#include <Core/Transform.hpp>

#include <Common/DisplayedTargets.hpp>

#include <algorithm>
#include <cmath>

#ifdef _EDITOR
#include <Editor/ResourceSlot.hpp>
#include "ImGui/imgui.h"
#endif

using namespace Droplet::Scene;
using namespace Droplet;

UIButtonComponent::UIButtonComponent()
{
	SetUpdateWhilePaused(true);
}

bool UIButtonComponent::UpdateInteraction()
{
	const bool hit = Raycast();

	if (hit && GameInput::Get().MousePressed(Mouse::LMB))
	{
		m_pressed = true;
	}

	if (!GameInput::Get().MouseHeld(Mouse::LMB))
	{
		m_pressed = false;
	}

	return m_pressed;
}

glm::vec2 UIButtonComponent::GetCursorNormalize()
{
	const glm::vec2 mousePos = { GameInput::Get().GetCursorX(), GameInput::Get().GetCursorY() };

#ifdef _EDITOR
	std::shared_ptr<CameraComponent> cam = FindingCamera();
	const auto rect = Common::DisplayedTargets::Find(cam->GetTarget().id);
	if (!rect)
	{
		return m_cursor = { 0.0f, 0.0f };
	}
	const glm::vec2 size = rect->max - rect->min;
	if (size.x > 0.0f && size.y > 0.0f)
	{
		const float normX = std::clamp((mousePos.x - rect->min.x) / size.x, 0.0f, 1.0f);
		const float normY = std::clamp((mousePos.y - rect->min.y) / size.y, 0.0f, 1.0f);
		return m_cursor = { normX, normY };
	}
#endif
	
	int winWidth = 0;
	int winHeight = 0;
	if (SDL_Window* window = GameInput::Get().GetMainWindow())
	{
		SDL_GetWindowSizeInPixels(window, &winWidth, &winHeight);
	}

	if (winWidth <= 0 || winHeight <= 0)
	{
		return m_cursor = { 0.0f, 0.0f };
	}

	const float normX = std::clamp(mousePos.x / static_cast<float>(winWidth), 0.0f, 1.0f);
	const float normY = std::clamp(mousePos.y / static_cast<float>(winHeight), 0.0f, 1.0f);
	return m_cursor = { normX, normY };
}

std::shared_ptr<CameraComponent> UIButtonComponent::FindingCamera()
{
	std::shared_ptr<Node> owner = GetOwner();
	if (!owner)
	{
		return nullptr;
	}

	std::shared_ptr<Node> currentParent = owner->GetParent().lock();
	while (currentParent)
	{
		if (auto cameraComp = currentParent->GetComponent<CameraComponent>())
		{
			return cameraComp;
		}
		currentParent = currentParent->GetParent().lock();
	}

	return nullptr;
}

bool UIButtonComponent::Raycast()
{
	const glm::vec2 cursor = GetCursorNormalize();

	std::shared_ptr<Node> owner = GetOwner();
	if (!owner)
	{
		Droplet::Debug::Log(Droplet::Debug::LogType::Error, "The owner of the UI button is null.");
		return false;
	}

	std::shared_ptr<CameraComponent> cameraComp = FindingCamera();
	if (!cameraComp)
	{
		Droplet::Debug::Log(Droplet::Debug::LogType::Error, "No camera component found.");
		return false;
	}

	const Math::Ray ray = cameraComp->GetCamera().GetViewRay(cursor);
	const glm::vec3 rayOrigin = ray.pos;
	const glm::vec3 rayDir = ray.dir;

	Transform& transform = owner->GetTransform();
	const glm::vec3 planeOrigin = transform.GetPosition(Transform::Space::World);
	const glm::vec3 right = glm::normalize(transform.GetRight(Transform::Space::World));
	const glm::vec3 up = glm::normalize(transform.GetUp(Transform::Space::World));
	const glm::vec3 normal = glm::normalize(glm::cross(right, up));

	const float denom = glm::dot(rayDir, normal);
	if (std::abs(denom) < 1e-6f)
	{
		return false;
	}

	const float t = glm::dot(planeOrigin - rayOrigin, normal) / denom;
	if (t < 0.0f)
	{
		return false;
	}

	const glm::vec3 hitPoint = rayOrigin + rayDir * t;
	const glm::mat4 invWorldMat = glm::inverse(transform.GetMatrix(Transform::Space::World));
	const glm::vec3 localHit = glm::vec3(invWorldMat * glm::vec4(hitPoint, 1.0f));

	const glm::vec3 center = m_bounds.GetLocalOBB().GetCenter();
	const glm::vec3 extents = m_bounds.GetLocalOBB().GetExtents();

	const float diffX = std::abs(localHit.x - center.x);
	const float diffY = std::abs(localHit.y - center.y);
	const float limitX = std::max(0.0f, extents.x);
	const float limitY = std::max(0.0f, extents.y);
	bool result = (diffX <= limitX) && (diffY <= limitY);

	return result;
}

void UIButtonComponent::StartImpl()
{
	UIElementComponent::StartImpl();
}

void UIButtonComponent::UpdateImpl()
{
	UIElementComponent::UpdateImpl();
}

void UIButtonComponent::RenderUIImpl()
{
#ifdef _EDITOR
	UIElementComponent::RenderUIImpl();

	ImGui::PushID(this);
	if (ImGui::BeginTable("UI button settings " ICON_LC_SETTINGS, 2, ImGuiTableFlags_SizingStretchProp))
	{
		ImGui::TableSetupColumn("label", ImGuiTableColumnFlags_WidthFixed, 80.0f);
		ImGui::TableSetupColumn("value", ImGuiTableColumnFlags_WidthStretch);

		GUID newGUID = C_INVALID_GUID;
		std::string newName;
		if (m_texturePressedName.empty())
		{
			m_texturePressedName = "None (drop resource here)";
		}

		if (ResourceSlot("Pressed", m_texturePressed.GetGUID(), m_texturePressedName, newGUID, newName, StaticResourceType::Texture2D))
		{
			SetPressedGUID(newGUID);
		}

		ImGui::EndTable();
	}
	ImGui::PopID();
#endif
}

Droplet::Common::RenderData UIButtonComponent::GetRenderDataImpl()
{
	Common::RenderData renderData = UIElementComponent::GetRenderDataImpl();

	const bool usePressed = m_pressed && (m_texturePressed.GetGUID() != C_INVALID_GUID);
	if (usePressed)
	{
		renderData.texData.GUID = m_texturePressed.GetGUID();
	}
	renderData.texPressData.GUID = m_texturePressed.GetGUID();

	return renderData;
}

void UIButtonComponent::SetPressedGUID(GUID p_guid)
{
	m_texturePressed = {};
	m_texturePressedName = "None (drop resource here)";

	if (p_guid == C_INVALID_GUID)
	{
		return;
	}

	ResourceManager& resMan = ResourceManager::GetInstance();
	m_texturePressed = resMan.LoadResource<Texture2DResource>(p_guid);

	if (MetaEntry entry; resMan.GetResourceMetaEntry(p_guid, entry))
	{
		m_texturePressedName = entry.displayName;
	}
}

nlohmann::json UIButtonComponent::SerializeImpl()
{
	nlohmann::json json = UIElementComponent::SerializeImpl();
	json["PressedGUID"] = m_texturePressed.GetGUID();
	json["texturePressedName"] = m_texturePressedName;
	return json;
}

void UIButtonComponent::DeserializeImpl(const nlohmann::json p_compJson)
{
	UIElementComponent::DeserializeImpl(p_compJson);

	if (p_compJson.contains("PressedGUID")) SetPressedGUID(p_compJson["PressedGUID"].get<GUID>());
	if (p_compJson.contains("texturePressedName")) m_texturePressedName = p_compJson["texturePressedName"];
}

void UIButtonComponent::ActiveChangedImpl(const bool p_active)
{
	UIElementComponent::ActiveChangedImpl(p_active);
	
	if (!p_active)
	{
		m_pressed = false;
	}
}


//OnUpdate -> OnPressed 