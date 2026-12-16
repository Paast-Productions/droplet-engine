#include "ScriptSystem.hpp"
#include "LuaBindings.hpp"

#include <Engine/EngineFlags.hpp>
#include <tracy/public/tracy/Tracy.hpp>

using namespace Droplet;
using namespace Droplet::Script;

ScriptSystem::ScriptSystem(): m_luaStateHandler(), m_scriptManager(m_luaStateHandler)
{
}

ScriptSystem::~ScriptSystem()
{
	ZoneScoped;

	Shutdown();
}

void ScriptSystem::Initialize(Scene::SceneManager &p_sceneManager)
{
	ZoneScoped;
	std::lock_guard<std::recursive_mutex> lock(m_mutex);

	Bindings::LuaBindings::RegisterBindings(m_luaStateHandler.GetState(), p_sceneManager);
	SetScriptPath(ROOT_PATH "/Assets/Scripts");
}

void ScriptSystem::Shutdown()
{
	std::lock_guard<std::recursive_mutex> lock(m_mutex);

	if (m_isShutdown)
	{
		return;
	}
	m_isShutdown = true;

	m_scriptManager.Shutdown();
	m_luaStateHandler.Shutdown();
}

void ScriptSystem::StartComponent(Droplet::Scene::Component *p_scriptComponent)
{
	ZoneScoped;
	std::lock_guard<std::recursive_mutex> lock(m_mutex);

	m_scriptManager.StartComponent(p_scriptComponent);
}

void ScriptSystem::StartBehaviour(Droplet::Scene::Behaviour *p_scriptBehaviour)
{
	ZoneScoped;
	std::lock_guard<std::recursive_mutex> lock(m_mutex);

	m_scriptManager.StartBehaviour(p_scriptBehaviour);
}

void ScriptSystem::UpdateComponent(Droplet::Scene::Component *p_scriptComponent, float p_deltaTime)
{
	ZoneScoped;
	std::lock_guard<std::recursive_mutex> lock(m_mutex);

	m_scriptManager.UpdateComponent(p_scriptComponent, p_deltaTime);
}

void ScriptSystem::UpdateBehaviour(Droplet::Scene::Behaviour *p_scriptBehaviour, float p_deltaTime)
{
	ZoneScoped;
	std::lock_guard<std::recursive_mutex> lock(m_mutex);

	m_scriptManager.UpdateBehaviour(p_scriptBehaviour, p_deltaTime);

	// Check for script file changes and reload if necessary, unless the SkipHotReloadScripts flag is set
	if (!EngineFlagsOwner::IsUpdateFlagSet(UpdateFlags::SkipHotReloadScripts))
	{
		m_scriptManager.CheckForFileChanges();
	}
}

std::string Droplet::Script::ScriptSystem::SerializeComponent(Droplet::Scene::Component *p_scriptComponent)
{
	ZoneScoped;
	std::lock_guard<std::recursive_mutex> lock(m_mutex);

	return m_scriptManager.SerializeComponent(p_scriptComponent);
}

void Droplet::Script::ScriptSystem::DeserializeComponent(Droplet::Scene::Component *p_scriptComponent, const std::string &p_data)
{
	ZoneScoped;
	std::lock_guard<std::recursive_mutex> lock(m_mutex);

	m_scriptManager.DeserializeComponent(p_scriptComponent, p_data);
}

std::string Droplet::Script::ScriptSystem::SerializeBehaviour(Droplet::Scene::Behaviour *p_scriptBehaviour)
{
	ZoneScoped;
	std::lock_guard<std::recursive_mutex> lock(m_mutex);

	return m_scriptManager.SerializeBehaviour(p_scriptBehaviour);
}

void Droplet::Script::ScriptSystem::DeserializeBehaviour(Droplet::Scene::Behaviour *p_scriptBehaviour, const std::string &p_data)
{
	ZoneScoped;
	std::lock_guard<std::recursive_mutex> lock(m_mutex);

	m_scriptManager.DeserializeBehaviour(p_scriptBehaviour, p_data);
}

void ScriptSystem::TriggerStayComponentScript(Droplet::Scene::Component *p_scriptComponent, float p_deltaTime, const std::shared_ptr<Droplet::Scene::Node> &p_otherNode )
{
	ZoneScoped;
	std::lock_guard<std::recursive_mutex> lock(m_mutex);
	
	m_scriptManager.TriggerStayComponentScript(p_scriptComponent, p_deltaTime, p_otherNode);
	
	if (!EngineFlagsOwner::IsUpdateFlagSet(UpdateFlags::SkipHotReloadScripts))
	{
		m_scriptManager.CheckForFileChanges();
	}
}

void Droplet::Script::ScriptSystem::TriggerEnterComponentScript(Droplet::Scene::Component *p_scriptComponent, float p_deltaTime, const std::shared_ptr<Droplet::Scene::Node> &p_otherNode)
{
	ZoneScoped;
	std::lock_guard<std::recursive_mutex> lock(m_mutex);

	m_scriptManager.TriggerEnterComponentScript(p_scriptComponent, p_deltaTime, p_otherNode);
}

void Droplet::Script::ScriptSystem::TriggerExitComponentScript(Droplet::Scene::Component *p_scriptComponent, float p_deltaTime, const std::shared_ptr<Droplet::Scene::Node> &p_otherNode)
{
	ZoneScoped;
	std::lock_guard<std::recursive_mutex> lock(m_mutex);

	m_scriptManager.TriggerExitComponentScript(p_scriptComponent, p_deltaTime, p_otherNode);
}

