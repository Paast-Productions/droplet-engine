#include "EditorScriptRunner.hpp"

#include <ScriptSystem/LuaBindings.hpp>
#include <math/Bounds/Ray.hpp>

#include <glm/glm.hpp>

#include <stdexcept>
#include <utility>
#include <vector>

using namespace Droplet::Editor;

namespace
{
	std::shared_ptr<Droplet::Scene::Scene> RequireActiveSceneNode(
		EditorContext &p_context,
		const std::shared_ptr<Droplet::Scene::Node> &p_node,
		const char *p_operation)
	{
		const auto scene = p_context.GetActiveScene().lock();
		if (!p_node || !scene || p_node->GetScene() != scene)
		{
			throw std::invalid_argument(std::string(p_operation) + " requires a node in the active scene.");
		}
		return scene;
	}

	void RegisterEditorScriptBindings(sol::state_view p_luaState)
	{
		using namespace Droplet::Scene;

		p_luaState.new_usertype<EditorContext>(
			"EditorContext",
			sol::no_constructor,
			"GetActiveScene",
			[](EditorContext &p_context)
			{
				return p_context.GetActiveScene().lock();
			},
			"GetRootNodes",
			[](EditorContext &p_context)
			{
				std::vector<std::shared_ptr<Node>> nodes;
				if (const auto scene = p_context.GetActiveScene().lock())
				{
					nodes = scene->GetRoots();
				}
				return sol::as_table(std::move(nodes));
			},
			"GetSelectedNodes",
			[](EditorContext &p_context)
			{
				std::vector<std::shared_ptr<Node>> nodes;
				for (const auto &weakNode : p_context.GetInteractionState().GetSelectedNodes())
				{
					if (const auto node = weakNode.lock())
					{
						nodes.push_back(node);
					}
				}
				return sol::as_table(std::move(nodes));
			},
			"GetSelectedRootNodes",
			[](EditorContext &p_context)
			{
				std::vector<std::shared_ptr<Node>> nodes;
				for (const auto &weakNode : p_context.GetInteractionState().GetSelectedRootNodes())
				{
					if (const auto node = weakNode.lock())
					{
						nodes.push_back(node);
					}
				}
				return sol::as_table(std::move(nodes));
			},
			"SelectNode",
			[](EditorContext &p_context, const std::shared_ptr<Node> &p_node, sol::optional<bool> p_addToSelection)
			{
				RequireActiveSceneNode(p_context, p_node, "SelectNode");
				p_context.GetInteractionState().SelectNode(p_node, !p_addToSelection.value_or(false));
			},
			"DeselectNode",
			[](EditorContext &p_context, const std::shared_ptr<Node> &p_node)
			{
				RequireActiveSceneNode(p_context, p_node, "DeselectNode");
				p_context.GetInteractionState().DeselectNode(p_node);
			},
			"ClearSelection", [](EditorContext &p_context) { p_context.GetInteractionState().ClearNodeSelection(); },
			"GetMouseRay",
			[](EditorContext &p_context) -> sol::optional<Droplet::Math::Ray>
			{
				const std::optional<Droplet::Math::Ray> ray = p_context.GetSceneViewMouseRay();
				return ray ? sol::optional<Droplet::Math::Ray>(*ray) : sol::nullopt;
			},
			"CreateNode",
			[](EditorContext &p_context, const std::string &p_name)
			{
				const auto scene = p_context.GetActiveScene().lock();
				if (!scene)
				{
					throw std::runtime_error("There is no active scene.");
				}
				auto node = scene->AddNode(p_name);
				p_context.GetUndoRecorder().RecordNodeCreated(node);
				return node;
			},
			"LoadPrefab",
			[](EditorContext &p_context, const std::string &p_path, sol::optional<glm::vec3> p_position)
			{
				const auto scene = p_context.GetActiveScene().lock();
				if (!scene)
				{
					throw std::runtime_error("There is no active scene.");
				}
				auto node = p_position
					? scene->LoadNodeFromFile(p_path, p_position.value())
					: scene->LoadNodeFromFile(p_path);
				p_context.GetUndoRecorder().RecordNodeCreated(node);
				return node;
			},
			"AddChild",
			[](EditorContext &p_context, const std::shared_ptr<Node> &p_parent, const std::shared_ptr<Node> &p_child)
			{
				RequireActiveSceneNode(p_context, p_parent, "AddChild");
				RequireActiveSceneNode(p_context, p_child, "AddChild");
				p_context.GetUndoRecorder().RecordNodeBeforeChange(p_child);
				return p_parent->AddChild(p_child);
			},
			"RemoveNode",
			[](EditorContext &p_context, const std::shared_ptr<Node> &p_node)
			{
				const auto scene = RequireActiveSceneNode(p_context, p_node, "RemoveNode");

				p_context.GetUndoRecorder().RecordNodeBeforeChange(p_node);
				if (const auto parent = p_node->GetParent().lock())
				{
					parent->RemoveChild(p_node, true, false);
				}
				else
				{
					scene->RemoveRoot(p_node);
				}
			},
			"RecordNodeBeforeChange",
			[](EditorContext &p_context, const std::shared_ptr<Node> &p_node)
			{
				RequireActiveSceneNode(p_context, p_node, "RecordNodeBeforeChange");
				p_context.GetUndoRecorder().RecordNodeBeforeChange(p_node);
			}
		);

		Droplet::Script::LuaClassDefinition editorDef;
		editorDef.name = "EditorContext";
		editorDef.functions =
		{
			{ "GetActiveScene", "Scene | nil", {} },
			{ "GetRootNodes", "Node[]", {} },
			{ "GetSelectedNodes", "Node[]", {} },
			{ "GetSelectedRootNodes", "Node[]", {} },
			{ "SelectNode", "void", { { "node", "Node" }, { "addToSelection", "bool", true } } },
			{ "DeselectNode", "void", { { "node", "Node" } } },
			{ "ClearSelection", "void", {} },
			{ "GetMouseRay", "Ray | nil", {} },
			{ "CreateNode", "Node", { { "name", "string" } } },
			{ "LoadPrefab", "Node", { { "path", "string" }, { "position", "Vec3", true } } },
			{ "AddChild", "Node", { { "parent", "Node" }, { "child", "Node" } } },
			{ "RemoveNode", "void", { { "node", "Node" } } },
			{ "RecordNodeBeforeChange", "void", { { "node", "Node" } } }
		};
		Droplet::Script::Bindings::LuaBindings::PushLuaClassDefinition(editorDef);
	}
}

