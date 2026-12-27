#include "ScriptsWindow.hpp"
#include "EditorScriptRunner.hpp"

#include <Debug/Logger.hpp>
#include <ScriptSystem/ScriptSystem.hpp>
#include <exception>
#include <filesystem>
#include <fstream>
#include <string>
#include <cstdint>
#include <cctype>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <Windows.h>
#include <shellapi.h>
#pragma comment(lib, "Shell32.lib")
#undef WIN32_LEAN_AND_MEAN
#endif


using namespace Droplet::Editor;

namespace
{
	bool IsEditorScript(const std::filesystem::path &p_relativePath)
	{
		const std::filesystem::path normalizedPath = p_relativePath.lexically_normal();
		const auto firstComponent = normalizedPath.begin();
		return firstComponent != normalizedPath.end() && *firstComponent == "Editor";
	}
}

ScriptsWindow::ScriptsWindow(EditorContext *p_editorContext) : EditorWindow(p_editorContext)
{
	m_scriptPath = Droplet::Script::ScriptSystem::Get().GetScriptPath();
	RefreshScripts();
}

ScriptsWindow::~ScriptsWindow() = default;

void ScriptsWindow::InitImpl()
{
	SetName("Scripts Browser");
	ToggleToolbar(true);
}

void ScriptsWindow::RenderToolbar()
{
	if (ImGui::MenuItem("Refresh"))
	{
		RefreshScripts();
	}
	ImGui::Separator();

	if (ImGui::BeginMenu("Add"))
	{
		if (ImGui::MenuItem("Component Script"))
		{
			ImGui::OpenPopup("Create Lua Script");
		}

		if (ImGui::MenuItem("Add Editor Script"))
		{
			ImGui::OpenPopup("Create Editor Script");
		}

		ImGui::EndMenu();
	}

	RenderAddScript();
	RenderAddEditorScript();

	if (IsEditorScript(std::filesystem::path(m_selectedScript)) && ImGui::MenuItem("Run Selected"))
	{
		RunEditorScript(std::filesystem::path(m_selectedScript));
	}

	ImGui::Separator();

	ImGui::SearchBar(m_searchFilter, ImVec2(50.0f, 0.0f));
}


void ScriptsWindow::RenderImpl()
{
	if (m_scriptPath.empty())
	{
		ImGui::TextUnformatted("Script folder not configured");
	}

	if (!m_refreshError.empty())
	{
		ImGui::TextWrapped("Could not read scripts: %s", m_refreshError.c_str());
		RenderEditorScriptSettings();
		return;
	}

	if (m_scriptTree.empty())
	{
		ImGui::TextDisabled("No Lua scripts found in this folder.");
		RenderEditorScriptSettings();
		return;
	}

	for (const ScriptTreeNode &node : m_scriptTree)
	{
		RenderTreeHelper(node);
	}

	RenderEditorScriptSettings();

}

