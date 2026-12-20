#include "PodComponent.hpp"
#include <SceneSystem/Node.hpp>
#include <SceneSystem/Scene.hpp>
#include <SceneSystem/Serialization/SerializationContext.hpp>
#include <SceneSystem/Behaviours/PodBehaviour.hpp>
#include <SceneSystem/Components/Render/CameraComponent.hpp>
#include <SceneSystem/Components/ScriptComponent.hpp>
#include <Editor/NodeSlot.hpp>
#include <GameInput.hpp>
#include <Time.hpp>
#include <MeshComponent.hpp>

using namespace Droplet::Scene;

PodComponent::~PodComponent()
{
	if (auto podBehaviourShared = m_podBehaviour.lock())
	{
		podBehaviourShared->RemovePodComponent(this);
	}
}

void PodComponent::ConstructImpl()
{
	// Search for the PodBehaviour. If none was found, create one.
	auto scene = GetOwner()->GetScene();

	auto podBehaviour = scene->GetBehaviour<PodBehaviour>();
	if (!podBehaviour)
	{
		podBehaviour = std::dynamic_pointer_cast<PodBehaviour>(scene->StartBehaviour("PodBehaviour").lock());
	}

	m_podBehaviour = podBehaviour;

	std::shared_ptr<PodComponent> sharedThis = std::dynamic_pointer_cast<PodComponent>(shared_from_this());
	podBehaviour->AddPodComponent(sharedThis);
}

void PodComponent::UpdateImpl()
{
	/*if (auto podBeh = m_podBehaviour.lock(); podBeh && GetOwner()->GetScene()->GetName() != "PodScene")
	{
		// If the pod scene is not loaded, load it.
		auto podScene = podBeh->GetPodInScene("PodScene");

		std::string currentSceneName = GetOwner()->GetScene()->GetName();
		if (currentSceneName != "PodScene" && currentSceneName != "BoatScene")
		{
			GetScene()->GetSceneManager()->ActivateScene("PodScene");		
		}
	}*/

	if (m_transitionState == Idle)
	{
		GameInput input = GameInput::Get();

		if (auto button = m_transitionButton.GetTarget())
		{
			// If 
			//	1. The transition key was pressed this frame
			//  2. The camera raycasts to the transition button
			//  3. The button is within reach
			// Then trigger the transition

			bool doTransition = true;

			if (!input.KeyPressed(m_transitionButtonKey))
			{
				doTransition = false;
			}

			if (doTransition)
			{
				std::shared_ptr<Node> casterNode = nullptr;

				if (m_playerNode.GetTarget())
				{
					casterNode = m_playerNode.GetTarget();
				}
				else if (m_droneNode.GetTarget())
				{
					casterNode = m_droneNode.GetTarget();
				}

				std::shared_ptr<CameraComponent> camera = nullptr;
				if (casterNode)
				{
					camera = casterNode->GetComponentInChildren<CameraComponent>(true);
				}

				if (!camera)
				{
					doTransition = false;
				}
				else
				{
					Math::Ray ray = camera->GetCamera().GetRay();

					Math::RayHit hit = button->GetBounds()->Raycast(ray, button->GetTransform().GetMatrix(Transform::Space::World));

					if (!hit.didHit || hit.distance > m_transitionButtonReach)
					{
						doTransition = false;
					}
				}
			}

			if (doTransition)
			{
				OnTransitionFromThisPod();
			}
		}
	}
	else
	{
		float prevDoorTimer = m_doorTimer;
		m_doorTimer -= Time::Get().GetDeltaTime();

		if (m_transitionState == ClosingDoor)
		{
			if (m_doorTimer <= 0.0f)
			{
				m_transitionState = Idle;
				if (auto podBehaviourShared = m_podBehaviour.lock())
				{
					podBehaviourShared->BeginTransition(m_targetSceneName, GetOwner()->GetScene());
				}
			}
		}
		else if (m_transitionState == OpeningDoor)
		{
			if (prevDoorTimer > m_timeToOpenDoor && m_doorTimer <= m_timeToOpenDoor)
			{
				if (m_doorNode.GetTarget())
				{
					std::weak_ptr<ScriptComponent> doorScriptComponent = m_doorNode.GetTarget()->GetComponent<ScriptComponent>();
					if (auto doorScript = doorScriptComponent.lock())
					{
						doorScript->Call("OpenDoor", m_timeToOpenDoor);
					}
				}
			}

			if (m_doorTimer <= 0.0f)
			{
				m_transitionState = Idle;
			}
		}
	}
}

