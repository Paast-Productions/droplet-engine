#include "SceneSerializer.hpp"
#include "ComponentFactory.hpp"
#include "SceneSystem/Serialization/SerializationContext.hpp"
#include "Core/IoManager.hpp"

#include <tracy/public/tracy/Tracy.hpp>

#include <algorithm>
#include <filesystem>
#include <set>
#include <string_view>
#include <vector>

using namespace Droplet::Scene;
using namespace Droplet;

nlohmann::json SceneSerializer::SerializeScene( const std::shared_ptr<Scene> p_scene)
{
    ZoneScoped;
	ZoneText(p_scene->GetName().c_str(), p_scene->GetName().size());

    nlohmann::json json;

    json["version"] = 1; // Should we even have version?, shouldn't be implemented like this tho
    json["name"] = p_scene->GetName();
    json["octreeExt"] = p_scene->GetOctree().GetExtentLength();
    json["octreeMaxNodes"] = p_scene->GetOctree().GetMaxNodes();
    json["octreeMaxDepth"] = p_scene->GetOctree().GetMaxDepth();
    
    std::shared_ptr<Physics> physics = p_scene->GetPhysics().lock();
    if (physics != nullptr)
    {
        JPH::Vec3 gravityVec = physics->GetPhysicsSystem()->GetGravity();
        json["gravity"][0] = gravityVec.GetX();
        json["gravity"][1] = gravityVec.GetY();
        json["gravity"][2] = gravityVec.GetZ();
    }
    
    json["roots"] = nlohmann::json::array();

    for (const auto& root : p_scene->GetRoots())
    {
        json["roots"].push_back(SerializeNode(*root));
    }
    
    return json;
}

void SceneSerializer::DeserializeScene(const nlohmann::json &p_json,std::shared_ptr<Scene> p_scene)
{
    ZoneScoped;
	ZoneText(p_json["name"].get<std::string>().c_str(), p_json["name"].get<std::string>().size());

    SerializationContext context;
    if (!p_scene)
    {
        std::cerr << "Failed to load Game scene\n";
        throw std::runtime_error("Cannot load Scene '" + p_json["name"]);
    }
    
    if (p_json.contains("name"))
    {
        p_scene->SetName(p_json["name"]);
    }
    if (p_json.contains("octreeExt"))
    {
        p_scene->InitializeOctree(p_json["octreeExt"]);
    }
    if (p_json.contains("octreeMaxNodes"))
    {
        Octree &octree = p_scene->GetOctree();
        octree.SetMaxNodes(p_json["octreeMaxNodes"]);
    }
    if (p_json.contains("octreeMaxDepth"))
    {
        Octree &octree = p_scene->GetOctree();
        octree.SetMaxDepth(p_json["octreeMaxDepth"]);
    }
    if (p_json.contains("gravity"))
    {
        p_scene->InitializePhysics();
        JPH::Vec3 gravityVec = JPH::Vec3(0.0f, 0.0f, 0.0f);
        gravityVec.SetX(p_json["gravity"][0]);
        gravityVec.SetY(p_json["gravity"][1]);
        gravityVec.SetZ(p_json["gravity"][2]);
        p_scene->GetPhysics().lock()->GetPhysicsSystem()->SetGravity(gravityVec);
    }

    for (const auto &rootJson : p_json["roots"])
    {
		DeserializeNode(rootJson, nullptr, p_scene, context);
    }
    context.ResolveAllReferences();
}

std::shared_ptr<Node> Droplet::Scene::SceneSerializer::DeserializeLonsesomeNode(const nlohmann::json &p_json, Droplet::Scene::Scene& p_scene, std::optional<glm::vec3> p_overridePosition)
{
    if (!p_json.contains("name"))
    {
        throw std::runtime_error("Node is missing required field 'name");
    }

    if (!p_json.contains("components"))
    {
        throw std::runtime_error("Node is missing required field 'components'");
    }

    if (!p_json.contains("transform"))
    {
        throw std::runtime_error("Node is missing required field 'transform'");
    }

    if (!p_json.contains("children"))
    {
        throw std::runtime_error("Node is missing required field 'name'");
    }

    if (!p_json.contains("id"))
    {
        throw std::runtime_error("Node is missing required field 'id'");
    }

    auto node = p_scene.AddNode(p_json["name"]);

	bool isWorldSpace = p_json.value("worldSpace", false);

    if (p_json.contains("drawLayer"))
    {
        uint16_t drawLayerValue = p_json["drawLayer"];
        node->SetDrawLayer(static_cast<Common::DrawLayer>(drawLayerValue));
    }

    if (p_json.contains("collisionLayerMask"))
    {
        uint16_t collisionLayerMaskValue = p_json["collisionLayerMask"];
        node->SetCollisionLayerMask(static_cast<CollisionLayer>(collisionLayerMaskValue));
    }

    if (p_json.contains("active"))
    {
        node->SetActiveSelf(p_json["active"]);
    }
    
    DeserializeTransform(p_json["transform"], node->GetTransform(), isWorldSpace);
    if (p_overridePosition.has_value())
    {
        node->GetTransform().SetPosition(*p_overridePosition);
    }

    std::shared_ptr<Droplet::Scene::Scene> scenePtr = p_scene.shared_from_this();

    SerializationContext context;

    for (const auto componentJson : p_json["components"])
    {
        DeserializeComponent(componentJson, node, p_json["id"], context);
    }
    for (const auto childJson : p_json["children"])
    {
        DeserializeNode(childJson, node, scenePtr, context);
    }

    context.ResolveAllReferences();

    return node;
}


