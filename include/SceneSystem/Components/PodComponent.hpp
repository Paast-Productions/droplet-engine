#pragma once
#include <SceneSystem/Component.hpp>
#include <string_view>
#include <memory>
#include <SceneSystem/Scene.hpp>
#include <GameInput.hpp>

namespace Droplet::Scene
{
	class PodBehaviour;

	class PodComponent : public Component
	{
	public:
		~PodComponent();

		[[nodiscard]] std::string_view GetTypeName() const override { return "PodComponent"; }

		std::weak_ptr<Node> GetPlayerNode() const { return m_playerNode.GetTarget(); }
		std::weak_ptr<Node> GetDroneNode() const { return m_droneNode.GetTarget(); }
		std::weak_ptr<Node> GetDeathUINode() const { return m_deathUINode.GetTarget(); }
		std::weak_ptr<Node> GetMonitorNode() const { return m_monitorNode.GetTarget(); }

		std::shared_ptr<Node> GetPlayerNodeShared() const
		{
			return GetPlayerNode().lock();
		}

		std::shared_ptr<Node> GetDroneNodeShared() const
		{
			return GetDroneNode().lock();
		}

		std::shared_ptr<Node> GetDeathUINodeShared() const
		{
			return GetDeathUINode().lock();
		}

		std::shared_ptr<Node> GetMonitorNodeShared() const
		{
			return GetMonitorNode().lock();
		}

		[[nodiscard]] bool IsLeaving() const { return m_transitionState == ClosingDoor; }

		[[nodiscard]] std::string GetTargetSceneName() const { return m_targetSceneName; }
		void SetTargetSceneName(const std::string &p_newTargetScene) { m_targetSceneName = p_newTargetScene; }

		void OnTransitionToThisPod();

		void OnTransitionFromThisPod();

		void TriggerDeath(std::shared_ptr<Node> p_drone);
		void TriggerRespawn();

	protected:
		void ConstructImpl() override;

		void UpdateImpl() override;

		void RenderUIImpl() override;

		[[nodiscard]] nlohmann::json SerializeImpl();
		void DeserializeImpl(const nlohmann::json p_compJson);
		void ResolveReferences(SerializationContext &p_context) override;

	private:
		std::weak_ptr<PodBehaviour> m_podBehaviour;
		SceneReference<Node> m_playerNode;
		SceneReference<Node> m_droneNode;
		SceneReference<Node> m_doorNode;
		SceneReference<Node> m_deathUINode;
		SceneReference<Node> m_monitorNode;

		std::string m_targetSceneName = "";
		std::string m_respawnSceneName = "";

		SceneReference<Node> m_transitionButton;
		float m_transitionButtonReach = 1.0f;
		Key m_transitionButtonKey = Key::KeyE;

		bool m_hasTransitionPeriod = false;
		enum TransitionState
		{
			Idle,
			ClosingDoor,
			OpeningDoor
		} m_transitionState = Idle;
		float m_timeToCloseDoor = 0.5f;
		float m_timeToOpenDoor = 2.0f;
		float m_doorTimer = 0.0f;
		float m_bufferTime = 0.5f;
		
	};
}