void PodComponent::RenderUIImpl()
{
#ifdef _EDITOR

	float buttonWidth = ImGui::GetContentRegionAvail().x;

	std::weak_ptr<Node> playerNode = m_playerNode.GetTarget();
	if (Editor::NodeSlot("Player", playerNode, ImVec2(buttonWidth, 0)))
	{
		m_playerNode.SetTarget(playerNode.lock());
	}

	std::weak_ptr<Node> droneNode = m_droneNode.GetTarget();
	if (Editor::NodeSlot("Drone", droneNode, ImVec2(buttonWidth, 0)))
	{
		m_droneNode.SetTarget(droneNode.lock());
	}

	std::weak_ptr<Node> buttonNode = m_transitionButton.GetTarget();
	if (Editor::NodeSlot("Button", buttonNode, ImVec2(buttonWidth, 0)))
	{
		m_transitionButton.SetTarget(buttonNode.lock());
	}

	std::weak_ptr<Node> doorNode = m_doorNode.GetTarget();
	if (Editor::NodeSlot("Door", doorNode, ImVec2(buttonWidth, 0)))
	{
		m_doorNode.SetTarget(doorNode.lock());
	}

	std::weak_ptr<Node> deathUINode = m_deathUINode.GetTarget();
	if (Editor::NodeSlot("Death UI", deathUINode, ImVec2(buttonWidth, 0)))
	{
		m_deathUINode.SetTarget(deathUINode.lock());
	}

	std::weak_ptr<Node> monitorNode = m_monitorNode.GetTarget();
	if (Editor::NodeSlot("Monitor", monitorNode, ImVec2(buttonWidth, 0)))
	{
		m_monitorNode.SetTarget(monitorNode.lock());
	}

	ImGui::InputText("Target Scene Name", &m_targetSceneName);

	ImGui::DragFloat("Button Reach", &m_transitionButtonReach, 0.05f, 0.2f);

	ImGui::Checkbox("Has Transition Period", &m_hasTransitionPeriod);

	if (m_hasTransitionPeriod)
	{
		ImGui::DragFloat("Time to Close Door", &m_timeToCloseDoor, 0.05f, 0.1f);
		ImGui::DragFloat("Time to Open Door", &m_timeToOpenDoor, 0.05f, 0.1f);
		ImGui::DragFloat("Buffer Time", &m_bufferTime, 0.05f, 0.0f);
	}

	if (ImGui::Button("Transition"))
	{
		OnTransitionFromThisPod();
	}
#endif
}

nlohmann::json PodComponent::SerializeImpl()
{
	nlohmann::json json;

	json["targetSceneName"] = m_targetSceneName;

	if (m_playerNode.GetTarget())
	{
		json["player"] = m_playerNode.GetTarget()->GetID();
	}

	if (m_droneNode.GetTarget())
	{
		json["drone"] = m_droneNode.GetTarget()->GetID();
	}

	if (m_transitionButton.GetTarget())
	{
		json["button"] = m_transitionButton.GetTarget()->GetID();
	}

	if (m_doorNode.GetTarget())
	{
		json["door"] = m_doorNode.GetTarget()->GetID();
	}

	if (m_deathUINode.GetTarget())
	{
		json["deathUI"] = m_deathUINode.GetTarget()->GetID();
	}

	if (m_monitorNode.GetTarget())
	{
		json["monitor"] = m_monitorNode.GetTarget()->GetID();
	}

	json["reach"] = m_transitionButtonReach;

	json["hasTransitionPeriod"] = m_hasTransitionPeriod;

	if (m_hasTransitionPeriod)
	{
		json["timeToCloseDoor"] = m_timeToCloseDoor;
		json["timeToOpenDoor"] = m_timeToOpenDoor;
		json["bufferTime"] = m_bufferTime;
	}

	return json;
}