EditorScriptRunner::EditorScriptRunner(EditorContext &p_editorContext)
	: m_editorContext(p_editorContext)
{
	sol::state &state = m_stateHandler.GetState();
	Droplet::Script::Bindings::LuaBindings::RegisterBindings(
		state,
		m_editorContext.GetEngine().GetSceneManager());
	RegisterEditorScriptBindings(state);

	Droplet::Script::Bindings::LuaBindings::PushLuaGlobalFunctionDefinition({ "OnRun", "void", {} });
	Droplet::Script::Bindings::LuaBindings::PushLuaGlobalFunctionDefinition({ "RenderSettings", "void", {} });
	Droplet::Script::Bindings::LuaBindings::GenerateApiDefinition();
}

bool EditorScriptRunner::Start(const std::filesystem::path &p_scriptPath)
{
	m_error.clear();
	m_scriptPath = p_scriptPath;
	m_renderSettings = sol::nil;
	m_onRun = sol::nil;
	m_environment = sol::environment(m_stateHandler.GetState(), sol::create, m_stateHandler.GetState().globals());
	m_environment["Editor"] = &m_editorContext;

	sol::load_result loadedScript = m_stateHandler.GetState().load_file(m_scriptPath.string());
	if (!loadedScript.valid())
	{
		sol::error error = loadedScript;
		m_error = "Could not load editor script: " + std::string(error.what());
		return false;
	}

	sol::protected_function scriptFunction = loadedScript;
	sol::set_environment(m_environment, scriptFunction);

	sol::protected_function_result loadResult = scriptFunction();
	if (!loadResult.valid())
	{
		sol::error error = loadResult;
		m_error = "Editor script error: " + std::string(error.what());
		return false;
	}

	m_onRun = m_environment["OnRun"];
	if (!m_onRun.valid())
	{
		m_error = "Editor scripts must define an OnRun() function.";
		return false;
	}

	sol::object settings = m_environment["RenderSettings"];
	if (settings != sol::nil)
	{
		if (settings.get_type() != sol::type::function)
		{
			m_error = "RenderSettings must be a function when defined.";
			return false;
		}
		m_renderSettings = settings.as<sol::protected_function>();
	}

	return true;
}

bool EditorScriptRunner::RenderSettings()
{
	if (!m_error.empty())
	{
		return false;
	}
	return !m_renderSettings.valid() || Call(m_renderSettings, "RenderSettings");
}

bool EditorScriptRunner::Apply()
{
	return Call(m_onRun, "OnRun");
}

bool EditorScriptRunner::Call(sol::protected_function &p_function, const char *p_functionName)
{
	sol::protected_function_result result = p_function();
	if (!result.valid())
	{
		sol::error error = result;
		m_error = std::string(p_functionName) + " error: " + error.what();
		return false;
	}

	return true;
}
