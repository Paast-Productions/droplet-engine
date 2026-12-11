#include "MeshComponent.hpp"

#include <SceneSystem/Scene.hpp>
#include <Resource/ResourceManager.hpp>
#include <SceneSystem/SceneResourceLoad.hpp>
#include <Common/RenderData.hpp>
#include <Engine/Engine.hpp>
#include <Engine/EngineFlags.hpp>
#include <Editor/DragDropFields.hpp>
#include <Editor/ResourceSlot.hpp>
#include <string>
#include <SceneSystem/Components/CameraComponent.hpp>

#include <algorithm>
#include <chrono>
#include <vector>

#ifdef _EDITOR
#include <Editor/ShaderOverride.hpp>
#endif

// imgui helper function

using namespace Droplet;
using namespace Droplet::Scene;

#ifdef _EDITOR
namespace
{
    /// @brief Target of every camera in the acitve scenes as a texture choice
	std::vector<ResourceSlotChoice> CameraChoices(const std::vector<std::weak_ptr<Droplet::Scene::Scene>> &p_scenes)
	{
		std::vector<ResourceSlotChoice> choices;
		for (const auto &weakScene : p_scenes)
		{
			if (const auto scene = weakScene.lock())
			{

				const auto addCameras = [&choices](const std::shared_ptr<Node> &p_node)
					{
						for (const auto &camera : p_node->GetComponents<CameraComponent>())
						{
							if (camera->GetTarget().id != C_INVALID_GUID)
							{
								choices.push_back({ "Camera: " + p_node->GetName(), camera->GetTarget().id });
							}
						}
					};

				for (const auto &root : scene->GetRoots())
				{
					if (!root)
						continue;
					addCameras(root);
					for (const auto &child : root->GetChildren(true))
					{
						addCameras(child);
					}
				}
			}
		}
		return choices;
	}
}
#endif


MeshComponent::MeshComponent() : m_bounds(this)
{
	if (EngineFlagsOwner::IsUpdateFlagSet(UpdateFlags::InEditor) && !EngineFlagsOwner::IsUpdateFlagSet(UpdateFlags::InPlayMode))
	{
		// Set default resources

		ResourceManager &rsMan = ResourceManager::GetInstance();
		MetaEntry entry; 

		// Mesh
		if (rsMan.GetResourceMetaEntry("Cube", entry))
		{
			SetMeshGUID(entry.guid);
		}
	}
}


void MeshComponent::StartImpl()
{
	SetRenderable();
	UpdateMaterialResources();
}

void MeshComponent::UpdateImpl()
{
	UpdateMaterialResources();
}

void MeshComponent::QueueRenderImpl()
{
	GetOwner()->GetScene()->QueueRenderable(shared_from_this());
}