void PodComponent::DeserializeImpl(const nlohmann::json p_compJson)
{
	if (p_compJson.contains("targetSceneName"))
	{
		m_targetSceneName = p_compJson["targetSceneName"].get<std::string>();
	}

	if (p_compJson.contains("player"))
	{
		SceneObjectID playerID;
		playerID.nodeID = p_compJson["player"].get<uint64_t>();
		m_playerNode.SetSerializedID(playerID);
	}

	if (p_compJson.contains("drone"))
	{
		SceneObjectID droneID;
		droneID.nodeID = p_compJson["drone"].get<uint64_t>();
		m_droneNode.SetSerializedID(droneID);
	}

	if (p_compJson.contains("button"))
	{
		SceneObjectID buttonID;
		buttonID.nodeID = p_compJson["button"].get<uint64_t>();
		m_transitionButton.SetSerializedID(buttonID);
	}

	if (p_compJson.contains("door"))
	{
		SceneObjectID doorID;
		doorID.nodeID = p_compJson["door"].get<uint64_t>();
		m_doorNode.SetSerializedID(doorID);
	}

	if (p_compJson.contains("deathUI"))
	{
		SceneObjectID deathUIID;
		deathUIID.nodeID = p_compJson["deathUI"].get<uint64_t>();
		m_deathUINode.SetSerializedID(deathUIID);
	}

	if (p_compJson.contains("monitor"))
	{
		SceneObjectID monitorID;
		monitorID.nodeID = p_compJson["monitor"].get<uint64_t>();
		m_monitorNode.SetSerializedID(monitorID);
	}

	if (p_compJson.contains("reach"))
	{
		m_transitionButtonReach = p_compJson["reach"].get<float>();
	}

	if (p_compJson.contains("hasTransitionPeriod"))
	{
		m_hasTransitionPeriod = p_compJson["hasTransitionPeriod"].get<bool>();
	}

	if (p_compJson.contains("timeToCloseDoor"))
	{
		m_timeToCloseDoor = p_compJson["timeToCloseDoor"].get<float>();
	}

	if (p_compJson.contains("timeToOpenDoor"))
	{
		m_timeToOpenDoor = p_compJson["timeToOpenDoor"].get<float>();
	}

	if (p_compJson.contains("bufferTime"))
	{
		m_bufferTime = p_compJson["bufferTime"].get<float>();
	}
}

void PodComponent::ResolveReferences(SerializationContext &p_context)
{
	auto player = p_context.FindNode(m_playerNode.serializedID.nodeID);
	if (player)
	{
		m_playerNode.SetTarget(player);
	}

	auto drone = p_context.FindNode(m_droneNode.serializedID.nodeID);
	if (drone)
	{
		m_droneNode.SetTarget(drone);
	}

	auto button = p_context.FindNode(m_transitionButton.serializedID.nodeID);
	if (button)
	{
		m_transitionButton.SetTarget(button);
	}

	auto door = p_context.FindNode(m_doorNode.serializedID.nodeID);
	if (door)
	{
		m_doorNode.SetTarget(door);
	}

	auto deathUI = p_context.FindNode(m_deathUINode.serializedID.nodeID);
	if (deathUI)
	{
		m_deathUINode.SetTarget(deathUI);
	}

	auto monitor = p_context.FindNode(m_monitorNode.serializedID.nodeID);
	if (monitor)
	{
		m_monitorNode.SetTarget(monitor);
	}
}

void PodComponent::OnTransitionToThisPod()
{
	if (!m_hasTransitionPeriod)
	{
		return;
	}

	m_transitionState = OpeningDoor;
	m_doorTimer = m_timeToOpenDoor + m_bufferTime;

	if (!m_doorNode.GetTarget())
	{
		return;
	}

	std::weak_ptr<ScriptComponent> doorScriptComponent = m_doorNode.GetTarget()->GetComponent<ScriptComponent>();
	if (auto doorScript = doorScriptComponent.lock())
	{
		doorScript->Call("SetDoorClosed");
	}
}

void PodComponent::OnTransitionFromThisPod()
{
	if (!m_hasTransitionPeriod)
	{
		if (auto podBehaviourShared = m_podBehaviour.lock())
		{
			podBehaviourShared->BeginTransition(m_targetSceneName, GetOwner()->GetScene());
		}

		return;
	}

	m_transitionState = ClosingDoor;
	m_doorTimer = m_timeToCloseDoor + m_bufferTime;

	std::weak_ptr<ScriptComponent> doorScriptComponent = m_doorNode.GetTarget()->GetComponent<ScriptComponent>();
	if (auto doorScript = doorScriptComponent.lock())
	{
		doorScript->Call("CloseDoor", m_timeToCloseDoor);
	}
}

