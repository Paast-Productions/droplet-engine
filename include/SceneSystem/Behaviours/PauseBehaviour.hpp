#pragma once

#include <SceneSystem/Behaviour.hpp>

namespace Droplet::Scene
{
	class PauseBehaviour : public Behaviour
	{
	public:
		PauseBehaviour() = default;
		
		std::string_view GetTypeName() override { return "PauseBehaviour"; }
		
		/// @brief Check if the GamePaused flag is set
		[[nodiscard]] bool IsPaused() const { return EngineFlagsOwner::IsUpdateFlagSet(UpdateFlags::GamePaused); }
		
		/// @brief Toggle if pausing the game is enabled
		void EnablePausing(bool p_enable);
		
		/// @brief Set whether the game is paused
		void SetPaused(bool p_paused);
		
		/// @brief Check if the game can pause at the moment
		/// @return Boolean representing if the game can be paused
		bool CanPause() const { return m_pausingEnabled; }
		
	protected:
		void PreUpdateImpl() override;
		void RenderUIImpl() override;
		
		nlohmann::json SerializeImpl() override;
		void DeserializeImpl(const nlohmann::json p_behJson) override;
		
		// we override this because the pause behavior always should run
		bool GetUpdateWhilePaused() const override { return true; }
		
	private:
		/// @brief Check the scene hierarchy to get a pointer to the pause menu prefab
		/// @note The pause menu prefab is set via the GUI
		[[nodiscard]] std::shared_ptr<Node> FindPauseMenu() const;
		
		std::string m_pauseMenuPrefab = "PauseMenu.json";
		
		bool m_pausingEnabled = true;
		// TODO: Allow for switching of which key acts as the pause button
	};
}