Droplet::Common::RenderData MeshComponent::GetRenderDataImpl()
{
	Droplet::Common::RenderData renderData{};

	const MaterialResource::Properties *materialProperties = nullptr;
	if (m_material.GetGUID() != C_INVALID_GUID)
	{
		if (const MaterialResource *material = m_material.Get())
		{
			materialProperties = &material->GetProperties();
		}
	}

	const auto resolveMaterialOverride = [](GUID p_override, GUID p_materialValue)
	{
		return p_override != C_INVALID_GUID ? p_override : p_materialValue;
	};
	const MaterialResource::Properties emptyMaterial{};
	const MaterialResource::Properties &properties = materialProperties ? *materialProperties : emptyMaterial;
	renderData.fsData.guid = resolveMaterialOverride(m_shaderData.fs.GetGUID(), properties.fsGUID);
	renderData.tcsData.guid = resolveMaterialOverride(m_shaderData.tcs.GetGUID(), properties.tcsGUID);
	renderData.tesData.guid = resolveMaterialOverride(m_shaderData.tes.GetGUID(), properties.tesGUID);
	renderData.gsData.guid = resolveMaterialOverride(m_shaderData.gs.GetGUID(), properties.gsGUID);
	renderData.vsData.guid = resolveMaterialOverride(m_shaderData.vs.GetGUID(), properties.vsGUID);
	
#ifdef _EDITOR

	ResourceManager &rsMan = ResourceManager::GetInstance();
	MetaEntry entry;

	if (Droplet::Editor::Graphics::ShaderOverride::GetVertexFlag() == Droplet::Editor::Graphics::VertexFlag::Basic)
	{
		if (rsMan.GetResourceMetaEntry("Base.VS", entry))
		{
			renderData.vsData.guid = entry.guid;
		}
	}

	switch (Droplet::Editor::Graphics::ShaderOverride::GetFragmentFlag())
	{
	default:
		break;
	case Droplet::Editor::Graphics::FragmentFlag::Basic:
		if (rsMan.GetResourceMetaEntry("Base.FS", entry))
		{
			renderData.fsData.guid = entry.guid;
		}
		break;
	case Droplet::Editor::Graphics::FragmentFlag::Color:
		if (rsMan.GetResourceMetaEntry("Color.FS", entry))
		{
			renderData.fsData.guid = entry.guid;
		}
		break;
	case Droplet::Editor::Graphics::FragmentFlag::Normal:
		if (rsMan.GetResourceMetaEntry("Normal.FS", entry))
		{
			renderData.fsData.guid = entry.guid;
		}
		break;
	case Droplet::Editor::Graphics::FragmentFlag::UV:
		if (rsMan.GetResourceMetaEntry("UV.FS", entry))
		{
			renderData.fsData.guid = entry.guid;
		}
		break;
	}
#endif

	renderData.meshData.GUID = m_mesh.GetGUID();
	renderData.texData.GUID = resolveMaterialOverride(GetTextureGUID(), properties.textureGUID);
	renderData.texData.isRenderTarget = m_textureIsTarget && GetTextureGUID() != C_INVALID_GUID;

	renderData.transparent = m_transparent;
	renderData.color = m_colorOverride.value_or(properties.color);
	renderData.effectStrength = m_effectStrengthOverride.value_or(properties.effectStrength);
	renderData.materialId = m_material.GetGUID();

	return renderData;
}

