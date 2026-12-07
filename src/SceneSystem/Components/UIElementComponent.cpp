#include <UIElementComponent.hpp>
#include "GameInput.hpp"
#include <Resource/StaticResourceHandle.hpp>
#include <Resource/Types/Texture2DResource.hpp>
#include "RenderData.hpp"
#include <SceneSystem/Node.hpp>
#include <SceneSystem/Scene.hpp>
#include <SceneSystem/SceneResourceLoad.hpp>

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


//bool UIElementComponent::IsPointInsideTriangle(glm::vec2 p_corner_a, glm::vec2 p_corner_b, glm::vec2 p_corner_c)
//{
//	const glm::vec2 normCurser = GetCursorNormalize();
//
//	float denominator =
//		(p_corner_b.y - p_corner_c.y) * (p_corner_a.x - p_corner_c.x) +
//		(p_corner_c.x -p_corner_b.x) * (p_corner_a.y - p_corner_c.y);
//
//	if (denominator == 0.0f)
//		return false;
//
//	float alpha =
//		((p_corner_b.y - p_corner_c.y) * (normCurser.x - p_corner_c.x) +
//			(p_corner_c.x - p_corner_b.x) * (normCurser.y - p_corner_c.y)) / denominator;
//
//	float beta =
//		((p_corner_c.y - p_corner_a.y) * (normCurser.x - p_corner_c.x) +
//			(p_corner_a.x - p_corner_c.x) * (normCurser.y - p_corner_c.y)) / denominator;
//
//	float gamma = 1.0f - alpha - beta;
//
//	bool result = alpha >= 0.0f &&
//			beta >= 0.0f &&
//			gamma >= 0.0f;
//
//	return result;
//}
//
//bool UIElementComponent::IsPointInsideRectangle(glm::vec2 p_position, glm::vec2 p_size)
//{
//	const glm::vec2 normCurser = GetCursorNormalize();
//
//	bool result = (normCurser.x >= p_position.x &&
//			normCurser.x <= p_position.x + p_size.x) &&
//			(normCurser.y >= p_position.y &&
//				normCurser.y <= p_position.y + p_size.y);
//		
//		//std::cout << "cursor: (" << normCurser.x << ", " << normCurser.y << ")"
//		//    << " | rect pos: (" << p_position.x << ", " << p_position.y << ")"
//		//    << " | rect size: (" << p_size.x << ", " << p_size.y << ")"
//		//    << " | inside: " << std::boolalpha << result << '\n';
//
//	return result;
//}
//
//	//This one good be wrong/
//glm::vec2 UIElementComponent::GetCursorNormalize()
//{
//		//vi kan kolla om är i editorn eller inte
//	if (EngineFlagsOwner::IsUpdateFlagSet(UpdateFlags::InEditor))
//	{
//			//TODO
//		   //få storlek och pos funnktionen heter renderimpl som finns i sceneviewwindow
//			//Engine::GetGameViewRect();
//		const glm::vec4 gameViewRect = GameInput::Get().GetGameViewRect();
//		const glm::vec2 mousePos = { GameInput::Get().GetCursorX(), GameInput::Get().GetCursorY() };
//		const float localX = mousePos.x - gameViewRect.x;
//		const float localY = mousePos.y - gameViewRect.y;
//
//			//std::cout << "--------------------------        " << localX << " " << localY << "             --------------------------\n";
//
//		const bool insideX = (localX >= 0.0f) && (localX <= gameViewRect.z);
//		const bool insideY = (localY >= 0.0f) && (localY <= gameViewRect.w);
//		const bool insideView = insideX && insideY;
//
//			//std::cout << "--------------------------        " << insideView << "             --------------------------\n";
//
//		const float normX = (gameViewRect.z > 0.0f) ? (localX / gameViewRect.z) : 0.0f;
//		const float normY = (gameViewRect.w > 0.0f) ? (localY / gameViewRect.w) : 0.0f;
//
//		if (GameInput::Get().KeyPressed(Key::KeySpace))
//		{
//			std::cout << "x: (" << gameViewRect.x << " < " << mousePos.x << " < " << gameViewRect.z << ")" << std::endl;
//			std::cout << "y: (" << gameViewRect.y << " < " << mousePos.y << " < " << gameViewRect.w << ")" << std::endl;
//			std::cout << std::endl;
//
//				//std::cout << (insideView ? "Inside" : "Outside") << "\t(" << localX << ", " << localY << ") (" <<  << std::endl;
//		}
//
//		return m_cursor = { normX, normY };
//	}
//	else
//	{
//		int width = 0;
//		int height = 0;
//		if (SDL_Window* window = GameInput::Get().GetMainWindow())
//		{
//			SDL_GetWindowSizeInPixels(window, &width, &height);
//		}
//		return m_cursor = { GameInput::Get().GetCursorX()/width, GameInput::Get().GetCursorY()/height};
//			
//	}
//}
//
//
//bool UIElementComponent::IsPointInsideCircle(glm::vec2 p_position, float p_radius)
//{
//	const glm::vec2 normCurser = GetCursorNormalize();
//
//	float dx = normCurser.x - p_position.x;
//	float dy = normCurser.y - p_position.y;
//
//	bool result = (dx * dx + dy * dy) <= (p_radius * p_radius);
//	return result;
//}
//
void Droplet::Scene::UIElementComponent::CropImage()
{
	glm::vec2 pivotCoord = GetPivotCoordinates(m_pivotPoint);

	float left = pivotCoord.x *(1.0f - m_scale.x);
	float right =pivotCoord.x + (1.0f - pivotCoord.x) * m_scale.x;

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
		m_aspectRatioScale = glm::vec2(width/height, 1.0f);
	}
	else
	{
		m_aspectRatioScale = glm::vec2(1.0f, height / width);
	}
	m_quadDirty = true;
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
	if (m_pressed)
	{
		if (GameInput::Get().MousePressed(Mouse::LMB))
		{
				//TODO
				//Need do to something. But currently i do not know
		}
	}

	bool dirty = false;

	if (!m_UIMesh)
	{
		BuildUIQuad();
	}

	if (ImGui::Button("Rebuild " ICON_LC_ROTATE_CCW))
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
		ImGui::EndTable();
	}
	ImGui::PopID();

	if (ImGui::TreeNode("Fill amount " ICON_LC_GLASS_WATER))
	{
		if (ImGui::SliderFloat("Fill amount X ", &m_scale.x, 0.0f, 1.0f, "%3f"))
		{
			SetScale(m_scale);
			CropImage();
			dirty = true;
		}


		if (ImGui::SliderFloat("Fill amount Y ", &m_scale.y, 0.0f, 1.0f, "%3f"))
		{
			SetScale(m_scale);
			CropImage();
			dirty = true;
		}
		ImGui::TreePop();
	}

	if (ImGui::TreeNode("Pivot Point " ICON_LC_PANEL_LEFT_CLOSE))
	{
		const float cellSize = 30.0f;

		const char *pivotNames[3][3] =
		{
			{"BL","BC","BR"},
			{"CL","C","CR"},
			{"TL","TC","TR"}
		};

		PivotPoint currentPoint = GetPivotPoint();

		for (int y = 0; y < 3; y++)
		{
			for (int x = 0; x < 3; x++)
			{
				if (x > 0)
				{
					ImGui::SameLine();
				}
				const int index = y * 3 + x;
				const PivotPoint pivot = static_cast<PivotPoint>(index);

				const bool isSelected = currentPoint == pivot;
				ImGui::PushID(index);
				if (ImGui::Selectable(pivotNames[y][x], isSelected, 0, ImVec2(cellSize, cellSize)))
				{
					SetPivotPoint(pivot);
				}
				ImGui::PopID();
			}
		}
		ImGui::TreePop();
	}

	if (dirty)
	{
		BuildUIQuad();
	}

