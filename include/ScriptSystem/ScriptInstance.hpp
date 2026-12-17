#pragma once

#include "LuaStateHandler.hpp"
#include "Platform/GameInput.hpp"

#include <SceneSystem/Node.hpp>
#include <SceneSystem/Physics/Physics.hpp>
#include <string>
#include <Debug/Logger.hpp>

namespace Droplet::Script
{
	/// @brief Represents an instance of a Lua script and its execution environment.
	/// A ScriptInstance associates a Lua script with a ScriptComponent and provides an
	/// isolated Lua environment in which the script is executed. It provides
	/// functions for calling arbitrary Lua functions as well as the standard
	/// OnStart and OnUpdate lifecycle functions.
	class ScriptInstance
	{
	public:
		/// @brief Creates a script instance and initializes its Lua environment.
		/// The provided Lua script is loaded into the instance's environment and
		/// the associated ScriptComponent and script path are stored for later use.
		/// @param p_owner Node that ScriptInstance sit upon.
		/// @param p_gameInput GameInput that we get from staic class
		/// @param p_stateHandler Lua state handler used by the script instance.
		/// @param p_script Loaded Lua script used to populate the script environment.
		/// @param p_scriptPath Path to the Lua script.
		ScriptInstance(
			Droplet::Scene::Node *p_owner,
			Droplet::GameInput &p_gameInput,
			LuaStateHandler &p_stateHandler,
			sol::load_result &p_script,
			const std::string &p_scriptPath);

		/// @brief Destroys the script instance.
		~ScriptInstance();

		/// @brief Calls an arbitrary Lua function in the script's environment.
		/// The function is looked up by name in the script's Lua environment.
		/// Arguments provided to this function are forwarded to the Lua function.
		/// @tparam Args Types of the arguments passed to the Lua function.
		/// @param functionName Name of the Lua function to call.
		/// @param args Arguments to forward to the Lua function.
		/// @return Result of the protected Lua function call.
		template<typename... Args>
		sol::protected_function_result Call(const std::string &functionName, Args&&... args);

		/// @brief Calls the script's OnStart lifecycle function.
		/// The OnStart function is intended to be called when the script instance
		/// begins execution.
		void OnStart();

		/// @brief Calls the script's OnUpdate lifecycle function.
		/// The OnUpdate function is intended to be called once per frame while
		/// the script is active.
		/// @param deltatime Time elapsed since the previous update, in seconds.
		void OnUpdate(float deltatime);

		/// @brief Calls the script's OnDestroy lifecycle function.
		/// The OnDestroy function is intended to be called when the script instance
		/// is about to be destroyed.
		void OnDestroy();
		
		/// @brief Calls the script's OnTrigger function
		/// The OnTrigger fumction is intented to be called when a triggercomponent detects 
		/// nodes inside its bounds.
		/// @param p_deltaTime Time elapsed since previous update, in seconds.
		/// @param p_otherNode Other node that the script will affect
		void OnTriggerStay(float p_deltaTime, const std::shared_ptr<Droplet::Scene::Node> &p_otherNode);
		/// @copydoc OnTriggerStay()
		void OnTriggerEnter(float p_deltaTime, const std::shared_ptr<Droplet::Scene::Node> &p_otherNode);
		/// @copydoc OnTriggerStay()
		void OnTriggerExit(float p_deltaTime, const std::shared_ptr<Droplet::Scene::Node> &p_otherNode);
		
		/// @brief Calls the script's OnCollisionEnter function when a physics body starts colliding with another body
		/// @param p_deltaTime The fixed delta time
		/// @param p_otherNode The Node owning the other body
		/// @param p_info Collision information, passed to Lua as a table with normal, penetrationDepth and contactPoints
		void OnCollisionEnter(float p_deltaTime, const std::shared_ptr<Droplet::Scene::Node> &p_otherNode, const Droplet::Physics::CollisionInfo &p_info);
		/// @copydoc OnCollisionEnter()
		void OnCollisionStay(float p_deltaTime, const std::shared_ptr<Droplet::Scene::Node> &p_otherNode, const Droplet::Physics::CollisionInfo &p_info);
		/// @copydoc OnCollisionEnter()
		void OnCollisionExit(float p_deltaTime, const std::shared_ptr<Droplet::Scene::Node> &p_otherNode, const Droplet::Physics::CollisionInfo &p_info);

		/// @brief Serializes the script instance's state to a string.
		/// @return Serialized string representation of the script instance's state.
		std::string OnSerialize();

		/// @brief Deserializes the script instance's state from a string.
		/// @param p_data Serialized string representation of the script instance's state.
		void OnDeserialize(const std::string &p_data);

		/// @brief Reloads the script instance with a new Lua script.
		/// The script environment is updated using the provided loaded script.
		/// @param p_script Loaded Lua script used to reload the instance.
		/// @return True if the script was successfully reloaded, otherwise false.
		bool Reload(sol::load_result &p_script);

		/// @brief Reloads the script instance with a new Lua script.
		void RenderInternalUI();

		/// @brief Gets the path of the Lua script associated with this instance.
		/// @return The path to the associated Lua script.
		[[nodiscard]] std::string GetScriptPath();

		/// @brief Gets the Lua environment that holds the script's variables and functions.
		/// @return Reference to the environment of this script instance.
		[[nodiscard]] sol::environment &GetEnvironment();

	private:
		/// @brief ScriptComponent associated with this script instance.
		Droplet::Scene::Node *m_owner = nullptr;

		/// @brief Reference to the Lua state used by the script instance.
		LuaStateHandler &m_stateHandler;

		/// @brief Lua environment in which this script instance is executed.
		/// Each ScriptInstance has its own environment, allowing multiple script
		/// instances to maintain separate Lua state and variables.
		sol::environment m_environment;

		/// @brief Path to the Lua script associated with this instance.
		std::string m_scriptPath;

		/// @brief Lua function used for the script's start lifecycle event.
		sol::protected_function m_onStart;

		/// @brief Lua function used for the script's update lifecycle event.
		sol::protected_function m_onUpdate;

		sol::protected_function m_onDestroy;
		
		sol::protected_function m_onTriggerStay;

		sol::protected_function m_onTriggerEnter;

		sol::protected_function m_onTriggerExit;

		sol::protected_function m_onCollisionEnter;

		sol::protected_function m_onCollisionStay;

		sol::protected_function m_onCollisionExit;

		/// @brief Builds the Lua table passed to collision callbacks from the collision information
		sol::table CreateCollisionInfoTable(const Droplet::Physics::CollisionInfo &p_info);
	};

	/// @brief Calls a Lua function in the script instance's environment.
	/// The function is looked up by name in the Lua environment. If the function
	/// does not exist or is not callable, an empty result is returned.
	/// @tparam Args Types of the arguments passed to the Lua function.
	/// @param functionName Name of the Lua function to call.
	/// @param args Arguments to forward to the Lua function.
	/// @return Result of the protected Lua function call.
	template<typename ...Args>
	inline sol::protected_function_result ScriptInstance::Call(
		const std::string &p_functionName,
		Args&& ...args)
	{
		sol::protected_function function = m_environment[p_functionName];

		if (!function.valid())
		{
			//Function does not exist or is not callable
			Log(Debug::LogType::Error, "Lua function '" + p_functionName + "' is not valid or callable.");
		}

		sol::protected_function_result result = function(std::forward<Args>(args)...);

		// Check for errors in the function call
		if (!result.valid())
		{
			sol::error err = result;
			Log(Debug::LogType::Error, "Runtime Error in Lua Function '" + p_functionName + "': " + err.what() + "\n");
		}

		return result;
	}
}
