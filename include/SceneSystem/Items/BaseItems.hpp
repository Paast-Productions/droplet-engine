#pragma once

#include <SceneSystem/Items/Item.hpp>

namespace Droplet::Game
{
    class ItemRegistry;

    struct Items
    {
        static inline ItemId Wood = InvalidItemId;
        static inline ItemId Metal = InvalidItemId;
        static inline ItemId Copper = InvalidItemId;
        static inline ItemId Tin = InvalidItemId;
		static inline ItemId Eye = InvalidItemId;

        static inline ItemId Stone = InvalidItemId;
        static inline ItemId Steel = InvalidItemId;
        static inline ItemId Lead = InvalidItemId;
        static inline ItemId Goo = InvalidItemId;

        static inline ItemId BrokenEnginePart = InvalidItemId;
		static inline ItemId RepairedEnginePart = InvalidItemId;
		static inline ItemId ExplosiveShell = InvalidItemId;
		static inline ItemId Gunpowder = InvalidItemId;
		static inline ItemId Bomb = InvalidItemId;

		static inline ItemId FreezeUpgrade = InvalidItemId;
        static inline ItemId HeatUpgrade = InvalidItemId;
		static inline ItemId RangeUpgrade = InvalidItemId;
        static inline ItemId RangeUpgrade2 = InvalidItemId;
        static inline ItemId PressureUpgrade = InvalidItemId;
        static inline ItemId PressureUpgrade2 = InvalidItemId;
        static inline ItemId BombUpgrade = InvalidItemId;
    };

    /// Registers the built-in items and fills the Items:: cache. Call once at startup.
    void RegisterBaseItems(ItemRegistry &p_registry);
}