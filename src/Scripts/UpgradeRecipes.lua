UpgradeRecipes = UpgradeRecipes or {}

UpgradeRecipes.potentialUpgrades = 
{
    HeatUpgrade = false,
    FreezeUpgrade = false,
    RangeUpgrade = false,
    RangeUpgrade2 = false,
    PressureUpgrade = false,
    PressureUpgrade2 = false
}

UpgradeRecipes.completedUpgrades = 
{
    HeatUpgrade = false,
    FreezeUpgrade = false,
    RangeUpgrade = false,
    RangeUpgade2 = false,
    PressureUpgrade = false,
    PressureUpgrade2 = false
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
    for upgradeName, _ in pairs(UpgradeRecipes.potentialUpgrades) do
        print("upgradename", upgradeName)
        UpgradeRecipes.potentialUpgrades[upgradeName] = false
    end

    local upgradeItems = {
        HeatUpgrade = "upgrade:heat",
        FreezeUpgrade = "upgrade:freeze",
        RangeUpgrade = "upgrade:range_upgrade",
        RangeUpgrade2 = "upgrade:range_upgrade2",
        PressureUpgrade = "upgrade:pressure_upgrade",
        PressureUpgrade2 = "upgrade:pressure_upgrade2"
    }

    for upgradeName, itemId in pairs(upgradeItems) do
        local item = itemRegistry:Find(itemId)

        if item ~= nil then
            if pb:CountItem(InventoryType.Player, item) > 0 then
                UpgradeRecipes.potentialUpgrades[upgradeName] = true
            end
        end
    end
end

function UpgradeRecipes.SetUpgradeOwned(upgradeName, owned)
    if UpgradeRecipes.potentialUpgrades[upgradeName] == nil then
        print("Unkown uprade: ".. tostring(upgradeName))
        return
    end
    UpgradeRecipes.potentialUpgrades[upgradeName] = owned
end

function UpgradeRecipes.SetUpgradeCrafted(upgradeName, owned)
    if UpgradeRecipes.completedUpgrades[upgradeName] == nil then
        print("Unkown uprade: ".. tostring(upgradeName))
        return
    end
    UpgradeRecipes.completedUpgrades[upgradeName] = owned
end

function UpgradeRecipes.IsUpgradeOwned(upgradeName)
    return UpgradeRecipes.potentialUpgrades[upgradeName] == true
end

function UpgradeRecipes.IsUpgradeCrafted(upgradeName)
    return UpgradeRecipes.completedUpgrades[upgradeName] == true
end


return UpgradeRecipes