void ScriptsWindow::RenderTreeHelper(const ScriptTreeNode &p_node)
{
	const std::string id = p_node.relativePath.generic_string();
	ImGui::PushID(id.c_str());

	if (p_node.isDirectory)
	{
		if (ImGui::TreeNodeEx(p_node.name.c_str(), ImGuiTreeNodeFlags_SpanAvailWidth))
		{
			for (const ScriptTreeNode &child : p_node.children)
			{
				RenderTreeHelper(child);
			}
			ImGui::TreePop();
		}
	}
	else
	{
		bool skip = false;
		if (!m_searchFilter.empty())
		{
			std::string lowerName = p_node.name;
			std::transform(lowerName.begin(), lowerName.end(), lowerName.begin(), ::tolower);

			if (lowerName.find(m_searchFilter) == std::string::npos)
			{
				skip = true;
			}
		}

		if (!skip)
		{
			const std::string path = p_node.relativePath.generic_string();
			const bool isSelected = m_selectedScript == path;

			if (ImGui::Selectable(p_node.name.c_str(), isSelected, ImGuiSelectableFlags_AllowDoubleClick))
			{
				m_selectedScript = path;
				if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
				{
					OpenScript(p_node.relativePath);
				}
			}

			if (ImGui::BeginPopupContextItem("ScriptContextMenu"))
			{
				if (IsEditorScript(p_node.relativePath) && ImGui::MenuItem("Run in Editor"))
				{
					m_selectedScript = path;
					RunEditorScript(p_node.relativePath);
				}

				if (ImGui::MenuItem("Rename"))
				{
					m_selectedScript = path;
					m_openRename = true;
				}

				if (ImGui::MenuItem("Delete"))
				{
					m_selectedScript = path;
					m_openDelete = true;
				}
				ImGui::EndPopup();
			}

			if (m_openRename)
			{
				ImGui::OpenPopup("RenameScript");
				m_openRename = false;
			}

			if (m_openDelete)
			{
				ImGui::OpenPopup("DeleteScriptConfirm");
				m_openDelete = false;
			}

			if (ImGui::BeginPopupModal("DeleteScriptConfirm", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
			{
				ImGui::Text("Are you sure you want to delete the script %s?\n", m_selectedScript.c_str());

				const float buttonWidth = 80.0f;
				const float spacing = ImGui::GetStyle().ItemSpacing.x;
				const float totalWidth = buttonWidth * 2.0f + spacing;

				ImGui::SetCursorPosX((ImGui::GetWindowSize().x - totalWidth) * 0.5f);

				if (ImGui::Button("Delete", ImVec2(buttonWidth, 0.0f)))
				{
					DeleteSelectedScript();
					ImGui::CloseCurrentPopup();
				}

				ImGui::SameLine();

				if (ImGui::Button("Cancel", ImVec2(buttonWidth, 0.0f)))
				{
					ImGui::CloseCurrentPopup();
				}
				ImGui::EndPopup();
			}

			if (ImGui::BeginPopupModal("RenameScript", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
			{
				ImGui::Text("Rename Script:");
				ImGui::SetNextItemWidth(250.0f);

				if (ImGui::IsWindowAppearing())
				{
					ImGui::SetKeyboardFocusHere();
				}
				const bool enterPressed = ImGui::InputText("##RenameFilename", &m_renameFilename, ImGuiInputTextFlags_EnterReturnsTrue);

				if (!m_renameError.empty())
				{
					ImGui::TextWrapped("%s", m_renameError.c_str());
				}

				if (ImGui::Button("Rename") || enterPressed)
				{
					RenameScript();
				}

				ImGui::SameLine();

				if (ImGui::Button("Cancel"))
				{
					m_renameError.clear();
					ImGui::CloseCurrentPopup();
				}

				ImGui::EndPopup();
			}

			if (ImGui::BeginDragDropSource())
			{
				ImGui::SetDragDropPayload("SCRIPT_PATH", path.c_str(), path.size() + 1);
				ImGui::TextUnformatted(p_node.name.c_str());
				ImGui::EndDragDropSource();
			}
		}
	}
	ImGui::PopID();
}

void ScriptsWindow::RefreshScripts()
{
	m_scriptTree.clear();
	m_selectedScript.clear();
	m_refreshError.clear();
	m_scriptPath = Droplet::Script::ScriptSystem::Get().GetScriptPath();

	if (m_scriptPath.empty())
	{
		m_refreshError = "The script directory has not been configured.";
		return;
	}

	std::error_code errorCode;
	if (!std::filesystem::is_directory(m_scriptPath, errorCode))
	{
		m_refreshError = errorCode ? errorCode.message() : "The configured path is not a directory.";
		return;
	}

	std::filesystem::recursive_directory_iterator iterator(m_scriptPath,
		std::filesystem::directory_options::skip_permission_denied, errorCode);

	const std::filesystem::recursive_directory_iterator end;
	if (errorCode)
	{
		m_refreshError = errorCode.message();
		return;
	}

	for (; iterator != end; iterator.increment(errorCode))
	{
		if (errorCode)
		{
			m_refreshError = errorCode.message();
			break;
		}

		if (!iterator->is_regular_file(errorCode)
			|| iterator->path().extension() != ".lua"
			|| iterator->path().filename().string() == "LuaHelper.d.lua")
		{
			continue;
		}

		const std::filesystem::path relativePath = iterator->path().lexically_relative(m_scriptPath);
		std::filesystem::path accumulatedPath;
		std::vector<ScriptTreeNode> *children = &m_scriptTree;

		for (auto component = relativePath.begin(); component != relativePath.end(); ++component)
		{
			const bool isFile = std::next(component) == relativePath.end();
			const std::string name = component->string();
			accumulatedPath /= *component;

			auto existing = std::find_if(children->begin(), children->end(),
				[&name](const ScriptTreeNode &p_node) { return p_node.name == name; });

			if (existing == children->end())
			{
				children->push_back({ name, accumulatedPath, !isFile, {} });
				existing = std::prev(children->end());
			}

			if (!isFile)
			{
				children = &existing->children;
			}
		}
	}

	const auto sortNodes = [](std::vector<ScriptTreeNode> &p_nodes, const auto &p_self) -> void
		{
			std::sort(p_nodes.begin(), p_nodes.end(), [](const ScriptTreeNode &p_left, const ScriptTreeNode &p_right)
				{
					if (p_left.isDirectory != p_right.isDirectory)
					{
						return p_left.isDirectory;
					}
					return p_left.name < p_right.name;
				});

			for (ScriptTreeNode &node : p_nodes)
			{
				p_self(node.children, p_self);
			}
		};
	sortNodes(m_scriptTree, sortNodes);
}

void ScriptsWindow::RenderAddScript()
{
	if (ImGui::BeginPopupModal("Create Lua Script", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
	{
		static char filename[128] = "";
		static std::string errorMessage;

		const std::string scriptTemplate = R"lua(
-- Called when script starts
function OnStart()

end

-- Called every frame
function OnUpdate(dt)

end

-- Called to render variables in the script
function RenderUI()

end
)lua";

		if (ImGui::IsWindowAppearing()) 
		{
			ImGui::SetKeyboardFocusHere();
		}
		const bool enterPressed = ImGui::InputText("Filename", filename, sizeof(filename), ImGuiInputTextFlags_EnterReturnsTrue);

		if (ImGui::Button("Create") || enterPressed)
		{
			std::string name = filename;

			if (name.empty())
			{
				errorMessage = "Enter filename";
			}
			else 
			{
				if (std::filesystem::path(name).extension() != ".lua")
				{
					name += ".lua";
				}

				if (std::filesystem::path(name).filename() != name || name == "." || name == "..")
				{
					errorMessage = "Invalid filename";
				}
				else
				{
					const std::filesystem::path scriptPath = m_scriptPath / name;

					std::error_code error;

					if (std::filesystem::exists(scriptPath, error))
					{
						errorMessage = "A script with this name already exists";
					}
					else if (error)
					{
						errorMessage = "Failed to check wheter the file exist";
					}
					else
					{
						std::ofstream file(scriptPath);

						file << scriptTemplate;

						if (!file)
						{
							errorMessage = "Failed to create the file";
						}
						else
						{
							file.close();

							filename[0] = '\0';
							errorMessage.clear();

							ImGui::CloseCurrentPopup();
							RefreshScripts();
						}
					}
				}
			}
		}

		ImGui::SameLine();

		if (ImGui::Button("Cancel"))
		{
			filename[0] = '\0';
			ImGui::CloseCurrentPopup();
		}

		if (!errorMessage.empty())
		{
			ImGui::TextWrapped("%s", errorMessage.c_str());
		}

		ImGui::EndPopup();
	}

	if (m_needsRefresh)
	{
		RefreshScripts();
		m_needsRefresh = false;
	}
}

void ScriptsWindow::RenderAddEditorScript()
{
	if (ImGui::BeginPopupModal("Create Editor Script", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
	{
		const std::string scriptTemplate = R"lua(
-- Called when Run in Editor is chosen, or after the settings are applied.
function OnRun()

end

-- Optional. Omit this function to run immediately without opening a settings menu.
function RenderSettings()
	ImGui.Text("Configure this editor tool before applying it.")
end
)lua";

		if (ImGui::IsWindowAppearing())
		{
			ImGui::SetKeyboardFocusHere();
		}
		const bool enterPressed = ImGui::InputText(
			"Filename",
			&m_editorScriptFilename,
			ImGuiInputTextFlags_EnterReturnsTrue);

		if (ImGui::Button("Create") || enterPressed)
		{
			std::string name = m_editorScriptFilename;
			if (name.empty())
			{
				m_editorScriptCreateError = "Enter filename";
			}
			else
			{
				if (std::filesystem::path(name).extension() != ".lua")
				{
					name += ".lua";
				}

				if (std::filesystem::path(name).filename() != name || name == "." || name == "..")
				{
					m_editorScriptCreateError = "Invalid filename";
				}
				else if (m_scriptPath.empty())
				{
					m_editorScriptCreateError = "The script directory has not been configured.";
				}
				else
				{
					const std::filesystem::path editorScriptDirectory = m_scriptPath / "Editor";
					std::error_code error;
					m_editorScriptCreateError.clear();
					std::filesystem::create_directories(editorScriptDirectory, error);
					if (error)
					{
						m_editorScriptCreateError = "Could not create the editor script directory: " + error.message();
					}
					else
					{
						const std::filesystem::path scriptPath = editorScriptDirectory / name;
						if (std::filesystem::exists(scriptPath, error))
						{
							m_editorScriptCreateError = "A script with this name already exists";
						}
						else if (error)
						{
							m_editorScriptCreateError = "Could not check the destination path: " + error.message();
						}
						else
						{
							std::ofstream file(scriptPath);
							file << scriptTemplate;
							if (!file)
							{
								m_editorScriptCreateError = "Failed to create the file";
							}
							else
							{
								m_editorScriptFilename.clear();
								m_editorScriptCreateError.clear();
								ImGui::CloseCurrentPopup();
								RefreshScripts();
							}
						}
					}
				}
			}
		}

		ImGui::SameLine();
		if (ImGui::Button("Cancel"))
		{
			m_editorScriptFilename.clear();
			m_editorScriptCreateError.clear();
			ImGui::CloseCurrentPopup();
		}

		if (!m_editorScriptCreateError.empty())
		{
			ImGui::TextWrapped("%s", m_editorScriptCreateError.c_str());
		}

		ImGui::EndPopup();
	}
}

void ScriptsWindow::RenderEditorScriptSettings()
{
	if (m_openEditorScriptSettings)
	{
		ImGui::OpenPopup("Editor Script Settings");
		m_openEditorScriptSettings = false;
	}

	if (!ImGui::BeginPopupModal("Editor Script Settings", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
	{
		return;
	}

	if (m_editorScriptRunner)
	{
		ImGui::TextWrapped("%s", m_editorScriptRunner->GetScriptPath().filename().string().c_str());
		const bool settingsRendered = m_editorScriptRunner->RenderSettings();
		if (!settingsRendered)
		{
			LogEditorScriptError(m_editorScriptRunner->GetError());
		}

		ImGui::BeginDisabled(!m_editorScriptRunner->GetError().empty());
		const bool applyPressed = ImGui::Button("Apply");
		ImGui::EndDisabled();
		if (applyPressed)
		{
			if (m_editorScriptRunner->Apply())
			{
				ImGui::CloseCurrentPopup();
			}
			else
			{
				LogEditorScriptError(m_editorScriptRunner->GetError());
			}
		}
	}

	ImGui::SameLine();
	if (ImGui::Button("Cancel"))
	{
		ImGui::CloseCurrentPopup();
	}

	ImGui::EndPopup();
}

void ScriptsWindow::RunEditorScript(const std::filesystem::path &p_relativePath)
{
	m_lastLoggedEditorScriptError.clear();
	m_openEditorScriptSettings = false;

	if (!IsEditorScript(p_relativePath))
	{
		LogEditorScriptError("Only scripts in the Editor folder can be run in the editor.");
		return;
	}

	try
	{
		if (!m_editorScriptRunner)
		{
			m_editorScriptRunner = std::make_unique<EditorScriptRunner>(*m_editorContext);
		}

		if (!m_editorScriptRunner->Start(m_scriptPath / p_relativePath))
		{
			LogEditorScriptError(m_editorScriptRunner->GetError());
			return;
		}

		if (m_editorScriptRunner->HasSettings())
		{
			m_openEditorScriptSettings = true;
		}
		else
		{
			if (!m_editorScriptRunner->Apply())
			{
				LogEditorScriptError(m_editorScriptRunner->GetError());
			}
		}
	}
	catch (const std::exception &error)
	{
		m_editorScriptRunner.reset();
		LogEditorScriptError(error.what());
	}
}

void ScriptsWindow::LogEditorScriptError(const std::string &p_error)
{
	if (p_error.empty() || p_error == m_lastLoggedEditorScriptError)
	{
		return;
	}

	m_lastLoggedEditorScriptError = p_error;
	std::string message = "Editor script error";
	if (!m_selectedScript.empty())
	{
		message += " in '" + m_selectedScript + "'";
	}
	message += ": " + p_error;
	Droplet::Debug::Log(Droplet::Debug::LogType::Error, message);
}

void ScriptsWindow::DeleteSelectedScript()
{
	const std::filesystem::path scriptPath = m_scriptPath / m_selectedScript;
	std::error_code error;

	if (std::filesystem::remove(scriptPath, error))
	{
		m_selectedScript.clear();
		m_needsRefresh = true;
	}
}

void ScriptsWindow::RenameScript()
{
	if (m_renameFilename.empty())
	{
		m_renameError = "Filename cannot be empty";
		return;
	}

	const std::filesystem::path newFilename(m_renameFilename);

	if (newFilename.has_parent_path() || m_renameFilename == "." || m_renameFilename == "..")
	{
		m_renameError = "Invalid filename";
		return;
	}

	std::string filename = m_renameFilename;

	if (std::filesystem::path(filename).extension() != ".lua")
	{
		filename += ".lua";
	}

	const std::filesystem::path oldPath = m_scriptPath / m_selectedScript;
	const std::filesystem::path newPath = oldPath.parent_path() / filename;

	if (oldPath == newPath)
	{
		ImGui::CloseCurrentPopup();
		return;
	}

	std::error_code error;

	if (std::filesystem::exists(newPath, error))
	{
		m_renameError = "Could not check the destination path.";
		return;
	}

	std::filesystem::rename(oldPath, newPath, error);

	if (error)
	{
		m_renameError = "Failed to rename script: " + error.message();
		return;
	}

	m_selectedScript = std::filesystem::relative(newPath, m_scriptPath).generic_string();
	m_renameError.clear();
	
	ImGui::CloseCurrentPopup();

	m_needsRefresh = true;
}

void ScriptsWindow::OpenScript(const std::filesystem::path &p_relativePath)
{
	m_openError.clear();

#ifdef _WIN32
	std::error_code errorCode;
	const std::filesystem::path absolutePath = std::filesystem::absolute(m_scriptPath / p_relativePath, errorCode);

	if (errorCode)
	{
		m_openError = errorCode.message();
		return;
	}

	const HINSTANCE result = ShellExecuteW(nullptr, L"open", absolutePath.c_str(), nullptr, nullptr, SW_SHOWNORMAL);

	const std::intptr_t resultCode = reinterpret_cast<std::intptr_t>(result);
	if (resultCode <= 32)
	{
		m_openError = "Windows could not open the file with its default application (error "
			+ std::to_string(resultCode) + ").";
	}
#else
	m_openError = "Opening scripts only works for Windows";
#endif
}
