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
		
	private:
		bool m_isPaused = false;
	};
}
