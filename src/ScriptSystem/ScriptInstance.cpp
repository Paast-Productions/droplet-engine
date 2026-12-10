#include "ScriptInstance.hpp"
#include "Node.hpp"
#include <print>
#include <bvh/v2/node.h>
#include <tracy/public/tracy/Tracy.hpp>

using namespace Droplet;
using namespace Droplet::Script;

ScriptInstance::ScriptInstance(Scene::Node *p_owner, GameInput &p_input, LuaStateHandler &p_stateHandler, sol::load_result &p_script, const std::string &p_scriptPath) :
	m_owner(p_owner),
	m_stateHandler(p_stateHandler),
	m_environment(m_stateHandler.GetState(), sol::create, m_stateHandler.GetState().globals()),
	m_scriptPath(p_scriptPath)
{
	ZoneScoped;

	if (m_owner) 
	{
		m_environment["self"] = p_owner;
	}

	sol::protected_function scriptFunction = p_script;

	sol::set_environment(m_environment, scriptFunction);

	sol::protected_function_result functionResult = scriptFunction();
	if (!functionResult.valid())
	{
		sol::error error = functionResult;
		std::print("Script error: {}\n", error.what());

		return;
	}

	m_environment["Input"] = &p_input;
	m_onStart = m_environment["OnStart"];
	m_onUpdate = m_environment["OnUpdate"];
	m_onDestroy = m_environment["OnDestroy"];
	m_onTriggerStay = m_environment["OnTrigger"];
	m_onTriggerEnter = m_environment["OnTriggerEnter"];
	m_onTriggerExit = m_environment["OnTriggerExit"];
	m_onCollision = m_environment["OnCollision"];
}

ScriptInstance::~ScriptInstance()
{
}

void ScriptInstance::OnStart()
{
	ZoneScoped;

	if (m_onStart.valid())
	{
		sol::protected_function_result result = m_onStart();

		if (!result.valid())
		{
			sol::error err = result;
			std::print("OnStart error: {}\n", err.what());
		}
	}
}

void ScriptInstance::OnUpdate(float p_deltaTime)
{
	if (m_onUpdate.valid())
	{
		sol::protected_function_result result = m_onUpdate(p_deltaTime);

		if (!result.valid())
		{
			sol::error err = result;
			std::print("ScriptInstance: Error in onUpdate for script {}: {}\n", m_scriptPath, err.what());
		}
	}
}

void Droplet::Script::ScriptInstance::OnDestroy()
{
	ZoneScoped;

	if (m_onDestroy.valid())
	{
		sol::protected_function_result result = m_onDestroy();
		if (!result.valid())
		{
			sol::error err = result;
			std::print("ScriptInstance: Error in OnDestroy for script {}\n", m_scriptPath, err.what());
		}
	}

	m_environment = sol::nil;
	m_onStart = sol::nil;
	m_onUpdate = sol::nil;
	m_onTriggerStay = sol::nil;
	m_onTriggerEnter = sol::nil;
	m_onTriggerExit = sol::nil;
	m_onCollision = sol::nil;
	m_onDestroy = sol::nil;
}

void ScriptInstance::OnTriggerStay(float p_deltaTime, const std::shared_ptr<Droplet::Scene::Node> &p_otherNode)
{
	if (m_onTriggerStay.valid())
	{
		sol::protected_function_result result = m_onTriggerStay(p_deltaTime, p_otherNode);
		if (!result.valid())
		{
			sol::error err = result;
			std::print("ScriptInstance: Error in OnTrigger for script {}\n", m_scriptPath, err.what());
		}
	}
}

void ScriptInstance::OnTriggerEnter(float p_deltaTime, const std::shared_ptr<Droplet::Scene::Node> &p_otherNode)
{
	ZoneScoped;
	if (m_onTriggerEnter.valid())
	{
		sol::protected_function_result result = m_onTriggerEnter(p_deltaTime, p_otherNode);
		if (!result.valid())
		{
			sol::error err = result;
			std::print("ScriptInstance: Error in OnTriggerEnter for script {}\n", m_scriptPath, err.what());
		}
	}
}

