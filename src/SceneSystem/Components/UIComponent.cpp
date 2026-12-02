#include <UIComponent.hpp>
#include "GameInput.hpp"
#include <Resource/StaticResourceHandle.hpp>
#include <Resource/Types/Texture2DResource.hpp>
#include "RenderData.hpp"
#include <SceneSystem/Node.hpp>
#include <SceneSystem/Scene.hpp>
#include <SceneSystem/SceneResourceLoad.hpp>
#include <iostream>

#include <vector>
#include <span>
#include <array>

#include <Editor/ResourceSlot.hpp>
#include "ImGui/imgui.h"

using namespace Droplet::Scene;
using namespace Droplet;

bool UIComponent::IsPointInsideRectangle(glm::vec2 p_rectMin, glm::vec2 p_rectMax)
{
	DynamicWorldToScreen(p_rectMin, p_rectMax);
    const glm::vec2 cursor = GetCursorNormalize();

    if (!std::isfinite(cursor.x) ||
        !std::isfinite(cursor.y))
        return false;

    bool result = (cursor.x >= p_rectMin.x &&
        cursor.x <= p_rectMax.x &&
        cursor.y >= p_rectMin.y &&
        cursor.y <= p_rectMax.y);

    if (GameInput::Get().KeyPressed(Key::KeySpace))
    {
        std::cout << "[UI Rect] inside=" << std::boolalpha << result
            << " | cursor=(" << cursor.x << ", " << cursor.y << ")"
            << " | min=(" << p_rectMin.x << ", " << p_rectMin.y << ")"
            << " | max=(" << p_rectMax.x << ", " << p_rectMax.y << ")"
            << std::endl;
    }

    return result;
}

glm::vec2 UIComponent::GetCursorNormalize()
{
    if (EngineFlagsOwner::IsUpdateFlagSet(UpdateFlags::InEditor))
    {
        const glm::vec4 gameViewRect = GameInput::Get().GetGameViewRect();
        const glm::vec2 mousePos = { GameInput::Get().GetCursorX(), GameInput::Get().GetCursorY() };

        const float viewWidth = gameViewRect.z - gameViewRect.x;
        const float viewHeight = gameViewRect.w - gameViewRect.y;

        const float normX = (viewWidth > 0.0f)
            ? (mousePos.x - gameViewRect.x) / viewWidth
            : 0.0f;

        const float normY = (viewHeight > 0.0f)
            ? (mousePos.y - gameViewRect.y) / viewHeight
            : 0.0f;

        //if (GameInput::Get().KeyPressed(Key::KeySpace))
        //{
        //    std::cout << "x: (" << gameViewRect.x << " < " << mousePos.x << " < " << gameViewRect.z << ")" << std::endl;
        //    std::cout << "y: (" << gameViewRect.y << " < " << mousePos.y << " < " << gameViewRect.w << ")" << std::endl;
        //    std::cout << std::endl;
        //}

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

        const float normX = (width > 0) ? (GameInput::Get().GetCursorX() / static_cast<float>(width)) : 0.0f;
        const float normY = (height > 0) ? (GameInput::Get().GetCursorY() / static_cast<float>(height)) : 0.0f;
        return m_cursor = { normX, normY };
    }
}

//static 
glm::vec2 UIComponent::WorldToScreen01(
    const glm::vec3& p_worldPos,
    const glm::mat4& p_view,
    const glm::mat4& p_projection)
{
    const glm::vec4 clip = p_projection * p_view * glm::vec4(p_worldPos, 1.0f);
    if (std::abs(clip.w) < 1e-6f)
    {
        return glm::vec2(-1.0f, -1.0f);
    }

    const glm::vec3 ndc = glm::vec3(clip) / clip.w;
    const float u = ndc.x * 0.5f + 0.5f + p_worldPos.x;
    const float v = 0.5f - ndc.y * 0.5f - p_worldPos.y;
    return glm::vec2(u, v);
}

glm::vec2 UIComponent::WorldScreenForUI()
{
	const glm::vec3 worldPos = GetOwner()->GetTransform().GetPosition(Transform::Space::World);
	const glm::mat4 view = m_camera.GetViewMatrix();
	const glm::mat4 projection = m_camera.GetProjectionMatrix();

	return WorldToScreen01(worldPos, view, projection);
}

//dynamic
void UIComponent::DynamicWorldToScreen(glm::vec2 &outMin, glm::vec2 &outMax)
{
	const glm::vec3 worldPos = GetOwner()->GetTransform().GetPosition(Transform::Space::World);
	const glm::vec3 scale = GetOwner()->GetTransform().GetScale();
	const glm::vec3 right = GetOwner()->GetTransform().GetRight(Transform::Space::World);
	const glm::vec3 up = GetOwner()->GetTransform().GetUp(Transform::Space::World);

	const glm::mat4 view = m_camera.GetViewMatrix();
	const glm::mat4 projection = m_camera.GetProjectionMatrix();

	const glm::vec2 center01 = WorldToScreen01(worldPos, view, projection);
	const glm::vec2 edgeX01 = WorldToScreen01(worldPos + right * (scale.x * 0.5f), view, projection);
	const glm::vec2 edgeY01 = WorldToScreen01(worldPos + up * (scale.y * 0.5f), view, projection);

	const float halfW = std::abs(edgeX01.x - center01.x);
	const float halfH = std::abs(edgeY01.y - center01.y);

	outMin = glm::vec2(center01.x - halfW, center01.y - halfH);
	outMax = glm::vec2(center01.x + halfW, center01.y + halfH);

	if (GameInput::Get().KeyPressed(Key::KeySpace))
	{
		std::cout << "[UI Dynamic]\t"
			<< "world=(" << worldPos.x << ", " << worldPos.y << ", " << worldPos.z << ")\t"
			<< "center01=(" << center01.x << ", " << center01.y << ")\t"
			<< "half=(" << halfW << ", " << halfH << ")\t"
			<< "outMin=(" << outMin.x << ", " << outMin.y << ")\t"
			<< "outMax=(" << outMax.x << ", " << outMax.y << ")"
			<< std::endl;
	}
}

