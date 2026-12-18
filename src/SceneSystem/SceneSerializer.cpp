#include "SceneSerializer.hpp"
#include "ComponentFactory.hpp"
#include "SceneSystem/Serialization/SerializationContext.hpp"
#include "Core/IoManager.hpp"

#include <tracy/public/tracy/Tracy.hpp>

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <map>
#include <set>
#include <stdexcept>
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

	p_scene->m_beingDeserialized = true;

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

    p_scene->m_beingDeserialized = false;

    if (p_scene->m_active)
    {
        for (const auto &root : p_scene->GetRoots())
        {
            if (root == nullptr)
            {
                continue;
            }

            root->ActiveChanged(true);
        }
	}
}

std::shared_ptr<Node> Droplet::Scene::SceneSerializer::DeserializeLonsesomeNode(const nlohmann::json &p_json, Droplet::Scene::Scene& p_scene, std::optional<glm::vec3> p_overridePosition)
{
    if (p_json.contains("prefab"))
    {
        // A copied prefab instance is loaded as in a scene file, so its children keep their prefab file IDs
        SerializationContext context;
        std::shared_ptr<Node> instance = DeserializeNode(p_json, nullptr, p_scene.shared_from_this(), context);
        instance->SetSceneFileID(0); // the copy is not in the scene file until the scene is saved
        
        if (p_overridePosition.has_value())
        {
            instance->GetTransform().SetPosition(*p_overridePosition);
        }
        
        return instance;
    }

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
    context.RegisterNode(p_json["id"], node);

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
    json["id"] = p_node.GetSerializedID(); // the same ID references to this node are saved with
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
			node->SetSceneFileID(p_json["id"].get<std::uint64_t>());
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

std::filesystem::path SceneSerializer::ResolvePrefabFile(const std::string &p_relativePath)
{
    const std::filesystem::path prefabRoot(ROOT_PATH "/GameData/Prefabs");
    const std::filesystem::path exactPath = prefabRoot / p_relativePath;
    if (std::filesystem::is_regular_file(exactPath))
    {
        return exactPath;
    }

    const std::string filename = std::filesystem::path(p_relativePath).filename().string();
    for (const auto &entry : std::filesystem::recursive_directory_iterator(prefabRoot))
    {
        if (entry.is_regular_file() && entry.path().filename() == filename)
        {
            return entry.path();
        }
    }

    return {};
}

nlohmann::json SceneSerializer::ReadPrefabJson(const std::string &p_relativePath)
{
    const std::filesystem::path file = ResolvePrefabFile(p_relativePath);
    if (file.empty())
    {
        return nlohmann::json();
    }

    return Droplet::Core::JsonIO::Read(file.string());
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

namespace
{
    std::vector<std::string> SplitJsonPointer(const std::string &p_path)
    {
        std::vector<std::string> tokens;
        std::size_t start = 1; // skip the leading '/'
        while (start <= p_path.size())
        {
            std::size_t end = p_path.find('/', start);
            if (end == std::string::npos)
            {
                end = p_path.size();
            }
            tokens.push_back(p_path.substr(start, end - start));
            start = end + 1;
        }
        return tokens;
    }

    bool IsIndex(const std::string &p_token)
    {
        return !p_token.empty() && std::all_of(p_token.begin(), p_token.end(), [](unsigned char c) { return std::isdigit(c); });
    }

    const nlohmann::json *FindKeyedChild(const nlohmann::json *p_keyed, const std::string &p_key)
    {
        if (!p_keyed || !p_keyed->contains("children") || !(*p_keyed)["children"].is_object())
        {
            return nullptr;
        }

        const auto &children = (*p_keyed)["children"];
        return children.contains(p_key) ? &children[p_key] : nullptr;
    }

    std::string FormatValue(const nlohmann::json &p_value)
    {
        constexpr std::size_t maxLength = 40;
        std::string text = p_value.dump();
        if (text.size() > maxLength)
        {
            text = text.substr(0, maxLength - 3) + "...";
        }
        return text;
    }

    /// Names the components of a transform vector, which are stored as plain arrays
    std::string FieldToken(const std::string &p_previous, const std::string &p_token)
    {
        if (IsIndex(p_token))
        {
            const std::size_t index = std::stoul(p_token);
            if ((p_previous == "position" || p_previous == "scale") && index < 3)
            {
                return std::string(1, "xyz"[index]);
            }
            if (p_previous == "rotation" && index < 4)
            {
                return std::string(1, "wxyz"[index]);
            }
        }
        return p_token;
    }

    std::string Join(const std::vector<std::string> &p_parts, const std::string &p_separator)
    {
        std::string result;
        for (const auto &part : p_parts)
        {
            if (!result.empty())
            {
                result += p_separator;
            }
            result += part;
        }
        return result;
    }

    SceneSerializer::PrefabOverride DescribeOverride(const nlohmann::json &p_operation, const nlohmann::json &p_prefab, const nlohmann::json &p_current)
    {
        SceneSerializer::PrefabOverride result;
        result.operation = p_operation;

        const std::string op = p_operation["op"].get<std::string>();
        const std::string path = p_operation["path"].get<std::string>();
        const std::vector<std::string> tokens = SplitJsonPointer(path);

        // Walks the prefab and the instance in parallel, so names come from whichever still has the node
        const nlohmann::json *prefabScope = &p_prefab;
        const nlohmann::json *currentScope = &p_current;
        std::vector<std::string> names;
        std::vector<std::string> fields;
        bool isChildOrder = false;

        for (std::size_t i = 0; i < tokens.size(); ++i)
        {
            const std::string &token = tokens[i];

            if (token == "children" && i + 1 < tokens.size())
            {
                const std::string &key = tokens[++i];
                if (key == "$order")
                {
                    isChildOrder = true;
                    break;
                }

                prefabScope = FindKeyedChild(prefabScope, key);
                currentScope = FindKeyedChild(currentScope, key);
                const nlohmann::json *named = currentScope ? currentScope : prefabScope;
                names.push_back(named ? named->value("name", key) : key);
                continue;
            }

            if (token == "components" && i + 1 < tokens.size() && IsIndex(tokens[i + 1]))
            {
                const nlohmann::json *owner = currentScope ? currentScope : prefabScope;
                const std::string &indexToken = tokens[++i];
                std::string label = "component " + indexToken;
                if (owner && owner->contains("components") && (*owner)["components"].is_array())
                {
                    const auto &components = (*owner)["components"];
                    const std::size_t index = std::stoul(indexToken);
                    if (index < components.size())
                    {
                        label = components[index].value("type", label);
                    }
                }
                fields.push_back(label);

                if (i + 1 < tokens.size() && tokens[i + 1] == "data")
                {
                    ++i;
                }
                continue;
            }

            fields.push_back(FieldToken(i > 0 ? tokens[i - 1] : "", token));
        }

        std::string target = Join(names, " / ");
        result.target = names.empty() ? p_prefab.value("name", std::string("Root")) : target;

        if (isChildOrder)
        {
            result.field = "child order";
            result.change = "changed";
            return result;
        }

        result.field = Join(fields, ".");
        if (op == "add")
        {
            result.change = "added";
        }
        else if (op == "remove")
        {
            result.change = "removed";
        }
        else
        {
            const nlohmann::json::json_pointer pointer(path);
            if (p_prefab.contains(pointer))
            {
                result.change = FormatValue(p_prefab[pointer]) + " -> " + FormatValue(p_operation["value"]);
            }
            else
            {
                result.change = "= " + FormatValue(p_operation["value"]);
            }
        }

        return result;
    }
}

std::vector<SceneSerializer::PrefabOverride> SceneSerializer::GetPrefabOverrides(const Node &p_node)
{
    std::vector<PrefabOverride> overrides;

    nlohmann::json prefabJson = ReadPrefabJson(p_node.GetPrefabPath());
    if (!prefabJson.is_object())
    {
        Droplet::Debug::Log(Droplet::Debug::LogType::Warning, "Prefab '" + p_node.GetPrefabPath() + "' could not be read, overrides of its instance '" + p_node.GetName() + "' are unknown");
        return overrides;
    }

    // Serialized like the prefab file so that unchanged data produces no operations
    nlohmann::json currentJson = SerializeNode(p_node, true);
    AnnotateSourceIds(currentJson, p_node);

    StripRootFields(prefabJson);
    StripRootFields(currentJson);

    const nlohmann::json prefabKeyed = KeyChildren(prefabJson, false);
    const nlohmann::json currentKeyed = KeyChildren(currentJson, true);

    const nlohmann::json operations = nlohmann::json::diff(prefabKeyed, currentKeyed);
    const auto &pendingReverts = p_node.GetPendingPrefabReverts();
    bool orderListed = false;

    auto addOverride = [&](const nlohmann::json &p_operation)
    {
        PrefabOverride entry = DescribeOverride(p_operation, prefabKeyed, currentKeyed);
        entry.isPendingRevert = std::find(pendingReverts.begin(), pendingReverts.end(), p_operation) != pendingReverts.end();
        overrides.push_back(std::move(entry));
    };

    for (const auto &operation : operations)
    {
        if (operation["path"].get<std::string>().starts_with("/children/$order"))
        {
            // Child order is one override, so it is listed and applied as a whole
            if (!orderListed)
            {
                addOverride({ { "op", "replace" }, { "path", "/children/$order" }, { "value", currentKeyed["children"]["$order"] } });
                orderListed = true;
            }
            continue;
        }

        addOverride(operation);
    }

    return overrides;
}

nlohmann::json SceneSerializer::SerializePrefabOverrides(const Node &p_node)
{
    nlohmann::json operations = nlohmann::json::array();
    for (const auto &entry : GetPrefabOverrides(p_node))
    {
        if (!entry.isPendingRevert)
        {
            operations.push_back(entry.operation);
        }
    }
    return operations;
}

namespace
{
    /// Collects the nodes a prefab file stores below its root: the descendants, without the contents of nested prefab instances
    void CollectPrefabFileNodes(const Node &p_node, std::vector<Node *> &p_nodes)
    {
        for (const auto &child : p_node.GetDirectChildren())
        {
            p_nodes.push_back(child.get());
            if (!child->IsPrefab())
            {
                CollectPrefabFileNodes(*child, p_nodes);
            }
        }
    }
}

std::vector<std::pair<Node *, std::uint64_t>> SceneSerializer::AssignPrefabSourceIDs(Node &p_root)
{
    std::vector<Node *> nodes;
    CollectPrefabFileNodes(p_root, nodes);

    // Source IDs that are already unique are kept, so children of an existing prefab keep their file IDs
    std::set<std::uint64_t> used;
    std::vector<Node *> unlinked;
    for (Node *node : nodes)
    {
        if (node->GetPrefabSourceID() == 0 || !used.insert(node->GetPrefabSourceID()).second)
        {
            unlinked.push_back(node);
        }
    }

    std::vector<std::pair<Node *, std::uint64_t>> previous;
    for (Node *node : unlinked)
    {
        std::uint64_t id = node->GetID();
        while (used.contains(id))
        {
            ++id;
        }
        used.insert(id);

        previous.emplace_back(node, node->GetPrefabSourceID());
        node->SetPrefabSourceID(id);
    }
    return previous;
}

void SceneSerializer::UnlinkPrefabSourceIDs(Node &p_instance)
{
    std::vector<Node *> nodes;
    CollectPrefabFileNodes(p_instance, nodes);
    for (Node *node : nodes)
    {
        node->SetPrefabSourceID(0);
    }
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
            Droplet::Debug::Log(Droplet::Debug::LogType::Warning, std::string("Skipped a prefab override that no longer applies: ") + p_error.what());
        }
    }

    return p_prefabJson;
}

