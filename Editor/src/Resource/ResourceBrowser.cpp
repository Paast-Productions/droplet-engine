#include "Resource/ResourceBrowser.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <exception>
#include <fstream>
#include <optional>
#include <system_error>
#include <utility>

#include <IconFontCppHeaders/IconsLucide.h>

#include <ImGui/imgui.h>
#include <ImGui/imgui_stdlib.h>

#include <EditorConfig.hpp>
#include <Platform/GameInput.hpp>
#include <Core/FileExplorer.hpp>
#include <resource/meta/MetaUtils.hpp>
#include <resource/io/MaterialFormat.hpp>
#include <Editor/DragDropFields.hpp>
#include <Editor/ResourceSlot.hpp>


using namespace Droplet;
using namespace Droplet::Editor::Resource;

namespace
{
	static bool s_isPreviewingResource = false;
	static bool s_assetPopupActive = false;

	bool IsValidBrowserEntryName(const std::string &p_name)
	{
		return !p_name.empty() && p_name != "." && p_name != ".." &&
			p_name.find_first_of("/\\") == std::string::npos;
	}

	std::string GetResourceDisplayName(GUID p_guid)
	{
		MetaEntry entry;
		return p_guid != C_INVALID_GUID && ResourceManager::GetInstance().GetResourceMetaEntry(p_guid, entry)
			? entry.displayName
			: std::string{};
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
	m_directoryHistory = { m_currentBrowserPath };
	m_directoryHistoryIndex = 0;
}

void ResourceBrowser::RenderToolbar()
{
	using namespace ImGui;

	if (BeginMenu(ICON_LC_PLUS " Add"))
	{
		if (MenuItem("Asset"))
		{
			RegisterAsset();
		}

		if (MenuItem("Material"))
		{
			m_openAddMaterialPopup = true;
		}

		if (MenuItem("Folder"))
		{
			m_openAddFolderPopup = true;
		}

		EndMenu();
	}

	if (BeginMenu(ICON_LC_SETTINGS " Options"))
	{
		if (MenuItem("Show resources from all subfolders", nullptr, &m_showAllSubfolders))
		{
			EditorConfig::StoreBool("ResourceBrowser.ShowAllSubfolders", m_showAllSubfolders);
		}

		EndMenu();
	}
	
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

	SearchBar(m_searchFilter, ImVec2(50.0f, GetContentRegionAvail().x));
}

void ResourceBrowser::RenderImpl()
{
	using namespace ImGui;
	
	bool updatedRegistry = false;
	s_isPreviewingResource = false;

	ResourceManager &resManInstance = ResourceManager::GetInstance();
	
	// --- Registering Resources ---
	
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
	if (updatedRegistry || m_browserTreeDirty)
	{
		BuildBrowserTree(resources);
		m_browserTreeDirty = false;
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
			m_directoryHistory = { m_currentBrowserPath };
			m_directoryHistoryIndex = 0;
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
		else
		{
			m_inspectedMaterialHandle = {};
			m_inspectedMaterialGuid = C_INVALID_GUID;
			m_inspectedMaterialLoaded = false;
		}
	}
	EndChild();

	DrawCreationPopups();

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

	const auto addDirectory = [this](const std::filesystem::path &p_relativePath)
	{
		BrowserNode *currentNode = &m_rootBrowserNode;
		for (const auto &part : p_relativePath)
		{
			const std::string partName = part.generic_string();
			BrowserNode &childNode = currentNode->children[partName];
			childNode.name = partName;
			childNode.isDirectory = true;
			currentNode = &childNode;
		}
	};

	const std::filesystem::path rootDirectory = ResourceManager::GetInstance().GetRootDirectory();
	for (const auto &entry : std::filesystem::recursive_directory_iterator(
		rootDirectory, std::filesystem::directory_options::skip_permission_denied))
	{
		if (!entry.is_symlink() && entry.is_directory())
		{
			addDirectory(entry.path().lexically_relative(rootDirectory));
		}
	}
	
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

	const auto drawContextMenu = [&, this]() {
		if (s_assetPopupActive)
			return;

		if (BeginPopupContextWindow(
			"ResourceBrowserContextMenu",
			ImGuiPopupFlags_MouseButtonRight | ImGuiPopupFlags_NoOpenOverItems))
		{
			if (MenuItem("Add Material"))
			{
				m_openAddMaterialPopup = true;
			}

			if (MenuItem("Add Folder"))
			{
				m_openAddFolderPopup = true;
			}

			EndPopup();
		}
	};

	if (IsWindowHovered())
	{
		GameInput &input = GameInput::Get();

		if (input.MousePressed(Mouse::MB4) && m_directoryHistoryIndex > 0)
		{
			--m_directoryHistoryIndex;
			m_currentBrowserPath = m_directoryHistory[m_directoryHistoryIndex];
		}
		else if (input.MousePressed(Mouse::MB5) && m_directoryHistoryIndex + 1 < m_directoryHistory.size())
		{
			++m_directoryHistoryIndex;
			m_currentBrowserPath = m_directoryHistory[m_directoryHistoryIndex];
		}
	}

	if (m_showAllSubfolders)
	{
		DrawFlatResourceList(*p_currentNode);
		drawContextMenu();
		return;
	}

	// Draw go back item
	if (!m_currentBrowserPath.empty())
	{
		if (Selectable(ICON_LC_CORNER_LEFT_UP "..", false))
		{
			NavigateToDirectory(m_currentBrowserPath.parent_path());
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
				NavigateToDirectory(m_currentBrowserPath / childName);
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
			if (IsItemHovered() && ImGui::IsMouseReleased(ImGuiMouseButton_Right))
			{
				std::printf("Right clicked on asset: %s\n", childName.c_str());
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
	
	s_assetPopupActive = false;

	// Actual removal of asset
	if (BeginPopup("RemovePopup"))
	{
		s_assetPopupActive = true;

		if (MenuItem("Remove Asset"))
		{
			if (removeNode != nullptr)
			{
				// Check if the asset can be removed.
				// This check is needed to prevent serializing used resources and then
				// removing said resources, and then deserializing removed resources.
				bool canRemove = true;
				
				/*for (const MetaEntry *resource : removeNode->resources)
				{
					if (resManInstance.GetRef(resource->guid) > 0)
					{
						Debug::Log(Debug::LogType::Info, "Resource could not be removed, still in use.");
						canRemove = false;
						break;
					}
				}*/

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

	drawContextMenu();
}

void ResourceBrowser::NavigateToDirectory(const std::filesystem::path &p_path)
{
	const std::filesystem::path nextPath = p_path.empty() ? std::filesystem::path{} : p_path.lexically_normal();
	if (nextPath == m_currentBrowserPath)
	{
		return;
	}

	m_currentBrowserPath = nextPath;
	if (m_directoryHistory.empty())
	{
		m_directoryHistory.push_back({});
		m_directoryHistoryIndex = 0;
	}
	m_directoryHistory.erase(
		m_directoryHistory.begin() + static_cast<std::ptrdiff_t>(m_directoryHistoryIndex + 1),
		m_directoryHistory.end());
	m_directoryHistory.push_back(m_currentBrowserPath);
	m_directoryHistoryIndex = m_directoryHistory.size() - 1;
}

bool ResourceBrowser::CreateFolder(const std::string &p_name, std::string &p_outError)
{
	if (!IsValidBrowserEntryName(p_name))
	{
		p_outError = "Enter a folder name without path separators.";
		return false;
	}

	const std::filesystem::path folderPath =
		ResourceManager::GetInstance().GetRootDirectory() / m_currentBrowserPath / p_name;
	std::error_code error;
	if (!std::filesystem::create_directory(folderPath, error))
	{
		p_outError = error ? error.message() : "A folder with that name already exists.";
		return false;
	}

	m_browserTreeDirty = true;
	return true;
}

bool ResourceBrowser::CreateMaterial(const std::string &p_name, std::string &p_outError)
{
	if (!IsValidBrowserEntryName(p_name))
	{
		p_outError = "Enter a material name without path separators.";
		return false;
	}

	ResourceManager &resManInstance = ResourceManager::GetInstance();
	const std::filesystem::path rootDirectory = resManInstance.GetRootDirectory();
	const std::filesystem::path assetPath = rootDirectory / m_currentBrowserPath / (p_name + ".material");
	std::error_code error;
	if (std::filesystem::exists(assetPath, error))
	{
		p_outError = "A material with that name already exists.";
		return false;
	}
	if (error)
	{
		p_outError = error.message();
		return false;
	}

	try
	{
		IO::MaterialFormat::SaveMaterial(assetPath, MaterialResource::Properties{});
	}
	catch (const std::exception &exception)
	{
		p_outError = exception.what();
		return false;
	}

	const std::filesystem::path relAssetPath = assetPath.lexically_relative(rootDirectory);
	resManInstance.RegisterAsset(relAssetPath,
		[this, relAssetPath](bool p_succeeded, const std::vector<MetaEntry> &p_entries)
		{
			if (p_succeeded && !p_entries.empty())
			{
				m_browserTreeDirty = true;
				m_selectedResourceGuid = p_entries.front().guid;
				m_inspectedEntry = p_entries.front();
				return;
			}

			m_asyncCreationError = "Failed to register material asset: " + relAssetPath.generic_string();
			m_showCreationError = true;
		});
	return true;
}

void ResourceBrowser::DrawCreationPopups()
{
	using namespace ImGui;

	if (m_openAddFolderPopup)
	{
		m_openAddFolderPopup = false;
		m_newFolderName = "New Folder";
		m_creationError.clear();
		OpenPopup("Create Folder");
	}
	if (BeginPopupModal("Create Folder", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
	{
		InputText("Name", &m_newFolderName);
		if (!m_creationError.empty())
		{
			TextColored(ImVec4(1.0f, 0.3f, 0.3f, 1.0f), "%s", m_creationError.c_str());
		}

		if (Button("Create"))
		{
			std::string error;
			if (CreateFolder(m_newFolderName, error))
			{
				m_creationError.clear();
				CloseCurrentPopup();
			}
			else
			{
				m_creationError = std::move(error);
			}
		}
		SameLine();
		if (Button("Cancel"))
		{
			m_creationError.clear();
			CloseCurrentPopup();
		}
		EndPopup();
	}

	if (m_openAddMaterialPopup)
	{
		m_openAddMaterialPopup = false;
		m_newMaterialName = "New Material";
		m_creationError.clear();
		OpenPopup("Create Material");
	}
	if (BeginPopupModal("Create Material", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
	{
		InputText("Name", &m_newMaterialName);
		if (!m_creationError.empty())
		{
			TextColored(ImVec4(1.0f, 0.3f, 0.3f, 1.0f), "%s", m_creationError.c_str());
		}

		if (Button("Create"))
		{
			std::string error;
			if (CreateMaterial(m_newMaterialName, error))
			{
				m_creationError.clear();
				CloseCurrentPopup();
			}
			else
			{
				m_creationError = std::move(error);
			}
		}
		SameLine();
		if (Button("Cancel"))
		{
			m_creationError.clear();
			CloseCurrentPopup();
		}
		EndPopup();
	}

	if (m_showCreationError)
	{
		m_showCreationError = false;
		OpenPopup("Resource Browser Error");
	}
	if (BeginPopupModal("Resource Browser Error", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
	{
		TextWrapped("%s", m_asyncCreationError.c_str());
		if (Button("Ok"))
		{
			m_asyncCreationError.clear();
			CloseCurrentPopup();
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
	if (p_entry.type == StaticResourceType::Material)
	{
		if (m_inspectedMaterialGuid != p_entry.guid)
		{
			m_inspectedMaterialHandle = resManInstance.LoadResource<MaterialResource>(p_entry.guid);
			m_inspectedMaterialGuid = p_entry.guid;
			m_inspectedMaterialLoaded = false;
			m_materialSaveError.clear();
		}

		if (!m_inspectedMaterialLoaded && m_inspectedMaterialHandle.IsReady())
		{
			if (const MaterialResource *material = m_inspectedMaterialHandle.Get())
			{
				m_inspectedMaterialProperties = material->GetProperties();
				m_originalMaterialProperties = m_inspectedMaterialProperties;
				m_inspectedMaterialLoaded = true;
				m_inspectedMaterialHandle = {};
			}
		}
		else if (m_inspectedMaterialHandle.HasFailed())
		{
			m_inspectedMaterialHandle = {};
		}
	}
	else
	{
		m_inspectedMaterialHandle = {};
		m_inspectedMaterialGuid = C_INVALID_GUID;
		m_inspectedMaterialLoaded = false;
		m_materialSaveError.clear();
	}

	ImVec2 windowSize = GetWindowSize();
	ImVec2 cursorStartPos = GetCursorPos();
	ImVec2 settingsSize = ImVec2(0, windowSize.y * 0.75f);

	SetNextWindowSizeConstraints(ImVec2(0, 0), ImVec2(FLT_MAX, windowSize.y - 12));

	BeginChild("Resource Settings", settingsSize, ImGuiChildFlags_ResizeY);

	DrawResourceSettings(m_inspectedEntry);
	if (p_entry.type == StaticResourceType::Material)
	{
		DrawMaterialProperties();
	}

	const bool materialDirty = p_entry.type == StaticResourceType::Material &&
		m_inspectedMaterialLoaded && m_inspectedMaterialProperties != m_originalMaterialProperties;
	bool isDirty = (m_inspectedEntry != p_entry) || materialDirty;
	if (isDirty)
	{
		Spacing();
		Separator();
		Spacing();

		if (Button("Revert", ImVec2(100, 0)))
		{
			m_inspectedEntry = p_entry; // Reset to the original
			if (p_entry.type == StaticResourceType::Material && m_inspectedMaterialLoaded)
			{
				m_inspectedMaterialProperties = m_originalMaterialProperties;
				m_materialSaveError.clear();
			}
		}
		SameLine();
		if (Button("Apply", ImVec2(100, 0)))
		{
			bool materialSaved = false;
			if (materialDirty)
			{
				try
				{
					IO::MaterialFormat::SaveMaterial(
						resManInstance.GetRootDirectory() / p_entry.relAssetPath,
						m_inspectedMaterialProperties);
					materialSaved = true;
					m_originalMaterialProperties = m_inspectedMaterialProperties;
					m_materialSaveError.clear();
				}
				catch (const std::exception &error)
				{
					m_materialSaveError = error.what();
				}
			}

			if (m_inspectedEntry != p_entry)
			{
				static_cast<void>(resManInstance.UpdateMetaEntry(m_selectedResourceGuid, m_inspectedEntry, !materialSaved));
			}
			if (materialSaved)
			{
				resManInstance.ReloadResource(m_selectedResourceGuid);
			}
		}
	}
	EndChild();

	float settingsHeight = GetItemRectSize().y;
	SetCursorPosY(cursorStartPos.y + settingsHeight - GetTextLineHeightWithSpacing() / 2);
	SeparatorText("Preview");
	SetCursorPosY(cursorStartPos.y + settingsHeight + GetTextLineHeightWithSpacing() / 2);

	// Remove window padding for the preview child window
	PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
	BeginChild("Resource Preview");
	DrawResourcePreview(m_inspectedEntry);
	EndChild();
	PopStyleVar();
}

void ResourceBrowser::DrawMaterialProperties()
{
	using namespace ImGui;

	SeparatorText("Material");
	if (!m_inspectedMaterialLoaded)
	{
		if (m_inspectedMaterialHandle.HasFailed() || !m_inspectedMaterialHandle.IsValid())
		{
			TextColored(ImVec4(1.0f, 0.3f, 0.3f, 1.0f), "Failed to load material resource.");
		}
		else
		{
			TextDisabled("Loading material...");
		}
		return;
	}

	ResourceManager &resManInstance = ResourceManager::GetInstance();
	if (BeginTable("MaterialResourceProperties", 2, ImGuiTableFlags_SizingStretchProp))
	{
		TableSetupColumn("label", ImGuiTableColumnFlags_WidthFixed, 110.0f);
		TableSetupColumn("value", ImGuiTableColumnFlags_WidthStretch);

		GUID newGUID = C_INVALID_GUID;
		std::string newName;
		if (ResourceSlot(
			"Texture",
			m_inspectedMaterialProperties.textureGUID,
			GetResourceDisplayName(m_inspectedMaterialProperties.textureGUID),
			newGUID,
			newName,
			StaticResourceType::Texture2D))
		{
			m_inspectedMaterialProperties.textureGUID = newGUID;
		}

		newGUID = C_INVALID_GUID;
		newName.clear();
		if (ResourceSlot(
			"Vertex Shader",
			m_inspectedMaterialProperties.vsGUID,
			GetResourceDisplayName(m_inspectedMaterialProperties.vsGUID),
			newGUID,
			newName,
			StaticResourceType::Shader,
			ShaderResource::ShaderType::Vertex))
		{
			m_inspectedMaterialProperties.vsGUID = newGUID;
		}

		newGUID = C_INVALID_GUID;
		newName.clear();
		if (ResourceSlot(
			"Tessellation Control Shader",
			m_inspectedMaterialProperties.tcsGUID,
			GetResourceDisplayName(m_inspectedMaterialProperties.tcsGUID),
			newGUID,
			newName,
			StaticResourceType::Shader,
			ShaderResource::ShaderType::TessellationControl))
		{
			m_inspectedMaterialProperties.tcsGUID = newGUID;
		}

		newGUID = C_INVALID_GUID;
		newName.clear();
		if (ResourceSlot(
			"Tessellation Evaluation Shader",
			m_inspectedMaterialProperties.tesGUID,
			GetResourceDisplayName(m_inspectedMaterialProperties.tesGUID),
			newGUID,
			newName,
			StaticResourceType::Shader,
			ShaderResource::ShaderType::TessellationEvaluation))
		{
			m_inspectedMaterialProperties.tesGUID = newGUID;
		}

		newGUID = C_INVALID_GUID;
		newName.clear();
		if (ResourceSlot(
			"Geometry Shader",
			m_inspectedMaterialProperties.gsGUID,
			GetResourceDisplayName(m_inspectedMaterialProperties.gsGUID),
			newGUID,
			newName,
			StaticResourceType::Shader,
			ShaderResource::ShaderType::Geometry))
		{
			m_inspectedMaterialProperties.gsGUID = newGUID;
		}

		newGUID = C_INVALID_GUID;
		newName.clear();
		if (ResourceSlot(
			"Fragment Shader",
			m_inspectedMaterialProperties.fsGUID,
			GetResourceDisplayName(m_inspectedMaterialProperties.fsGUID),
			newGUID,
			newName,
			StaticResourceType::Shader,
			ShaderResource::ShaderType::Fragment))
		{
			m_inspectedMaterialProperties.fsGUID = newGUID;
		}

		EndTable();
	}

	ColorEdit4("Color", &m_inspectedMaterialProperties.color.x, ImGuiColorEditFlags_Float);
	DragFloat("Effect Strength", &m_inspectedMaterialProperties.effectStrength, 0.01f);

	if (!m_materialSaveError.empty())
	{
		TextColored(ImVec4(1.0f, 0.3f, 0.3f, 1.0f), "%s", m_materialSaveError.c_str());
	}

}

void ResourceBrowser::DrawResourceSettings(MetaEntry &p_entry) const
{
	using namespace ImGui;

	// Name change here
	InputText("##ResourceName", &p_entry.displayName);

	Text("GUID:", p_entry.guid);
	SameLine();
	TextDisabled("%llu", p_entry.guid);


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
