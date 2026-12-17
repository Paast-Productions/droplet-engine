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
		GUID newFlashGUID = C_INVALID_GUID;
		std::string newFlashName;
 
		if (ResourceSlot("FlashTexture", m_flashTexture.GetGUID(), m_flashTextureDisplayName, newFlashGUID, newFlashName, StaticResourceType::Texture2D))
		{
			SetFlashTextureGUID(newFlashGUID);
		}
		
		GUID newShaderGUID = C_INVALID_GUID;
		std::string newShaderName;
		if (ResourceSlot("Fragment Shader", m_fragmentShader.GetGUID(), m_fragmentShaderDisplayName, newShaderGUID, newShaderName, StaticResourceType::Shader, Droplet::ShaderResource::ShaderType::Fragment))
		{
			SetFragmentShaderGUID(newShaderGUID);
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
	
	ImGui::ColorEdit4("Color", &m_color.x);

	ImGui::SliderFloat(
		"Effect Strength",
		&m_effectStrength,
		0.0f,
		1.0f
	);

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
	renderData.texData.GUID = m_texture.GetGUID();
	renderData.vsData.guid = C_INVALID_GUID;
	renderData.gsData.guid = C_INVALID_GUID;
	if (m_flashActive && m_flashTexture.GetGUID() != C_INVALID_GUID)
	{
		renderData.texData.GUID = m_flashTexture.GetGUID();
	}
	else
	{
		renderData.texData.GUID = m_texture.GetGUID();
	}
	
	renderData.transparent = m_transparent;		
	
	renderData.color = m_color;
	renderData.effectStrength = 1.0f;
	return renderData;
}

UIElementComponent::UIElementComponent()
{
	SetUpdateWhilePaused(true);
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
void Droplet::Scene::UIElementComponent::SetFlashTextureGUID(GUID p_guid)
{
	m_flashTexture = {};
	m_flashTextureDisplayName.clear();

	if (p_guid == C_INVALID_GUID)
	{
		return;
	}
	ResourceManager &resMan = ResourceManager::GetInstance();
	m_flashTexture = resMan.LoadResource<Texture2DResource>(p_guid,
		[this](StaticResourceHandle<Texture2DResource> texture)
		{
			AdjustScaleToTextureSize(texture);
		}
	);


	if (MetaEntry entry; resMan.GetResourceMetaEntry(p_guid, entry))
	{
		m_flashTextureDisplayName = entry.displayName;
	}

}

void Droplet::Scene::UIElementComponent::SetFragmentShaderGUID(GUID p_guid)
{
	if (p_guid == C_INVALID_GUID)
	{
		return;
	}
	
	m_fragmentShader = LoadTrackedResource<ShaderResource>(TryGetScene(), p_guid);
	m_fragmentShaderDisplayName.clear();
	ResourceManager &resMan = ResourceManager::GetInstance();
	if (MetaEntry entry; resMan.GetResourceMetaEntry(p_guid, entry))
	{
		m_fragmentShaderDisplayName	= entry.displayName;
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

void Droplet::Scene::UIElementComponent::SetFlashActive(bool p_active)
{
	m_flashActive = p_active;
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

	json["size"] = { m_size.x, m_size.y };
	json["scale"] = { m_scale.x, m_scale.y };
	json["aspectRatio"] = { m_aspectRatioScale.x,m_aspectRatioScale.y };
	json["pivotpoint"] = static_cast<int>(m_pivotPoint);



	json["transparency"] = m_transparent;
	json["textureGUID"] = m_texture.GetGUID();
	json["textureDisplatyName"] = m_textureDisplayName;
	json["flashTextureGUID"] = m_flashTexture.GetGUID();
	json["flashTextureDisplatyName"] = m_flashTextureDisplayName;
	
	json["fragmentShaderGUID"] = m_fragmentShader.GetGUID();

	return json;
}

void UIElementComponent::DeserializeImpl(const nlohmann::json p_compJson)
{
	if (p_compJson.contains("size")) m_size = glm::vec2(p_compJson["size"][0], p_compJson["size"][1]);
	if (p_compJson.contains("scale")) m_scale = glm::vec2(p_compJson["scale"][0], p_compJson["scale"][1]);
	if (p_compJson.contains("aspectRatio")) m_aspectRatioScale = glm::vec2(p_compJson["aspectRatio"][0], p_compJson["aspectRatio"][1]);
	if (p_compJson.contains("pivotpoint")) SetPivotPoint(static_cast<PivotPoint>(p_compJson["pivotpoint"]));

	if (p_compJson.contains("transparency")) m_transparent = p_compJson["transparency"];
	if (p_compJson.contains("textureGUID")) SetTextureGUID(p_compJson["textureGUID"].get<GUID>());
	if (p_compJson.contains("textureDisplayName")) m_textureDisplayName = p_compJson["textureDisplayName"];
	if (p_compJson.contains("flashTextureGUID")) SetFlashTextureGUID(p_compJson["flashTextureGUID"].get<GUID>());
	if (p_compJson.contains("flashTextureDisplayName")) m_textureDisplayName = p_compJson["flashTextureDisplayName"];
	
	if (p_compJson.contains("fragmentShaderGUID")) SetFragmentShaderGUID( p_compJson["fragmentShaderGUID"].get<GUID>());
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
