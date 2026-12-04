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
	bool good = raycast();

	if(good)
	{
		std::cout << "Raycast hit the rectangle!" << std::endl;
	}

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
	glm::vec3 worldPos = GetOwner()->GetTransform().GetPosition(Transform::Space::World);
	//const glm::mat4 view = m_camera.GetViewMatrix();
	//const glm::mat4 proj = m_camera.GetProjectionMatrix();
	//const glm::vec2 centralPos = FindCentralMesh(worldPos);
	const glm::vec2 halfSize = GetOwner()->GetTransform().GetScale() * 0.5f;

	const std::array<glm::vec2, 4> corners =
	{
		glm::vec2{ worldPos.x - halfSize.x, worldPos.y - halfSize.y },
		glm::vec2{ worldPos.x + halfSize.x, worldPos.y - halfSize.y },
		glm::vec2{ worldPos.x + halfSize.x, worldPos.y + halfSize.y },
		glm::vec2{ worldPos.x - halfSize.x, worldPos.y + halfSize.y }
	};

	//glm::vec2 screenMin = { std::numeric_limits<float>::max(), std::numeric_limits<float>::max() };
	//glm::vec2 screenMax = { std::numeric_limits<float>::lowest(), std::numeric_limits<float>::lowest() };

	for(int x = 0; x < 4; ++x)
	{
		const glm::vec2 corner = corners[x];

		//if (GameInput::Get().KeyPressed(Key::KeySpace))
		//{
		//	std::cout << "x: (" << corner.x << ")" << std::endl;
		//	std::cout << "y: (" << corner.y << ")" << std::endl;
		//	std::cout << std::endl;
		//}

		//screenMin = glm::min(screenMin, centralPos);
		//screenMax = glm::max(screenMax, centralPos);
	}
	return Bounds{};
}

	//This one good be wrong/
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

		const bool insideGameView =
			normX >= 0.0f && normX <= 1.0f &&
			normY >= 0.0f && normY <= 1.0f;

		if (GameInput::Get().MousePressed(Mouse::RMB))
		{
			if (!insideGameView)
			{
				std::cout << "The mouse is not inside the editorView" << std::endl;
			}
			else
			{
				std::cout << "The mouse is inside the editorView" << std::endl;
			}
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

glm::vec2 Droplet::Scene::UIElementComponent::FindCentralMesh(glm::vec3 &p_worldPos)
{
	p_worldPos.y *= 0.5f;
	p_worldPos.x *= 0.5f;

	return { p_worldPos.x, p_worldPos.y };
}

bool Droplet::Scene::UIElementComponent::raycast()
{
	const glm::vec2 cursor = GetCursorNormalize();

	const Math::Ray ray = m_camera.GetViewRay(cursor);
	const glm::vec3 rayOrigin = ray.pos;
	const glm::vec3 rayDir = ray.dir;

	Transform &transform = GetOwner()->GetTransform();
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
	const glm::vec3 offset = hitPoint - planeOrigin;

	const glm::vec3 worldScale = transform.GetScale();
	const float halfW = (m_size.x * m_scale.x * 0.5f) * worldScale.x;
	const float halfH = (m_size.y * m_scale.y * 0.5f) * worldScale.y;

	const float localX = glm::dot(offset, right);
	const float localY = glm::dot(offset, up);

	const glm::vec3 toObject = glm::normalize(
		planeOrigin - rayOrigin
	);


	if (GameInput::Get().MousePressed(Mouse::LMB))
	{
		std::cout << "========== RAYCAST DEBUG ==========" << std::endl;

		std::cout << "Cursor Normalize: ("
			<< cursor.x << ", "
			<< cursor.y << ")" << std::endl;

		std::cout << "Ray Origin: ("
			<< rayOrigin.x << ", "
			<< rayOrigin.y << ", "
			<< rayOrigin.z << ")" << std::endl;

		std::cout << "Ray Direction: ("
			<< rayDir.x << ", "
			<< rayDir.y << ", "
			<< rayDir.z << ")" << std::endl;

		std::cout << "Plane Origin: ("
			<< planeOrigin.x << ", "
			<< planeOrigin.y << ", "
			<< planeOrigin.z << ")" << std::endl;

		std::cout << "Right: ("
			<< right.x << ", "
			<< right.y << ", "
			<< right.z << ")" << std::endl;

		std::cout << "Up: ("
			<< up.x << ", "
			<< up.y << ", "
			<< up.z << ")" << std::endl;

		std::cout << "Normal: ("
			<< normal.x << ", "
			<< normal.y << ", "
			<< normal.z << ")" << std::endl;

		std::cout << "Denom: " << denom << std::endl;
		std::cout << "T: " << t << std::endl;

		std::cout << "Hit Point: ("
			<< hitPoint.x << ", "
			<< hitPoint.y << ", "
			<< hitPoint.z << ")" << std::endl;

		std::cout << "Offset: ("
			<< offset.x << ", "
			<< offset.y << ", "
			<< offset.z << ")" << std::endl;

		std::cout << "World Scale: ("
			<< worldScale.x << ", "
			<< worldScale.y << ", "
			<< worldScale.z << ")" << std::endl;

		std::cout << "m_size: ("
			<< m_size.x << ", "
			<< m_size.y << ")" << std::endl;

		std::cout << "m_scale: ("
			<< m_scale.x << ", "
			<< m_scale.y << ")" << std::endl;

		std::cout << "Transform Scale: ("
			<< transform.GetScale().x << ", "
			<< transform.GetScale().y << ", "
			<< transform.GetScale().z << ")" << std::endl;

		std::cout << "World Right: ("
			<< right.x << ", "
			<< right.y << ", "
			<< right.z << ")" << std::endl;

		std::cout << "World Up: ("
			<< up.x << ", "
			<< up.y << ", "
			<< up.z << ")" << std::endl;

		std::cout << "Half Width: " << halfW << std::endl;
		std::cout << "Half Height: " << halfH << std::endl;

		std::cout << "Local X: " << localX << std::endl;
		std::cout << "Local Y: " << localY << std::endl;

		std::cout << "Inside X: " << (std::abs(localX) <= halfW) << std::endl;
		std::cout << "Inside Y: " << (std::abs(localY) <= halfH) << std::endl;

		std::cout << "Is Inside: "
			<< ((std::abs(localX) <= halfW) &&
				(std::abs(localY) <= halfH))
			<< std::endl;

		std::cout << "Direction To Object: ("
			<< toObject.x << ", "
			<< toObject.y << ", "
			<< toObject.z << ")" << std::endl;

		std::cout << "Ray Dot Object: "
			<< glm::dot(rayDir, toObject) << std::endl;

		std::cout << "===================================" << std::endl;
	}

	return (std::abs(localX) <= halfW) && (std::abs(localY) <= halfH);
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
		
	// work with bounds it and ray cast.
	m_bounds.SetExtents(glm::vec3{ halfWidth,halfHeight, 0.01f });
	
	GetTransform().MakePhysicsDirty();
	m_quadDirty = false;
}
