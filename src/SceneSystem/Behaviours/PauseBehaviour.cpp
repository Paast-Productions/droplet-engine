#include "PauseBehaviour.hpp"

#include "GameInput.hpp"

void Droplet::Scene::PauseBehaviour::PreUpdateImpl()
{
	GameInput &gameInput = GameInput::Get();
	
	if (gameInput.KeyPressed(Key::KeyEscape))
	{
		m_isPaused = !m_isPaused;
		
		// TODO: Reset the cursor to the middle of the window.
		gameInput.LockCursor(!m_isPaused, gameInput.GetCursorX(), gameInput.GetCursorY());
		EngineFlagsOwner::SetUpdateFlagBits(UpdateFlags::GamePaused, m_isPaused);
		
		// TODO: Show a pause menu
	}
}
