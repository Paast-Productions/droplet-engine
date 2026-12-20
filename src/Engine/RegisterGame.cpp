#include <RegisterGame.hpp>

#include <SceneSystem/ComponentRegistry.hpp>
#include <SceneSystem/BehaviourRegistry.hpp>

#include <SceneSystem/Components/HealthComponent.hpp>
#include <SceneSystem/Components/PlayerComponent.hpp>
#include <SceneSystem/Components/HazardComponent.hpp>
#include <SceneSystem/Components/InteractableComponent.hpp>
#include <SceneSystem/Components/PodComponent.hpp>
#include <SceneSystem/Components/LadderComponent.hpp>
#include <SceneSystem/Components/CollectibleTypeComponent.hpp>

#include <SceneSystem/Components/BoidsComponent.hpp>
#include <SceneSystem/Components/NavComponent.hpp>

#include <SceneSystem/Behaviours/PlayerBehaviour.hpp>
#include <SceneSystem/Behaviours/PodBehaviour.hpp>
#include <SceneSystem/Behaviours/LadderBehaviour.hpp>

using namespace Droplet::Scene;

namespace Droplet::Game
{
	void RegisterGameComponents()
	{
		ComponentRegistry::RegisterComponent("HealthComponent", []() { return std::make_unique<HealthComponent>(); });
		ComponentRegistry::RegisterComponent("PlayerComponent", []() { return std::make_unique<PlayerComponent>(); });
		ComponentRegistry::RegisterComponent("HazardComponent", []() { return std::make_unique<HazardComponent>(); });
		ComponentRegistry::RegisterComponent("InteractableComponent", []() { return std::make_unique<InteractableComponent>(); });
		ComponentRegistry::RegisterComponent("PodComponent", []() { return std::make_unique<PodComponent>(); });
		ComponentRegistry::RegisterComponent("LadderComponent", []() { return std::make_unique<LadderComponent>(); });
		ComponentRegistry::RegisterComponent("CollectibleTypeComponent", []() { return std::make_unique<CollectibleTypeComponent>(); });
		ComponentRegistry::RegisterComponent("BoidsComponent", []() { return std::make_unique<BoidsComponent>(); });
		ComponentRegistry::RegisterComponent("NavComponent", []() { return std::make_unique<NavComponent>(); });
	}

	void RegisterGameBehaviours()
	{
		BehaviourRegistry::RegisterBehaviour("PlayerBehaviour", []() { return std::make_unique<PlayerBehaviour>(); });
		BehaviourRegistry::RegisterBehaviour("PodBehaviour", []() { return std::make_unique<PodBehaviour>(); });
		BehaviourRegistry::RegisterBehaviour("LadderBehaviour", []() { return std::make_unique<LadderBehaviour>(); });
	}
}
 