#endif
}

Droplet::Common::RenderData UIElementComponent::GetRenderDataImpl()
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

void UIElementComponent::SetPressedGUID(GUID p_guid)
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

glm::vec2 Droplet::Scene::UIElementComponent::GetPivotCoordinates(PivotPoint p_point)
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

void Droplet::Scene::UIElementComponent::SetPivotPoint(PivotPoint p_pivot)
{
	if (p_pivot == m_pivotPoint)
	{
		return;
	}
	m_pivotPoint = p_pivot;
	m_quadDirty = true;
}

void Droplet::Scene::UIElementComponent::SetUVRect(glm::vec2 p_uvMin, glm::vec2 p_uvMax)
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
	json["aspectRatio"] = { m_aspectRatioScale.x,m_aspectRatioScale.y };
	json["pivotpoint"] = static_cast<int>(m_pivotPoint);



	json["transparency"] = m_transparent;
	json["textureGUID"] = m_texture.GetGUID();
	json["textureDisplatyName"] = m_textureDisplayName;

	return json;
}

void UIElementComponent::DeserializeImpl(const nlohmann::json p_compJson)
{
	if (p_compJson.contains("pressed")) m_pressed = p_compJson["pressed"];

	if (p_compJson.contains("size")) m_size = glm::vec2(p_compJson["size"][0], p_compJson["size"][1]);
	if (p_compJson.contains("scale")) m_scale = glm::vec2(p_compJson["scale"][0], p_compJson["scale"][1]);
	if (p_compJson.contains("aspectRatio")) m_aspectRatioScale = glm::vec2(p_compJson["aspectRatio"][0], p_compJson["aspectRatio"][1]);
	if (p_compJson.contains("pivotpoint")) SetPivotPoint(static_cast<PivotPoint>(p_compJson["pivotpoint"]));

	if (p_compJson.contains("transparency")) m_transparent = p_compJson["transparency"];
	if (p_compJson.contains("textureGUID")) SetTextureGUID(p_compJson["textureGUID"].get<GUID>());
	if (p_compJson.contains("textureDisplayName")) m_textureDisplayName = p_compJson["textureDisplayName"];

	CropImage();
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

	const float width = m_size.x * m_scale.x * m_aspectRatioScale.x;
	const float height = m_size.y * m_scale.y * m_aspectRatioScale.y;

	glm::vec2 pivotCoord = GetPivotCoordinates(m_pivotPoint);

	const float left = -pivotCoord.x * width;
	const float right = (1.0f - pivotCoord.x) * width;

	const float bottom = -pivotCoord.y * height;
	const float top = (1.0f - pivotCoord.y) * height;


	const std::array<QuadVertex, 6> vertices{
		{
			{{left, bottom, 0.0f}, {0, 0, 1}, {m_uvMin.x, m_uvMin.y}}, {{right, bottom, 0.0f}, {0, 0, 1}, {m_uvMax.x, m_uvMin.y}},
			{{right, top, 0.0f}, {0, 0, 1}, {m_uvMax.x, m_uvMax.y}}, {{left, bottom, 0.0f}, {0, 0, 1}, {m_uvMin.x, m_uvMin.y}},
			{{right, top, 0.0f}, {0, 0, 1}, {m_uvMax.x, m_uvMax.y}}, {{left, top, 0.0f}, {0, 0, 1}, {m_uvMin.x, m_uvMax.y}}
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
	
	const float halfWidth = m_size.x * m_aspectRatioScale.x *m_scale.x / 2;
	const float halfHeight = m_size.y * m_aspectRatioScale.y * m_scale.y / 2;
	m_bounds.SetExtents(glm::vec3{ halfWidth,halfHeight, 0.01f });
	glm::vec3 center = { (right + left) * 0.5f, (top + bottom) * 0.5f, 0.0f };
	m_bounds.SetCenter(center);
	GetTransform().MakePhysicsDirty();
	m_quadDirty = false;
}
