#pragma once

#include <bvh/v2/node.h>

#include "ScriptManager.hpp"
#include "LuaStateHandler.hpp"

#include <SceneSystem/Component.hpp>
#include <SceneSystem/Behaviour.hpp>
#include <SceneSystem/SceneManager.hpp>

#include <mutex>

namespace Droplet::Script
{
	/// @brief Provides the main interface for the engine's Lua scripting system.
	/// ScriptSystem manages the lifecycle of scripts and coordinates between the
	/// Lua state and the ScriptManager. It is responsible for starting and
	/// updating the scripting system, loading and unloading script files, and
	/// creating, activating, deactivating, and destroying script instances.
	///
	/// All public functions are thread-safe. A single recursive mutex serializes
	/// access to the Lua state and to all script bookkeeping. It is recursive so
	/// that Lua bindings may re-enter the script system on the same thread.
	class ScriptSystem
	{
	public:
		/// @brief Constructs the script system.
		ScriptSystem();

		/// @brief Destroy the script system.
		~ScriptSystem();

		/// @brief Copy constructor deleting any attempt to create a 
		/// new scriptsystem using an existing scriptsystem
		/// @param ScriptSystem
		ScriptSystem(const ScriptSystem &) = delete;

		/// @brief Copy assignment operator deleting itself
		/// @param ScriptSystem
		ScriptSystem &operator=(const ScriptSystem &) = delete;

		[[nodiscard]] static ScriptSystem &Get()
		{
			static ScriptSystem scriptSystem;
			return scriptSystem;
		}

		void Initialize(Scene::SceneManager &p_sceneManager);

		void Shutdown();

		/// @brief Starts the components.
		/// This should be called once the scene starts with the script system.
		/// @param ScriptComponent to call its script instance
		void StartComponent(Droplet::Scene::Component *p_scriptComponent);

		/// @brief Starts the behaviour.
		/// This should be called once the scene starts with the script system.
		/// @param ScriptBehaviour to call its script instance
		void StartBehaviour(Droplet::Scene::Behaviour *p_scriptBehaviour);

		/// @brief Updates the component.
		/// This should be called once per frame to allow active scripts to perform
		/// their per-frame update logic.
		/// @param ScriptComponent to call its script instance
		/// @param p_deltaTime Time elapsed since the previous update, in seconds.
		void UpdateComponent(Droplet::Scene::Component *p_scriptComponent, float p_deltaTime);

		/// @brief Updates the behaviour.
		/// This should be called once per frame to allow active scripts to perform
		/// their per-frame update logic.
		/// @param ScriptBehaviour to call its script instance
		/// @param p_deltaTime Time elapsed since the previous update, in seconds.
		void UpdateBehaviour(Droplet::Scene::Behaviour *p_scriptBehaviour, float p_deltaTime);

		/// @brief Serializes a script component to a string representation.
		/// @param p_scriptComponent Component to serialize
		/// @return String representation of the serialized component
		[[nodiscard]] std::string SerializeComponent(Droplet::Scene::Component *p_scriptComponent);

		/// @brief Deserializes a script component from a string representation.
		/// @param p_scriptComponent Component to deserialize
		/// @param p_data String representation of the serialized component
		void DeserializeComponent(Droplet::Scene::Component *p_scriptComponent, const std::string &p_data);

		/// @brief Serializes a script behaviour to a string representation.
		/// @param p_scriptBehaviour Behaviour to serialize
		/// @return String representation of the serialized behaviour
		[[nodiscard]] std::string SerializeBehaviour(Droplet::Scene::Behaviour *p_scriptBehaviour);

		/// @brief Deserializes a script behaviour from a string representation.
		/// @param p_scriptBehaviour Behaviour to deserialize
		/// @param p_data String representation of the serialized behaviour
		void DeserializeBehaviour(Droplet::Scene::Behaviour *p_scriptBehaviour, const std::string &p_data);

		/// @brief Creates a script instance for a component.
		/// @param p_scriptComponent Component that will connect to the script instance.
		/// @param p_scriptFile Path to the Lua script file associated with the instance.
		void CreateComponentScript(Droplet::Scene::Component *p_scriptComponent, const std::string &p_scriptFile);

		/// @brief Creates a script instance for a behaviour
		/// @param p_scirptBehaviour Behaviour that will connect to the script instance.
		/// @param p_scriptFile Path to the Lua script file associated with the instance.
		void CreateBehaviourScript(Droplet::Scene::Behaviour *p_scriptBehaviour, const std::string &p_scriptFile);

		/// @brief Delete a script instance form its component 
		/// @param p_scriptComponent 
		/// @param p_scriptComponent Component that will connect to the script instance
		void DeleteComponentScript(Droplet::Scene::Component *p_scriptComponent);
		
		/// @brief Runs the script components onTrigger function 
		/// This should be called once per fixed frame to allow active scripts to perform
		/// their onTrigger update logic.
		/// @param ScriptComponent to call its script instance
		/// @param p_deltaTime Time elapsed since the previous update, in seconds.
		/// @param p_otherNode Other node that the script will affect
		void TriggerStayComponentScript(Droplet::Scene::Component *p_scriptComponent, float p_deltaTime, const std::shared_ptr<Droplet::Scene::Node> &p_otherNode);

		void TriggerEnterComponentScript(Droplet::Scene::Component *p_scriptComponent, float p_deltaTime, const std::shared_ptr<Droplet::Scene::Node> &p_otherNode);

		void TriggerExitComponentScript(Droplet::Scene::Component *p_scriptComponent, float p_deltaTime, const std::shared_ptr<Droplet::Scene::Node> &p_otherNode);

