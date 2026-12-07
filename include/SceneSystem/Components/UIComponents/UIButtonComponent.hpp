#pragma once

#include<SceneSystem/Components/UIElementComponent.hpp>
namespace Droplet::Scene
{
	class UIButtonComponent : public UIElementComponent
	{
	public:
		[[nodiscard]] std::string_view GetTypeName() const override { return "UIButtonComponent"; }
	protected:

	private:

	};
}

