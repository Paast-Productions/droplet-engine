#pragma once

#include <ScriptSystem/LuaStateHandler.hpp>
#include <EditorContext.hpp>

#include <filesystem>
#include <string>

namespace Droplet::Editor
{
	class EditorScriptRunner
	{
	public:
		explicit EditorScriptRunner(EditorContext &p_editorContext);

		bool Start(const std::filesystem::path &p_scriptPath);
		[[nodiscard]] bool HasSettings() const { return m_renderSettings.valid(); }
		bool RenderSettings();
		bool Apply();

		[[nodiscard]] const std::string &GetError() const { return m_error; }
		[[nodiscard]] const std::filesystem::path &GetScriptPath() const { return m_scriptPath; }

	private:
		bool Call(sol::protected_function &p_function, const char *p_functionName);

		EditorContext &m_editorContext;
		Droplet::Script::LuaStateHandler m_stateHandler;
		sol::environment m_environment;
		sol::protected_function m_renderSettings;
		sol::protected_function m_onRun;
		std::filesystem::path m_scriptPath;
		std::string m_error;
	};
}
