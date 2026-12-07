#include <UIElementComponent.hpp>
#include "GameInput.hpp"
#include <Resource/StaticResourceHandle.hpp>
#include <Resource/Types/Texture2DResource.hpp>
#include "RenderData.hpp"
#include <SceneSystem/Node.hpp>
#include <SceneSystem/Scene.hpp>
#include <SceneSystem/SceneResourceLoad.hpp>
#include <Core/Transform.hpp>

#include <vector>
#include <span>
#include <array>
#include <cmath>

#ifdef _EDITOR
#include <Editor/ResourceSlot.hpp>
#include "ImGui/imgui.h"
#endif

using namespace Droplet::Scene;
using namespace Droplet;

bool UIElementComponent::UpdateInteraction()
{
	const glm::vec2 normCurser = GetCursorNormalize();
	bool good = Raycast();

	if (good && GameInput::Get().MousePressed(Mouse::LMB))
	{
		m_pressed = true;
	}

	if (GameInput::Get().MouseReleased(Mouse::LMB))
	{
		m_pressed = false;
	}
	return m_pressed;
}

glm::vec2 UIElementComponent::GetCursorNormalize()
{
	if (EngineFlagsOwner::IsUpdateFlagSet(UpdateFlags::InEditor))
	{
		const glm::vec4 gameViewRect = GameInput::Get().GetGameViewRect();
		const glm::vec2 mousePos = { GameInput::Get().GetCursorX(), GameInput::Get().GetCursorY() };

		const float normX = (gameViewRect.z - gameViewRect.x > 0.0f) ? ((mousePos.x - gameViewRect.x) / (gameViewRect.z - gameViewRect.x)) : 0.0f;
		const float normY = (gameViewRect.w - gameViewRect.y > 0.0f) ? ((mousePos.y - gameViewRect.y) / (gameViewRect.w - gameViewRect.y)) : 0.0f;

		if (GameInput::Get().KeyPressed(Key::KeySpace))
		{
			std::cout << "x: (" << gameViewRect.x << " < " << mousePos.x << " < " << gameViewRect.z << ")" << std::endl;
			std::cout << "y: (" << gameViewRect.y << " < " << mousePos.y << " < " << gameViewRect.w << ")" << std::endl;
			std::cout << "(normX: " << normX << ", normY:" << normY << ")" << std::endl;

			std::cout << std::endl;
		}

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
		return m_cursor = { GameInput::Get().GetCursorX()/width, GameInput::Get().GetCursorY()/height};	
	}
}

std::shared_ptr<CameraComponent> UIElementComponent::FindingCamera()
{
	std::shared_ptr<Node> owner = GetOwner();
	std::shared_ptr<Node> currentParent = owner->GetParent().lock();
	std::shared_ptr<CameraComponent> cameraComp;
	while (currentParent)
	{	
		cameraComp = currentParent->GetComponent<CameraComponent>();
		if (cameraComp)
		{
			break;
		}
		currentParent = currentParent->GetParent().lock();
	}
	return cameraComp;
}

void UIElementComponent::CropImage()
{
	glm::vec2 pivotCoord = GetPivotCoordinates(m_pivotPoint);

	float left = pivotCoord.x * (1.0f - m_scale.x);
	float right = pivotCoord.x + (1.0f - pivotCoord.x) * m_scale.x;

	float top = pivotCoord.y * (1.0f - m_scale.y);
	float bottom = pivotCoord.y + (1.0f - pivotCoord.y) * m_scale.y;

	glm::vec2 uvMin = { left,top };
	glm::vec2 uvMax = { right,bottom };

	SetUVRect(uvMin, uvMax);
}

void Droplet::Scene::UIElementComponent::AdjustScaleToTextureSize(StaticResourceHandle<Texture2DResource> p_texture)
{
	float width = p_texture.Get()->GetWidth();
	float height = p_texture.Get()->GetHeight();

	if (width <= height)
	{
		m_scale = glm::vec2(width/height, 1.0f);
	}
	else
	{
		m_scale = glm::vec2(1.0f, height / width);
	}
}

bool UIElementComponent::Raycast()
{
	const glm::vec2 cursor = GetCursorNormalize();

	std::shared_ptr<Node> owner = GetOwner();
	if (!owner)
	{
		Droplet::Debug::Log(Droplet::Debug::LogType::Error, "The owner of the UI element is null.");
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
		Droplet::Debug::Log(Droplet::Debug::LogType::Error, "Invalid ray intersection.");
		return false;
	}

	const float t = glm::dot(planeOrigin - rayOrigin, normal) / denom;
	if (t < 0.0f)
	{
		Droplet::Debug::Log(Droplet::Debug::LogType::Error, "Invalid ray intersection.");
		return false;
	}

	const glm::vec3 hitPoint = rayOrigin + rayDir * t;

	const glm::mat4 worldMat = transform.GetMatrix(Transform::Space::World);
	const glm::mat4 invWorldMat = glm::inverse(worldMat);
	const glm::vec3 localHit = glm::vec3(invWorldMat * glm::vec4(hitPoint, 1.0f));

	const glm::vec3 extents = m_bounds.GetLocalExtents();
	const float halfW = extents.x;
	const float halfH = extents.y;

	const float localX = localHit.x;
	const float localY = localHit.y;

	const bool insideX = std::abs(localX) <= halfW - 0.01;
	const bool insideY = std::abs(localY) <= halfH - 0.03;
	const bool isInside = insideX && insideY;

	return isInside;
}

