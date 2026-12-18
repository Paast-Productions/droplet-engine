#include <SceneSystem/Items/BaseItems.hpp>
#include <SceneSystem/Items/ItemRegistry.hpp>
#include <cassert>

namespace Droplet::Game
{
    void RegisterBaseItems(ItemRegistry &p_registry)
    {
        // Materials
        Items::Wood = p_registry.Register({ "resource:wood", "Wood", 99 });
        Items::Metal = p_registry.Register({ "resource:metal", "Metal", 99 });
        Items::Copper = p_registry.Register({ "resource:copper", "Copper", 99 });
        Items::Tin = p_registry.Register({ "resource:tin", "Tin", 99 });
		Items::Goo = p_registry.Register({ "resource:goo", "Goo", 99 });
		Items::ExplosiveShell = p_registry.Register({ "resource:explosiveshell", "ExplosiveShell", 99 });
		Items::Gunpowder = p_registry.Register({ "resource:gunpowder", "Gunpowder", 99 });

        //Items::Stone = p_registry.Register({ "resource:stone", "Stone", 20 });
        //Items::Steel = p_registry.Register({ "resource:steel", "Steel", 20 });
        //Items::Goo = p_registry.Register({ "resource:goo", "Goo", 20 });

        Items::BrokenEnginePart = p_registry.Register({ "upgrade:broken_engine_part", "Broken Engine Part", 99 });
		Items::RepairedEnginePart = p_registry.Register({ "upgrade:repaired_engine_part", "Repaired Engine Part", 99 });

		Items::FreezeUpgrade = p_registry.Register({ "upgrade:freeze", "Freeze Upgrade", 99 });
		Items::HeatUpgrade = p_registry.Register({ "upgrade:heat", "Heat Upgrade", 99 });
		Items::RangeUpgrade = p_registry.Register({ "upgrade:range", "Range Upgrade", 99 });
		Items::RangeUpgrade2 = p_registry.Register({ "upgrade:range2", "Range Upgrade 2", 99 });
		Items::PressureUpgrade = p_registry.Register({ "upgrade:pressure", "Pressure Upgrade", 99 });
		Items::PressureUpgrade2 = p_registry.Register({ "upgrade:pressure2", "Pressure Upgrade 2", 99 });
        Items::BombUpgrade = p_registry.Register({ "upgrade:bomb", "Bomb Upgrade", 99 });

        assert(Items::Wood);
        assert(Items::Metal);
        assert(Items::Copper);
        assert(Items::Tin);
        assert(Items::Goo);
        //assert(Items::Stone);
        //assert(Items::Steel);
        //assert(Items::Goo);
		assert(Items::BrokenEnginePart);
		assert(Items::RepairedEnginePart);
		assert(Items::ExplosiveShell);
		assert(Items::Gunpowder);

		assert(Items::FreezeUpgrade);
        assert(Items::HeatUpgrade);
        assert(Items::RangeUpgrade);
        assert(Items::RangeUpgrade2);
        assert(Items::PressureUpgrade);
        assert(Items::PressureUpgrade2);
        assert(Items::BombUpgrade);
    }
}