nlohmann::json SceneSerializer::SerializeNode(const Node &p_node, bool p_undoPrefab, bool p_undoPrefabRecursively, bool p_worldSpace)
{
    nlohmann::json json;

    json["name"] = p_node.GetName();
    json["id"] = p_node.GetID();
    json["active"] = p_node.IsActiveSelf();
    json["drawLayer"] = static_cast<uint16_t>(p_node.GetDrawLayer());
    json["collisionLayerMask"] = static_cast<uint16_t>(p_node.GetCollisionLayerMask());
    json["transform"] = SerializeTransform(p_node.GetTransform(), p_worldSpace);
	json["worldSpace"] = p_worldSpace;

    if (p_node.IsPrefab() && !p_undoPrefab)
    {
		json["prefab"] = p_node.GetPrefabPath();

        nlohmann::json overrides = SerializePrefabOverrides(p_node);
        if (!overrides.empty())
        {
            json["overrides"] = std::move(overrides);
        }
	}
    else
    {
        json["components"] = nlohmann::json::array();

        for (const auto &component : p_node.GetAllComponents())
        {
            json["components"].push_back(component->Serialize());
        }

        json["children"] = nlohmann::json::array();

        for (const auto &child : p_node.GetChildren())
        {
            json["children"].push_back(SerializeNode(*child, p_undoPrefabRecursively, p_undoPrefabRecursively));
        }
    }

    return json;
}

std::shared_ptr<Node> SceneSerializer::DeserializeNode(const nlohmann::json& p_json, std::shared_ptr<Droplet::Scene::Node> p_parentNode, std::shared_ptr<Droplet::Scene::Scene> p_scene, SerializationContext& p_context)
{
    if (!p_json.contains("name"))
    {
        throw std::runtime_error("Node is missing required field 'name'");
    }

    if (!p_json.contains("transform"))
    {
        throw std::runtime_error("Node is missing required field 'transform'");
    }

	std::shared_ptr<Node> node = nullptr;

	if (p_json.contains("prefab"))
	{
		const std::string relativePath = NormalizePrefabPath(p_json["prefab"].get<std::string>());
		nlohmann::json instanceJson = ReadPrefabInstanceJson(relativePath, p_json.value("overrides", nlohmann::json::array()));
		if (!instanceJson.is_object())
		{
			throw std::runtime_error("Prefab '" + relativePath + "' could not be loaded");
		}

		// The instance's identity and placement belong to the scene, not the prefab file
		instanceJson.erase("prefab");
		instanceJson.erase("worldSpace");
		instanceJson["name"] = p_json["name"];
		instanceJson["transform"] = p_json["transform"];
		if (p_json.contains("id"))
		{
			instanceJson["id"] = p_json["id"];
		}
		if (p_json.contains("active"))
		{
			instanceJson["active"] = p_json["active"];
		}

		// Prefab-internal IDs come from the prefab file and are shared by every instance, so they get their own context
		SerializationContext instanceContext;
		node = DeserializeNode(instanceJson, p_parentNode, p_scene, instanceContext);
		instanceContext.ResolveAllReferences();

		node->SetPrefabPath(relativePath);
		if (p_json.contains("sourceId"))
		{
			node->SetPrefabSourceID(p_json["sourceId"].get<std::uint64_t>());
		}

		if (p_json.contains("id"))
		{
			p_context.RegisterNode(p_json["id"], node);
		}

		return node;
	}

    node = p_scene->AddNode(p_json["name"]);
    if (p_json.contains("sourceId"))
    {
        node->SetPrefabSourceID(p_json["sourceId"].get<std::uint64_t>());
    }
    if (p_parentNode)
    {
        p_parentNode->AddChild(node);
    }

    if (p_json.contains("id"))
    {
        p_context.RegisterNode(p_json["id"], node);
    }

    if (p_json.contains("drawLayer"))
    {
        uint16_t drawLayerValue = p_json["drawLayer"];
        node->SetDrawLayer(static_cast<Common::DrawLayer>(drawLayerValue));
    }

    if (p_json.contains("collisionLayerMask"))
    {
        uint16_t collisionLayerMaskValue = p_json["collisionLayerMask"];
        node->SetCollisionLayerMask(static_cast<CollisionLayer>(collisionLayerMaskValue));
    }

    DeserializeTransform(p_json["transform"], node->GetTransform(), false);

    if (p_json.contains("children"))
    {
        for (const auto &childJson : p_json["children"])
        {
            DeserializeNode(childJson, node, p_scene, p_context);
        }
    }

    if (p_json.contains("components"))
    {
        for (const auto &componentJson : p_json["components"])
        {
            DeserializeComponent(componentJson, node, p_json.value("id", std::uint64_t{0}), p_context);
        }
    }

    if (p_json.contains("active"))
    {
        node->SetActiveSelf(p_json["active"]);
    }

    return node;
}

