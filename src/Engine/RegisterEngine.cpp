#include <RegisterEngine.hpp>

#include <SceneSystem/ComponentRegistry.hpp>
#include <SceneSystem/Components/ScriptComponent.hpp>
#include <SceneSystem/Components/PhysicsComponent.hpp>
#include <SceneSystem/Components/TriggerComponent.hpp>
#include <SceneSystem/Components/TrackerComponent.hpp>
#include <SceneSystem/Components/Audio/AudioPlayerComponent.hpp>
#include <SceneSystem/Components/Audio/AudioEmitterComponent.hpp>
#include <SceneSystem/Components/Audio/AudioListenerComponent.hpp>
#include <SceneSystem/Components/Render/MeshComponent.hpp>
#include <SceneSystem/Components/Render/SkeletonComponent.hpp>
#include <SceneSystem/Components/Render/CameraComponent.hpp>
#include <SceneSystem/Components/Render/ParticleEmitterComponent.hpp>
#include <SceneSystem/Components/Render/TextComponent.hpp>
#include <SceneSystem/Components/Render/LightComponent.hpp>
#include <SceneSystem/Components/UI/UIElementComponent.hpp>
#include <SceneSystem/Components/UI/UIButtonComponent.hpp>
#include <SceneSystem/Components/UI/UIPanelComponent.hpp>
#include <SceneSystem/Components/UI/UIQuitComponent.hpp>
#include <SceneSystem/Components/UI/CanvasComponent.hpp>

#include <SceneSystem/BehaviourRegistry.hpp>
#include <SceneSystem/Behaviours/ScriptBehaviour.hpp>
#include <SceneSystem/Behaviours/AudioBehaviour.hpp>
#include <SceneSystem/Behaviours/PauseBehaviour.hpp>

using namespace Droplet::Scene;

namespace Droplet
{
	void RegisterEngineComponents()
	{
		ComponentRegistry::RegisterComponent("MeshComponent", []() { return std::make_unique<MeshComponent>(); });
		ComponentRegistry::RegisterComponent("ScriptComponent", []() { return std::make_unique<ScriptComponent>(); });
		ComponentRegistry::RegisterComponent("AudioPlayerComponent", []() { return std::make_unique<AudioPlayerComponent>();});
		ComponentRegistry::RegisterComponent("AudioEmitterComponent", []() { return std::make_unique<AudioEmitterComponent>();});
		ComponentRegistry::RegisterComponent("AudioListenerComponent", []() { return std::make_unique<AudioListenerComponent>();});
		ComponentRegistry::RegisterComponent("PhysicsComponent", []() { return std::make_unique<PhysicsComponent>(); });
		ComponentRegistry::RegisterComponent("CameraComponent", []() { return std::make_unique<CameraComponent>(); });
		ComponentRegistry::RegisterComponent("SkeletonComponent", []() { return std::make_unique<SkeletonComponent>(); });
		ComponentRegistry::RegisterComponent("ParticleEmitterComponent", []() { return std::make_unique<ParticleEmitterComponent>(); });
		ComponentRegistry::RegisterComponent("LightComponent", []() { return std::make_unique<LightComponent>(); });
		ComponentRegistry::RegisterComponent("TextComponent", []() { return std::make_unique<TextComponent>(); });
		ComponentRegistry::RegisterComponent("TriggerComponent", []() { return std::make_unique<TriggerComponent>(); });
		ComponentRegistry::RegisterComponent("UIElementComponent", []() { return std::make_unique<UIElementComponent>(); });
		ComponentRegistry::RegisterComponent("UIButtonComponent", []() {return std::make_unique<UIButtonComponent>(); });
		ComponentRegistry::RegisterComponent("UIPanelComponent", []() {return std::make_unique<UIPanelComponent>(); });
		ComponentRegistry::RegisterComponent("UIQuitComponent", []() { return std::make_unique<UIQuitComponent>(); });
		ComponentRegistry::RegisterComponent("TrackerComponent", []() { return std::make_unique<TrackerComponent>(); });
	}

	void RegisterEngineBehaviours()
	{
		BehaviourRegistry::RegisterBehaviour("ScriptBehaviour", []() { return std::make_unique<ScriptBehaviour>(); });
	    BehaviourRegistry::RegisterBehaviour("AudioBehaviour", []() { return std::make_unique<AudioBehaviour>(); });
		BehaviourRegistry::RegisterBehaviour("PauseBehaviour", [](){ return std::make_unique<PauseBehaviour>(); });
	}
}