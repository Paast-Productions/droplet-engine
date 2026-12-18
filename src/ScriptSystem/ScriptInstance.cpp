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
	ZoneText(p_scriptPath.c_str(), p_scriptPath.size());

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
	m_onCollisionEnter = m_environment["OnCollisionEnter"];
	m_onCollisionStay = m_environment["OnCollisionStay"];
	m_onCollisionExit = m_environment["OnCollisionExit"];
}

ScriptInstance::~ScriptInstance()
{
}

void ScriptInstance::OnStart()
{
	if (m_onStart.valid())
	{
		ZoneScoped;
		ZoneText(m_scriptPath.c_str(), m_scriptPath.size());

		sol::protected_function_result result = m_onStart();

		if (!result.valid())
		{
			sol::error err = result;
			std::print("OnStart error in {}: {}\n", m_scriptPath, err.what());
		}
	}
}

void ScriptInstance::OnUpdate(float p_deltaTime)
{
	if (m_onUpdate.valid())
	{
		ZoneScoped;
		ZoneText(m_scriptPath.c_str(), m_scriptPath.size());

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
	if (m_onDestroy.valid())
	{
		ZoneScoped;
		ZoneText(m_scriptPath.c_str(), m_scriptPath.size());

		sol::protected_function_result result = m_onDestroy();
		if (!result.valid())
		{
			sol::error err = result;
			std::print("ScriptInstance: Error in OnDestroy for script {}: {}\n", m_scriptPath, err.what());
		}
	}

	m_environment = sol::nil;
	m_onStart = sol::nil;
	m_onUpdate = sol::nil;
	m_onTriggerStay = sol::nil;
	m_onTriggerEnter = sol::nil;
	m_onTriggerExit = sol::nil;
	m_onCollisionEnter = sol::nil;
	m_onCollisionStay = sol::nil;
	m_onCollisionExit = sol::nil;
	m_onDestroy = sol::nil;
}

void ScriptInstance::OnTriggerStay(float p_deltaTime, const std::shared_ptr<Droplet::Scene::Node> &p_otherNode)
{
	if (m_onTriggerStay.valid())
	{
		ZoneScoped;
		ZoneText(m_scriptPath.c_str(), m_scriptPath.size());

		sol::protected_function_result result = m_onTriggerStay(p_deltaTime, p_otherNode);
		if (!result.valid())
		{
			sol::error err = result;
			std::print("ScriptInstance: Error in OnTrigger for script {}: {}\n", m_scriptPath, err.what());
		}
	}
}

void ScriptInstance::OnTriggerEnter(float p_deltaTime, const std::shared_ptr<Droplet::Scene::Node> &p_otherNode)
{
	if (m_onTriggerEnter.valid())
	{
		ZoneScoped;
		ZoneText(m_scriptPath.c_str(), m_scriptPath.size());

		sol::protected_function_result result = m_onTriggerEnter(p_deltaTime, p_otherNode);
		if (!result.valid())
		{
			sol::error err = result;
			std::print("ScriptInstance: Error in OnTriggerEnter for script {}: {}\n", m_scriptPath, err.what());
		}
	}
}

void ScriptInstance::OnTriggerExit(float p_deltaTime, const std::shared_ptr<Droplet::Scene::Node> &p_otherNode)
{
	if (m_onTriggerExit.valid())
	{
		ZoneScoped;
		ZoneText(m_scriptPath.c_str(), m_scriptPath.size());

		sol::protected_function_result result = m_onTriggerExit(p_deltaTime, p_otherNode);
		if (!result.valid())
		{
			sol::error err = result;
			std::print("ScriptInstance: Error in OnTriggerExit for script {}: {}\n", m_scriptPath, err.what());
		}
	}
}

sol::table ScriptInstance::CreateCollisionInfoTable(const Droplet::Physics::CollisionInfo &p_info)
{
	sol::state_view lua(m_environment.lua_state());
	sol::table info = lua.create_table();
	info["normal"] = p_info.normal;
	info["penetrationDepth"] = p_info.penetrationDepth; // hehe

	sol::table points = lua.create_table();
	for (std::size_t i = 0; i < p_info.contactPoints.size(); i++)
	{
		points[i + 1] = p_info.contactPoints[i];
	}
	info["contactPoints"] = points;

	return info;
}

void ScriptInstance::OnCollisionEnter(float p_deltaTime, const std::shared_ptr<Droplet::Scene::Node> &p_otherNode, const Droplet::Physics::CollisionInfo &p_info)
{
	if (m_onCollisionEnter.valid())
	{
		ZoneScoped;
		ZoneText(m_scriptPath.c_str(), m_scriptPath.size());

		sol::protected_function_result result = m_onCollisionEnter(p_deltaTime, p_otherNode, CreateCollisionInfoTable(p_info));
		if (!result.valid())
		{
			sol::error err = result;
			std::print("ScriptInstance: Error in OnCollisionEnter for script {}: {}\n", m_scriptPath, err.what());
		}
	}
}

void ScriptInstance::OnCollisionStay(float p_deltaTime, const std::shared_ptr<Droplet::Scene::Node> &p_otherNode, const Droplet::Physics::CollisionInfo &p_info)
{
	if (m_onCollisionStay.valid())
	{
		ZoneScoped;
		ZoneText(m_scriptPath.c_str(), m_scriptPath.size());

		sol::protected_function_result result = m_onCollisionStay(p_deltaTime, p_otherNode, CreateCollisionInfoTable(p_info));
		if (!result.valid())
		{
			sol::error err = result;
			std::print("ScriptInstance: Error in OnCollisionStay for script {}: {}\n", m_scriptPath, err.what());
		}
	}
}

void ScriptInstance::OnCollisionExit(float p_deltaTime, const std::shared_ptr<Droplet::Scene::Node> &p_otherNode, const Droplet::Physics::CollisionInfo &p_info)
{
	if (m_onCollisionExit.valid())
	{
		ZoneScoped;
		ZoneText(m_scriptPath.c_str(), m_scriptPath.size());

		sol::protected_function_result result = m_onCollisionExit(p_deltaTime, p_otherNode, CreateCollisionInfoTable(p_info));
		if (!result.valid())
		{
			sol::error err = result;
			std::print("ScriptInstance: Error in OnCollisionExit for script {}: {}\n", m_scriptPath, err.what());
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

	ZoneScoped;
	ZoneText(m_scriptPath.c_str(), m_scriptPath.size());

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

	ZoneScoped;
	ZoneText(m_scriptPath.c_str(), m_scriptPath.size());

	sol::protected_function_result result = deserializeFunction(p_data);
	if (!result.valid())
	{
		sol::error error = result;
		std::print("ScriptInstance: Error in Deserialize for script {}: {}\n", m_scriptPath, error.what());
	}
}

bool ScriptInstance::Reload(sol::load_result &p_script)
{
	if (!p_script.valid())
	{
		return false;
	}

	ZoneScoped;
	ZoneText(m_scriptPath.c_str(), m_scriptPath.size());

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
	m_onCollisionEnter = m_environment["OnCollisionEnter"];
	m_onCollisionStay = m_environment["OnCollisionStay"];
	m_onCollisionExit = m_environment["OnCollisionExit"];

	return true;
}

void ScriptInstance::RenderInternalUI() 
{
	sol::protected_function renderUI = m_environment["RenderUI"];

	if (!renderUI.valid())
	{
		return;
	}

	ZoneScoped;
	ZoneText(m_scriptPath.c_str(), m_scriptPath.size());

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

sol::environment &ScriptInstance::GetEnvironment()
{
	return m_environment;
}
