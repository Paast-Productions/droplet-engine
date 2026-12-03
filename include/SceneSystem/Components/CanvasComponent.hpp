#pragma once
#include <SceneSystem/Component.hpp>


namespace Droplet::Scene
{
	class UIElementComponent;

	struct CanvasRect
	{
		glm::vec2 position;
		glm::vec2 size;
	};

	class CanvasComponent : public Component
	{
	public:
		CanvasComponent() = default;
		~CanvasComponent() = default;


		[[nodiscard]] std::string_view GetTypeName() const override
		{
			return "CanvasComponent";
		}

		void SetRect(const CanvasRect &p_rect) { m_rect = p_rect; }
		const CanvasRect &GetRect() { return m_rect; }

		void GatherElements(std::vector<UIElementComponent> &p_element);

	protected:

	private:
		
		CanvasRect m_rect;
		//Used to sort the drawing order, background behind the foreground
		int32_t m_sortingOrder = 0;

	};
}

