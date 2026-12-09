#include <RegisterEngine.hpp>

#include <SceneSystem/ComponentRegistry.hpp>
#include <SceneSystem/Components/MeshComponent.hpp>
#include <SceneSystem/Components/SkeletonComponent.hpp>
#include <SceneSystem/Components/ScriptComponent.hpp>
#include <SceneSystem/Components/AudioPlayerComponent.hpp>
#include <SceneSystem/Components/AudioEmitterComponent.hpp>
#include <SceneSystem/Components/AudioListenerComponent.hpp>
#include <SceneSystem/Components/PhysicsComponent.hpp>
#include <SceneSystem/Components/CameraComponent.hpp>
#include <SceneSystem/Components/ParticleEmitterComponent.hpp>
#include <SceneSystem/Components/TestDynamicMeshComponent.hpp>
#include <SceneSystem/Components/TextComponent.hpp>
#include <SceneSystem/Components/LightComponent.hpp>
#include <SceneSystem/Components/UIElementComponent.hpp>
#include <SceneSystem/Components/UIComponents/UIButtonComponent.hpp>
#include <SceneSystem/Components/UIComponents/UIPanelComponent.hpp>
#include <SceneSystem/Components/UIComponents/UIQuitComponent.hpp>

#include <SceneSystem/BehaviourRegistry.hpp>
#include <SceneSystem/Behaviours/ScriptBehaviour.hpp>
#include <SceneSystem/Behaviours/AudioBehaviour.hpp>
#include <SceneSystem/Behaviours/PauseBehaviour.hpp>

namespace Droplet
{
	void RegisterEngineComponents()
	{
		Droplet::Scene::ComponentRegistry::RegisterComponent("MeshComponent", []() { return std::make_unique<Droplet::Scene::MeshComponent>(); });
		Droplet::Scene::ComponentRegistry::RegisterComponent("ScriptComponent", []() { return std::make_unique<Droplet::Scene::ScriptComponent>(); });
		Droplet::Scene::ComponentRegistry::RegisterComponent("AudioPlayerComponent", []() { return std::make_unique<Droplet::Scene::AudioPlayerComponent>();});
		Droplet::Scene::ComponentRegistry::RegisterComponent("AudioEmitterComponent", []() { return std::make_unique<Droplet::Scene::AudioEmitterComponent>();});
		Droplet::Scene::ComponentRegistry::RegisterComponent("AudioListenerComponent", []() { return std::make_unique<Droplet::Scene::AudioListenerComponent>();});
		Droplet::Scene::ComponentRegistry::RegisterComponent("PhysicsComponent", []() { return std::make_unique<Droplet::Scene::PhysicsComponent>(); });
		Droplet::Scene::ComponentRegistry::RegisterComponent("CameraComponent", []() { return std::make_unique<Droplet::Scene::CameraComponent>(); });
		Droplet::Scene::ComponentRegistry::RegisterComponent("SkeletonComponent", []() { return std::make_unique<Droplet::Scene::SkeletonComponent>(); });
		Droplet::Scene::ComponentRegistry::RegisterComponent("ParticleEmitterComponent", []() { return std::make_unique<Droplet::Scene::ParticleEmitterComponent>(); });
		Droplet::Scene::ComponentRegistry::RegisterComponent("TestDynamicMeshComponent", []() { return std::make_unique<Droplet::Scene::TestDynamicMeshComponent>(); }); // test only: remove with the component
		Droplet::Scene::ComponentRegistry::RegisterComponent("LightComponent", []() { return std::make_unique<Droplet::Scene::LightComponent>(); });
		Droplet::Scene::ComponentRegistry::RegisterComponent("TextComponent", []() { return std::make_unique<Droplet::Scene::TextComponent>(); });
		Droplet::Scene::ComponentRegistry::RegisterComponent("UIElementComponent", []() { return std::make_unique<Droplet::Scene::UIElementComponent>(); });
		Droplet::Scene::ComponentRegistry::RegisterComponent("UIButtonComponent", []() {return std::make_unique<Droplet::Scene::UIButtonComponent>(); });
		Droplet::Scene::ComponentRegistry::RegisterComponent("UIPanelComponent", []() {return std::make_unique<Droplet::Scene::UIPanelComponent>(); });
		Droplet::Scene::ComponentRegistry::RegisterComponent("UIQuitComponent", []() { return std::make_unique<Droplet::Scene::UIQuitComponent>(); });
	}

	void RegisterEngineBehaviours()
	{
		Scene::BehaviourRegistry::RegisterBehaviour("ScriptBehaviour", []() { return std::make_unique<Scene::ScriptBehaviour>(); });
	    Scene::BehaviourRegistry::RegisterBehaviour("AudioBehaviour", []() { return std::make_unique<Scene::AudioBehaviour>(); });
		Scene::BehaviourRegistry::RegisterBehaviour("PauseBehaviour", [](){ return std::make_unique<Scene::PauseBehaviour>(); });
	}
}