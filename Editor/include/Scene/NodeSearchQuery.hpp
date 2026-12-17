#pragma once

#include <Common/DrawLayer.hpp>
#include <SceneSystem/Physics/CollisionLayer.hpp>
#include <string>
#include <vector>

namespace Droplet::Scene
{
    class Node;
}

namespace Droplet::Editor
{
    /// @brief Requires a value inside a component's serialized data to equal a given value.
    struct NodeSearchValueCriterion
    {
        /// @brief Dot-separated path into the component's data, e.g. "position.x" or "layers.0".
        std::string path;

        /// @brief Expected value. Parsed as JSON when possible, otherwise compared as a plain string.
        std::string value;
    };

    /// @brief Requires a node to have a component of the given type whose data satisfies all value criteria.
    struct NodeSearchComponentCriterion
    {
        /// @brief Type name of the component, as registered in the ComponentRegistry.
        std::string typeName;

        std::vector<NodeSearchValueCriterion> values;
    };

    /// @brief Criteria used by the advanced node search in the hierarchy window. All active criteria must match.
    struct NodeSearchQuery
    {
        /// @brief Nodes must be on at least one of these draw layers. None disables the criterion.
        Common::DrawLayer drawLayers = Common::DrawLayer::None;

        /// @brief Nodes must share at least one of these collision layers. None disables the criterion.
        CollisionLayer collisionLayers = CollisionLayer::None;

        std::vector<NodeSearchComponentCriterion> components;

        /// @brief Whether no criteria are active, in which case every node matches.
        [[nodiscard]] bool IsEmpty() const;

        /// @brief Checks whether a node satisfies all active criteria.
        [[nodiscard]] bool Matches(const Droplet::Scene::Node &p_node) const;
    };
}