void PodComponent::TriggerDeath(std::shared_ptr<Node> p_drone)
{
	if (!GetOwner())
	{
		std::print("PodComponent::TriggerDeath: GetOwner() is nullptr.\n");
		return;
	}

	if (!GetOwner()->GetScene())
	{
		std::print("PodComponent::TriggerDeath: GetOwner()->GetScene() is nullptr.\n");
		return;
	}

	if (!p_drone)
	{
		std::print("PodComponent::TriggerDeath (Scene: {}): p_drone is nullptr.\n", GetOwner()->GetScene()->GetName()); 
		return;
	}

	m_respawnSceneName = p_drone->GetScene()->GetName();

	std::shared_ptr<CameraComponent> deathUICamera = nullptr;
	std::shared_ptr<ScriptComponent> deathScreenScript = nullptr;
	if (auto deathUINode = m_deathUINode.GetTarget())
	{
		deathUINode->SetActiveSelf(true);

		if (deathUICamera = deathUINode->GetComponent<CameraComponent>(); !deathUICamera)
		{
			std::print("PodComponent::TriggerDeath (Scene: {}): Death UI node does not have a CameraComponent.\n", deathUINode->GetScene()->GetName());
			return;
		}

		if (deathScreenScript = deathUINode->GetScriptComponent("DeathScreen"); !deathScreenScript)
		{
			std::print("PodComponent::TriggerDeath (Scene: {}): Death UI node does not have a DeathScreen script.\n", deathUINode->GetScene()->GetName());
			return;
		}
	}
	else
	{
		std::print("PodComponent::TriggerDeath (Scene: {}): Death UI node is not set.\n", GetOwner()->GetScene()->GetName());
		return;
	}

	deathScreenScript->Call("OnDeath");

	std::shared_ptr<MeshComponent> monitorMesh = nullptr;
	if (auto monitorNode = m_monitorNode.GetTarget())
	{
		auto monitorParent = monitorNode->GetParent().lock();
		auto monitorMeshNode = monitorParent->GetChildByName("MonitorScreen");

		if (monitorMesh = monitorMeshNode->GetComponent<MeshComponent>(); !monitorMesh)
		{
			std::print("PodComponent::TriggerDeath (Scene: {}): Monitor node does not have a MeshComponent.\n", monitorMeshNode->GetScene()->GetName());
			return;
		}

		if (auto monitorScript = monitorNode->GetScriptComponent("PodMonitor"))
		{
			monitorScript->SetActiveSelf(false);
		}
		else
		{
			std::print("PodComponent::TriggerDeath (Scene: {}): Monitor node does not have a PodMonitor script.\n", monitorNode->GetScene()->GetName());
			return;
		}
	}
	else
	{
		std::print("PodComponent::TriggerDeath (Scene: {}): Monitor node is not set.\n", GetOwner()->GetScene()->GetName());
		return;
	}

	deathUICamera->GetOwner()->SetActiveSelf(true);

	// Set the monitor texture to the death UI camera's render target
	monitorMesh->ShowCamera(*deathUICamera, deathUICamera->GetOwner()->GetName());

	// Reload the divesite scene
	auto sceneManager = GetOwner()->GetScene()->GetSceneManager();
	sceneManager->UnloadScene(m_respawnSceneName);
	sceneManager->LoadFromFileAsync(ROOT_PATH "/GameData/Scenes/" + m_respawnSceneName + ".json");
}

void PodComponent::TriggerRespawn()
{
	// Activate the divesite scene
	auto sceneManager = GetOwner()->GetScene()->GetSceneManager();
	sceneManager->ActivateScene(m_respawnSceneName);

	if (auto deathUINode = m_deathUINode.GetTarget())
	{
		deathUINode->SetActiveSelf(false);
	}
	else
	{
		std::print("PodComponent::TriggerRespawn (Scene: {}): Death UI node is not set.\n", GetOwner()->GetScene()->GetName());
		return;
	}

	auto monitorScript = m_monitorNode.GetTarget()->GetScriptComponent("PodMonitor");
	if (monitorScript)
	{
		monitorScript->SetActiveSelf(true);
		monitorScript->Call("OnSpawn");
		monitorScript->Call("ReInitTargetScene", m_respawnSceneName);
	}
	else
	{
		std::print("PodComponent::TriggerRespawn (Scene: {}): Monitor node does not have a PodMonitor script.\n", GetOwner()->GetScene()->GetName());
		return;
	}

	m_respawnSceneName = "";
}
