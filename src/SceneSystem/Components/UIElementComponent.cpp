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


bool UIElementComponent::IsPointInsideTriangle(glm::vec2 p_corner_a,
	glm::vec2 p_corner_b, glm::vec2 p_corner_c)
{
	const glm::vec2 normCurser = GetCursorNormalize();

	float denominator =
		(p_corner_b.y - p_corner_c.y) * (p_corner_a.x - p_corner_c.x) +
		(p_corner_c.x -p_corner_b.x) * (p_corner_a.y - p_corner_c.y);

	if (denominator == 0.0f)
		return false;

	float alpha =
		((p_corner_b.y - p_corner_c.y) * (normCurser.x - p_corner_c.x) +
			(p_corner_c.x - p_corner_b.x) * (normCurser.y - p_corner_c.y)) / denominator;

	float beta =
		((p_corner_c.y - p_corner_a.y) * (normCurser.x - p_corner_c.x) +
			(p_corner_a.x - p_corner_c.x) * (normCurser.y - p_corner_c.y)) / denominator;

	float gamma = 1.0f - alpha - beta;

	bool result = alpha >= 0.0f &&
			beta >= 0.0f &&
			gamma >= 0.0f;

	return result;
}

bool UIElementComponent::IsPointInsideRectangle(glm::vec2 min, glm::vec2 max)
{
	const glm::vec2 normCurser = GetCursorNormalize();
	Bounds bounds = GetScreenToMesh(min, max);

	bool result = (normCurser.x >= bounds.min.x &&
			normCurser.x <= bounds.max.x) &&
			(normCurser.y >= bounds.min.y &&
				normCurser.y <= bounds.max.y);
		

	if (GameInput::Get().KeyPressed(Key::KeySpace))
	{
		std::cout << "cursor: (" << normCurser.x << ", " << normCurser.y << ")"
		    << " | rect pos: (" << bounds.min.x << ", " << bounds.min.y << ")"
		    << " | rect size: (" << bounds.max.x << ", " << bounds.max.y << ")"
		    << " | inside: " << std::boolalpha << result << '\n';
	}

	return result;
}

UIElementComponent::Bounds UIElementComponent::GetScreenToMesh(glm::vec2 min, glm::vec2 max)
{
	const glm::vec3 worldPos = GetOwner()->GetTransform().GetPosition(Transform::Space::World);
	const glm::mat4 view = m_camera.GetViewMatrix();
	const glm::mat4 proj = m_camera.GetProjectionMatrix();
	const glm::vec2 halfSize = GetOwner()->GetTransform().GetScale() * 0.5f;

	const glm::vec2 corners[4] =
	{
		{ -halfSize.x, -halfSize.y },
		{ halfSize.x, -halfSize.y },
		{ halfSize.x,  halfSize.y },
		{ -halfSize.x,  halfSize.y }
	};

	glm::vec2 scrrenMin = { std::numeric_limits<float>::max(), std::numeric_limits<float>::max() };
	glm::vec2 screenMax = { std::numeric_limits<float>::lowest(), std::numeric_limits<float>::lowest() };

	for(int x = 0; x < 4; ++x)
	{
		const glm::vec2 corner = corners[x];
		const glm::vec4 clipSpacePos = proj * view * glm::vec4(worldPos + glm::vec3(corner, 0.0f), 1.0f);
		if (clipSpacePos.w != 0.0f)
		{
			const glm::vec3 ndcSpacePos = glm::vec3(clipSpacePos) / clipSpacePos.w;
			scrrenMin.x = std::min(scrrenMin.x, ndcSpacePos.x);
			scrrenMin.y = std::min(scrrenMin.y, ndcSpacePos.y);
			screenMax.x = std::max(screenMax.x, ndcSpacePos.x);
			screenMax.y = std::max(screenMax.y, ndcSpacePos.y);
		}
	}

	return Bounds{ scrrenMin, screenMax };
}

	//This one good be wrong/
glm::vec2 UIElementComponent::GetCursorNormalize()
{
		//vi kan kolla om är i editorn eller inte
	if (EngineFlagsOwner::IsUpdateFlagSet(UpdateFlags::InEditor))
	{
		const glm::vec4 gameViewRect = GameInput::Get().GetGameViewRect();
		const glm::vec2 mousePos = { GameInput::Get().GetCursorX(), GameInput::Get().GetCursorY() };

		const float normX = (gameViewRect.z > 0.0f) ? ((mousePos.x - gameViewRect.x) / gameViewRect.z) : 0.0f;
		const float normY = (gameViewRect.w > 0.0f) ? ((mousePos.y - gameViewRect.y) / gameViewRect.w) : 0.0f;

		if (GameInput::Get().KeyPressed(Key::KeySpace))
		{
			std::cout << "x: (" << gameViewRect.x << " < " << mousePos.x << " < " << gameViewRect.z << ")" << std::endl;
			std::cout << "y: (" << gameViewRect.y << " < " << mousePos.y << " < " << gameViewRect.w << ")" << std::endl;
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

bool UIElementComponent::IsPointInsideCircle(glm::vec2 p_position, float p_radius)
{
	const glm::vec2 normCurser = GetCursorNormalize();

	float dx = normCurser.x - p_position.x;
	float dy = normCurser.y - p_position.y;

	bool result = (dx * dx + dy * dy) <= (p_radius * p_radius);
	return result;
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

glm::vec2 Droplet::Scene::UIElementComponent::FindCentralMesh(const glm::vec3 &p_worldPos,
	const glm::vec4 &p_view, const glm::vec4 &p_projection)
{
	const glm::vec4 clipSpacePos = p_projection * p_view * glm::vec4(p_worldPos, 1.0f);
	if (clipSpacePos.w < 1e-6f)
	{
		return glm::vec2(0.0f, 0.0f);
	}
	const glm::vec3 ndcSpacePos = glm::vec3(clipSpacePos) / clipSpacePos.w;
	return glm::vec2(ndcSpacePos.x, ndcSpacePos.y);
}

void Droplet::Scene::UIElementComponent::StartImpl()
{
	BuildUIQuad();
}

void UIElementComponent::UpdateImpl()
{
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
		ImGui::EndTable();
	}
	ImGui::PopID();

#endif
}

Droplet::Common::RenderData Droplet::Scene::UIElementComponent::GetRenderDataImpl()
{
	Common::RenderData renderData{};
	renderData.dynamicMesh = m_UIMesh;
	renderData.texData.GUID = m_texture.GetGUID();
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

nlohmann::json UIElementComponent::SerializeImpl()
{
	nlohmann::json json;

	json["pressed"] = m_pressed;

	json["size"] = { m_size.x, m_size.y };
	json["scale"] = { m_scale.x, m_scale.y };
	json["pivot"] = { m_pivot.x,m_pivot.y };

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
	if (p_compJson.contains("pivot")) m_pivot = glm::vec2(p_compJson["pivot"][0], p_compJson["pivot"][1]);

	if (p_compJson.contains("transparency")) m_transparent = p_compJson["transparency"];
	if (p_compJson.contains("textureGUID")) SetTextureGUID(p_compJson["textureGUID"].get<GUID>());
	if (p_compJson.contains("textureDisplayName")) m_textureDisplayName = p_compJson["textureDisplayName"];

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
		
	m_bounds.SetExtents(glm::vec3{ halfWidth,halfHeight, 0.01f });
	
	GetTransform().MakePhysicsDirty();
	m_quadDirty = false;
}
