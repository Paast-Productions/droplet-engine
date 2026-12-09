#include "SceneBindings.hpp"
#include <tracy/public/tracy/Tracy.hpp>
#include <LuaBindings.hpp>
#include <SceneSystem/Scene.hpp>
#include <SceneSystem/Node.hpp>
#include <SceneSystem/Component.hpp>
#include <SceneSystem/Serialization/SerializationContext.hpp>
#include <vector>

using namespace Droplet;

void Script::Bindings::RegisterScenes(sol::state_view p_luaState, Scene::SceneManager &p_sceneManager)
{
	ZoneScoped;

	p_luaState.new_usertype<SceneObjectID>(
		"SceneObjectID",
		sol::constructors<SceneObjectID()>(),
		"nodeID", &SceneObjectID::nodeID,
		"componentID", &SceneObjectID::componentID
	);

	p_luaState.new_usertype<Scene::SerializationContext>(
		"SerializationContext",
		sol::constructors<Scene::SerializationContext()>(),
		"RegisterNode", &Scene::SerializationContext::RegisterNode,
		"RegisterComponent",
		[](Scene::SerializationContext &p_context, std::uint64_t p_nodeID,
			std::uint64_t p_componentID, const std::shared_ptr<Scene::Component> &p_component)
		{
			p_context.RegisterComponent(p_nodeID, p_componentID, p_component);
		},
		"FindNode", &Scene::SerializationContext::FindNode,
		"FindComponent", &Scene::SerializationContext::FindComponent,
		"ResolveAllReferences", &Scene::SerializationContext::ResolveAllReferences
	);

	p_luaState.new_usertype<SceneReference<Scene::Node>>(
		"SceneReferenceNode",
		sol::constructors<SceneReference<Scene::Node>()>(),
		"SetTarget", &SceneReference<Scene::Node>::SetTarget,
		"GetTarget", &SceneReference<Scene::Node>::GetTarget,
		"SetSerializedID", &SceneReference<Scene::Node>::SetSerializedID,
		"GetSerializedID", [](const SceneReference<Scene::Node> &p_reference)
		{
			return p_reference.serializedID;
		},
		"ResolveReferences", &SceneReference<Scene::Node>::ResolveReferences
	);

	p_luaState.new_usertype<SceneReference<Scene::Component>>(
		"SceneReferenceComponent",
		sol::constructors<SceneReference<Scene::Component>()>(),
		"SetTarget", &SceneReference<Scene::Component>::SetTarget,
		"GetTarget", &SceneReference<Scene::Component>::GetTarget,
		"SetSerializedID", &SceneReference<Scene::Component>::SetSerializedID,
		"GetSerializedID", [](const SceneReference<Scene::Component> &p_reference)
		{
			return p_reference.serializedID;
		},
		"ResolveReferences", &SceneReference<Scene::Component>::ResolveReferences
	);

	LuaClassDefinition objectIDDef;
	objectIDDef.name = "SceneObjectID";
	objectIDDef.properties =
	{
		{ "nodeID", "integer" },
		{ "componentID", "integer" }
	};
	LuaBindings::PushLuaClassDefinition(objectIDDef);

	LuaClassDefinition contextDef;
	contextDef.name = "SerializationContext";
	contextDef.functions =
	{
		{ "RegisterNode", "void", { { "nodeID", "integer" }, { "node", "Node" } } },
		{ "RegisterComponent", "void", { { "nodeID", "integer" }, { "componentID", "integer" }, { "component", "Component" } } },
		{ "FindNode", "Node | nil", { { "nodeID", "integer" } } },
		{ "FindComponent", "Component | nil", { { "nodeID", "integer" }, { "componentID", "integer" } } },
		{ "ResolveAllReferences", "void", {} }
	};
	LuaBindings::PushLuaClassDefinition(contextDef);

	LuaClassDefinition nodeReferenceDef;
	nodeReferenceDef.name = "SceneReferenceNode";
	nodeReferenceDef.functions =
	{
		{ "SetTarget", "void", { { "target", "Node | nil" } } },
		{ "GetTarget", "Node | nil", {} },
		{ "SetSerializedID", "void", { { "id", "SceneObjectID" } } },
		{ "GetSerializedID", "SceneObjectID", {} },
		{ "ResolveReferences", "void", { { "context", "SerializationContext" } } }
	};
	LuaBindings::PushLuaClassDefinition(nodeReferenceDef);

	LuaClassDefinition componentReferenceDef;
	componentReferenceDef.name = "SceneReferenceComponent";
	componentReferenceDef.functions =
	{
		{ "SetTarget", "void", { { "target", "Component | nil" } } },
		{ "GetTarget", "Component | nil", {} },
		{ "SetSerializedID", "void", { { "id", "SceneObjectID" } } },
		{ "GetSerializedID", "SceneObjectID", {} },
		{ "ResolveReferences", "void", { { "context", "SerializationContext" } } }
	};
	LuaBindings::PushLuaClassDefinition(componentReferenceDef);
     
	p_luaState.new_usertype<Scene::Scene>(
		"Scene",
		"RemoveNode",
		[](Scene::Scene &p_scene, Scene::Node *p_node)
		{
            if (p_node == nullptr)
            {
                return;
            }

            auto node = p_node->shared_from_this();

            if (auto parent = p_node->GetParent().lock())
            {
                parent->RemoveChild(node, true);
            }
            
            p_scene.RemoveRoot(node);
		},
        "FindNodeById",
        [](Scene::Scene &p_scene, std::uint64_t p_id)
        {
            return p_scene.FindNodeById(p_id).lock();
        },
		"RaycastNode",
		[](Scene::Scene &p_scene, const Math::Ray &p_ray, sol::optional<float> p_maxLength)
		{
			Math::RayHit hit{};

			std::weak_ptr<Scene::Node> weakNode = p_scene.RaycastNode(p_ray, &hit, nullptr, CollisionLayer::All, p_maxLength.value_or(std::numeric_limits<float>::infinity()));

			auto node = weakNode.lock();

			if (!node || !hit.didHit)
			{
				return std::make_tuple(std::shared_ptr<Scene::Node>{}, hit);
			}

			return std::make_tuple(node, hit);
		},
		"RaycastNodes",
		[](Scene::Scene &p_scene, const Math::Ray &p_ray, sol::optional<float> p_maxLength)
		{
			std::vector<std::shared_ptr<Scene::Node>> nodes;

			for (const auto &weakNode : p_scene.RaycastNodes(p_ray, CollisionLayer::All, p_maxLength.value_or(std::numeric_limits<float>::infinity())))
			{
				if (auto node = weakNode.lock())
				{
					nodes.push_back(std::move(node));
				}
			}

			return sol::as_table(std::move(nodes));
		}
	);

	p_luaState.new_usertype<Scene::SceneManager>(
		"SceneManager",
		"LoadScene", &Droplet::Scene::SceneManager::LoadScene,
		"LoadFromFile",
		[](Scene::SceneManager &p_sceneManager, const std::string &p_filePath)
		{
			return p_sceneManager.LoadFromFile(ROOT_PATH "/GameData/Scenes/" + p_filePath + ".json");
		},
		"UnloadScene", &Droplet::Scene::SceneManager::UnloadScene,
		"ActivateScene", &Droplet::Scene::SceneManager::ActivateScene,
		"DeactivateScene", &Droplet::Scene::SceneManager::DeactivateScene,
		"GetScene", &Droplet::Scene::SceneManager::GetScene,
		"GetActiveScenes", &Droplet::Scene::SceneManager::GetActiveScenes
	);

	p_luaState["SceneManagerInstance"] = &p_sceneManager;

    LuaClassDefinition classDef;
    classDef.name = "Scene";

    classDef.functions =
    {
	    {
    		"RemoveNode",
			"void",
			{
				{"node", "Node"}
			}
	    },
        {
			"RemoveNode",
			"void",
			{
				{"node", "Node"}
			}
        },
        {
            "FindNodeById",
            "Node | nil",
            {
                {"id", "integer"}
            }
        },
        {
            "RaycastNode",
            "tuple<Node, RayHit>",
            {
                {"ray", "Ray"},
                {"maxLength", "number"}
            }
        },
        {
            "RaycastNodes",
            "Node[]",
            {
                {"ray", "Ray"},
                {"maxLength", "number"}
            }
        }
    };

    LuaBindings::PushLuaClassDefinition(classDef);


    classDef = {};
    classDef.name = "SceneManager";

    classDef.functions =
    {
        {
            "LoadScene",
            "void",
            {
                {"scenePath", "string"}
            }
        },
		{
			"LoadFromFile",
			"Scene",
			{
				{"scenePath", "string"}
			}
		},
        {
            "UnloadScene",
            "void",
            {
                {"scenePath", "string"}
            }
        },
        {
            "ActivateScene",
            "void",
            {
                {"scene", "Scene"}
            }
        },
        {
            "DeactivateScene",
            "void",
            {
                {"scene", "Scene"}
            }
        },
        {
            "GetScene",
            "Scene",
            {
                {"sceneName", "string"}
            }
        },
        {
            "GetActiveScenes",
            "Scene[]",
            {}
        }
    };

	LuaBindings::PushLuaClassDefinition(classDef);
}
