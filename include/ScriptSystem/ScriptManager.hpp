#pragma once

#include "ScriptInstance.hpp"
#include "Platform/GameInput.hpp"

#include <SceneSystem/Component.hpp>
#include <SceneSystem/Behaviour.hpp>
#include <vector>
#include <string>
#include <filesystem>

namespace Droplet::Script
{
	/// @brief Stores information about a loaded Lua script.
	/// LoadedScript contains the compiled Lua chunk together with information
	/// about the source file. The file timestamp is used to detect when the
	/// @brief script has been modified and needs to be reloaded.
	struct LoadedScript
	{
		/// @brief Path to the source Lua script.
		std::filesystem::path scriptPath;

		/// @brief Last recorded modification time of the source script.
		std::filesystem::file_time_type lastWriteTime;
	};

	/// @brief Manages Lua scripts and their relationships with script components.
	///
	/// ScriptManager is responsible for loading, unloading, reloading, and
	/// retrieving Lua scripts. It also manages the relationship between
	/// TestNode components and their ScriptInstance objects.
	///
	/// ScriptManager owns the created ScriptInstance objects and keeps track of
	/// which scripts are currently active. It uses the LuaStateHandler provided
	/// by the ScriptSystem to interact with the Lua state.
	class ScriptManager
	{
	public:
		/// @brief Constructs a ScriptManager
		/// The LuaStateHandler is provided by the ScriptSystem and is used by the
		/// manager when loading and executing Lua scripts
		/// @param p_luaState Lua state handler used by the script manager.
		ScriptManager(LuaStateHandler &p_luaState);

		/// @brief Destroys the ScriptManager.
		~ScriptManager();

		void Shutdown();
		
		/// @brief Starts components script instance.
		/// @param ScriptComponent to call its script instance
		void StartComponent(Droplet::Scene::Component *p_scriptComponent);

		/// @brief Starts behaviour script instance.
		/// @param ScriptBehaviour to call its script instance
		void StartBehaviour(Droplet::Scene::Behaviour *p_scriptBehaviour);

		/// @brief Updates component script instance
		/// This should be called once per frame to allow active scripts to perform
		/// their update logic.
		/// @param ScriptComponent to call its script instance
		/// @param p_deltaTime Time elapsed since the previous update, in seconds.
		void UpdateComponent(Droplet::Scene::Component *p_scriptComponent, float p_deltaTime);

		/// @brief Updates behaviour script instance.
		/// This should be called once per frame to allow active scripts to perform
		/// their update logic.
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


		/// @brief Calls a Lua function on a script attached to a component.
		/// The function is looked up through the relationship between the
		/// ScriptComponent and its ScriptInstance. The supplied arguments are forwarded
		/// to the Lua function.
		/// @tparam Args Types of the arguments passed to the Lua function.
		/// @param p_scriptComponent Component whose attached script should receive
		/// the function call.
		/// @param p_functionName Name of the Lua function to call.
		/// @param p_args Arguments to forward to the Lua function.
		/// @return Result of the protected Lua function call.
		template<typename... Args>
		sol::protected_function_result Call(
			Droplet::Scene::Component *p_scriptComponent,
			const std::string &p_functionName,
			Args&&... p_args);


		template<typename... Args>
		sol::protected_function_result Call(
			Droplet::Scene::Behaviour *p_scriptBehaviour,
			const std::string &p_functionName,
			Args&&... p_args);
		/// @brief Updates component script instance
		/// This should be called once per frame to allow active scripts to perform
		/// their update logic.
		/// @param ScriptComponent to call its script instance
		/// @param p_deltaTime Time elapsed since the previous update, in seconds.
		/// @param p_otherNode Other node that the script will affect
		void TriggerStayComponentScript(Droplet::Scene::Component *p_scriptComponent, float p_deltaTime, const std::shared_ptr<Droplet::Scene::Node> &p_otherNode);

		void TriggerEnterComponentScript(Droplet::Scene::Component *p_scriptComponent, float p_deltaTime, const std::shared_ptr<Droplet::Scene::Node> &p_otherNode);

		void TriggerExitComponentScript(Droplet::Scene::Component *p_scriptComponent, float p_deltaTime, const std::shared_ptr<Droplet::Scene::Node> &p_otherNode);

