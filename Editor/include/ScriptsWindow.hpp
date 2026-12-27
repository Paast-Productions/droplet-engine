#pragma once

#include "EditorWindow.hpp"
#include "InteractionState.hpp"

#include <filesystem>
#include <memory>

namespace Droplet::Editor
{
	class EditorScriptRunner;

	/// @brief Editor window for browsing and opening Lua scripts.
	/// ScriptsWindow displays scripts and directories in a tree structure,
	/// allowing developers to navigate the script directory and open or run scripts.
	class ScriptsWindow : public EditorWindow
	{
	public:
		ScriptsWindow(EditorContext *p_editorContext);
		~ScriptsWindow();

	protected:
		void InitImpl() override;
		void RenderToolbar() override;
		void RenderImpl() override;

	private:
		/// @brief Represents a file or directory in the script tree.
		/// Directory nodes can contain child nodes, allowing the tree to
		/// represent nested directories and their contents.
		struct ScriptTreeNode
		{
			/// @brief Name of the file or directory.
			std::string name;

			/// @brief Path relative to the script root directory.
			std::filesystem::path relativePath;

			/// @brief Indicates whether this node represents a directory.
			bool isDirectory = false;

			/// @brief Child files and directories contained in this directory.
			std::vector<ScriptTreeNode> children;
		};

		/// @brief Recursively renders a node in the script tree.
		/// @param node Script tree node to render.
		void RenderTreeHelper(const ScriptTreeNode &node);

		/// @brief Refreshes the script tree from the script directory.
		/// Updates the tree to reflect the current files and directories.
		/// Any errors encountered during the refresh can be stored for display.
		void RefreshScripts();

		/// @brief Renders the "Add Script" popup for creating new scripts.
		void RenderAddScript();
		void RenderAddEditorScript();
		void RenderEditorScriptSettings();
		void RunEditorScript(const std::filesystem::path &p_relativePath);
		void LogEditorScriptError(const std::string &p_error);
		
		/// @brief Help function for deleting the selected script file.
		void DeleteSelectedScript();

		void RenameScript();

		/// @brief Opens the selected script.
		/// @param p_relativePath Path to the script relative to the script root.
		void OpenScript(const std::filesystem::path &p_relativePath);

		/// @brief Root directory containing the scripts.
		std::filesystem::path m_scriptPath;

		/// @brief Hierarchical representation of the script directory.
		std::vector<ScriptTreeNode> m_scriptTree;

		/// @brief Name or path of the currently selected script.
		std::string m_selectedScript;

		/// @brief Store new name for file.
		std::string m_renameFilename;

		/// @brief Error message produced while refreshing the script tree.
		std::string m_refreshError;

		/// @brief Error message produced while opening a script.
		std::string m_openError;

		/// @brief Error message produced while renaming script.
		std::string m_renameError;

		/// @brief Check if scriptfile needs to refresh.
		bool m_needsRefresh = false;

		/// @brief Check if we should open Rename from right-click.
		bool m_openRename = false;

		/// @brief Check if we should open delete from right-click.
		bool m_openDelete = false;

		std::string m_searchFilter = "";
		std::string m_editorScriptFilename;
		std::string m_editorScriptCreateError;
		std::string m_lastLoggedEditorScriptError;
		std::unique_ptr<EditorScriptRunner> m_editorScriptRunner;
		bool m_openEditorScriptSettings = false;
	};
}