void Droplet::Scene::UIElementComponent::StartImpl()
{
	BuildUIQuad();
}

void UIElementComponent::UpdateImpl()
{
	UpdateInteraction();
	if (m_quadDirty)
	{
		BuildUIQuad();
	}
}

void UIElementComponent::QueueRenderImpl()
{
	if (GetOwner() && GetOwner()->GetScene())
	{
		GetOwner()->GetScene()->QueueRenderable(shared_from_this());
	}
}

void UIElementComponent::RenderUIImpl()
{
#ifdef _EDITOR
	ImGui::TableNextColumn(); ImGui::Checkbox("Click", &m_pressed);

	if (!m_UIMesh)
	{
		BuildUIQuad();
	}

	if (ImGui::Button("New revision"))
	{
		BuildUIQuad();
	}

	ImGui::PushID(this);
	if (ImGui::BeginTable("UI component settings " ICON_LC_SETTINGS, 2, ImGuiTableFlags_SizingStretchProp))
	{
		ImGui::TableSetupColumn("label", ImGuiTableColumnFlags_WidthFixed, 80.0f);
		ImGui::TableSetupColumn("value", ImGuiTableColumnFlags_WidthStretch);
		GUID newGUID = C_INVALID_GUID;
		std::string newName;

		if (ResourceSlot("Texture", m_texture.GetGUID(), m_textureDisplayName, newGUID, newName, StaticResourceType::Texture2D))
		{
			SetTextureGUID(newGUID);
		}
		GUID newGUIDPressed = C_INVALID_GUID;
		std::string newNamePressed;
		if (ResourceSlot("Pressed", m_texturePressed.GetGUID(), m_texturePressedName, newGUIDPressed, newNamePressed, StaticResourceType::Texture2D))
		{
			SetPressedGUID(newGUIDPressed);
		}

		ImGui::EndTable();
	}
	ImGui::PopID();

#endif
}

Droplet::Common::RenderData Droplet::Scene::UIElementComponent::GetRenderDataImpl()
{
	Common::RenderData renderData{};
	renderData.dynamicMesh = m_UIMesh;
	const bool usePressed = m_pressed && (m_texturePressed.GetGUID() != C_INVALID_GUID);
	renderData.texData.GUID = usePressed ? m_texturePressed.GetGUID() : m_texture.GetGUID();
	renderData.texPressData.GUID = m_texturePressed.GetGUID();
	renderData.vsData.guid = C_INVALID_GUID;
	renderData.gsData.guid = C_INVALID_GUID;
	renderData.fsData.guid = C_INVALID_GUID;
	renderData.transparent = m_transparent;
	return renderData;
}

void Droplet::Scene::UIElementComponent::SetTextureGUID(GUID p_guid)
{
	m_texture = {};
	m_textureDisplayName.clear();

	if (p_guid == C_INVALID_GUID)
	{
		return;
	}
	ResourceManager &resMan = ResourceManager::GetInstance();
	m_texture = resMan.LoadResource<Texture2DResource>(p_guid,
		[this](StaticResourceHandle<Texture2DResource> texture)
		{
			AdjustScaleToTextureSize(texture);
		}
	);

	if (MetaEntry entry; resMan.GetResourceMetaEntry(p_guid, entry))
	{
		m_textureDisplayName = entry.displayName;
	}

}

void Droplet::Scene::UIElementComponent::SetPressedGUID(GUID p_guid)
{
	m_texturePressed = {};
	m_texturePressedName.clear();

	if (p_guid == C_INVALID_GUID)
	{
		return;
	}
	ResourceManager &resMan = ResourceManager::GetInstance();
	m_texturePressed = resMan.LoadResource<Texture2DResource>(p_guid,
		[this](StaticResourceHandle<Texture2DResource> texture)
		{
			AdjustScaleToTextureSize(texture);
		}
	);

	if (MetaEntry entry; resMan.GetResourceMetaEntry(p_guid, entry))
	{
		m_texturePressedName = entry.displayName;
	}
}

void Droplet::Scene::UIElementComponent::SetSize(glm::vec2 p_size)
{
	if (p_size == m_size)
	{
		return;
	}
	m_size = p_size;
	m_quadDirty = true;
}

void Droplet::Scene::UIElementComponent::SetScale(glm::vec2 p_scale)
{
	if (p_scale == m_scale)
	{
		return;
	}
	m_scale = p_scale;
	m_quadDirty = true;
}

