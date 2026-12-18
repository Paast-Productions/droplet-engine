#pragma once

#include <json/json.hpp>

#include <filesystem>
#include <string>
#include <vector>

#include <SceneSystem/Scene.hpp>
#include <SceneSystem/Node.hpp>
#include <SceneSystem/Components/ScriptComponent.hpp>
#include <SceneSystem/Components/MeshComponent.hpp>

#include "Debug/Logger.hpp"

namespace Droplet::Scene
{

	class SerializationContext;

	/// @brief Serializes a scene
	///
	/// Scene Serializer is supposed to take in a scene and serialize it into a single json
	/// The serializer doesn't save it to a json that is the managers job
	/// Scene serializer also deserializes a scene, takes in a json and creates all the nodes and their info
	/// 
	class SceneSerializer
	{
	public:
		SceneSerializer() = default;

		/// @brief Serializes the scene and all of it's nodes
		/// @param p_scene The scene you want to serialize
		/// @return Returns a json for the IO manager to later write to a json file
		nlohmann::json SerializeScene(const std::shared_ptr<Droplet::Scene::Scene> p_scene);


		/// @brief Deserializes a scene, It creates all the components and their contents of the saved scene
		/// @param p_json The saved scene saved as a json
		/// @param p_sceneManager The scenemanager that is supposed to load the scene
		void DeserializeScene(const nlohmann::json& p_json,std::shared_ptr<Scene> p_scene);


		std::shared_ptr<Node> DeserializeLonsesomeNode(const nlohmann::json &p_json, Droplet::Scene::Scene &p_scene, std::optional<glm::vec3> p_overridePosition = std::nullopt);


		/// @brief Serializes a node
		///
		/// A prefab instance is stored as its prefab path, its scene-specific root fields and an
		/// "overrides" JSON Patch describing how it differs from the prefab file.
		/// @param p_node The node you want to serialize
		/// @param p_undoPrefab Whether to undo the prefab path
		/// @param p_undoPrefabRecursively Whether to undo the prefab path recursively for all children
		/// @param p_worldSpace Whether the transform is in world space
		/// @return Returns a json to be stored in the scene json
		nlohmann::json SerializeNode(const Droplet::Scene::Node& p_node, bool p_undoPrefab = false, bool p_undoPrefabRecursively = false, bool p_worldSpace = false);

		/// @brief Deserializes a node, Creating it, its transform, and its children
		/// @param p_json the saved node saved as a json
		/// @param p_parentNode The parentnode that is the owner of this node
		/// @param p_scene The scene the node belongs to
		/// @return The created node
		std::shared_ptr<Droplet::Scene::Node> DeserializeNode(const nlohmann::json& p_json, std::shared_ptr<Droplet::Scene::Node> p_parentNode, std::shared_ptr<Droplet::Scene::Scene> p_scene, SerializationContext &p_context);

		/// @brief Normalizes a prefab reference to a path relative to GameData/Prefabs
		/// @param p_filepath A prefab path, optionally prefixed with GameData/Prefabs/ or Prefabs/
		/// @return The relative prefab path
		static std::string NormalizePrefabPath(const std::string &p_filepath);

		/// @brief Reads a prefab file, preferring the exact path and falling back to a recursive filename search
		/// @param p_relativePath A path normalized with NormalizePrefabPath
		/// @return The prefab json, or a null json if the prefab could not be found
		static nlohmann::json ReadPrefabJson(const std::string &p_relativePath);

		/// @brief Builds the json of a prefab instance: the prefab file with the overrides applied
		///
		/// Children are returned with "id" set to their prefab file ID and "sourceId" marking them as prefab-derived.
		/// @param p_relativePath A path normalized with NormalizePrefabPath
		/// @param p_overrides The stored overrides, an empty array for the unmodified prefab
		/// @return The instance json, ready for DeserializeNode
		static nlohmann::json ReadPrefabInstanceJson(const std::string &p_relativePath, const nlohmann::json &p_overrides);

		/// @brief Serializes a node as the prefab file it is saved to, keeping the file IDs of prefab-derived children
		/// @param p_node The node to save as a prefab
		/// @return The prefab json
		nlohmann::json SerializePrefabFile(const Droplet::Scene::Node& p_node);

		/// @brief Gives every node below p_root that a prefab file of p_root stores the ID it gets in that file, as its prefab source ID
		///
		/// Called before p_root becomes an instance of a new prefab file, so its children are matched to the file
		/// and references between them are saved as file IDs. Unique source IDs are kept, the others get a free ID.
		/// @param p_root The node that is saved as a prefab
		/// @return The nodes whose source ID changed, with their previous source ID
		static std::vector<std::pair<Droplet::Scene::Node *, std::uint64_t>> AssignPrefabSourceIDs(Droplet::Scene::Node& p_root);

