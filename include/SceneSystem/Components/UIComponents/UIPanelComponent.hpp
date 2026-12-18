#pragma once

#include<SceneSystem/Components/UIElementComponent.hpp>
namespace Droplet::Scene
{
	class UIPanelComponent : public UIElementComponent
	{
	public:
		[[nodiscard]] std::string_view GetTypeName() const override { return "UIPanelComponent"; }
	protected:

	private:

	};
}