void MeshComponent::RenderUIImpl()
{
#ifdef _EDITOR
	using namespace ImGui;

	PushID(this);

	Checkbox("Transparent", &m_transparent);

	const MaterialResource *material = m_material.Get();
	const MaterialResource::Properties *materialProperties =
		material ? &material->GetProperties() : nullptr;

	GUID newGUID = C_INVALID_GUID;
	std::string newName;
	if (BeginTable("MeshProps", 2, ImGuiTableFlags_SizingStretchProp))
	{
		TableSetupColumn("label", ImGuiTableColumnFlags_WidthFixed, 80.0f);
		TableSetupColumn("value", ImGuiTableColumnFlags_WidthStretch);

		if (ResourceSlot(
			"Mesh",
			m_mesh.GetGUID(),
			m_meshDisplayName,
			newGUID,
			newName,
			Droplet::StaticResourceType::Mesh))
		{
			SetMeshGUID(newGUID);
			m_meshDisplayName = newName;
		}

		newGUID = C_INVALID_GUID;
		newName.clear();

		if (ResourceSlot(
			"Material",
			GetMaterialGUID(),
			m_materialDisplayName,
			newGUID,
			newName,
			Droplet::StaticResourceType::Material))
		{
			SetMaterialGUID(newGUID);
			m_materialDisplayName = newName;
		}

		EndTable();
	}

	if (TreeNode("Material Overrides"))
	{
		bool overrideColor = m_colorOverride.has_value();
		if (Checkbox("Override Color", &overrideColor))
		{
			if (overrideColor)
			{
				m_colorOverride = materialProperties ? materialProperties->color : glm::vec4{ 1.0f };
			}
			else
			{
				m_colorOverride.reset();
			}
		}
		if (m_colorOverride)
		{
			ColorEdit4("Color", &m_colorOverride->x, ImGuiColorEditFlags_Float);
		}

		bool overrideEffectStrength = m_effectStrengthOverride.has_value();
		if (Checkbox("Override Effect Strength", &overrideEffectStrength))
		{
			if (overrideEffectStrength)
			{
				m_effectStrengthOverride = materialProperties ? materialProperties->effectStrength : 0.0f;
			}
			else
			{
				m_effectStrengthOverride.reset();
			}
		}
		if (m_effectStrengthOverride)
		{
			DragFloat("Effect Strength", &*m_effectStrengthOverride, 0.01f);
		}

		const auto scene = GetOwner()->GetScene();
		auto sceneManager = scene->GetSceneManager();
		const std::vector<ResourceSlotChoice> cameraChoices = scene
			? CameraChoices(sceneManager->GetActiveScenes())
			: std::vector<ResourceSlotChoice>{};

		if (BeginTable("MaterialOverrideProps", 2, ImGuiTableFlags_SizingStretchProp))
		{
			TableSetupColumn("label", ImGuiTableColumnFlags_WidthFixed, 80.0f);
			TableSetupColumn("value", ImGuiTableColumnFlags_WidthStretch);

			newGUID = C_INVALID_GUID;
			newName.clear();
			if (ResourceSlot(
				"Texture",
				GetTextureGUID(),
				m_textureDisplayName,
				newGUID,
				newName,
				Droplet::StaticResourceType::Texture2D,
				Droplet::ShaderResource::ShaderType::Vertex,
				cameraChoices))
			{
				const bool isCamera = newGUID != C_INVALID_GUID &&
					std::ranges::any_of(cameraChoices, [newGUID](const ResourceSlotChoice &p_choice)
					{
						return p_choice.guid == newGUID;
					});
				if (isCamera)
				{
					SetTextureTarget(newGUID, newName);
				}
				else
				{
					SetTextureGUID(newGUID);
				}
				m_textureDisplayName = newName;
			}

			newGUID = C_INVALID_GUID;
			newName.clear();
			if (ResourceSlot(
				"Vertex Shader",
				m_shaderData.vs.GetGUID(),
				m_vsDisplayName,
				newGUID,
				newName,
				Droplet::StaticResourceType::Shader,
				Droplet::ShaderResource::ShaderType::Vertex))
			{
				SetVSGUID(newGUID);
				m_vsDisplayName = newName;
			}

			newGUID = C_INVALID_GUID;
			newName.clear();
			if (ResourceSlot(
				"Tessellation Control Shader",
				m_shaderData.tcs.GetGUID(),
				m_tcsDisplayName,
				newGUID,
				newName,
				Droplet::StaticResourceType::Shader,
				Droplet::ShaderResource::ShaderType::TessellationControl))
			{
				SetTCSGUID(newGUID);
				m_tcsDisplayName = newName;
			}

			newGUID = C_INVALID_GUID;
			newName.clear();
			if (ResourceSlot(
				"Tessellation Evaluation Shader",
				m_shaderData.tes.GetGUID(),
				m_tesDisplayName,
				newGUID,
				newName,
				Droplet::StaticResourceType::Shader,
				Droplet::ShaderResource::ShaderType::TessellationEvaluation))
			{
				SetTESGUID(newGUID);
				m_tesDisplayName = newName;
			}

			newGUID = C_INVALID_GUID;
			newName.clear();
			if (ResourceSlot(
				"Geometry Shader",
				m_shaderData.gs.GetGUID(),
				m_gsDisplayName,
				newGUID,
				newName,
				Droplet::StaticResourceType::Shader,
				Droplet::ShaderResource::ShaderType::Geometry))
			{
				SetGSGUID(newGUID);
				m_gsDisplayName = newName;
			}

			newGUID = C_INVALID_GUID;
			newName.clear();
			if (ResourceSlot(
				"Fragment Shader",
				m_shaderData.fs.GetGUID(),
				m_fsDisplayName,
				newGUID,
				newName,
				Droplet::StaticResourceType::Shader,
				Droplet::ShaderResource::ShaderType::Fragment))
			{
				SetFSGUID(newGUID);
				m_fsDisplayName = newName;
			}

			EndTable();
		}

		if (Button("Clear Overrides"))
		{
			m_colorOverride.reset();
			m_effectStrengthOverride.reset();

			SetTextureGUID(C_INVALID_GUID);
			SetVSGUID(C_INVALID_GUID);
			SetFSGUID(C_INVALID_GUID);
			SetGSGUID(C_INVALID_GUID);
			SetTCSGUID(C_INVALID_GUID);
			SetTESGUID(C_INVALID_GUID);
		}

		TreePop();
	}
	
	PopID();
#endif
}

