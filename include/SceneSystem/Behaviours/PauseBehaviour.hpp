#pragma once

#include <SceneSystem/Behaviour.hpp>

namespace Droplet::Scene
{
	class PauseBehaviour : public Behaviour
	{
	public:
		PauseBehaviour() = default;
		
		std::string_view GetTypeName() override { return "PauseBehaviour"; }
		
		[[nodiscard]] bool IsPaused() const { return m_isPaused; }
		
	protected:
		void PreUpdateImpl() override;
		void RenderUIImpl() override;
		
		nlohmann::json SerializeImpl() override;
		void DeserializeImpl(const nlohmann::json p_behJson) override;
		
	private:
		[[nodiscard]] std::shared_ptr<Node> FindPauseMenu() const;
		void SetPaused(bool p_paused);
		
		std::string m_pauseMenuPrefab = "PauseMenu.json";
		bool m_isPaused = false;
	};
}