void ScriptInstance::OnTriggerExit(float p_deltaTime, const std::shared_ptr<Droplet::Scene::Node> &p_otherNode)
{
	ZoneScoped;
	if (m_onTriggerExit.valid())
	{
		sol::protected_function_result result = m_onTriggerExit(p_deltaTime, p_otherNode);
		if (!result.valid())
		{
			sol::error err = result;
			std::print("ScriptInstance: Error in OnTriggerExit for script {}\n", m_scriptPath, err.what());
		}
	}
}

void ScriptInstance::OnCollision(float p_deltaTime, const std::shared_ptr<Droplet::Scene::Node> &p_otherNode, const Droplet::Physics::CollisionInfo &p_info)
{
	ZoneScoped;
	if (m_onCollision.valid())
	{
		sol::state_view lua(m_environment.lua_state());
		sol::table info = lua.create_table();
		info["normal"] = p_info.normal;
		info["penetrationDepth"] = p_info.penetrationDepth;

		sol::table points = lua.create_table();
		for (std::size_t i = 0; i < p_info.contactPoints.size(); i++)
		{
			points[i + 1] = p_info.contactPoints[i];
		}
		info["contactPoints"] = points;

		sol::protected_function_result result = m_onCollision(p_deltaTime, p_otherNode, info);
		if (!result.valid())
		{
			sol::error err = result;
			std::print("ScriptInstance: Error in OnCollision for script {}\n", m_scriptPath, err.what());
		}
	}
}

std::string ScriptInstance::OnSerialize()
{
	sol::protected_function serializeFunction = m_environment["Serialize"];
	if (!serializeFunction.valid())
	{
		return std::string();
	}

	sol::protected_function_result result = serializeFunction();
	if (!result.valid())
	{
		sol::error error = result;
		std::print("ScriptInstance: Error in Serialize for script {}\n", m_scriptPath, error.what());
		return std::string();
	}
	return result.get<std::string>();
}

void ScriptInstance::OnDeserialize(const std::string &p_data)
{
	sol::protected_function deserializeFunction = m_environment["Deserialize"];
	if (!deserializeFunction.valid())
	{
		return;
	}

	sol::protected_function_result result = deserializeFunction(p_data);
	if (!result.valid())
	{
		sol::error error = result;
		std::print("ScriptInstance: Error in Deserialize for script {}\n", m_scriptPath, error.what());
	}
}

bool ScriptInstance::Reload(sol::load_result &p_script)
{
	ZoneScoped;

	if (!p_script.valid())
	{
		return false;
	}

	sol::protected_function scriptFunction = p_script;

	sol::set_environment(m_environment, scriptFunction);

	sol::protected_function_result functionResult = scriptFunction();
	if (!functionResult.valid())
	{
		sol::error error = functionResult;
		std::print("Script error: {}\n", error.what());

		return false;
	}

	m_onStart = m_environment["OnStart"];
	m_onUpdate = m_environment["OnUpdate"];
	m_onDestroy = m_environment["OnDestroy"];
	m_onTriggerStay = m_environment["OnTrigger"];
	m_onTriggerEnter = m_environment["OnTriggerEnter"];
	m_onTriggerExit = m_environment["OnTriggerExit"];
	m_onCollision = m_environment["OnCollision"];

	return true;
}

void ScriptInstance::RenderInternalUI() 
{
	sol::protected_function renderUI = m_environment["RenderUI"];

	if (!renderUI.valid())
	{
		return;
	}

	sol::protected_function_result result = renderUI();

	if (!result.valid())
	{
		sol::error error = result;
	}
}

std::string ScriptInstance::GetScriptPath()
{
	return m_scriptPath;
}