void Droplet::Scene::SceneSerializer::DeserializeComponent(const nlohmann::json &p_json, std::shared_ptr<Droplet::Scene::Node> p_node, std::uint64_t p_serializedNodeID,SerializationContext& p_context)
{
    if (!p_json.contains("type"))
    {
        throw std::runtime_error("Component is missing required field 'type'");
    }
    if (!p_json.contains("id"))
    {
        throw std::runtime_error("Component is missing required field 'id'");
    }
    if (!p_json.contains("data"))
    {
        throw std::runtime_error("Component is missing required field 'data'");
    }
    std::string type = p_json["type"];
    auto component = ComponentFactory::CreateComponent(type);
    std::shared_ptr<Component> sharedComponent(std::move(component));
    p_node->AttachComponent(sharedComponent, p_json["id"]);
    sharedComponent->Deserialize(p_json);

    std::uint64_t ID = p_json["id"];
    if (p_serializedNodeID != 0)
    {
        p_context.RegisterComponent(p_serializedNodeID, ID, sharedComponent);
    }
}

nlohmann::json SceneSerializer::SerializeTransform( const Transform &p_transform, bool p_worldSpace)
{
    nlohmann::json json;

	Transform::Space space = p_worldSpace ? Transform::Space::World : Transform::Space::Local;

	glm::vec3 position = p_transform.GetPosition(space);
	glm::quat rotation = p_transform.GetRotation(space);
	glm::vec3 scale = p_transform.GetScale();
    
    json["position"] = { position.x, position.y, position.z };

    json["rotation"] = { rotation.w , rotation.x, rotation.y, rotation.z };

    json["scale"] = { scale.x, scale.y, scale.z };

    return json;
}

void SceneSerializer::DeserializeTransform(const nlohmann::json& p_json, Transform& p_transform, bool p_isWorldSpace)
{
    if (!p_json.contains("scale"))
    {
        throw std::runtime_error("transform is missing required field 'scale'");
    }

    if (!p_json.contains("rotation"))
    {
        throw std::runtime_error("transform is missing required field 'rotation'");
    }

    if (!p_json.contains("position"))
    {
        throw std::runtime_error("transform is missing required field 'position'");
    }

    glm::vec3 position = glm::vec3(p_json["position"][0], p_json["position"][1], p_json["position"][2]);

    //TODO: (SCENE) make sure glm reads w x y z or x y z w
    glm::quat rotation = glm::quat(p_json["rotation"][0], p_json["rotation"][1], p_json["rotation"][2], p_json["rotation"][3]);

    glm::vec3 scale = glm::vec3(p_json["scale"][0], p_json["scale"][1], p_json["scale"][2]);

	Transform::Space space = p_isWorldSpace ? Transform::Space::World : Transform::Space::Local;

    p_transform.SetPosition(position, space);
    p_transform.SetRotation(rotation, space);
    p_transform.SetScale(scale);
}