namespace
{
    void CollectNodeIds(const nlohmann::json &p_fileJson, std::set<std::uint64_t> &p_ids)
    {
        if (p_fileJson.contains("id"))
        {
            p_ids.insert(p_fileJson["id"].get<std::uint64_t>());
        }

        if (p_fileJson.contains("children") && p_fileJson["children"].is_array())
        {
            for (const auto &child : p_fileJson["children"])
            {
                CollectNodeIds(child, p_ids);
            }
        }
    }

    /// Renames the keys of new children (runtime IDs) to free prefab file IDs, and records the mapping
    void AssignFileKeysToNewChildren(nlohmann::json &p_keyed, std::set<std::uint64_t> &p_used, std::map<std::uint64_t, std::uint64_t> &p_assigned)
    {
        if (!p_keyed.is_object() || !p_keyed.contains("children") || !p_keyed["children"].is_object())
        {
            return;
        }

        const nlohmann::json oldChildren = p_keyed["children"];
        nlohmann::json newChildren = nlohmann::json::object();
        std::map<std::string, std::string> renamedKeys;

        for (const auto &item : oldChildren.items())
        {
            const std::string &key = item.key();
            if (key == s_orderKey)
            {
                continue;
            }

            std::string newKey = key;
            if (key.starts_with(s_newKeyPrefix))
            {
                const std::uint64_t runtimeID = std::stoull(key.substr(std::string_view(s_newKeyPrefix).size()));
                std::uint64_t fileID = runtimeID;
                while (p_used.contains(fileID))
                {
                    ++fileID;
                }
                p_used.insert(fileID);
                p_assigned[runtimeID] = fileID;

                newKey = std::to_string(fileID);
                renamedKeys[key] = newKey;
            }

            nlohmann::json child = item.value();
            AssignFileKeysToNewChildren(child, p_used, p_assigned);
            newChildren[newKey] = std::move(child);
        }

        nlohmann::json order = nlohmann::json::array();
        if (oldChildren.contains(s_orderKey) && oldChildren[s_orderKey].is_array())
        {
            for (const auto &key : oldChildren[s_orderKey])
            {
                const std::string keyString = key.get<std::string>();
                const auto it = renamedKeys.find(keyString);
                order.push_back(it != renamedKeys.end() ? it->second : keyString);
            }
        }
        newChildren[s_orderKey] = std::move(order);

        p_keyed["children"] = std::move(newChildren);
    }