void Droplet::Script::ScriptSystem::CollisionEnterComponentScript(Droplet::Scene::Component *p_scriptComponent, float p_deltaTime, const std::shared_ptr<Droplet::Scene::Node> &p_otherNode, const Droplet::Physics::CollisionInfo &p_info)
{
	ZoneScoped;
	std::lock_guard<std::recursive_mutex> lock(m_mutex);

	m_scriptManager.CollisionEnterComponentScript(p_scriptComponent, p_deltaTime, p_otherNode, p_info);
}

void Droplet::Script::ScriptSystem::CollisionStayComponentScript(Droplet::Scene::Component *p_scriptComponent, float p_deltaTime, const std::shared_ptr<Droplet::Scene::Node> &p_otherNode, const Droplet::Physics::CollisionInfo &p_info)
{
	ZoneScoped;
	std::lock_guard<std::recursive_mutex> lock(m_mutex);

	m_scriptManager.CollisionStayComponentScript(p_scriptComponent, p_deltaTime, p_otherNode, p_info);
}

void Droplet::Script::ScriptSystem::CollisionExitComponentScript(Droplet::Scene::Component *p_scriptComponent, float p_deltaTime, const std::shared_ptr<Droplet::Scene::Node> &p_otherNode, const Droplet::Physics::CollisionInfo &p_info)
{
	ZoneScoped;
	std::lock_guard<std::recursive_mutex> lock(m_mutex);

	m_scriptManager.CollisionExitComponentScript(p_scriptComponent, p_deltaTime, p_otherNode, p_info);
}

void ScriptSystem::CreateComponentScript(Scene::Component *p_sciptComponent, const std::string &p_scriptFile)
{
	ZoneScoped;
	std::lock_guard<std::recursive_mutex> lock(m_mutex);
	ZoneText(p_scriptFile.c_str(), p_scriptFile.size());

	if (p_scriptFile.empty())
	{
		return;
	}

	m_scriptManager.CreateComponentScript(p_sciptComponent, p_scriptFile);
}

void ScriptSystem::CreateBehaviourScript(Scene::Behaviour *p_scriptBehaviour, const std::string &p_scriptFile)
{
	ZoneScoped;
	std::lock_guard<std::recursive_mutex> lock(m_mutex);
	ZoneText(p_scriptFile.c_str(), p_scriptFile.size());

	if (p_scriptFile.empty())
	{
		return;
	}

	m_scriptManager.CreateBehaviourScript(p_scriptBehaviour, p_scriptFile);
}

void Droplet::Script::ScriptSystem::DeleteComponentScript(Droplet::Scene::Component *p_scriptComponent)
{
	std::lock_guard<std::recursive_mutex> lock(m_mutex);

	m_scriptManager.DestoryComponentScript(p_scriptComponent);
}

void ScriptSystem::LoadScript(const std::string &p_scriptFile)
{
	ZoneScoped;
	std::lock_guard<std::recursive_mutex> lock(m_mutex);
	ZoneText(p_scriptFile.c_str(), p_scriptFile.size());

	m_scriptManager.LoadScript(p_scriptFile);
}

void ScriptSystem::UnloadScript(const std::string &p_scriptFile)
{
	ZoneScoped;
	std::lock_guard<std::recursive_mutex> lock(m_mutex);
	ZoneText(p_scriptFile.c_str(), p_scriptFile.size());

	m_scriptManager.UnloadScript(p_scriptFile);
}

void ScriptSystem::DetachComponentScript(Scene::Component *p_scriptComponent)
{
	ZoneScoped;
	std::lock_guard<std::recursive_mutex> lock(m_mutex);

	m_scriptManager.DetachComponentScript(p_scriptComponent);
}

void ScriptSystem::DetachBehaviourScript(Scene::Behaviour *p_scriptBehaviour)
{
	ZoneScoped;
	std::lock_guard<std::recursive_mutex> lock(m_mutex);

	m_scriptManager.DetachBehaviourScript(p_scriptBehaviour);
}

void ScriptSystem::SetScriptPath(const std::string &p_directoryPath)
{
	std::lock_guard<std::recursive_mutex> lock(m_mutex);
	m_scriptManager.SetScriptDirectory(p_directoryPath);
}

sol::optional<sol::table> ScriptSystem::GetComponentEnvironment(Droplet::Scene::Component *p_scriptComponent)
{
	ZoneScoped;
	std::lock_guard<std::recursive_mutex> lock(m_mutex);

	return m_scriptManager.GetComponentEnvironment(p_scriptComponent);
}

std::string ScriptSystem::GetScriptPath()
{
	std::lock_guard<std::recursive_mutex> lock(m_mutex);
	return m_scriptManager.GetScriptDirectory();
}

void ScriptSystem::ReloadChangedScripts()
{
	ZoneScoped;
	std::lock_guard<std::recursive_mutex> lock(m_mutex);

	m_scriptManager.CheckForFileChanges(); // No flag check since this is an explicit reload call
}

void ScriptSystem::DetachAllInstancesToScript(const std::string &p_scriptPath)
{
	ZoneScoped;
	std::lock_guard<std::recursive_mutex> lock(m_mutex);

	m_scriptManager.DetachAllInstancesToScript(p_scriptPath);
}
