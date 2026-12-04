UpgradeRecipes = UpgradeRecipes or {}

UpgradeRecipes.upgrades = 
{
    HeatUpgrade = false,
    FreezeUpgrade = false,
    RangeUpgrade1 = false,
    RangeUpgade2 = false,
    PressureUpgrade1 = false,
    PresusureUpgrade2 = false
}

UpgradeRecipes.recipes = {
    FreezeUpgrade = {
        Metal = 2
    },

    HeatUpgrade = {
        Wood = 3,
        Metal = 1
    },

    RangeUpgrade = {

    },

    RangeUpgrade2 = {

    },

    PressureUpgrade = {

    },

    PressureUpgrade2 = {

    }
}


function UpgradeRecipes.GetRecipes(upgrade)
    local recipe = UpgradeRecipes.recipes[upgrade]

    if recipe == nil then
        print("Upgrade recipe no found:", tostring(upgrade))
        return nil
    end

    return recipe
end

function UpgradeRecipes.RegisterRecipes(pb, itemRegistry)
    for upgradeName, _ in pairs(UpgradeRecipes.upgrades) do
        UpgradeRecipes.upgrades[upgradeName] = false
    end

    local upgradeItems = {
        HeatUpgrade = "upgrade:heat",
        FreezeUpgrade = "upgrade:freeze",
        RangeUpgrade1 = "upgrade:range_upgrade",
        RangeUpgrade2 = "upgrade:range_upgrade2",
        PressureUpgrade1 = "upgrade:pressure_upgrade",
        PressureUpgrade2 = "upgrade:pressure_upgrade2"
    }

    for upgradeName, itemId in pairs(upgradeItems) do
        local item = itemRegistry:Find(itemId)

        if item ~= nil then
            if pb:CountItem(InventoryType.Player, item) > 0 then
                UpgradeRecipes.upgrades[upgradeName] = true
            end
        end
    end
end

function UpgradeRecipes.SetUpgradeOwned(upgradeName, owned)
    if UpgradeRecipes.upgrades[upgradeName] == nil then
        print("Unkown uprade: ".. tostring(upgradeName))
        return
    end
    UpgradeRecipes.upgrades[upgradeName] = owned
end

function UpgradeRecipes.IsUpgradeOwned(upgradeName)
    return UpgradeRecipes.upgrades[upgradeName] == true
end


return UpgradeRecipes