    /// Points the live new children at the file IDs they were written with, so later diffs match them as prefab children
    void LinkNewChildren(Node &p_node, const std::map<std::uint64_t, std::uint64_t> &p_assigned)
    {
        for (const auto &child : p_node.GetDirectChildren())
        {
            const auto it = p_assigned.find(child->GetID());
            if (it != p_assigned.end())
            {
                child->SetPrefabSourceID(it->second);
            }
            LinkNewChildren(*child, p_assigned);
        }
    }
}

void SceneSerializer::CommitPrefabOverrides(Node &p_instance, const nlohmann::json &p_operations)
{
    if (!p_instance.IsPrefab())
    {
        throw std::invalid_argument("Cannot apply overrides of a node that is not a prefab instance.");
    }

    if (p_operations.empty())
    {
        return;
    }

    const std::filesystem::path file = ResolvePrefabFile(p_instance.GetPrefabPath());
    nlohmann::json prefabJson = ReadPrefabJson(p_instance.GetPrefabPath());
    if (file.empty() || !prefabJson.is_object())
    {
        throw std::runtime_error("Prefab '" + p_instance.GetPrefabPath() + "' could not be read");
    }

    std::set<std::uint64_t> used;
    CollectNodeIds(prefabJson, used);

    // Applied in order, as when the instance is loaded. A failing operation throws before anything is written
    nlohmann::json keyed = KeyChildren(prefabJson, false);
    for (const auto &operation : p_operations)
    {
        try
        {
            keyed = keyed.patch(nlohmann::json::array({ operation }));
        }
        catch (const nlohmann::json::exception &p_error)
        {
            throw std::runtime_error("Prefab '" + p_instance.GetPrefabPath() + "' cannot take override '" + operation.dump() + "': " + p_error.what());
        }
    }

    std::map<std::uint64_t, std::uint64_t> assigned;
    AssignFileKeysToNewChildren(keyed, used, assigned);

    nlohmann::json fileJson = UnkeyChildren(keyed);
    std::set<std::uint64_t> fileIDs;
    CollectSourceIds(fileJson, fileIDs);
    AssignPrefabFileIds(fileJson, fileIDs);

    Droplet::Core::JsonIO::Write(file.string(), fileJson);

    LinkNewChildren(p_instance, assigned);
}