nlohmann::json MeshComponent::SerializeImpl()
{
	nlohmann::json json;

	// GUIDS

	json["meshGUID"] = GetMeshGUID();
	json["materialGUID"] = GetMaterialGUID();
	json["textureGUID"] = GetTextureGUID();
	json["textureIsRenderTarget"] = m_textureIsTarget;

	// Shaders GUIDS
	json["vs"] = GetVSGUID();
	json["tcs"] = GetTCSGUID();
	json["tes"] = GetTESGUID();
	json["gs"] = GetGSGUID();
	json["fs"] = GetFSGUID();

	// Names

	json["meshDisplayName"] = m_meshDisplayName;
	json["materialDisplayName"] = m_materialDisplayName;
	json["textureDisplayName"] = m_textureDisplayName;

	// Shader Names 

	json["vsName"] = m_vsDisplayName;
	json["tcsName"] = m_tcsDisplayName;
	json["tesName"] = m_tesDisplayName;
	json["gsName"] = m_gsDisplayName;
	json["fsName"] = m_fsDisplayName;

	// Settings
	json["transparent"] = m_transparent;
	json["colorOverrideEnabled"] = m_colorOverride.has_value();
	if (m_colorOverride)
	{
		json["color"] = {
			m_colorOverride->r,
			m_colorOverride->g,
			m_colorOverride->b,
			m_colorOverride->a
		};
	}
	json["effectStrengthOverrideEnabled"] = m_effectStrengthOverride.has_value();
	if (m_effectStrengthOverride)
	{
		json["effectStrength"] = *m_effectStrengthOverride;
	}

	return json;
}