std::string SceneSerializer::NormalizePrefabPath(const std::string &p_filepath)
{
    std::string relativePath = p_filepath;
    std::replace(relativePath.begin(), relativePath.end(), '\\', '/');

    const std::size_t gameDataPrefixPosition = relativePath.find("GameData/Prefabs/");
    if (gameDataPrefixPosition != std::string::npos)
    {
        relativePath.erase(0, gameDataPrefixPosition + std::string_view("GameData/Prefabs/").size());
    }
    else if (relativePath.starts_with("Prefabs/"))
    {
        relativePath.erase(0, std::string_view("Prefabs/").size());
    }

    return relativePath;
}

nlohmann::json SceneSerializer::ReadPrefabJson(const std::string &p_relativePath)
{
    const std::filesystem::path prefabRoot(ROOT_PATH "/GameData/Prefabs");
    const std::filesystem::path exactPath = prefabRoot / p_relativePath;
    if (std::filesystem::is_regular_file(exactPath))
    {
        return Droplet::Core::JsonIO::Read(exactPath.string());
    }

    return Droplet::Core::JsonIO::ReadRecursive(prefabRoot, p_relativePath);
}

namespace
{
    // Key of the child order list inside a keyed "children" object. Child keys are never equal to it.
    constexpr const char *s_orderKey = "$order";
    constexpr const char *s_newKeyPrefix = "new:";
    constexpr const char *s_fileKeyPrefix = "file:";

    /// Stores the prefab file ID of each prefab-derived node in a serialized tree.
    /// The json children are in the same order as the node children, so they are walked in parallel.
    void AnnotateSourceIds(nlohmann::json &p_json, const Node &p_node)
    {
        if (!p_json.is_object() || !p_json.contains("children") || !p_json["children"].is_array())
        {
            return;
        }

        auto &childrenJson = p_json["children"];
        const auto &children = p_node.GetChildren();
        for (std::size_t i = 0; i < childrenJson.size() && i < children.size(); ++i)
        {
            if (children[i]->GetPrefabSourceID() != 0)
            {
                childrenJson[i]["sourceId"] = children[i]->GetPrefabSourceID();
            }
            AnnotateSourceIds(childrenJson[i], *children[i]);
        }
    }

    /// Removes the root fields that belong to the scene instance and not to the prefab: its ID, name, active state, transform and space
    void StripRootFields(nlohmann::json &p_json)
    {
        for (const char *field : { "id", "name", "active", "transform", "worldSpace" })
        {
            p_json.erase(field);
        }
    }

    std::string ChildKey(const nlohmann::json &p_child, bool p_bySourceID, std::size_t p_index)
    {
        if (p_bySourceID)
        {
            if (p_child.contains("sourceId"))
            {
                return std::to_string(p_child["sourceId"].get<std::uint64_t>());
            }
            return s_newKeyPrefix + std::to_string(p_child.value("id", std::uint64_t{ 0 }));
        }

        if (p_child.contains("id"))
        {
            return std::to_string(p_child["id"].get<std::uint64_t>());
        }
        return s_fileKeyPrefix + std::to_string(p_index);
    }

    /// Turns the children array of every node in the tree into an object keyed by ID, plus the "$order" list.
    /// Prefab files are keyed by "id". Instances are keyed by "sourceId", and children without one are keyed by their runtime ID as new children.
    nlohmann::json KeyChildren(nlohmann::json p_json, bool p_bySourceID)
    {
        // Prefab references carry their children in their own prefab file
        if (!p_json.is_object() || p_json.contains("prefab"))
        {
            return p_json;
        }

        nlohmann::json keyed = nlohmann::json::object();
        nlohmann::json order = nlohmann::json::array();

        if (p_json.contains("children") && p_json["children"].is_array())
        {
            std::size_t index = 0;
            for (nlohmann::json child : p_json["children"])
            {
                const std::string key = ChildKey(child, p_bySourceID, index++);
                child = KeyChildren(child, p_bySourceID);
                child.erase("id");
                child.erase("sourceId");

                keyed[key] = std::move(child);
                order.push_back(key);
            }
        }

        keyed[s_orderKey] = std::move(order);
        p_json["children"] = std::move(keyed);
        return p_json;
    }

