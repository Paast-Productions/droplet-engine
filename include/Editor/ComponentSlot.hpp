#pragma once
#ifndef _GAME

#include <memory>
#include <functional>
#include <string>
#include <type_traits>
#include <ImGui/imgui.h>
#include <SceneSystem/Component.hpp>

namespace Droplet::Editor
{
	bool ComponentSlotImpl(
		const char *p_label,
		std::weak_ptr<Droplet::Scene::Component> &p_component,
		ImVec2 p_buttonSize,
		const std::function<bool(const std::shared_ptr<Droplet::Scene::Component> &)> &p_acceptComponent);

	bool ComponentSlotByType(
		const char *p_label,
		std::weak_ptr<Droplet::Scene::Component> &p_component,
		const std::string &p_componentType,
		ImVec2 p_buttonSize = ImVec2(0, 0));

	/// @brief Displays a slot that accepts a dropped component of type T.
	/// Dropping a node searches it and its descendants for matching components.
	template<typename T>
	bool ComponentSlot(
		const char *p_label,
		std::weak_ptr<T> &p_component,
		ImVec2 p_buttonSize = ImVec2(0, 0))
	{
		static_assert(std::is_base_of_v<Droplet::Scene::Component, T>,
			"T must derive from Scene::Component.");

		std::weak_ptr<Droplet::Scene::Component> component = p_component;
		const bool changed = ComponentSlotImpl(
			p_label,
			component,
			p_buttonSize,
			[](const std::shared_ptr<Droplet::Scene::Component> &candidate)
			{
				return static_cast<bool>(std::dynamic_pointer_cast<T>(candidate));
			});

		if (changed)
		{
			p_component = std::dynamic_pointer_cast<T>(component.lock());
		}

		return changed;
	}
}

#endif
