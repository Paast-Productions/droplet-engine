#pragma once

#include <json/json.hpp>

#include <SceneSystem/Scene.hpp>
#include <SceneSystem/Component.hpp>
#include <SceneSystem/Node.hpp>

#include "Debug/Logger.hpp"

#include <type_traits>

namespace Droplet::Scene
{
	class Node;
	class Component;

	/// @brief Allows components to have references
	/// The serialization context maps newly deserialized nodes and components.
	/// Allowing components to find the objects they were serializing, 
	/// since nodeID can be changed between loads depending on what was created before mapping the serialized IDs neccessary to keep track of the desired object
	/// 
	class SerializationContext
	{
	public:
		/// @brief Maps a node and its serialized ID
		/// 
		/// Registers a node and its ID to be mapped and referenced later
		/// 
		/// @param p_nodeID The serialized ID
		/// @param p_node The newly deserialized node
		void RegisterNode(std::uint64_t p_nodeID,  std::shared_ptr<Node> p_node);

		/// @brief Registers a component and maps it to be referenced during the resolve stage
		/// @param p_nodeID The nodeID the component is attached to
		/// @param p_componentID the component ID
		/// @param p_component The newly deserialized component
		void RegisterComponent(std::uint64_t p_nodeID, std::uint64_t p_componentID, std::shared_ptr<Component> p_component);


		/// @brief Finds a node in the map by its serialized ID
		/// @param p_nodeID The SerializedID
		/// @return returns the newly deserialized created node
		std:: shared_ptr<Node> FindNode(std::uint64_t p_nodeID);

		/// @brief Finds a component in the map by the nodeId and ComponentID
		/// @param p_nodeID serialized nodeID the component was attached to
		/// @param p_componentID The serialized component ID
		/// @return Returns the newly deserialized component
		std::shared_ptr<Component> FindComponent(std::uint64_t p_nodeID, std::uint64_t p_componentID);

		/// @brief Iterates through all the deserialized components and calls resolve reference on them all
		void ResolveAllReferences();

	private:

		/// @brief Mapping of serialized ID and the created Node
		std::unordered_map<std::uint64_t, std::weak_ptr<Node>> m_nodes;
		/// @brief Mapping of the created Component, it's serialized ID, and the nodes serialized id the component is attached to
		std::unordered_map<std::uint64_t, std::unordered_map<std::uint64_t, std::weak_ptr<Component>>> m_components;
		/// @brief A vector of the created components this scene
		std::vector<std::weak_ptr<Component>> m_registeredComponents;
	};
};

template<typename T>
SceneObjectID SceneReference<T>::GetSavedID() const
{
	const std::shared_ptr<T> target = GetTarget();
	if (!target)
	{
		return serializedID; // keeps an ID that did not resolve, so it survives a save
	}

	if constexpr (std::is_same_v<T, Droplet::Scene::Node>)
	{
		return SceneObjectID { .nodeID = target->GetSerializedID() };
	}
	else
	{
		const std::shared_ptr<Droplet::Scene::Node> owner = target->GetOwner();
		
		return owner 
		? SceneObjectID {
			.nodeID = owner->GetSerializedID(), 
			.componentID = target->GetID() } 
		: SceneObjectID{};
	}
}

template<typename T>
void SceneReference<T>::ResolveReferences(Droplet::Scene::SerializationContext &p_context)
{
	if constexpr (std::is_same_v<T, Droplet::Scene::Node>)
	{
		if (auto target = p_context.FindNode(serializedID.nodeID))
		{
			SetTarget(target);
		}
		else
		{
			resolvedObject.reset();
		}
	}
	else if constexpr (std::is_base_of_v<Droplet::Scene::Component, T>)
	{
		if (auto target = std::dynamic_pointer_cast<T>(
			p_context.FindComponent(serializedID.nodeID, serializedID.componentID)))
		{
			SetTarget(target);
		}
		else
		{
			resolvedObject.reset();
		}
	}
	else
	{
		static_assert(std::is_same_v<T, Droplet::Scene::Node> ||
			std::is_base_of_v<Droplet::Scene::Component, T>,
			"SceneReference only supports Node and Component types.");
	}
}
