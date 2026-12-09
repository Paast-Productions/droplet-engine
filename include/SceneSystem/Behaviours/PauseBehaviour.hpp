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
		void EnablePausing(bool p_enable);
		void SetPaused(bool p_paused);
		
	protected:
		void PreUpdateImpl() override;
		void RenderUIImpl() override;
		
		nlohmann::json SerializeImpl() override;
		void DeserializeImpl(const nlohmann::json p_behJson) override;
		
	private:
		[[nodiscard]] std::shared_ptr<Node> FindPauseMenu() const;
		
		std::string m_pauseMenuPrefab = "PauseMenu.json";
		bool m_isPaused = false;
		
		bool m_enablePausing = true;
		// TODO: Allow for switching of which key acts as the pause button
	};
}