		/// @brief Runs the OnCollisionEnter function of a script component
		void CollisionEnterComponentScript(Droplet::Scene::Component *p_scriptComponent, float p_deltaTime, const std::shared_ptr<Droplet::Scene::Node> &p_otherNode, const Droplet::Physics::CollisionInfo &p_info);
		/// @brief Runs the OnCollisionStay function of a script component
		void CollisionStayComponentScript(Droplet::Scene::Component *p_scriptComponent, float p_deltaTime, const std::shared_ptr<Droplet::Scene::Node> &p_otherNode, const Droplet::Physics::CollisionInfo &p_info);
		/// @brief Runs the OnCollisionExit function of a script component
		void CollisionExitComponentScript(Droplet::Scene::Component *p_scriptComponent, float p_deltaTime, const std::shared_ptr<Droplet::Scene::Node> &p_otherNode, const Droplet::Physics::CollisionInfo &p_info);
		
		/// @brief Loads a Lua script from a file.
		/// @param p_scriptFile Path to the Lua script file.
		void LoadScript(const std::string &p_scriptFile);

		/// @brief Unloads a previously loaded Lua script.
		/// @param p_scriptFile Path to the Lua script file.
		void UnloadScript(const std::string &p_scriptFile);
		
		/// @brief Detach Script from Component
		/// @param p_scriptComponent to call its script instance
		void DetachComponentScript(Droplet::Scene::Component *p_scriptComponent);

		/// @brief Detach Script from Behaviour
		/// @param p_scriptBehaviour to call its scripts instance
		void DetachBehaviourScript(Droplet::Scene::Behaviour *p_scriptBehaviour);

		/// @brief Detaches components to a certain script
		/// @param p_scriptInstance This is the lua file you want to disconnect all instances to
		void DetachAllInstancesToScript(const std::string &p_scriptPath);
		
		/// @brief Set path for where the scripts is
		/// @param p_directoryPath
		void SetScriptPath(const std::string &p_directoryPath);

		/// @brief Get path for where the scripts is
		/// return String path for scripts		
		std::string GetScriptPath();

		/// @brief Gets the Lua environment of the script attached to a component.
		/// Reading and writing fields on the returned table reads and writes the
		/// script's variables.
		/// @param p_scriptComponent Script component whose environment is requested.
		/// @return Environment table, or an empty optional if no script is attached.
		[[nodiscard]] sol::optional<sol::table> GetComponentEnvironment(Droplet::Scene::Component *p_scriptComponent);

		/// @brief Calls a Lua function on a script component.
		/// The supplied arguments are forwarded to the Lua function. The result
		/// contains the status and return values of the protected Lua function call.
		/// @tparam Args Types of the arguments passed to the Lua function.
		/// @param p_scriptComponent Script component containing the function to call.
		/// @param p_functionName Name of the Lua function to call.
		/// @param p_args Arguments to forward to the Lua function.
		/// @return Result of the protected Lua function call.
		template<typename... Args>
		sol::protected_function_result Call(
			Droplet::Scene::Component *p_scriptComponent, const std::string &p_functionName, Args&&... p_args);

		/// @brief Calls a Lua function on a script component.
		/// The supplied arguments are forwarded to the Lua function. The result
		/// contains the status and return values of the protected Lua function call.
		/// @tparam Args Types of the arguments passed to the Lua function.
		/// @param p_scriptComponent Script component containing the function to call.
		/// @param p_functionName Name of the Lua function to call.
		/// @param p_args Arguments to forward to the Lua function.
		/// @return Result of the protected Lua function call.
		template<typename... Args>
		sol::protected_function_result Call(
			Droplet::Scene::Behaviour *p_scriptBehavior, const std::string& p_functionName, Args&&... p_args);
		
		void ReloadChangedScripts();

	private:
		/// @brief Guards the Lua state and all script manager bookkeeping.
		std::recursive_mutex m_mutex;

		/// @brief Handles the Lua state used by the scripting system.
		LuaStateHandler m_luaStateHandler;

		/// @brief Manages script instances and their interaction with Lua.
		ScriptManager m_scriptManager;

		bool m_isShutdown = false;
	};

	/// @brief Calls a Lua function through the ScriptManager. 
	/// @tparam Args Types of the arguments passed to the Lua function.
	/// @param p_scriptComponent Script component containing the function to call.
	/// @param p_functionName Name of the Lua function to call.
	/// @param p_args Arguments to forward to the Lua function.
	/// @return Result of the protected Lua function call.
	template<typename... Args>
	inline sol::protected_function_result ScriptSystem::Call(
		Droplet::Scene::Component *p_scriptComponent, const std::string &p_functionName, Args&&... p_args)
	{
		std::lock_guard<std::recursive_mutex> lock(m_mutex);
		return m_scriptManager.Call(p_scriptComponent, p_functionName, std::forward<Args>(p_args)...);
	}

	/// @brief Calls a Lua function through the ScriptManager.
	/// @tparam Args Types of the arguments passed to the Lua function.
	/// @param p_scriptComponent Script component containing the function to call.
	/// @param p_functionName Name of the Lua function to call.
	/// @param p_args Arguments to forward to the Lua function.
	/// @return Result of the protected Lua function call.
	template<typename... Args>
	inline sol::protected_function_result ScriptSystem::Call(
		Droplet::Scene::Behaviour *p_scriptBehaviour, const std::string& p_functionName, Args&&... p_args)
	{
		std::lock_guard<std::recursive_mutex> lock(m_mutex);
		return m_scriptManager.Call(p_scriptBehaviour, p_functionName, std::forward<Args>(p_args)...);
	}
}
