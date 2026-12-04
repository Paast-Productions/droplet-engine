#include "Resource/ResourceBrowser.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <map>
#include <optional>

#include <IconFontCppHeaders/IconsLucide.h>

#include <ImGui/imgui.h>
#include <ImGui/imgui_stdlib.h>

#include <EditorConfig.hpp>
#include <Platform/GameInput.hpp>
#include <Core/FileExplorer.hpp>
#include <resource/meta/MetaUtils.hpp>
#include <Editor/DragDropFields.hpp>
#include <Editor/ResourceSlot.hpp>


using namespace Droplet;
using namespace Droplet::Editor::Resource;

namespace
{
	static bool s_isPreviewingResource = false;

	GUID ReadSettingGUID(const nlohmann::json &p_object, const char *p_key)
	{
		if (!p_object.is_object() || !p_object.contains(p_key))
		{
			return C_INVALID_GUID;
		}

		const nlohmann::json &value = p_object[p_key];
		if (!value.is_number_integer() && !value.is_number_unsigned())
		{
			return C_INVALID_GUID;
		}
		return value.get<GUID>();
	}

	nlohmann::json DefaultParameterValue(Droplet::ShaderParameterType p_type)
	{
		switch (p_type)
		{
		case Droplet::ShaderParameterType::Bool: return false;
		case Droplet::ShaderParameterType::Int: return 0;
		case Droplet::ShaderParameterType::UInt: return 0u;
		case Droplet::ShaderParameterType::Float: return 0.0f;
		case Droplet::ShaderParameterType::Float2: return nlohmann::json::array({0.0f, 0.0f});
		case Droplet::ShaderParameterType::Float3: return nlohmann::json::array({0.0f, 0.0f, 0.0f});
		case Droplet::ShaderParameterType::Float4: return nlohmann::json::array({0.0f, 0.0f, 0.0f, 0.0f});
		}
		return 0.0f;
	}
}

ResourceBrowser::~ResourceBrowser()
{
	if (m_previewResourceHandle.IsValid())
	{
		m_previewResourceHandle = {};
	}

	m_previewCamera = {};
}

void ResourceBrowser::InitImpl()
{
	SetName("Resource Browser");
	ToggleToolbar(true);

	BuildBrowserTree(ResourceManager::GetInstance().GetRegisteredResources());

	m_previewCamera.camera = Common::Camera(
		glm::vec3(0, 0, -10), // Position
		glm::vec3(0, 0, 1), // Forward
		glm::vec3(0, 1, 0), // Up
		45.0f, // FOV
		1.0f, // Aspect ratio
		glm::vec2(0.1f, 100.0f) // Near and far planes
	);

	// the renderer creates the image when the preview first renders. Released if unused for a while
	m_previewCamera.target.id = GuidUtils::Generate();
	m_previewCamera.target.extent = {
		static_cast<std::uint32_t>(m_previewCamera.resolution.x), static_cast<std::uint32_t>(m_previewCamera.resolution.y) };

	m_showAllSubfolders = EditorConfig::LoadBool("ResourceBrowser.ShowAllSubfolders", false);
}

