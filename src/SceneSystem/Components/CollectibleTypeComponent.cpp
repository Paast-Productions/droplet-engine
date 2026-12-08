#include "CollectibleTypeComponent.hpp"
#include <print>

using namespace Droplet::Scene;

void CollectibleTypeComponent::SetCollectibleType(CollectibleType p_collectibleType)
{
    m_collectibleType = p_collectibleType;
}

CollectibleType CollectibleTypeComponent::GetCollectibleType() const
{
    return m_collectibleType;
}

void CollectibleTypeComponent::SetItemId(Game::ItemId p_itemId)
{
	m_itemId = p_itemId;
}

Droplet::Game::ItemId CollectibleTypeComponent::GetItemId() const
{
    return m_itemId;
}

void Droplet::Scene::CollectibleTypeComponent::SetAmount(int p_amount)
{
    m_amount = p_amount;
}

int CollectibleTypeComponent::GetAmount() const
{
	return m_amount;
}

void Droplet::Scene::CollectibleTypeComponent::StartImpl()
{

}

void Droplet::Scene::CollectibleTypeComponent::UpdateImpl()
{
}

void CollectibleTypeComponent::RenderUIImpl()
{
#ifdef _EDITOR
    const char *collectibleTypes[] =
    {
        "Fish",
        "Upgrade",
        "Broken Part"
    };

    int currentType = static_cast<int>(m_collectibleType);

    if (ImGui::Combo(
        "Collectible Type",
        &currentType,
        collectibleTypes,
        IM_ARRAYSIZE(collectibleTypes)))
    {
        m_collectibleType = static_cast<CollectibleType>(currentType);
        SetCollectibleType(m_collectibleType);
    }


    ImGui::Separator();

    const char *itemNames[] =
    {
        "Wood",
        "Stone",
        "Steel",
        "Metal",
        "Copper",
        "Tin",
        "Lead",
        "Goo",
        "Broken Engine Part",
        "Repaired Engine Part",
        "Antenna1",
        "Antenna2",
        "Hull1",
        "Hull2",
        "Jets",
        "Heater",
        "HeatSink"
    };

    Game::ItemId itemIds[] =
    {
        Game::Items::Wood,
        Game::Items::Stone,
        Game::Items::Steel,
        Game::Items::Metal,
        Game::Items::Copper,
        Game::Items::Tin,
        Game::Items::Lead,
        Game::Items::Goo,
        Game::Items::BrokenEnginePart,
        Game::Items::RepairedEnginePart,
        Game::Items::RangeUpgrade,
        Game::Items::RangeUpgrade2,
        Game::Items::PressureUpgrade,
        Game::Items::PressureUpgrade2,
        Game::Items::FreezeUpgrade,
        Game::Items::HeatUpgrade
    };

    int currentItem = -1;

    for (int i = 0; i < IM_ARRAYSIZE(itemIds); ++i)
    {
        if (m_itemId == itemIds[i])
        {
            currentItem = i;
            break;
        }
    }

    if (ImGui::Combo(
        "Item",
        &currentItem,
        itemNames,
        IM_ARRAYSIZE(itemNames)))
    {
        if (currentItem >= 0)
        {
            m_itemId = itemIds[currentItem];
        }
    }

    ImGui::InputInt("Amount", &m_amount);
#endif
}

nlohmann::json Droplet::Scene::CollectibleTypeComponent::SerializeImpl()
{
    return {
            {"collectibleType", m_collectibleType},
            {"itemId", m_itemId.value},
            {"amount", m_amount}
    };
}

void Droplet::Scene::CollectibleTypeComponent::DeserializeImpl(const nlohmann::json p_compJson)
{
	if (p_compJson.contains("collectibleType"))
	{
		m_collectibleType = p_compJson["collectibleType"].get<CollectibleType>();
	}
	if (p_compJson.contains("itemId"))
	{
		m_itemId = Game::ItemId(p_compJson["itemId"].get<int>());
	}
	if (p_compJson.contains("amount"))
	{
		m_amount = p_compJson["amount"].get<int>();
	}
}