		void CollisionEnterComponentScript(Droplet::Scene::Component *p_scriptComponent, float p_deltaTime, const std::shared_ptr<Droplet::Scene::Node> &p_otherNode, const Droplet::Physics::CollisionInfo &p_info);
		void CollisionStayComponentScript(Droplet::Scene::Component *p_scriptComponent, float p_deltaTime, const std::shared_ptr<Droplet::Scene::Node> &p_otherNode, const Droplet::Physics::CollisionInfo &p_info);
		void CollisionExitComponentScript(Droplet::Scene::Component *p_scriptComponent, float p_deltaTime, const std::shared_ptr<Droplet::Scene::Node> &p_otherNode, const Droplet::Physics::CollisionInfo &p_info);
		
		/// @brief Creates a script instance and associates it with a component.
		/// The created ScriptInstance establishes the relationship between the
		/// specified component and the requested Lua script.
		/// @param p_scriptComponent Component that will own the script instance.
		/// @param p_scriptFile Path or name of the Lua script to associate with the component.
		void CreateComponentScript(Droplet::Scene::Component *p_scriptComponent, const std::string &p_scriptFile);

		/// @brief Creates a script instance and associates it with a behaviour.
		/// The created ScriptInstance establishes the relationship between the
		/// specified behaviour and the requested Lua script.
		/// @param p_scriptBehaviour Behaviour that will own the script instance.
		/// @param p_scriptFile Path or name of the Lua script to associate with the component.
		void CreateBehaviourScript(Droplet::Scene::Behaviour *p_scriptBehaviour, const std::string &p_scriptFile);

		/// @brief Detaches the script instance from a component.
		/// This removes the relationship between the specified component and its
		/// associated ScriptInstance.
		/// @param p_scriptComponent Component from which the script should be detached.
		void DetachComponentScript(Droplet::Scene::Component *p_scriptComponent);

		/// @brief Detaches the script instance from a behaviour.
		/// This removes the relationship between the specified component and its
		/// associated ScriptInstance.
		/// @param p_scriptBehaviour Behaviour from which the script should be detached.
		void DetachBehaviourScript(Droplet::Scene::Behaviour *p_scriptBehaviour);

		/// @brief Decouples every instance to a certain script file.
		/// Removes the specified scriptfile and its associated relationships.
		/// @param p_scriptInstance Script File to detach.
		void DetachAllInstancesToScript(const std::string &p_scritpfile);

		/// @brief Loads a Lua script into the scripting system
		/// If the script is already loaded, the existing loaded script is kept
		/// rather than loading it again
		/// @param p_scriptFile Path or name of the Lua script to load.
		/// @return True if the script was successfully loaded or was already
		/// loaded, otherwise false.
		void LoadScript(const std::string &p_scriptFile);

		/// @brief Unloads a previously loaded Lua script
		/// @param p_scriptFile Path or name of the Lua script to unload.
		/// @return True if the script was successfully unloaded, otherwise false.
		void UnloadScript(const std::string &p_scriptFile);

		/// @brief Checks whether a Lua script is currently loaded
		/// @param p_scriptFile Path or name of the Lua script to check.
		/// @return True if the script is loaded, otherwise false.
		[[nodiscard]] bool IsLoaded(const std::string &p_scriptFile);

		/// @brief Reloads a Lua script from its source file
		/// The existing loaded version is replaced with the current version of
		/// the script on disk
		/// @param p_scriptFile Path or name of the Lua script to reload.
		/// @return True if the script was successfully reloaded, otherwise false.
		void ReloadScript(const std::string &p_scriptFile);

		/// @brief Checks loaded scripts for changes to their source files
		/// Scripts whose source files have been modified since they were loaded
		/// can be reloaded by the script manager.
		void CheckForFileChanges();

		void DestoryComponentScript(Droplet::Scene::Component *p_scriptComponent);

		/// @brief Retrieves a loaded Lua script
		/// @param p_scriptFile Path or name of the loaded Lua script.
		/// @return LoadedScript that holds the scripts path and when it was last loaded.
		[[nodiscard]] LoadedScript *GetLoadedScriptInfo(const std::string &p_scriptFile);

		/// @brief Sets the directory Path
		/// @param p_directoryPath This is the path for your working directory to the scripts
		void SetScriptDirectory(const std::string &p_directoryPath);

		/// @brief Gets the directory Path
		/// @return String of the directory Path
		std::string GetScriptDirectory();

	private:
		/// @brief Finds the path to a Lua script
		/// Searches for a script using its file name and returns the path to the corresponding file
		/// @param p_scriptFile Name of the script file to find.
		/// @return Path to the script file.
		[[nodiscard]] std::filesystem::path FindScript(const std::string &p_scriptFile);

