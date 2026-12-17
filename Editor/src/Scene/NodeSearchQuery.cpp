#include "NodeSearchQuery.hpp"

#include <Core/Layer.hpp>
#include <SceneSystem/Component.hpp>
#include <SceneSystem/Node.hpp>
#include <json/json.hpp>

#include <charconv>
#include <string_view>

using namespace Droplet::Editor;
using namespace Droplet::Scene;

namespace
{
    /// @brief Follows a dot-separated path through JSON objects and arrays. Returns nullptr if the path does not exist.
    const nlohmann::json *ResolvePath(const nlohmann::json &p_json, std::string_view p_path)
    {
        if (p_path.empty())
        {
            return &p_json;
        }

        const nlohmann::json *current = &p_json;
        size_t start = 0;

        while (true)
        {
            const size_t dot = p_path.find('.', start);
            const std::string_view token = p_path.substr(start, dot == std::string_view::npos ? std::string_view::npos : dot - start);

            if (current->is_object())
            {
                auto it = current->find(std::string(token));
                if (it == current->end())
                {
                    return nullptr;
                }
                current = &*it;
            }
            else if (current->is_array())
            {
                size_t index = 0;
                const auto [end, error] = std::from_chars(token.data(), token.data() + token.size(), index);
                if (error != std::errc() || end != token.data() + token.size() || index >= current->size())
                {
                    return nullptr;
                }
                current = &(*current)[index];
            }
            else
            {
                return nullptr;
            }

            if (dot == std::string_view::npos)
            {
                return current;
            }

            start = dot + 1;
        }
    }

    /// @brief Checks whether the JSON value at p_path equals p_expected. Plain strings also match their raw text.
    bool ValueMatches(const nlohmann::json &p_data, const NodeSearchValueCriterion &p_criterion)
    {
        const nlohmann::json *actual = ResolvePath(p_data, p_criterion.path);
        if (!actual)
        {
            return false;
        }

        const nlohmann::json parsed = nlohmann::json::parse(p_criterion.value, nullptr, false);
        if (!parsed.is_discarded() && *actual == parsed)
        {
            return true;
        }

        return actual->is_string() && actual->get_ref<const std::string &>() == p_criterion.value;
    }

    bool IsActiveValueCriterion(const NodeSearchValueCriterion &p_criterion)
    {
        return !p_criterion.path.empty();
    }

    bool ComponentMatches(const Node &p_node, const NodeSearchComponentCriterion &p_criterion)
    {
        for (const auto &component : p_node.GetAllComponents())
        {
            if (component->GetTypeName() != p_criterion.typeName)
            {
                continue;
            }

            const nlohmann::json compJson = component->Serialize();
            const nlohmann::json data = compJson.value("data", nlohmann::json::object());

            bool allValuesMatch = true;
            for (const auto &valueCriterion : p_criterion.values)
            {
                if (IsActiveValueCriterion(valueCriterion) && !ValueMatches(data, valueCriterion))
                {
                    allValuesMatch = false;
                    break;
                }
            }

            if (allValuesMatch)
            {
                return true;
            }
        }

        return false;
    }

    bool IsActiveComponentCriterion(const NodeSearchComponentCriterion &p_criterion)
    {
        return !p_criterion.typeName.empty();
    }
}

bool NodeSearchQuery::IsEmpty() const
{
    if (drawLayers != Common::DrawLayer::None || collisionLayers != CollisionLayer::None)
    {
        return false;
    }

    for (const auto &component : components)
    {
        if (IsActiveComponentCriterion(component))
        {
            return false;
        }
    }

    return true;
}

bool NodeSearchQuery::Matches(const Node &p_node) const
{
    if (drawLayers != Common::DrawLayer::None &&
        !Core::LayerUtility::IsAnyLayerEnabled(p_node.GetDrawLayer(), drawLayers))
    {
        return false;
    }

    if (collisionLayers != CollisionLayer::None &&
        !Core::LayerUtility::IsAnyLayerEnabled(p_node.GetCollisionLayerMask(), collisionLayers))
    {
        return false;
    }

    for (const auto &component : components)
    {
        if (!IsActiveComponentCriterion(component))
        {
            continue;
        }

        if (!ComponentMatches(p_node, component))
        {
            return false;
        }
    }

    return true;
}
