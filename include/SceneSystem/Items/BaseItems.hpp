#pragma once

#include <SceneSystem/Items/Item.hpp>

namespace Droplet::Game
{
    class ItemRegistry;

    struct Items
    {
        static inline ItemId Wood = InvalidItemId;
        static inline ItemId Stone = InvalidItemId;
        static inline ItemId Steel = InvalidItemId;
        static inline ItemId Metal = InvalidItemId;
        static inline ItemId Copper = InvalidItemId;
        static inline ItemId Tin = InvalidItemId;
        static inline ItemId Lead = InvalidItemId;
        static inline ItemId Goo = InvalidItemId;
        static inline ItemId BrokenEnginePart = InvalidItemId;
		static inline ItemId RepairedEnginePart = InvalidItemId;
        
        //Drone upgrades
        static inline ItemId Antenna1 = InvalidItemId;
        static inline ItemId Antenna2 = InvalidItemId;
        static inline ItemId Hull1 = InvalidItemId;
        static inline ItemId Hull2 = InvalidItemId;
        static inline ItemId Jets = InvalidItemId;
        static inline ItemId Heater = InvalidItemId;
        static inline ItemId HeatSink = InvalidItemId;

        // Objective Items
    };

    /// Registers the built-in items and fills the Items:: cache. Call once at startup.
    void RegisterBaseItems(ItemRegistry &p_registry);
}