		/// @brief Destroys a script instance internally
		/// @param p_scriptInstance Script instance to destroy.
		void DestroyInstance(ScriptInstance *p_scriptInstance);

		/// @brief Checks whether a script file has been modified
		/// @param p_scriptFile Path to the Lua script file.
		/// @return True if the file has changed since it was last loaded,
		/// otherwise false.
		[[nodiscard]] bool HasScriptFileChanged(const std::string &p_scriptFile);

	private:
		/// @brief Get script instance corresponding to given components
		/// @param p_scriptComponent 
		/// @return ScriptInstance 
		ScriptInstance *GetComponentsScript(Droplet::Scene::Component *p_scriptComponent);

		/// @brief Get the Lua environment of the script attached to a component
		/// @param p_scriptComponent Component whose script environment is requested
		/// @return Environment table, or an empty optional if no script is attached
		sol::optional<sol::table> GetComponentEnvironment(Droplet::Scene::Component *p_scriptComponent);

		/// @brief Get script instance corresponding to given behaviours
		/// @param p_scriptComponent 
		/// @return ScriptInstance 
		ScriptInstance *GetBehaviourScript(Droplet::Scene::Behaviour *p_scriptBehaviour);

		/// @brief Reference to the Lua state used by the script manager
		/// The LuaStateHandler is owned by the ScriptSystem.
		LuaStateHandler &m_StateHandler;

		/// @brief Owns all script instances created by the manager.
		std::vector<std::unique_ptr<ScriptInstance>> m_scriptInstances;

		/// @brief Maps script components to their associated script instances
		std::unordered_map<Droplet::Scene::Component *, ScriptInstance *> m_componentScripts;

		/// @brief Maps script behaviour to their associated script instances
		std::unordered_map<Droplet::Scene::Behaviour *, ScriptInstance *> m_behaviourScripts;

		/// @brief Stores all Lua scripts that have been loaded
		/// The script path and modification time are stored together with the
		/// compiled Lua chunk to support script lookup and hot reloading.
		std::unordered_map<std::string, LoadedScript> m_loadedScripts;

		/// @brief Stores all currently active script instances
		/// Only active scripts are processed during the update loop.
		//std::vector<ScriptInstance *> m_activeScripts;

		/// @brief Is the path from the working directory to the map that 
		/// contains all the lua script files
		std::filesystem::path m_scriptDirectoryPath;

		bool m_isShutdown = false;

	};

	/// @brief Calls a Lua function on the script attached to a component
	/// The component is used to find its associated ScriptInstance. If the
	/// component is null or does not have an attached script, an empty result
	/// is returned
	/// @tparam Args Types of the arguments passed to the Lua function.
	/// @param p_scriptComponent Component whose script should receive the call.
	/// @param p_functionName Name of the Lua function to call.
	/// @param p_args Arguments to forward to the Lua function.
	/// @return Result of the protected Lua function call.
	template <typename... Args>
	inline sol::protected_function_result ScriptManager::Call(
		Droplet::Scene::Component *p_scriptComponent,
		const std::string &p_functionName,
		Args&&... p_args)
	{
		ScriptInstance *instance = GetComponentsScript(p_scriptComponent);

		if (instance == nullptr)
		{
			return sol::protected_function_result(m_StateHandler.GetState(), 0, 0, 0, sol::call_status::runtime);
		}

		return instance->Call(p_functionName, std::forward<Args>(p_args)...);
	}

	/// @brief Calls a Lua function on the script attached to the game
	/// The behaviour is used to find its associated ScriptInstance. If the
	/// behaviour is null or does not have an attached script, an empty result
	/// is returned
	/// @tparam Args Types of the arguments passed to the Lua function.
	/// @param p_scriptBehaviour Behaviour whose script should receive the call.
	/// @param p_functionName Name of the Lua function to call.
	/// @param p_args Arguments to forward to the Lua function.
	/// @return Result of the protected Lua function call.
	template <typename... Args>
	inline sol::protected_function_result ScriptManager::Call(
		Droplet::Scene::Behaviour *p_scriptBehaviour,
		const std::string &p_functionName,
		Args&&... p_args)
	{
		ScriptInstance *instance = GetBehaviourScript(p_scriptBehaviour);

		if (instance == nullptr)
		{
			return sol::protected_function_result(m_StateHandler.GetState(), 0, 0, 0, sol::call_status::runtime);
		}

		return instance->Call(p_functionName, std::forward<Args>(p_args)...);
	}
}
