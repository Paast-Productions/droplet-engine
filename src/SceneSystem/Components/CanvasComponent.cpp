#include "CanvasComponent.hpp"
#include <SceneSystem/Node.hpp>

void Droplet::Scene::CanvasComponent::GatherElements(std::vector<UIElementComponent> &p_element)
{
	auto owner = GetOwner();
	if (!owner)
	{
		return;
	}

	auto children = owner->GetChildren();
}
