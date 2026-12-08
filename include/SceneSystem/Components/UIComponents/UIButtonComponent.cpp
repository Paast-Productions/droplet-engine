#include <UIButtonComponent.hpp>
#include "GameInput.hpp"
#include <Resource/StaticResourceHandle.hpp>
#include <Resource/Types/Texture2DResource.hpp>
#include "RenderData.hpp"
#include <SceneSystem/Node.hpp>
#include <SceneSystem/Scene.hpp>
#include <SceneSystem/SceneResourceLoad.hpp>
#include <Core/Transform.hpp>
#include <iostream>

#include <cmath>

#ifdef _EDITOR
#include <Editor/ResourceSlot.hpp>
#include "ImGui/imgui.h"
#endif

using namespace Droplet::Scene;
using namespace Droplet;

bool UIButtonComponent::UpdateInteraction()
{
	const bool hit = Raycast();

	if (hit && GameInput::Get().MousePressed(Mouse::LMB))
	{
		m_pressed = true;
		std::cout << "hello world" << std::endl;
	}

	if (GameInput::Get().MouseReleased(Mouse::LMB))
	{
		m_pressed = false;
	}

	return m_pressed;
}

glm::vec2 UIButtonComponent::GetCursorNormalize()
{
	if (EngineFlagsOwner::IsUpdateFlagSet(UpdateFlags::InEditor))
	{
		const glm::vec4 gameViewRect = GameInput::Get().GetGameViewRect();
		const glm::vec2 mousePos = { GameInput::Get().GetCursorX(), GameInput::Get().GetCursorY() };

		const float normX = (gameViewRect.z - gameViewRect.x > 0.0f) ? ((mousePos.x - gameViewRect.x) / (gameViewRect.z - gameViewRect.x)) : 0.0f;
		const float normY = (gameViewRect.w - gameViewRect.y > 0.0f) ? ((mousePos.y - gameViewRect.y) / (gameViewRect.w - gameViewRect.y)) : 0.0f;

		return m_cursor = { normX, normY };
	}
	else
	{
		int width = 0;
		int height = 0;
		if (SDL_Window* window = GameInput::Get().GetMainWindow())
		{
			SDL_GetWindowSizeInPixels(window, &width, &height);
		}

		if (width <= 0 || height <= 0)
		{
			return m_cursor = { 0.0f, 0.0f };
		}

		return m_cursor = { GameInput::Get().GetCursorX() / width, GameInput::Get().GetCursorY() / height };
	}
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

	const glm::mat4 worldMat = transform.GetMatrix(Transform::Space::World);
	const glm::mat4 invWorldMat = glm::inverse(worldMat);
	const glm::vec3 localHit = glm::vec3(invWorldMat * glm::vec4(hitPoint, 1.0f));

	const glm::vec3 center = m_bounds.GetLocalOBB().GetCenter();
	const glm::vec3 extents = m_bounds.GetLocalOBB().GetExtents();
	const float halfW = extents.x;
	const float halfH = extents.y;

	const float diffX = std::abs(localHit.x - center.x);
	const float diffY = std::abs(localHit.y - center.y);
	const float limitX = halfW - 0.01f;
	const float limitY = halfH - 0.3f;

	const bool insideX = diffX <= limitX;
	const bool insideY = diffY <= limitY;
	const bool result = insideX && insideY;

	if (GameInput::Get().MousePressed(Mouse::LMB))
	{
		std::cout << "=== UIButton Raycast Debug ===" << std::endl;
		std::cout << "cursor norm: (" << cursor.x << ", " << cursor.y << ")" << std::endl;
		std::cout << "rayOrigin:   (" << rayOrigin.x << ", " << rayOrigin.y << ", " << rayOrigin.z << ")" << std::endl;
		std::cout << "rayDir:      (" << rayDir.x << ", " << rayDir.y << ", " << rayDir.z << ")" << std::endl;
		std::cout << "planeOrigin: (" << planeOrigin.x << ", " << planeOrigin.y << ", " << planeOrigin.z << ")" << std::endl;
		std::cout << "normal:      (" << normal.x << ", " << normal.y << ", " << normal.z << ")" << std::endl;
		std::cout << "denom:       " << denom << ", t: " << t << std::endl;
		std::cout << "hitPoint:    (" << hitPoint.x << ", " << hitPoint.y << ", " << hitPoint.z << ")" << std::endl;
		std::cout << "localHit:    (" << localHit.x << ", " << localHit.y << ", " << localHit.z << ")" << std::endl;
		std::cout << "bounds c:    (" << center.x << ", " << center.y << ", " << center.z << ")" << std::endl;
		std::cout << "bounds ext:  (" << extents.x << ", " << extents.y << ", " << extents.z << ")" << std::endl;
		std::cout << "diffX / limX: " << diffX << " / " << limitX << " -> insideX: " << insideX << std::endl;
		std::cout << "diffY / limY: " << diffY << " / " << limitY << " -> insideY: " << insideY << std::endl;
		std::cout << "RESULT:      " << (result ? "TRUE" : "FALSE") << std::endl;
		std::cout << "==============================" << std::endl;
	}

	return result;
}

void UIButtonComponent::StartImpl()
{
	UIElementComponent::StartImpl();

	//m_pressed = false;
	//if (m_texturePressedName.empty())
	//{
	//	m_texturePressedName = "None (drop resource here)";
	//}
}

void UIButtonComponent::UpdateImpl()
{
	UpdateInteraction();
	UIElementComponent::UpdateImpl();
}

void UIButtonComponent::RenderUIImpl()
{
#ifdef _EDITOR
	UIElementComponent::RenderUIImpl();

	ImGui::Checkbox("Click", &m_pressed);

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
	json["pressed"] = m_pressed;
	json["PressedGUID"] = m_texturePressed.GetGUID();
	json["texturePressedName"] = m_texturePressedName;
	return json;
}

void UIButtonComponent::DeserializeImpl(const nlohmann::json p_compJson)
{
	UIElementComponent::DeserializeImpl(p_compJson);

	if (p_compJson.contains("pressed")) m_pressed = p_compJson["pressed"];
	if (p_compJson.contains("PressedGUID")) SetPressedGUID(p_compJson["PressedGUID"].get<GUID>());
	if (p_compJson.contains("texturePressedName")) m_texturePressedName = p_compJson["texturePressedName"];
}