    /// Inverse of KeyChildren: restores the children array in "$order" and the IDs of prefab-derived children.
    /// Keys that are missing from "$order" are appended in key order.
    nlohmann::json UnkeyChildren(nlohmann::json p_json)
    {
        if (!p_json.is_object() || p_json.contains("prefab") || !p_json.contains("children") || !p_json["children"].is_object())
        {
            return p_json;
        }

        const nlohmann::json keyed = p_json["children"];

        std::vector<std::string> keys;
        std::set<std::string> seen;
        if (keyed.contains(s_orderKey) && keyed[s_orderKey].is_array())
        {
            for (const auto &key : keyed[s_orderKey])
            {
                const std::string keyString = key.get<std::string>();
                if (keyed.contains(keyString) && seen.insert(keyString).second)
                {
                    keys.push_back(keyString);
                }
            }
        }
        for (const auto &item : keyed.items())
        {
            const std::string key = item.key();
            if (key != s_orderKey && seen.insert(key).second)
            {
                keys.push_back(key);
            }
        }

        nlohmann::json children = nlohmann::json::array();
        for (const std::string &key : keys)
        {
            nlohmann::json child = UnkeyChildren(keyed[key]);

            if (!key.starts_with(s_newKeyPrefix) && !key.starts_with(s_fileKeyPrefix))
            {
                const std::uint64_t fileID = std::stoull(key);
                child["id"] = fileID;
                child["sourceId"] = fileID;
            }

            children.push_back(std::move(child));
        }

        p_json["children"] = std::move(children);
        return p_json;
    }

    void CollectSourceIds(const nlohmann::json &p_json, std::set<std::uint64_t> &p_used)
    {
        if (!p_json.is_object() || !p_json.contains("children") || !p_json["children"].is_array())
        {
            return;
        }

        for (const auto &child : p_json["children"])
        {
            if (child.contains("sourceId"))
            {
                p_used.insert(child["sourceId"].get<std::uint64_t>());
            }
            CollectSourceIds(child, p_used);
        }
    }

    /// Gives every node of a prefab file a unique ID. Prefab-derived nodes keep their file ID; others get their runtime ID, moved past the IDs in use.
    void AssignPrefabFileIds(nlohmann::json &p_json, std::set<std::uint64_t> &p_used)
    {
        if (!p_json.is_object())
        {
            return;
        }

        if (p_json.contains("sourceId"))
        {
            p_json["id"] = p_json["sourceId"];
        }
        else
        {
            std::uint64_t id = p_json.value("id", std::uint64_t{ 0 });
            while (p_used.contains(id))
            {
                ++id;
            }
            p_used.insert(id);
            p_json["id"] = id;
        }
        p_json.erase("sourceId");

        if (p_json.contains("children") && p_json["children"].is_array())
        {
            for (auto &child : p_json["children"])
            {
                AssignPrefabFileIds(child, p_used);
            }
        }
    }
}

nlohmann::json SceneSerializer::SerializePrefabOverrides(const Node &p_node)
{
    nlohmann::json prefabJson = ReadPrefabJson(p_node.GetPrefabPath());
    if (!prefabJson.is_object())
    {
        Log(Droplet::Debug::LogType::Warning, "Prefab '" + p_node.GetPrefabPath() + "' could not be read, overrides of its instance '" + p_node.GetName() + "' were not saved");
        return nlohmann::json::array();
    }

    // Serialized like the prefab file so that unchanged data produces no operations
    nlohmann::json currentJson = SerializeNode(p_node, true);
    AnnotateSourceIds(currentJson, p_node);

    StripRootFields(prefabJson);
    StripRootFields(currentJson);

    return nlohmann::json::diff(KeyChildren(prefabJson, false), KeyChildren(currentJson, true));
}

nlohmann::json SceneSerializer::SerializePrefabFile(const Node &p_node)
{
    nlohmann::json json = SerializeNode(p_node, true);
    AnnotateSourceIds(json, p_node);

    std::set<std::uint64_t> used;
    CollectSourceIds(json, used);
    AssignPrefabFileIds(json, used);
    return json;
}

nlohmann::json SceneSerializer::ReadPrefabInstanceJson(const std::string &p_relativePath, const nlohmann::json &p_overrides)
{
    return UnkeyChildren(ApplyPrefabOverrides(KeyChildren(ReadPrefabJson(p_relativePath), false), p_overrides));
}

nlohmann::json SceneSerializer::ApplyPrefabOverrides(nlohmann::json p_prefabJson, const nlohmann::json &p_overrides)
{
    for (const auto &operation : p_overrides)
    {
        try
        {
            p_prefabJson = p_prefabJson.patch(nlohmann::json::array({ operation }));
        }
        catch (const nlohmann::json::exception &p_error)
        {
            // The prefab changed after the override was saved, so this value no longer has a place to apply to
            Log(Droplet::Debug::LogType::Warning, std::string("Skipped a prefab override that no longer applies: ") + p_error.what());
        }
    }

    return p_prefabJson;
}