//glm::vec2 UIComponent::DynamicWorldScreenForUI()
//{
//	const glm::vec3 worldPos = GetOwner()->GetTransform().GetPosition(Transform::Space::World);
//	const glm::mat4 view = m_camera.GetViewMatrix();
//	const glm::mat4 projection = m_camera.GetProjectionMatrix();
//
//	return WorldToScreen01(worldPos, view, projection);
//}

bool UIComponent::IsPointInsideCircle(glm::vec2 p_position, float p_radius)
{
    const glm::vec2 normCurser = GetCursorNormalize();

    float dx = normCurser.x - p_position.x;
    float dy = normCurser.y - p_position.y;

    bool result = (dx * dx + dy * dy) <= (p_radius * p_radius);
    return result;
}

Droplet::Scene::UIComponent::UIComponent()
{
	BuildUIQuad();
}

bool UIComponent::IsPointInsideTriangle(glm::vec2 p_corner_a, glm::vec2 p_corner_b, glm::vec2 p_corner_c)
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

bool UIComponent::IsPointInsideRectangle(glm::vec2 p_position, glm::vec2 p_size)
{
	const glm::vec2 normCurser = GetCursorNormalize();

	bool result = (normCurser.x >= p_position.x &&
			normCurser.x <= p_position.x + p_size.x) &&
			(normCurser.y >= p_position.y &&
				normCurser.y <= p_position.y + p_size.y);
		
		//std::cout << "cursor: (" << normCurser.x << ", " << normCurser.y << ")"
		//    << " | rect pos: (" << p_position.x << ", " << p_position.y << ")"
		//    << " | rect size: (" << p_size.x << ", " << p_size.y << ")"
		//    << " | inside: " << std::boolalpha << result << '\n';

	return result;
}

	//This one good be wrong/
glm::vec2 UIComponent::GetCursorNormalize()
{
		//vi kan kolla om är i editorn eller inte
	if (EngineFlagsOwner::IsUpdateFlagSet(UpdateFlags::InEditor))
	{
			//TODO
		   //få storlek och pos funnktionen heter renderimpl som finns i sceneviewwindow
			//Engine::GetGameViewRect();
		const glm::vec4 gameViewRect = GameInput::Get().GetGameViewRect();
		const glm::vec2 mousePos = { GameInput::Get().GetCursorX(), GameInput::Get().GetCursorY() };
		const float localX = mousePos.x - gameViewRect.x;
		const float localY = mousePos.y - gameViewRect.y;

			//std::cout << "--------------------------        " << localX << " " << localY << "             --------------------------\n";

		const bool insideX = (localX >= 0.0f) && (localX <= gameViewRect.z);
		const bool insideY = (localY >= 0.0f) && (localY <= gameViewRect.w);
		const bool insideView = insideX && insideY;

			//std::cout << "--------------------------        " << insideView << "             --------------------------\n";

		const float normX = (gameViewRect.z > 0.0f) ? (localX / gameViewRect.z) : 0.0f;
		const float normY = (gameViewRect.w > 0.0f) ? (localY / gameViewRect.w) : 0.0f;

		if (GameInput::Get().KeyPressed(Key::KeySpace))
		{
			std::cout << "x: (" << gameViewRect.x << " < " << mousePos.x << " < " << gameViewRect.z << ")" << std::endl;
			std::cout << "y: (" << gameViewRect.y << " < " << mousePos.y << " < " << gameViewRect.w << ")" << std::endl;
			std::cout << std::endl;

				//std::cout << (insideView ? "Inside" : "Outside") << "\t(" << localX << ", " << localY << ") (" <<  << std::endl;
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


bool UIComponent::IsPointInsideCircle(glm::vec2 p_position, float p_radius)
{
	const glm::vec2 normCurser = GetCursorNormalize();

	float dx = normCurser.x - p_position.x;
	float dy = normCurser.y - p_position.y;

	bool result = (dx * dx + dy * dy) <= (p_radius * p_radius);
	return result;
}

void Droplet::Scene::UIComponent::SetSize(float p_width, float p_height)
{
	m_size = glm::vec2(p_width, p_height);
}

void Droplet::Scene::UIComponent::AdjustScaleToTextureSize(StaticResourceHandle<Texture2DResource> p_texture)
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

void Droplet::Scene::UIComponent::StartImpl()
{
	BuildUIQuad();
}

void UIComponent::UpdateImpl()
{
		//I am not using it
}

void UIComponent::QueueRenderImpl()
{
	if (GetOwner() && GetOwner()->GetScene())
	{
		GetOwner()->GetScene()->QueueRenderable(shared_from_this());
	}
}

void UIComponent::RenderUIImpl()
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

Droplet::Common::RenderData Droplet::Scene::UIComponent::GetRenderDataImpl()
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

void Droplet::Scene::UIComponent::SetTextureGUID(GUID p_guid)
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

nlohmann::json UIComponent::SerializeImpl()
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

void UIComponent::DeserializeImpl(const nlohmann::json p_compJson)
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

void UIComponent::BuildUIQuad()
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
}

