#include "SceneSerializer.hpp"
#include "ComponentFactory.hpp"
#include "SceneSystem/Serialization/SerializationContext.hpp"

#include <tracy/public/tracy/Tracy.hpp>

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

void SceneSerializer::DeserializeNode(const nlohmann::json& p_json, std::shared_ptr<Node> p_parentNode, std::shared_ptr<Droplet::Scene::Scene> p_scene, SerializationContext& p_context)
{
    if (!p_json.contains("name"))
    {
        throw std::runtime_error("Node is missing required field 'name'");
    }

    if (!p_json.contains("transform"))
    {
        throw std::runtime_error("Node is missing required field 'transform'");
    }

    if (!p_json.contains("id"))
    {
        throw std::runtime_error("Node is missing required field 'id'");
    }

	std::shared_ptr<Node> node = nullptr;

	if (p_json.contains("prefab"))
	{
		std::string prefabPath = p_json["prefab"];

        node = p_scene->LoadNodeFromFile(prefabPath);
		node->SetName(p_json["name"]);

        if (p_parentNode)
        {
            p_parentNode->AddChild(node);
        }

        p_context.RegisterNode(p_json["id"], node);

        if (p_json.contains("active"))
        {
            node->SetActiveSelf(p_json["active"]);
        }
	    
	    DeserializeTransform(p_json["transform"], node->GetTransform(), false);
	}
    else
    {
        node = p_scene->AddNode(p_json["name"]);
        if (p_parentNode)
        {
            p_parentNode->AddChild(node);
        }

        p_context.RegisterNode(p_json["id"], node);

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
                DeserializeComponent(componentJson, node, p_json["id"], p_context);
            }
        }
        
        if (p_json.contains("active"))
        {
            node->SetActiveSelf(p_json["active"]);
        }
    }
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
    p_context.RegisterComponent(p_serializedNodeID, ID, sharedComponent);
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