void MeshComponent::DeserializeImpl([[maybe_unused]] const nlohmann::json p_compJson)
{
	// GUIDS

	if (p_compJson.contains("meshGUID"))
	{
		SetMeshGUID(p_compJson["meshGUID"].get<GUID>());
	}

	if (p_compJson.contains("materialGUID"))
	{
		SetMaterialGUID(p_compJson["materialGUID"].get<GUID>());
	}

	if (p_compJson.contains("textureGUID"))
	{
		const GUID textureGUID = p_compJson["textureGUID"].get<GUID>();
		if (p_compJson.value("textureIsRenderTarget", false))
		{
			SetTextureTarget(textureGUID, p_compJson.value("textureDisplayName", std::string{}));
		}
		else
		{
			SetTextureGUID(textureGUID);
		}
	}

	// Shader GUIDS

    if (p_compJson.contains("vs"))
    {
        SetVSGUID(p_compJson["vs"]);
    }
    if (p_compJson.contains("tcs"))
    {
        SetTCSGUID(p_compJson["tcs"]);
    }
    if (p_compJson.contains("tes"))
    {
        SetTESGUID(p_compJson["tes"]);
    }
    if (p_compJson.contains("gs"))
    {
        SetGSGUID(p_compJson["gs"]);
    }
    if (p_compJson.contains("fs"))
    {
        SetFSGUID(p_compJson["fs"]);

    }


	// Names

	if (p_compJson.contains("meshDisplayName"))
	{
        m_meshDisplayName = p_compJson["meshDisplayName"].get<std::string>();
    }

	if (p_compJson.contains("materialDisplayName"))
	{
		m_materialDisplayName = p_compJson["materialDisplayName"].get<std::string>();
	}

	if (p_compJson.contains("textureDisplayName"))
	{
        m_textureDisplayName = p_compJson["textureDisplayName"].get<std::string>();
    }


	// Shader Names

	if (!p_compJson.contains("vsName"))
	{
		throw std::runtime_error("Meshcomponent missing required field 'textureDisplayName'");
	}
	if (!p_compJson.contains("tcsName"))
	{
		throw std::runtime_error("Meshcomponent missing required field 'textureDisplayName'");
	}
	if (!p_compJson.contains("tesName"))
	{
		throw std::runtime_error("Meshcomponent missing required field 'textureDisplayName'");
	}
	if (!p_compJson.contains("gsName"))
	{
		throw std::runtime_error("Meshcomponent missing required field 'textureDisplayName'");
	}
	if (!p_compJson.contains("fsName"))
	{
		throw std::runtime_error("Meshcomponent missing required field 'textureDisplayName'");
	}

	m_vsDisplayName = p_compJson["vsName"].get<std::string>();
	m_tcsDisplayName = p_compJson["tcsName"].get<std::string>();
	m_tesDisplayName = p_compJson["tesName"].get<std::string>();
	m_gsDisplayName = p_compJson["gsName"].get<std::string>();
	m_fsDisplayName = p_compJson["fsName"].get<std::string>();

	// Settings
	if (p_compJson.contains("transparent"))
	{
		m_transparent = p_compJson["transparent"].get<bool>();
	}
	const bool hasColorOverride = p_compJson.value("colorOverrideEnabled", p_compJson.contains("color"));
	if (hasColorOverride)
	{
		if (!p_compJson.contains("color"))
		{
			throw std::runtime_error("MeshComponent color override is enabled but has no color value.");
		}
		const auto &color = p_compJson["color"];
		if (!color.is_array() || color.size() != 4)
		{
			throw std::runtime_error("MeshComponent color override must be an array of four values.");
		}
		m_colorOverride = glm::vec4(
			color[0].get<float>(),
			color[1].get<float>(),
			color[2].get<float>(),
			color[3].get<float>());
	}
	else
	{
		//m_colorOverride.reset();
	}

	const bool hasEffectStrengthOverride =
		p_compJson.value("effectStrengthOverrideEnabled", p_compJson.contains("effectStrength"));
	if (hasEffectStrengthOverride)
	{
		if (!p_compJson.contains("effectStrength"))
		{
			throw std::runtime_error("MeshComponent effect strength override is enabled but has no value.");
		}
		m_effectStrengthOverride = p_compJson["effectStrength"].get<float>();
	}
	else
	{
		//m_effectStrengthOverride.reset();
	}
}

namespace
{
	/// @brief The MeshComponent slot that a dropped resource can be applied to.
	enum class MeshSlotTarget
	{
		None,
		Mesh,
		Material,
		Texture,
		VS,
		TCS,
		TES,
		GS,
		FS
	};

	MeshSlotTarget GetMeshSlotTarget(const MetaEntry &p_entry)
	{
		switch (p_entry.type)
		{
		case StaticResourceType::Mesh:
			return MeshSlotTarget::Mesh;
		case StaticResourceType::Material:
			return MeshSlotTarget::Material;
		case StaticResourceType::Texture2D:
			return MeshSlotTarget::Texture;
		case StaticResourceType::Shader:
		{
			const auto shaderType = p_entry.loadSettings.value(MetaLoadSettings::C_SHADER_TYPE.key, MetaLoadSettings::C_SHADER_TYPE.defaultValue);
			switch (shaderType)
			{
			case ShaderResource::ShaderType::Vertex:                 return MeshSlotTarget::VS;
			case ShaderResource::ShaderType::TessellationControl:    return MeshSlotTarget::TCS;
			case ShaderResource::ShaderType::TessellationEvaluation: return MeshSlotTarget::TES;
			case ShaderResource::ShaderType::Geometry:               return MeshSlotTarget::GS;
			case ShaderResource::ShaderType::Fragment:               return MeshSlotTarget::FS;
			default:                                                 return MeshSlotTarget::None;
			}
		}
		default:
			return MeshSlotTarget::None;
		}
	}
}

