#pragma once

#include <SceneSystem/Component.hpp>

namespace Droplet::Scene 
{
	class UIQuitComponent : public Component
	{
	public:
		std::string_view GetTypeName() const override { return "UIQuitComponent"; }
		
		void Quit();
	};
}