		/// @brief Clears the prefab source IDs of the nodes below p_instance that its prefab file stores, before it is unpacked
		///
		/// Their IDs belong to that prefab file. After unpacking, an enclosing prefab instance would take them for its own file IDs.
		/// The contents of nested prefab instances keep theirs, since they still belong to those instances.
		/// @param p_instance The prefab instance that is unpacked
		static void UnlinkPrefabSourceIDs(Droplet::Scene::Node& p_instance);

		/// @brief One override of a prefab instance
		struct PrefabOverride
		{
			/// @brief JSON Patch operation against the prefab file, with children keyed by file ID
			nlohmann::json operation;
			/// @brief Names of the nodes on the path to the overridden value, joined by " / "
			std::string target;
			/// @brief The overridden field, e.g. "transform.position.y" or "MeshComponent.speed"
			std::string field;
			/// @brief The old and new value, or what was added or removed
			std::string change;
			/// @brief True if the override was reverted in the scene file and applies in memory until the scene is reloaded
			bool isPendingRevert = false;
		};

		/// @brief Lists the differences between a prefab instance and its prefab file
		/// @param p_node A prefab instance
		/// @return One entry per override, empty if the instance matches its prefab
		std::vector<PrefabOverride> GetPrefabOverrides(const Droplet::Scene::Node& p_node);

		/// @brief Writes overrides of a prefab instance into its prefab file, so every instance receives them
		/// @param p_instance The prefab instance the overrides come from. Its new children are linked to their file IDs
		/// @param p_operations JSON Patch operations as returned in PrefabOverride::operation
		/// @throws std::runtime_error if an operation does not apply to the prefab file, in which case nothing is written
		void CommitPrefabOverrides(Droplet::Scene::Node& p_instance, const nlohmann::json& p_operations);

		/// @brief Writes the current overrides of a prefab instance into its entry in a scene file, leaving the rest of the file untouched
		/// @param p_instance A prefab instance. Instances the scene file does not know yet are skipped, since the next scene save writes them
		/// @param p_scenePath The scene file
		/// @throws std::runtime_error if the scene file cannot be read or does not contain the instance
		void UpdateSceneFileOverrides(const Droplet::Scene::Node& p_instance, const std::string& p_scenePath);

		/// @brief Reverts overrides of a prefab instance in the scene file. They stay applied in memory until the scene is reloaded
		/// @param p_instance The prefab instance
		/// @param p_operations The overrides to revert, as returned in PrefabOverride::operation
		/// @param p_scenePath The scene file
		void RevertPrefabOverrides(Droplet::Scene::Node& p_instance, const nlohmann::json& p_operations, const std::string& p_scenePath);

	private:
		/// @brief Computes the overrides that turn the prefab file of a prefab instance into the instance's current state
		///
		/// Children are matched by their prefab file ID, so reordering, adding or removing children
		/// does not shift the overrides of the others. The order of children is stored in "$order".
		/// @param p_node A node whose prefab path is set
		/// @return The JSON Patch operations, empty if the instance matches its prefab
		nlohmann::json SerializePrefabOverrides(const Droplet::Scene::Node& p_node);

		/// @brief Applies stored prefab overrides to the prefab json. Operations that no longer apply are skipped
		/// @param p_prefabJson The prefab json
		/// @param p_overrides The stored JSON Patch operations
		/// @return The prefab json with the overrides applied
		static nlohmann::json ApplyPrefabOverrides(nlohmann::json p_prefabJson, const nlohmann::json &p_overrides);

		/// @brief Finds the file of a prefab
		/// @param p_relativePath A path normalized with NormalizePrefabPath
		/// @return The exact file if it exists, otherwise the first file with the same name, or an empty path
		static std::filesystem::path ResolvePrefabFile(const std::string &p_relativePath);

		/// @brief Desereliazes Components,
		/// It needs to check the components type to be able to either deserialize them here or call their own deserializations
		/// @param p_json The component saved as a json
		/// @param p_node the node this component is attached to
		void DeserializeComponent(const nlohmann::json &p_json, std::shared_ptr<Droplet::Scene::Node> p_node, std::uint64_t p_serializedNodeID, SerializationContext& p_context);

		/// @brief Serializes a transform, saves it as position rotation and scale
		/// @param p_transform The transform that is being serialized
		/// @param p_worldSpace Whether the transform is in world space
		/// @return Returns a json to be stored in the corresponding owning node
		nlohmann::json SerializeTransform(const Droplet::Scene::Transform& p_transform, bool p_worldSpace);

		/// @brief Deserializes a transform, setting its values
		/// @param p_json The transform saved as a json
		/// @param p_transform the transform that has it's values changed
		/// @param p_isWorldSpace Whether the transform is in world space
		void DeserializeTransform(const nlohmann::json& p_json, Droplet::Scene::Transform& p_transform, bool p_isWorldSpace);
	};
};