bool MeshComponent::CanApplyResource(const MetaEntry &p_entry) const
{
	return GetMeshSlotTarget(p_entry) != MeshSlotTarget::None;
}

bool MeshComponent::TryApplyResource(const MetaEntry &p_entry)
{
	switch (GetMeshSlotTarget(p_entry))
	{
	case MeshSlotTarget::Mesh:    SetMeshGUID(p_entry.guid); return true;
	case MeshSlotTarget::Material: SetMaterialGUID(p_entry.guid); return true;
	case MeshSlotTarget::Texture: SetTextureGUID(p_entry.guid); return true;
	case MeshSlotTarget::VS:      SetVSGUID(p_entry.guid); return true;
	case MeshSlotTarget::TCS:     SetTCSGUID(p_entry.guid); return true;
	case MeshSlotTarget::TES:     SetTESGUID(p_entry.guid); return true;
	case MeshSlotTarget::GS:      SetGSGUID(p_entry.guid); return true;
	case MeshSlotTarget::FS:      SetFSGUID(p_entry.guid); return true;
	default:                      return false;
	}
}

void MeshComponent::SetMeshGUID(GUID p_guid)
{
	m_mesh = LoadTrackedResource<MeshResource>(TryGetScene(), p_guid);
	if (MetaEntry entry; ResourceManager::GetInstance().GetResourceMetaEntry(p_guid, entry))
	{
		m_meshDisplayName = entry.displayName;
	}
}

void MeshComponent::SetMaterialGUID(GUID p_guid)
{
	m_material = LoadTrackedResource<MaterialResource>(TryGetScene(), p_guid);
	m_materialTexture = {};
	m_materialShaderData = {};
	m_materialDependencyGuids = {};
	UpdateMaterialResources();
	if (p_guid == C_INVALID_GUID)
	{
		m_materialDisplayName.clear();
	}
	else if (MetaEntry entry; ResourceManager::GetInstance().GetResourceMetaEntry(p_guid, entry))
	{
		m_materialDisplayName = entry.displayName;
	}
}

void MeshComponent::UpdateMaterialResources()
{
	const MaterialResource *material = m_material.IsReady() ? m_material.Get() : nullptr;
	if (!material)
	{
		m_materialTexture = {};
		m_materialShaderData = {};
		m_materialDependencyGuids = {};
		return;
	}

	const MaterialResource::Properties &properties = material->GetProperties();
	const GUID textureGUID =
		!m_textureIsTarget && m_2dTexture.GetGUID() == C_INVALID_GUID ? properties.textureGUID : C_INVALID_GUID;
	if (textureGUID != m_materialDependencyGuids.textureGUID)
	{
		m_materialTexture = LoadTrackedResource<Texture2DResource>(TryGetScene(), textureGUID);
		m_materialDependencyGuids.textureGUID = textureGUID;
	}

	const GUID vsGUID =
		m_shaderData.vs.GetGUID() == C_INVALID_GUID ? properties.vsGUID : C_INVALID_GUID;
	if (vsGUID != m_materialDependencyGuids.vsGUID)
	{
		m_materialShaderData.vs = LoadTrackedResource<ShaderResource>(TryGetScene(), vsGUID);
		m_materialDependencyGuids.vsGUID = vsGUID;
	}

	const GUID tcsGUID =
		m_shaderData.tcs.GetGUID() == C_INVALID_GUID ? properties.tcsGUID : C_INVALID_GUID;
	if (tcsGUID != m_materialDependencyGuids.tcsGUID)
	{
		m_materialShaderData.tcs = LoadTrackedResource<ShaderResource>(TryGetScene(), tcsGUID);
		m_materialDependencyGuids.tcsGUID = tcsGUID;
	}

	const GUID tesGUID =
		m_shaderData.tes.GetGUID() == C_INVALID_GUID ? properties.tesGUID : C_INVALID_GUID;
	if (tesGUID != m_materialDependencyGuids.tesGUID)
	{
		m_materialShaderData.tes = LoadTrackedResource<ShaderResource>(TryGetScene(), tesGUID);
		m_materialDependencyGuids.tesGUID = tesGUID;
	}

	const GUID gsGUID =
		m_shaderData.gs.GetGUID() == C_INVALID_GUID ? properties.gsGUID : C_INVALID_GUID;
	if (gsGUID != m_materialDependencyGuids.gsGUID)
	{
		m_materialShaderData.gs = LoadTrackedResource<ShaderResource>(TryGetScene(), gsGUID);
		m_materialDependencyGuids.gsGUID = gsGUID;
	}

	const GUID fsGUID =
		m_shaderData.fs.GetGUID() == C_INVALID_GUID ? properties.fsGUID : C_INVALID_GUID;
	if (fsGUID != m_materialDependencyGuids.fsGUID)
	{
		m_materialShaderData.fs = LoadTrackedResource<ShaderResource>(TryGetScene(), fsGUID);
		m_materialDependencyGuids.fsGUID = fsGUID;
	}
}

