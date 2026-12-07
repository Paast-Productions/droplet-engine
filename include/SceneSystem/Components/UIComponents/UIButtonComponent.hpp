#pragma once

#include<SceneSystem/Components/UIElementComponent.hpp>
namespace Droplet::Scene
{
	class UIButtonComponent : public UIElementComponent
	{
	public:
		[[nodiscard]] std::string_view GetTypeName() const override { return "UIButtonComponent"; }

		///@brief Check if a point is inside a rectangle defined by min and max points.
		bool UpdateInteraction();

		///@brief calulating the buttons raycasting, if the mouse is inside the button's rectangle, it will return true.
		bool Raycast();

		///@brief Get the cursor position normalized to the game view rectangle.
		glm::vec2 GetCursorNormalize();


	protected:

	private:

	};
}