glm::vec2 UIElementComponent::GetPivotCoordinates(PivotPoint p_point)
{
	switch (p_point)
	{
	case PivotPoint::BottomLeft: return { 0.0f,0.0f };
	case PivotPoint::BottomCenter: return { 0.5f,0.0f };
	case PivotPoint::BottomRight: return { 1.0f,0.0f };

	case PivotPoint::CenterLeft: return { 0.0f,0.5f };
	case PivotPoint::Center: return { 0.5f,0.5f };
	case PivotPoint::CenterRight: return { 1.0f,0.5f };

	case PivotPoint::TopLeft: return { 0.0f,1.0f };
	case PivotPoint::TopCenter: return { 0.5f,1.0f };
	case PivotPoint::TopRight: return { 1.0f,1.0f };

	}
	return { 0.5f,0.5f };
}

void UIElementComponent::SetPivotPoint(PivotPoint p_pivot)
{
	if (p_pivot == m_pivotPoint)
	{
		return;
	}
	m_pivotPoint = p_pivot;
	m_quadDirty = true;
}

void UIElementComponent::SetUVRect(glm::vec2 p_uvMin, glm::vec2 p_uvMax)
{
	if (p_uvMin == m_uvMin && p_uvMax == m_uvMax)
	{
		return;
	}

	glm::vec2 minBounds(0.0f, 0.0f);
	glm::vec2 maxBounds(1.0f, 1.0f);

	m_uvMin = glm::clamp(p_uvMin, minBounds, maxBounds);
	m_uvMax = glm::clamp(p_uvMax, minBounds, maxBounds);

	m_quadDirty = true;
}

nlohmann::json UIElementComponent::SerializeImpl()
{
	nlohmann::json json;

	json["pressed"] = m_pressed;

	json["size"] = { m_size.x, m_size.y };
	json["scale"] = { m_scale.x, m_scale.y };
	json["pivotpoint"] = static_cast<int>(m_pivotPoint);

	json["transparency"] = m_transparent;
	json["textureGUID"] = m_texture.GetGUID();
	json["textureDisplayName"] = m_textureDisplayName;

	json["PressedGUID"] = m_texturePressed.GetGUID();
	json["texturePressedName"] = m_texturePressedName;
	return json;
}

void UIElementComponent::DeserializeImpl(const nlohmann::json p_compJson)
{
	if (p_compJson.contains("pressed")) m_pressed = p_compJson["pressed"];

	if (p_compJson.contains("size")) m_size = glm::vec2(p_compJson["size"][0], p_compJson["size"][1]);
	if (p_compJson.contains("scale")) m_scale = glm::vec2(p_compJson["scale"][0], p_compJson["scale"][1]);
	if (p_compJson.contains("pivotpoint")) SetPivotPoint(static_cast<PivotPoint>(p_compJson["pivotpoint"]));

	if (p_compJson.contains("transparency")) m_transparent = p_compJson["transparency"];
	
	if (p_compJson.contains("textureGUID")) SetTextureGUID(p_compJson["textureGUID"].get<GUID>());
	if (p_compJson.contains("PressedGUID")) SetPressedGUID(p_compJson["PressedGUID"].get<GUID>());
	
	if (p_compJson.contains("textureDisplayName")) m_textureDisplayName = p_compJson["textureDisplayName"];
	if (p_compJson.contains("texturePressedName")) m_texturePressedName = p_compJson["texturePressedName"];

	BuildUIQuad();
}

void UIElementComponent::BuildUIQuad()
{
	ZoneScoped;

	struct QuadVertex
	{
		glm::vec3 position;
		glm::vec3 normal;
		glm::vec2 uv;
	};
	
	const float halfWidth = m_size.x * m_scale.x / 2;
	const float halfHeight = m_size.y * m_scale.y / 2;


	const std::array<QuadVertex, 6> vertices{
		{
			{{-halfWidth, -halfHeight, 0.0f}, {0, 0, 1}, {0, 0}}, {{halfWidth, -halfHeight, 0.0f}, {0, 0, 1}, {1, 0}},
			{{halfWidth, halfHeight, 0.0f}, {0, 0, 1}, {1, 1}}, {{-halfWidth, -halfHeight, 0.0f}, {0, 0, 1}, {0, 0}},
			{{halfWidth, halfHeight, 0.0f}, {0, 0, 1}, {1, 1}}, {{-halfWidth, halfHeight, 0.0f}, {0, 0, 1}, {0, 1}}
		}
	};

	const std::span<const std::byte> bytes = std::as_bytes(std::span<const QuadVertex>(vertices));

	m_UIMesh = std::make_shared<const Common::DynamicMeshData>(Common::DynamicMeshData{
		.vertexStride = sizeof(QuadVertex),
		.attributes = {
			{.location = 0, .format = Common::VertexFormat::Float3, .offset = offsetof(QuadVertex, position)},
			{.location = 1, .format = Common::VertexFormat::Float3, .offset = offsetof(QuadVertex, normal)},
			{.location = 2, .format = Common::VertexFormat::Float2, .offset = offsetof(QuadVertex, uv)}
		},
		.vertexData ={bytes.begin(), bytes.end()},
		.indices = {}
	});
		
	// work with bounds it and ray cast.
	m_bounds.SetExtents(glm::vec3{ halfWidth,halfHeight, 0.01f });
	
	GetTransform().MakePhysicsDirty();
	m_quadDirty = false;
}