namespace
{
    nlohmann::json *FindSceneEntry(nlohmann::json &p_nodes, std::uint64_t p_sceneFileID)
    {
        if (!p_nodes.is_array())
        {
            return nullptr;
        }

        for (auto &nodeJson : p_nodes)
        {
            if (nodeJson.contains("prefab") && nodeJson.value("id", std::uint64_t{ 0 }) == p_sceneFileID)
            {
                return &nodeJson;
            }

            if (nodeJson.contains("children"))
            {
                if (nlohmann::json *found = FindSceneEntry(nodeJson["children"], p_sceneFileID))
                {
                    return found;
                }
            }
        }

        return nullptr;
    }
}

void SceneSerializer::UpdateSceneFileOverrides(const Node &p_instance, const std::string &p_scenePath)
{
    if (p_instance.GetSceneFileID() == 0)
    {
        return;
    }

    nlohmann::json sceneJson = Droplet::Core::JsonIO::Read(p_scenePath);
    if (!sceneJson.is_object() || !sceneJson.contains("roots"))
    {
        throw std::runtime_error("Scene file '" + p_scenePath + "' could not be read");
    }

    nlohmann::json *entry = FindSceneEntry(sceneJson["roots"], p_instance.GetSceneFileID());
    if (!entry)
    {
        throw std::runtime_error("Prefab instance '" + p_instance.GetName() + "' is not in scene file '" + p_scenePath + "'");
    }

    const nlohmann::json overrides = SerializePrefabOverrides(p_instance);
    if (overrides.empty())
    {
        entry->erase("overrides");
    }
    else
    {
        (*entry)["overrides"] = overrides;
    }

    Droplet::Core::JsonIO::Write(p_scenePath, sceneJson);
}

void SceneSerializer::RevertPrefabOverrides(Node &p_instance, const nlohmann::json &p_operations, const std::string &p_scenePath)
{
    if (!p_instance.IsPrefab())
    {
        throw std::invalid_argument("Cannot revert overrides of a node that is not a prefab instance.");
    }

    for (const auto &operation : p_operations)
    {
        p_instance.AddPendingPrefabRevert(operation);
    }

    UpdateSceneFileOverrides(p_instance, p_scenePath);
}
