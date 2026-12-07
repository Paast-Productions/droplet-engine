#include <SceneSystem/Items/BaseItems.hpp>
#include <SceneSystem/Items/ItemRegistry.hpp>
#include <cassert>

namespace Droplet::Game
{
    void RegisterBaseItems(ItemRegistry &p_registry)
    {
        // Materials
        Items::Wood = p_registry.Register({ "resource:wood", "Wood", 16 });
        Items::Stone = p_registry.Register({ "resource:stone", "Stone", 16 });
        Items::Steel = p_registry.Register({ "resource:steel", "Steel", 16 });
        Items::Metal = p_registry.Register({ "resource:metal", "Metal", 16 });
        Items::Copper = p_registry.Register({ "resource:copper", "Copper", 16 });
        Items::Tin = p_registry.Register({ "resource:tin", "Tin", 16 });
        Items::Goo = p_registry.Register({ "resource:goo", "Goo", 16 });
        Items::BrokenEnginePart = p_registry.Register({ "upgrade:broken_engine_part", "Broken Engine Part", 1 });
		Items::RepairedEnginePart = p_registry.Register({ "upgrade:repaired_engine_part", "Repaired Engine Part", 1 });

        // Upgrade Parts
        Items::Antenna1 = p_registry.Register({ "resource:Antenna1", "Antenna1", 16 });
        Items::Antenna2 = p_registry.Register({ "resource:Antenna2", "Antenna2", 16 });
        Items::Hull1 = p_registry.Register({ "resource:Hull1", "Hull1", 16 });
        Items::Hull2 = p_registry.Register({ "resource:Hull2", "Hull2", 16 });
        Items::Jets = p_registry.Register({ "resource:Jets", "Jets", 16 });
        Items::Heater = p_registry.Register({ "resource:Heater", "Heater", 16 });
        Items::HeatSink = p_registry.Register({ "resource:HeatSink", "HeatSink", 16 });
        
        //Materials
        assert(Items::Wood);
        assert(Items::Stone);
        assert(Items::Steel);
        assert(Items::Metal);
        assert(Items::Copper);
        assert(Items::Tin);
        assert(Items::Goo);
		assert(Items::BrokenEnginePart);
		assert(Items::RepairedEnginePart);

        //Upgrades
        assert(Items::Antenna1);
        assert(Items::Antenna2);
        assert(Items::Hull1);
        assert(Items::Hull2);
        assert(Items::Jets);
        assert(Items::Heater);
        assert(Items::HeatSink);
    }
}