void ResourceBrowser::RenderToolbar()
{
	using namespace ImGui;
	ResourceManager &resManInstance = ResourceManager::GetInstance();
	
	if (Button("Register Resource"))
	{
		RegisterAsset();
	}

	SameLine();
	if (Button("New Material"))
	{
		m_materialCreationError.clear();
		OpenPopup("Create Material");
	}

	if (BeginPopupModal("Create Material", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
	{
		InputText("Name", &m_newMaterialName);
		if (!m_materialCreationError.empty())
		{
			TextColored(ImVec4(1.0f, 0.3f, 0.3f, 1.0f), "%s", m_materialCreationError.c_str());
		}

		if (Button("Create", ImVec2(100, 0)))
		{
			std::filesystem::path fileName(m_newMaterialName);
			if (fileName.empty() || fileName.filename() != fileName || fileName == "." || fileName == "..")
			{
				m_materialCreationError = "Enter a material name without a path.";
			}
			else
			{
				if (fileName.extension() == ".material")
				{
					fileName.replace_extension();
				}

				const std::filesystem::path root = resManInstance.GetRootDirectory();
				const std::filesystem::path materialPath =
					root / m_currentBrowserPath / (fileName.string() + ".material");
				if (std::filesystem::exists(materialPath))
				{
					m_materialCreationError = "A file with that name already exists.";
				}
				else
				{
					std::ofstream marker(materialPath, std::ios::binary);
					if (!marker)
					{
						m_materialCreationError = "Could not create the material file.";
					}
					else
					{
						marker.close();
						if (!marker)
						{
							m_materialCreationError = "Could not finish writing the material file.";
						}
						else
						{
							const std::filesystem::path relativePath = materialPath.lexically_relative(root);
							resManInstance.RegisterAsset(relativePath,
								[this](bool p_succeeded, const std::vector<MetaEntry> &p_entries)
								{
									if (p_succeeded && !p_entries.empty())
									{
										m_registerPopupQueue.push(p_entries);
									}
									else
									{
										m_materialCreationError = "Could not register the material.";
									}
								});
							CloseCurrentPopup();
						}
					}
				}
			}
		}

		SameLine();
		if (Button("Cancel", ImVec2(100, 0)))
		{
			CloseCurrentPopup();
		}
		EndPopup();
	}

	Separator();

	if (Button(ICON_LC_SETTINGS " Options"))
	{
		OpenPopup("ResourceBrowserOptions");
	}

	SameLine();
	
	const std::string typeFilterLabel = m_typeFilter ? ResourceTypeToString(*m_typeFilter) : "All Types";
	SetNextItemWidth(GetFrameHeight() * 8.0f);
	if (BeginCombo("##TypeFilter", (ICON_LC_FILTER " " + typeFilterLabel).c_str()))
	{
		if (Selectable("All Types", !m_typeFilter.has_value()))
		{
			m_typeFilter.reset();
		}

		constexpr std::array C_FILTERABLE_TYPES = {
			StaticResourceType::Texture2D, StaticResourceType::Texture3D, StaticResourceType::Mesh,
			StaticResourceType::SkinnedMesh, StaticResourceType::Animation, StaticResourceType::Shader,
			StaticResourceType::Material, StaticResourceType::Sound, StaticResourceType::Font };

		for (StaticResourceType type : C_FILTERABLE_TYPES)
		{
			const bool isSelected = (m_typeFilter == type);
			if (Selectable(ResourceTypeToString(type).c_str(), isSelected))
			{
				m_typeFilter = type;
			}
		}
		EndCombo();
	}

	if (BeginPopup("ResourceBrowserOptions"))
	{
		if (Checkbox("Show resources from all subfolders", &m_showAllSubfolders))
		{
			EditorConfig::StoreBool("ResourceBrowser.ShowAllSubfolders", m_showAllSubfolders);
		}
		EndPopup();
	}

	SameLine();
	SearchBar(m_searchFilter, ImVec2(50.0f, GetContentRegionAvail().x));
}

void ResourceBrowser::RenderImpl()
{
	using namespace ImGui;
	
	bool updatedRegistry = false;
	s_isPreviewingResource = false;

	ResourceManager &resManInstance = ResourceManager::GetInstance();
	
	// --- Registering Resources ---
	TextDisabled(std::filesystem::absolute(resManInstance.GetRootDirectory()).string().c_str());
	Separator();
	
	// --- Queued Popup Rendering ---
	if (m_showUnsupportedPopup)
	{
		OpenPopup("Unsupported Assets");
		m_showUnsupportedPopup = false;
	}
	
	bool isUnsupportedPopupOpen = true;
	if (BeginPopupModal("Unsupported Assets", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
	{
		Text("The following files are not supported:");
		Spacing();
		TextDisabled("%s", m_unsupportedFilesList.c_str());
		Spacing();
		Spacing();
		
		float buttonWidth = 100.0f;
		SetCursorPosX(GetWindowWidth() - buttonWidth - GetStyle().WindowPadding.x);
		if (Button("Ok", ImVec2(buttonWidth, 0)))
		{
			CloseCurrentPopup();
		}
	
		EndPopup();
	}
	else
	{
		isUnsupportedPopupOpen = false;
	}
	
	if (!m_registerPopupQueue.empty() && !isUnsupportedPopupOpen && !IsPopupOpen("Resource Settings"))
	{
		OpenPopup("Resource Settings");
		m_selectedResourceGuid = C_INVALID_GUID;
	}
	
	if (BeginPopupModal("Resource Settings", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
	{
		std::vector<MetaEntry>& currentEntries = m_registerPopupQueue.front();
		
		TextDisabled("%s", currentEntries.front().relAssetPath.c_str());
		Spacing();
		for (size_t i = 0; i < currentEntries.size(); i++)
		{
			MetaEntry &entry = currentEntries[i];
			PushID(static_cast<int>(i));
			
			SeparatorText(ResourceTypeToString(entry.type).c_str());
			
			DrawResourceSettings(entry);
			Spacing();
			
			PopID();
		}
		
		if (Button("Cancel"))
		{
			m_registerPopupQueue.pop();
			CloseCurrentPopup();
		}
		SameLine();
		if (Button("Apply"))
		{
			for (const auto &entry : currentEntries)
			{
				static_cast<void>(resManInstance.UpdateMetaEntry(entry.guid, entry));
				updatedRegistry = true;
			}
			
			m_registerPopupQueue.pop(); // Registering has been handled
			CloseCurrentPopup();
		}
		
		if (m_registerPopupQueue.size() > 1)
		{
			TextDisabled("(%zu more files waiting...)", m_registerPopupQueue.size() - 1);
		}
		
		EndPopup();
	}
	
	// --- Resource Browser ---
	
	// Split the window into two child windows: one for the resource list and one for the resource details

	ImVec2 windowSize = GetWindowSize();
	ImVec2 cursorStartPos = GetCursorPos();
	ImVec2 listSize = ImVec2(windowSize.x * 0.5f, 0);
	
	std::vector<const MetaEntry *> resources = resManInstance.GetRegisteredResources();
	if (updatedRegistry)
	{
		BuildBrowserTree(resources);
	}
	
	BrowserNode *currentNode = &m_rootBrowserNode;
	for (const auto &part : m_currentBrowserPath)
	{
		if (currentNode->children.contains(part.generic_string()))
		{
			currentNode = &currentNode->children[part.generic_string()];
		}
		else
		{
			// Fallback
			m_currentBrowserPath.clear();
			currentNode = &m_rootBrowserNode;
			break;
		}
	}

	// Selectable and draggable resource entries
	BeginChild("Resource List", listSize, ImGuiChildFlags_ResizeX);
	DrawResourceList(resources, currentNode);
	EndChild();

	SetCursorPos(ImVec2(cursorStartPos.x + GetItemRectSize().x, cursorStartPos.y));

	// Details of selected resource
	BeginChild("Resource Inspector", ImVec2(0, 0), ImGuiChildFlags_Borders, ImGuiWindowFlags_NoScrollbar);
	{
		if (m_selectedResourceGuid != C_INVALID_GUID)
		{
			for (const MetaEntry *entry : resources)
			{
				if (entry->guid != m_selectedResourceGuid)
					continue;
				
				DrawResourceInspector(*entry);
				break;
			}
		}
	}
	EndChild();

	if (!s_isPreviewingResource)
	{
		if (m_previewResourceHandle.IsValid())
		{
			m_previewResourceHandle = {};
		}

		m_previewCamera.texHandle = {};
		m_previewCamera.vsHandle = {};
		m_previewCamera.fsHandle = {};
	}
}

void ResourceBrowser::BuildBrowserTree(const std::vector<const MetaEntry *> &p_resources)
{
	m_rootBrowserNode.children.clear();
	m_rootBrowserNode.name = "Assets";
	m_rootBrowserNode.isDirectory = true;
	
	for (const MetaEntry *entry : p_resources)
	{
		std::filesystem::path relPath = entry->relAssetPath;
		BrowserNode *currentNode = &m_rootBrowserNode;
		
		// Iterate through the relative path
		auto it = relPath.begin();
		while (it != relPath.end())
		{
			std::string partName = it->generic_string();
			bool isLastNode = (std::next(it)) == relPath.end();
			
			// If the directory or file does not exist in the tree yet -> create it
			if (currentNode->children.find(partName) == currentNode->children.end())
			{
				currentNode->children[partName] = BrowserNode();
				currentNode->children[partName].name = partName;
				currentNode->children[partName].isDirectory = !isLastNode;
			}
			
			currentNode = &currentNode->children[partName];
			if (isLastNode)
			{
				// Node is a file -> Add the resource to it
				currentNode->resources.push_back(entry);
			}
			++it;
		}
	}
}

void ResourceBrowser::DrawResourceList([[maybe_unused]] const std::vector<const MetaEntry *> &p_resources, BrowserNode *p_currentNode)
{
	using namespace ImGui;

	ResourceManager &resManInstance = ResourceManager::GetInstance();

	TextDisabled("Current Path: /%s", m_currentBrowserPath.generic_string().c_str());
	Separator();

	if (m_showAllSubfolders)
	{
		DrawFlatResourceList(*p_currentNode);
		return;
	}

	// Draw go back item
	if (!m_currentBrowserPath.empty())
	{
		if (Selectable(ICON_LC_CORNER_LEFT_UP "..", false))
		{
			m_currentBrowserPath = m_currentBrowserPath.parent_path();
		}
		Separator();
	}

	// Draw directories
	for (auto &[childName, childNode] : p_currentNode->children)
	{
		if (childNode.isDirectory && (!m_typeFilter.has_value() || SubtreeHasMatchingType(childNode)))
		{
			std::string label = ICON_LC_FOLDER " " + childName;
			if (Selectable(label.c_str(), false))
			{
				m_currentBrowserPath /= childName;
			}
		}
	}

	// Draw files and their resources
	static BrowserNode *removeNode = nullptr;
	static std::string removeNodeName;
	for (auto &[childName, childNode] : p_currentNode->children)
	{
		if (!childNode.isDirectory)
		{
			if (!m_searchFilter.empty())
			{
				std::string lowerName = childName;
				std::transform(lowerName.begin(), lowerName.end(), lowerName.begin(), ::tolower);

				if (lowerName.find(m_searchFilter) == std::string::npos)
				{
					continue;
				}
			}

			if (m_typeFilter.has_value() && !std::any_of(childNode.resources.begin(), childNode.resources.end(),
				[this](const MetaEntry *p_entry) { return MatchesTypeFilter(p_entry->type); }))
			{
				continue;
			}

			// --- Asset ---
			std::string fileLabel = ICON_LC_FILE " " + childName;
			bool isNodeOpen = TreeNodeEx(fileLabel.c_str(), ImGuiTreeNodeFlags_SpanAvailWidth);
			
			// Right click to remove
			if (IsItemClicked(ImGuiMouseButton_Right))
			{
				OpenPopup("RemovePopup");
				removeNodeName = childName;
				removeNode = &childNode;
				// Removal of the asset happens below this for-loop
			}
			
			// Asset drag source
			if (BeginDragDropSource(ImGuiDragDropFlags_SourceAllowNullID))
			{
				// Create a list of pointers to the resource metadata entries.
				std::vector<const MetaEntry *> payloads;
				payloads.reserve(childNode.resources.size());

				for (const MetaEntry *entry : childNode.resources)
				{
					payloads.push_back(entry);
				}

				SetDragDropPayload(
					PAYLOAD_ASSET.data(),
					payloads.data(),
					payloads.size() * sizeof(const MetaEntry *));

				TextDisabled(
					"Asset: %s (%zu resources)",
					childName.c_str(),
					payloads.size());

				EndDragDropSource();
			}

			// Resources it contains
			if (isNodeOpen)
			{
				for (const MetaEntry *entry : childNode.resources)
				{
					// --- Resource ---
					if (!MatchesTypeFilter(entry->type))
					{
						continue;
					}

					std::string resLabel = ICON_LC_PACKAGE " " + entry->displayName + " [" + ResourceTypeToString(entry->type) + "]";
					DrawResourceRow(*entry, resLabel);
				}
				TreePop();
			}
		}
	}
	
	// Actual removal of asset
	if (BeginPopup("RemovePopup"))
	{
		if (MenuItem("Remove Asset"))
		{
			if (removeNode != nullptr)
			{
				// Check if the asset can be removed.
				// This check is needed to prevent serializing used resources and then
				// removing said resources, and then deserializing removed resources.
				bool canRemove = true;
				for (const MetaEntry *resource : removeNode->resources)
				{
					if (resManInstance.GetRef(resource->guid) > 0)
					{
						Debug::Log(Debug::LogType::Info, "Resource could not be removed, still in use.");
						canRemove = false;
						break;
					}
				}
				
				if (canRemove)
				{
					for (const MetaEntry *resource : removeNode->resources)
					{
						resManInstance.RemoveResourceMeta(resource->guid, true);
					}
					auto it = p_currentNode->children.find(removeNodeName);
					p_currentNode->children.erase(it);
				}
			}
		}
		EndPopup();
	}
}

void ResourceBrowser::DrawFlatResourceList(const BrowserNode &p_node)
{
	using namespace ImGui;

	std::vector<const MetaEntry *> resources;
	CollectResources(p_node, resources);

	std::erase_if(resources, [this](const MetaEntry *p_entry)
	{
		if (!MatchesTypeFilter(p_entry->type))
		{
			return true;
		}

		if (m_searchFilter.empty())
		{
			return false;
		}

		std::string lowerName = p_entry->displayName;
		std::transform(lowerName.begin(), lowerName.end(), lowerName.begin(), ::tolower);
		return lowerName.find(m_searchFilter) == std::string::npos;
	});

	TextDisabled("%zu matching resources", resources.size());
	Separator();

	if (resources.empty())
	{
		TextDisabled("No matching resources");
		return;
	}

	for (size_t i = 0; i < resources.size(); i++)
	{
		const MetaEntry &entry = *resources[i];

		PushID(static_cast<int>(i));
		std::string label = ICON_LC_PACKAGE " " + entry.displayName + " [" + ResourceTypeToString(entry.type) + "]";
		DrawResourceRow(entry, label);
		SameLine();
		TextDisabled("%s", entry.relAssetPath.c_str());
		PopID();
	}
}

void ResourceBrowser::DrawResourceRow(const MetaEntry &p_entry, const std::string &p_label)
{
	using namespace ImGui;

	bool isSelected = (m_selectedResourceGuid == p_entry.guid);
	if (Selectable(p_label.c_str(), isSelected))
	{
		if (isSelected)
		{
			m_selectedResourceGuid = C_INVALID_GUID;
		}
		else
		{
			m_selectedResourceGuid = p_entry.guid;
			m_inspectedEntry = p_entry;
		}
	}

	// Resource drag source
	if (BeginDragDropSource())
	{
		const MetaEntry *payload = &p_entry;

		SetDragDropPayload(
			PAYLOAD_RESOURCE.data(),
			&payload,
			sizeof(payload));

		TextDisabled("Resource: %s", p_entry.displayName.c_str());

		EndDragDropSource();
	}
}

bool ResourceBrowser::MatchesTypeFilter(StaticResourceType p_type) const
{
	return !m_typeFilter.has_value() || *m_typeFilter == p_type;
}

bool ResourceBrowser::SubtreeHasMatchingType(const BrowserNode &p_node) const
{
	if (std::any_of(p_node.resources.begin(), p_node.resources.end(),
		[this](const MetaEntry *p_entry) { return MatchesTypeFilter(p_entry->type); }))
	{
		return true;
	}

	return std::any_of(p_node.children.begin(), p_node.children.end(),
		[this](const auto &p_child) { return SubtreeHasMatchingType(p_child.second); });
}

void ResourceBrowser::CollectResources(const BrowserNode &p_node, std::vector<const MetaEntry *> &p_outResources) const
{
	p_outResources.insert(p_outResources.end(), p_node.resources.begin(), p_node.resources.end());

	for (const auto &[childName, childNode] : p_node.children)
	{
		CollectResources(childNode, p_outResources);
	}
}

void ResourceBrowser::DrawResourceInspector(const MetaEntry &p_entry)
{
	using namespace ImGui;

	ResourceManager &resManInstance = ResourceManager::GetInstance();

	ImVec2 windowSize = GetWindowSize();
	ImVec2 cursorStartPos = GetCursorPos();
	ImVec2 settingsSize = ImVec2(0, windowSize.y * 0.6f);

	SetNextWindowSizeConstraints(ImVec2(0, 0), ImVec2(FLT_MAX, windowSize.y - 12));

	BeginChild("Resource Settings", settingsSize, ImGuiChildFlags_ResizeY);

	DrawResourceSettings(m_inspectedEntry);

	bool isDirty = (m_inspectedEntry != p_entry);
	if (isDirty)
	{
		Spacing();
		Separator();
		Spacing();

		if (Button("Revert", ImVec2(100, 0)))
		{
			m_inspectedEntry = p_entry; // Reset to the original
		}
		SameLine();
		if (Button("Apply", ImVec2(100, 0)))
		{
			static_cast<void>(resManInstance.UpdateMetaEntry(m_selectedResourceGuid, m_inspectedEntry, true));
		}
	}
	EndChild();

	float settingsHeight = GetItemRectSize().y;
	SetCursorPosY(cursorStartPos.y + settingsHeight - GetTextLineHeightWithSpacing() / 2);
	SeparatorText("Preview");
	SetCursorPosY(cursorStartPos.y + settingsHeight + GetTextLineHeightWithSpacing() / 2);

	BeginChild("Resource Preview");
	DrawResourcePreview(m_inspectedEntry);
	EndChild();
}

void ResourceBrowser::DrawResourceSettings(MetaEntry &p_entry)
{
	using namespace ImGui;

	// Name change here
	InputText("##ResourceName", &p_entry.displayName);

	Text("GUID:", p_entry.guid);
	SameLine();
	TextDisabled("%llu", p_entry.guid);

	if (p_entry.type == StaticResourceType::Material)
	{
		DrawMaterialSettings(p_entry);
		return;
	}

	for (StaticResourceHandle<ShaderResource> &shader : m_materialShaderHandles)
	{
		shader = {};
	}

	// Draw UI based on descriptor
	auto schema = ResourceManager::GetInstance().GetSettingsSchema(p_entry.type);
	for (const auto &desc : schema)
	{
		// Settings that a .meta file predates show their default; it is written with the next change to the entry
		if (!p_entry.loadSettings.contains(desc.key)) p_entry.loadSettings[desc.key] = desc.defaultValue;

		if (desc.type == MetaLoadSettings::Type::Bool)
		{
			bool val = p_entry.loadSettings[desc.key].get<bool>();
			if (Checkbox(desc.key.c_str(), &val))
			{
				p_entry.loadSettings[desc.key] = val;
			}
		}
		else if (desc.type == MetaLoadSettings::Type::Int)
		{
			int val = p_entry.loadSettings[desc.key].get<int>();
			if (InputInt(desc.key.c_str(), &val))
			{
				p_entry.loadSettings[desc.key] = val;
			}
		}
		else if (desc.type == MetaLoadSettings::Type::Float)
		{
			float val = p_entry.loadSettings[desc.key].get<float>();
			if (InputFloat(desc.key.c_str(), &val))
			{
				p_entry.loadSettings[desc.key] = val;
			}
		}
		else if (desc.type == MetaLoadSettings::Type::String)
		{
			std::string val = p_entry.loadSettings[desc.key].get<std::string>();
			char buffer[512];
			snprintf(buffer, sizeof(buffer), "%s", val.c_str());
			if (InputText(desc.key.c_str(), buffer, sizeof(buffer)))
			{
				p_entry.loadSettings[desc.key] = std::string(buffer);
			}
		}
		else if (desc.type == MetaLoadSettings::Type::Enum)
		{
			int currentIndex = p_entry.loadSettings[desc.key].get<int>();
			const char *previewVal;
			if (currentIndex >= 0 && currentIndex < desc.enumOptions.size())
			{
				previewVal = desc.enumOptions[currentIndex].c_str();
			}
			else
			{
				previewVal = "Unknown";
			}

			if (BeginCombo(desc.displayName.c_str(), previewVal))
			{
				for (int i = 0; i < desc.enumOptions.size(); i++)
				{
					const bool isSelected = (currentIndex == i);
					if (Selectable(desc.enumOptions[i].c_str(), isSelected))
					{
						p_entry.loadSettings[desc.key] = i;
					}

					if (isSelected)
					{
						SetItemDefaultFocus();
					}
				}

				EndCombo();
			}
		}
	}

	// TODO: (RESOURCES) Dependency modifications should go here when we start using that
}

void ResourceBrowser::DrawMaterialSettings(MetaEntry &p_entry)
{
	using namespace ImGui;

	ResourceManager &resMan = ResourceManager::GetInstance();
	nlohmann::json &settings = p_entry.loadSettings;
	if (!settings.is_object())
	{
		settings = nlohmann::json::object();
	}

	nlohmann::json &pipeline = settings[MaterialSettings::C_PIPELINE];
	if (!pipeline.is_object())
	{
		pipeline = nlohmann::json::object();
	}
	nlohmann::json &resources = settings[MaterialSettings::C_RESOURCES];
	if (!resources.is_object())
	{
		resources = nlohmann::json::object();
	}
	nlohmann::json &parameters = settings[MaterialSettings::C_PARAMETERS];
	if (!parameters.is_object())
	{
		parameters = nlohmann::json::object();
	}

	struct ShaderSlot
	{
		const char *label;
		const char *setting;
		ShaderResource::ShaderType type;
	};
	constexpr std::array shaderSlots{
		ShaderSlot{"Vertex Shader", MaterialSettings::C_VERTEX_SHADER, ShaderResource::ShaderType::Vertex},
		ShaderSlot{"Tessellation Control Shader", MaterialSettings::C_TESS_CONTROL_SHADER, ShaderResource::ShaderType::TessellationControl},
		ShaderSlot{"Tessellation Evaluation Shader", MaterialSettings::C_TESS_EVALUATION_SHADER, ShaderResource::ShaderType::TessellationEvaluation},
		ShaderSlot{"Geometry Shader", MaterialSettings::C_GEOMETRY_SHADER, ShaderResource::ShaderType::Geometry},
		ShaderSlot{"Fragment Shader", MaterialSettings::C_FRAGMENT_SHADER, ShaderResource::ShaderType::Fragment}
	};

	std::array<GUID, shaderSlots.size()> shaderGUIDs{};
	for (std::size_t i = 0; i < shaderSlots.size(); ++i)
	{
		shaderGUIDs[i] = ReadSettingGUID(pipeline, shaderSlots[i].setting);
		if (shaderGUIDs[i] != C_INVALID_GUID)
		{
			pipeline[shaderSlots[i].setting] = shaderGUIDs[i];
		}
		else if (!pipeline.contains(shaderSlots[i].setting))
		{
			pipeline[shaderSlots[i].setting] = C_INVALID_GUID;
		}

		if (m_materialShaderHandles[i].GetGUID() != shaderGUIDs[i])
		{
			m_materialShaderHandles[i] = shaderGUIDs[i] == C_INVALID_GUID
				? StaticResourceHandle<ShaderResource>{}
				: resMan.LoadResource<ShaderResource>(shaderGUIDs[i]);
		}
	}

	TextUnformatted("Pipeline");
	if (BeginTable("MaterialPipeline", 2, ImGuiTableFlags_SizingStretchProp))
	{
		TableSetupColumn("label", ImGuiTableColumnFlags_WidthFixed, 180.0f);
		TableSetupColumn("value", ImGuiTableColumnFlags_WidthStretch);

		for (std::size_t i = 0; i < shaderSlots.size(); ++i)
		{
			MetaEntry shaderEntry;
			const std::string displayName = resMan.GetResourceMetaEntry(shaderGUIDs[i], shaderEntry)
				? shaderEntry.displayName
				: std::string{};

			GUID newGUID = C_INVALID_GUID;
			std::string newName;
			if (ResourceSlot(
				shaderSlots[i].label,
				shaderGUIDs[i],
				displayName,
				newGUID,
				newName,
				StaticResourceType::Shader,
				shaderSlots[i].type))
			{
				shaderGUIDs[i] = newGUID;
				pipeline[shaderSlots[i].setting] = newGUID;
				m_materialShaderHandles[i] = newGUID == C_INVALID_GUID
					? StaticResourceHandle<ShaderResource>{}
					: resMan.LoadResource<ShaderResource>(newGUID);
			}
		}
		EndTable();
	}

	std::map<std::string, StaticResourceType> reflectedResources;
	std::map<std::string, ShaderParameterType> reflectedParameters;
	bool allShadersReady = true;
	bool hasShader = false;
	bool shaderFailed = false;
	for (std::size_t i = 0; i < shaderSlots.size(); ++i)
	{
		if (shaderGUIDs[i] == C_INVALID_GUID)
		{
			continue;
		}
		hasShader = true;
		if (!m_materialShaderHandles[i].IsReady())
		{
			allShadersReady = false;
			shaderFailed = shaderFailed || m_materialShaderHandles[i].HasFailed();
			continue;
		}

		const ShaderReflection &reflection = m_materialShaderHandles[i].Get()->GetReflection();
		for (const ShaderIndexBinding &binding : reflection.indexBindings)
		{
			if (binding.kind == ShaderIndexKind::Texture)
			{
				reflectedResources.try_emplace(binding.name, StaticResourceType::Texture2D);
			}
		}
		for (const ShaderParameter &parameter : reflection.parameters)
		{
			reflectedParameters.try_emplace(parameter.name, parameter.type);
		}
	}

	if (allShadersReady && hasShader)
	{
		for (auto it = resources.begin(); it != resources.end();)
		{
			if (!reflectedResources.contains(it.key()))
			{
				it = resources.erase(it);
			}
			else
			{
				++it;
			}
		}
		for (auto it = parameters.begin(); it != parameters.end();)
		{
			if (!reflectedParameters.contains(it.key()))
			{
				it = parameters.erase(it);
			}
			else
			{
				++it;
			}
		}
	}

	TextUnformatted("Reflected Resources");
	if (reflectedResources.empty())
	{
		const char *message = !hasShader
			? "Assign shaders to discover resources."
			: shaderFailed
				? "A shader failed to load; its interface is unavailable."
				: allShadersReady
					? "No bindable texture resources found."
					: "Waiting for shader reflection.";
		TextDisabled("%s", message);
	}
	else if (BeginTable("MaterialResources", 2, ImGuiTableFlags_SizingStretchProp))
	{
		TableSetupColumn("label", ImGuiTableColumnFlags_WidthFixed, 180.0f);
		TableSetupColumn("value", ImGuiTableColumnFlags_WidthStretch);

		for (const auto &[name, type] : reflectedResources)
		{
			const nlohmann::json stored = resources.value(name, nlohmann::json::object());
			GUID currentGUID = stored.is_object()
				? ReadSettingGUID(stored, MaterialSettings::C_RESOURCE_GUID)
				: (stored.is_number_integer() || stored.is_number_unsigned()
					? stored.get<GUID>()
					: C_INVALID_GUID);
			MetaEntry resourceEntry;
			const std::string displayName = resMan.GetResourceMetaEntry(currentGUID, resourceEntry)
				? resourceEntry.displayName
				: std::string{};

			GUID newGUID = C_INVALID_GUID;
			std::string newName;
			if (ResourceSlot(name.c_str(), currentGUID, displayName, newGUID, newName, type))
			{
				resources[name] = {
					{MaterialSettings::C_RESOURCE_GUID, newGUID},
					{MaterialSettings::C_RESOURCE_TYPE, static_cast<std::uint8_t>(type)}
				};
			}
			else if (!resources.contains(name))
			{
				resources[name] = {
					{MaterialSettings::C_RESOURCE_GUID, C_INVALID_GUID},
					{MaterialSettings::C_RESOURCE_TYPE, static_cast<std::uint8_t>(type)}
				};
			}
		}
		EndTable();
	}

	TextUnformatted("Reflected Parameters");
	if (reflectedParameters.empty())
	{
		TextDisabled("No editable scalar or vector parameters found.");
	}
	for (const auto &[name, type] : reflectedParameters)
	{
		const nlohmann::json defaultValue = DefaultParameterValue(type);
		if (!parameters.contains(name))
		{
			parameters[name] = defaultValue;
		}

		nlohmann::json &value = parameters[name];
		if (type == ShaderParameterType::Bool)
		{
			if (!value.is_boolean()) value = defaultValue;
			bool current = value.get<bool>();
			if (Checkbox(name.c_str(), &current)) value = current;
		}
		else if (type == ShaderParameterType::Int)
		{
			if (!value.is_number_integer()) value = defaultValue;
			int current = value.get<int>();
			if (InputInt(name.c_str(), &current)) value = current;
		}
		else if (type == ShaderParameterType::UInt)
		{
			if (!value.is_number_unsigned()) value = defaultValue;
			std::uint32_t current = value.get<std::uint32_t>();
			if (InputScalar(name.c_str(), ImGuiDataType_U32, &current)) value = current;
		}
		else if (type == ShaderParameterType::Float)
		{
			if (!value.is_number()) value = defaultValue;
			float current = value.get<float>();
			if (InputFloat(name.c_str(), &current)) value = current;
		}
		else
		{
			const int componentCount = type == ShaderParameterType::Float2 ? 2 :
				type == ShaderParameterType::Float3 ? 3 : 4;
			if (!value.is_array() || value.size() != static_cast<std::size_t>(componentCount))
			{
				value = defaultValue;
			}

			std::array<float, 4> components{};
			for (int i = 0; i < componentCount; ++i)
			{
				if (!value[i].is_number())
				{
					value = defaultValue;
				}
				components[i] = value[i].get<float>();
			}

			bool changed = false;
			if (componentCount == 2) changed = InputFloat2(name.c_str(), components.data());
			else if (componentCount == 3) changed = InputFloat3(name.c_str(), components.data());
			else changed = InputFloat4(name.c_str(), components.data());
			if (changed)
			{
				value = nlohmann::json::array();
				for (int i = 0; i < componentCount; ++i) value.push_back(components[i]);
			}
		}
	}
}

void ResourceBrowser::DrawResourcePreview(const MetaEntry &p_entry)
{
	using namespace ImGui;

	s_isPreviewingResource = true;

	ResourceManager &resManInstance = ResourceManager::GetInstance();

	ImVec2 regionSize = GetContentRegionAvail();
	ImVec2 regionMin = GetCursorPos();
	ImVec2 regionMax = regionMin + regionSize;
	ImVec2 regionCenter = (regionMax - regionMin) * 0.5f;

	switch (p_entry.type)
	{
	case StaticResourceType::Texture2D:
		if (m_previewResourceHandle.GetGUID() != p_entry.guid)
		{
			m_isPreviewResourceLoaded = false;

			StaticResourceHandle<Texture2DResource> textureHandle = resManInstance.LoadResource<Texture2DResource>(
				p_entry.guid,
				[this]([[maybe_unused]] StaticResourceHandle<Texture2DResource> handle) { m_isPreviewResourceLoaded = true; }
			);

			m_previewResourceHandle = StaticResourceHandle<IStaticResource>(textureHandle.GetGUID(), &resManInstance);
		}

		if (m_isPreviewResourceLoaded)
		{
			GUID guid = m_previewResourceHandle.GetGUID();

			StaticResourceHandle<Texture2DResource> texHandle = StaticResourceHandle<Texture2DResource>(guid, &resManInstance);
			Texture2DResource *texture = texHandle.Get();

			// Calculate the size to maintain aspect ratio
			ImVec2 imageSize = ImVec2(static_cast<float>(texture->GetWidth()), static_cast<float>(texture->GetHeight()));

			float imageAspect = imageSize.x / imageSize.y;
			float regionAspect = regionSize.x / regionSize.y;

			float imageScale = 1.0f;
			if (imageAspect > regionAspect)
			{
				imageScale = regionSize.x / imageSize.x;
			}
			else
			{
				imageScale = regionSize.y / imageSize.y;
			}

			ImVec2 scaledImageSize = imageSize * imageScale;
			ImVec2 previewPos = regionCenter - scaledImageSize * 0.5f;

			ImTextureRef textureRef = ImTextureRef(Common::ImGuiTextureId(guid));
			
			SetCursorPos(previewPos);
			BeginChild("Preview Image", scaledImageSize);
			ImGui::Image(textureRef, GetContentRegionAvail(), ImVec2(0, 0), ImVec2(1, 1));
			EndChild();
		}

		break;

	case StaticResourceType::Mesh:
		if (m_previewResourceHandle.GetGUID() != p_entry.guid)
		{
			m_isPreviewResourceLoaded = false;
			m_resetPreviewCamera = true;

			StaticResourceHandle<MeshResource> meshHandle = resManInstance.LoadResource<MeshResource>(
				p_entry.guid,
				[this]([[maybe_unused]] StaticResourceHandle<MeshResource> handle) { 
					m_isPreviewResourceLoaded = true; 
				}
			);

			m_previewResourceHandle = StaticResourceHandle<IStaticResource>(meshHandle.GetGUID(), &resManInstance);

			// Texture
			if (!m_previewCamera.texHandle.IsValid())
			{
				if (MetaEntry entry; resManInstance.GetResourceMetaEntry("White", entry))
				{
					m_previewCamera.texHandle = ResourceManager::GetInstance().LoadResource<Texture2DResource>(entry.guid);
				}
			}

			// Vertex Shader
			if (!m_previewCamera.vsHandle.IsValid())
			{
				if (MetaEntry entry; resManInstance.GetResourceMetaEntry("Base.VS", entry))
				{
					m_previewCamera.vsHandle = ResourceManager::GetInstance().LoadResource<ShaderResource>(entry.guid);
				}
			}

			// Fragment Shader
			if (!m_previewCamera.fsHandle.IsValid())
			{
				if (MetaEntry entry; resManInstance.GetResourceMetaEntry("Base.FS", entry))
				{
					m_previewCamera.fsHandle = ResourceManager::GetInstance().LoadResource<ShaderResource>(entry.guid);
				}
			}
		}

		if (m_isPreviewResourceLoaded)
		{
			GUID guid = m_previewResourceHandle.GetGUID();

			StaticResourceHandle<MeshResource> meshHandle = StaticResourceHandle<MeshResource>(guid, &resManInstance);

			if (m_resetPreviewCamera)
			{
				if (const MeshResource *mesh = meshHandle.Get())
				{
					ResetMeshPreviewCamera(*mesh);
				}
				m_resetPreviewCamera = false;
			}

			// Calculate the size to maintain aspect ratio
			float previewSizeX = static_cast<float>(m_previewCamera.resolution.x);
			float previewSizeY = static_cast<float>(m_previewCamera.resolution.y);

			float imageAspect = previewSizeX / previewSizeY;
			float regionAspect = regionSize.x / regionSize.y;

			float imageScale = 1.0f;
			if (imageAspect > regionAspect)
			{
				imageScale = regionSize.x / previewSizeX;
			}
			else
			{
				imageScale = regionSize.y / previewSizeY;
			}

			ImVec2 scaledImageSize = ImVec2(previewSizeX, previewSizeY) * imageScale;
			ImVec2 previewPos = regionCenter - scaledImageSize * 0.5f;

			ImTextureRef previewTexture = ImTextureRef(Common::ImGuiTextureId(m_previewCamera.target.id));

			SetCursorPos(previewPos);
			BeginChild("Preview Image", scaledImageSize);
			const ImVec2 imagePos = GetCursorScreenPos();
			const ImVec2 imageSize = GetContentRegionAvail();
			ImGui::Image(previewTexture, imageSize, ImVec2(0, 0), ImVec2(1, 1));

			// Invisible button over the image to capture mouse input for the camera
			SetCursorScreenPos(imagePos);
			InvisibleButton("##MeshPreviewInput", imageSize, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonMiddle);
			ProcessMeshPreviewInput(imageSize);

			EndChild();

			{
				Common::CameraRenderData camRenderData{};
				camRenderData.camera = m_previewCamera.camera;
				camRenderData.priority = 100;
				camRenderData.target = m_previewCamera.target;
				camRenderData.debug = false;

				Common::RenderData renderData{
					.vsData = Common::ShaderData(m_previewCamera.vsHandle.GetGUID()),
					.fsData = Common::ShaderData(m_previewCamera.fsHandle.GetGUID()),
					.meshData = Common::MeshData(guid),
					.texData = Common::TextureData(m_previewCamera.texHandle.GetGUID()),
					.transform = glm::mat4(1.0f)
				};
				camRenderData.renderData.push_back(renderData);

				m_editorContext->QueueEditorCamera(camRenderData);
			}
		}
		break;

	default:
	case StaticResourceType::None:
	case StaticResourceType::Texture3D:
	case StaticResourceType::SkinnedMesh:
	case StaticResourceType::Animation:
	case StaticResourceType::Shader:
	case StaticResourceType::Material:

		// Draw text in center of the preview area
		ImVec2 textSize = CalcTextSize("No Preview Available");
		SetCursorPosX(regionCenter.x - textSize.x * 0.5f);
		SetCursorPosY(regionCenter.y - textSize.y * 0.5f);
		TextDisabled("No Preview Available");
		break;
	}
}

void ResourceBrowser::ResetMeshPreviewCamera(const MeshResource &p_mesh)
{
	if (!p_mesh.GetBVH().IsGenerated())
		return;

	constexpr float C_FIT_MARGIN = 1.1f; // Leaves a small border around the mesh

	const Math::AABB bounds = p_mesh.GetBVH().GetBounds();
	const float boundsRadius = std::max(glm::length(bounds.extents), 1e-3f);
	const float halfFovRad = glm::radians(m_previewCamera.camera.GetFOV()) * 0.5f;

	m_previewCamera.fitRadius = boundsRadius / std::sin(halfFovRad) * C_FIT_MARGIN;
	m_previewCamera.pivot = bounds.center;
	m_previewCamera.pivotRadius = m_previewCamera.fitRadius;

	m_previewCamera.camera.SetOrientation(glm::vec3(0, 0, 1), glm::vec3(0, 1, 0));
	m_previewCamera.camera.SetPlanes(m_previewCamera.fitRadius * 0.01f, m_previewCamera.fitRadius * 50.0f);
	ApplyMeshPreviewPivot();
}

void ResourceBrowser::SetPreviewCursorLocked(bool p_locked)
{
	if (m_previewCursorLocked == p_locked)
		return;

	m_previewCursorLocked = p_locked;

	GameInput &input = GameInput::Get();
	ImGuiIO &io = ImGui::GetIO();

	if (p_locked)
	{
		// Remember where the cursor was so it can be restored on release
		const ImVec2 mainViewportPos = ImGui::GetMainViewport()->Pos;
		m_previewCursorRestorePos = ImVec2(io.MousePos.x - mainViewportPos.x, io.MousePos.y - mainViewportPos.y);

		// Called while the preview input button is the last item, so its rect is the preview area
		const ImVec2 itemMin = ImGui::GetItemRectMin();
		const ImVec2 itemMax = ImGui::GetItemRectMax();
		const ImVec2 windowPos = ImGui::GetWindowPos();
		const float centerX = (itemMin.x + itemMax.x) * 0.5f - windowPos.x;
		const float centerY = (itemMin.y + itemMax.y) * 0.5f - windowPos.y;

		io.ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;
		input.LockCursor(true, centerX, centerY);
		input.HideCursor(true);
	}
	else
	{
		io.ConfigFlags &= ~ImGuiConfigFlags_NoMouseCursorChange;
		input.LockCursor(false, 0.0f, 0.0f);

		if (SDL_Window *window = input.GetMainWindow())
		{
			SDL_WarpMouseInWindow(window, m_previewCursorRestorePos.x, m_previewCursorRestorePos.y);
		}

		input.HideCursor(false);
	}
}

void ResourceBrowser::ProcessMeshPreviewInput(const ImVec2 &p_imageSize)
{
	using namespace ImGui;

	const ImGuiIO &io = GetIO();
	Common::Camera &camera = m_previewCamera.camera;

	const bool orbiting = IsItemActive() && IsMouseDown(ImGuiMouseButton_Left);
	const bool panning = !orbiting && IsItemActive() && IsMouseDown(ImGuiMouseButton_Middle);
	SetPreviewCursorLocked(orbiting || panning);

	// Raw relative motion keeps working while the cursor is locked and warped
	const glm::vec2 mouseDelta = GameInput::Get().GetDeltaMouse();

	if (orbiting)
	{
		constexpr float C_ORBIT_SENSITIVITY = 0.3f;

		camera.Rotate(-mouseDelta.x * C_ORBIT_SENSITIVITY, -mouseDelta.y * C_ORBIT_SENSITIVITY);
		ApplyMeshPreviewPivot();
	}
	else if (panning && p_imageSize.y > 0.0f)
	{
		// Pan the pivot in the plane perpendicular to the camera's forward direction
		const float viewHeight = 2.0f * m_previewCamera.pivotRadius * std::tan(glm::radians(camera.GetFOV()) * 0.5f);
		const float worldPerPixel = viewHeight / p_imageSize.y;
		const glm::vec3 offset = (-camera.GetRight() * mouseDelta.x + camera.GetUp() * mouseDelta.y) * worldPerPixel;

		m_previewCamera.pivot += offset;
		ApplyMeshPreviewPivot();
	}

	if (IsItemHovered() && IsMouseClicked(ImGuiMouseButton_Right))
	{
		m_resetPreviewCamera = true;
	}

	if (IsItemHovered() && io.MouseWheel != 0.0f)
	{
		constexpr float C_ZOOM_STEP = 0.1f;

		const float minRadius = m_previewCamera.fitRadius * 0.05f;
		const float maxRadius = m_previewCamera.fitRadius * 20.0f;
		const float radius = m_previewCamera.pivotRadius * (1.0f - io.MouseWheel * C_ZOOM_STEP);

		m_previewCamera.pivotRadius = std::clamp(radius, minRadius, maxRadius);
		ApplyMeshPreviewPivot();
	}
}

void ResourceBrowser::ApplyMeshPreviewPivot()
{
	Common::Camera &camera = m_previewCamera.camera;
	camera.SetPosition(m_previewCamera.pivot - camera.GetForward() * m_previewCamera.pivotRadius);
}

void ResourceBrowser::RegisterAsset()
{
	ResourceManager &resManInstance = ResourceManager::GetInstance();

	auto absPaths = FileExplorer::OpenFileDialog(true, resManInstance.GetRootDirectory());
	if (!absPaths.empty())
	{
		std::filesystem::path assetRoot = resManInstance.GetRootDirectory();
		std::filesystem::path normAssetRoot = std::filesystem::weakly_canonical(assetRoot);
		
		std::filesystem::path destinationBrowserDir = normAssetRoot;
		if (!m_currentBrowserPath.empty())
		{
			destinationBrowserDir /= m_currentBrowserPath;
		}
		
		m_unsupportedFilesList.clear(); // Clear previous
			
		for (auto &absPath : absPaths)
		{
			if (!resManInstance.IsAssetSupported(absPath))
			{
				m_unsupportedFilesList += "- " + absPath.filename().string() + "\n";
				continue;
			}
			
			std::filesystem::path relPath;
			
			// Normalize to be case-insensitive
			std::filesystem::path normAbsPath = std::filesystem::weakly_canonical(absPath);
			
			// Check if it's already in the directory
			std::filesystem::path relPathTemp = normAbsPath.lexically_relative(normAssetRoot); // Generate relative path
			if (relPathTemp.empty() || relPathTemp.string().starts_with("..") || relPathTemp.is_absolute())
			{
				// The file is from outside the root asset dir -> Copy it
				std::filesystem::path destination = destinationBrowserDir / normAbsPath.filename();
				std::filesystem::create_directories(destination.parent_path()); // Create in case it's been deleted
				
				std::error_code ec;
				std::filesystem::copy_file(normAbsPath, destination, std::filesystem::copy_options::overwrite_existing, ec);
				if (ec)
				{
					// TODO: (LOGGING) Log error
					continue;
				}
				
				relPath = destination.lexically_relative(normAssetRoot);
			}
			else
			{
				relPath = relPathTemp;
			}
			
			resManInstance.RegisterAsset(relPath,
				[this](bool p_succeeded, const std::vector<MetaEntry>& entries)
				{
					if (p_succeeded && !entries.empty())
					{
						m_registerPopupQueue.push(entries);
					}
				}
			);
		}
		// Show popup if any of the files were unsupported
		if (!m_unsupportedFilesList.empty())
		{
			m_showUnsupportedPopup = true;
		}
	}
}

std::string ResourceBrowser::ResourceTypeToString(StaticResourceType p_type)
{
	switch (p_type)
	{
		case StaticResourceType::Animation:
			return "Animation";
		case StaticResourceType::Material:
			return "Material";
		case StaticResourceType::Mesh:
			return "Mesh";
		case StaticResourceType::Shader:
			return "Shader";
		case StaticResourceType::SkinnedMesh:
			return "Skinned Mesh";
		case StaticResourceType::Texture2D:
				return "2D Texture";
		case StaticResourceType::Texture3D:
			return "3D Texture";
	    case StaticResourceType::Sound:
	        return "Sound";
	case StaticResourceType::Font:
			return "Font";
		default:
			return "None";
	}
}