void MeshComponent::SetTextureTarget(GUID p_targetId, const std::string& p_displayName)
{
    m_2dTexture = {};
    m_textureTarget = p_targetId;
    m_textureIsTarget = p_targetId != C_INVALID_GUID;
    m_textureDisplayName = p_displayName;
}


void MeshComponent::SetTextureGUID(GUID p_guid)
{
	m_textureIsTarget = false;
	m_textureTarget = C_INVALID_GUID;
	m_2dTexture = LoadTrackedResource<Texture2DResource>(TryGetScene(), p_guid);
	
	if (MetaEntry entry; ResourceManager::GetInstance().GetResourceMetaEntry(p_guid, entry))
	{
		m_textureDisplayName = entry.displayName;
	}
}

void MeshComponent::ShowCamera(const CameraComponent& p_camera, const std::string& p_displayName)
{
	if (!m_textureIsTarget)
	{
		m_textureBeforeCamera = m_2dTexture.GetGUID(); // remember texture
	}
	SetTextureTarget(p_camera.GetTarget().id, p_displayName); // an overlay camera shows its base's image
}

void MeshComponent::StopShowingCamera()
{
	if (m_textureIsTarget)
	{
		SetTextureGUID(m_textureBeforeCamera);
		m_textureBeforeCamera = C_INVALID_GUID;
	}
}

void MeshComponent::SetVSGUID(GUID p_guid)
{
	m_shaderData.vs = LoadTrackedResource<ShaderResource>(TryGetScene(), p_guid); 
	if (MetaEntry entry; ResourceManager::GetInstance().GetResourceMetaEntry(p_guid, entry))
	{
		m_vsDisplayName = entry.displayName;
	}
}

void MeshComponent::SetTCSGUID(GUID p_guid)
{
	m_shaderData.tcs = LoadTrackedResource<ShaderResource>(TryGetScene(), p_guid);
	if (MetaEntry entry; ResourceManager::GetInstance().GetResourceMetaEntry(p_guid, entry))
	{
		m_tcsDisplayName = entry.displayName;
	}
}

void MeshComponent::SetTESGUID(GUID p_guid)
{
	m_shaderData.tes = LoadTrackedResource<ShaderResource>(TryGetScene(), p_guid);
	if (MetaEntry entry; ResourceManager::GetInstance().GetResourceMetaEntry(p_guid, entry))
	{
		m_tesDisplayName = entry.displayName;
	}
}

void MeshComponent::SetGSGUID(GUID p_guid)
{
	m_shaderData.gs = LoadTrackedResource<ShaderResource>(TryGetScene(), p_guid);
	if (MetaEntry entry; ResourceManager::GetInstance().GetResourceMetaEntry(p_guid, entry))
	{
		m_gsDisplayName = entry.displayName;
	}
}

void MeshComponent::SetFSGUID(GUID p_guid)
{ 
	m_shaderData.fs = LoadTrackedResource<ShaderResource>(TryGetScene(), p_guid); 
	if (MetaEntry entry; ResourceManager::GetInstance().GetResourceMetaEntry(p_guid, entry))
	{
		m_fsDisplayName = entry.displayName;
	}
}
