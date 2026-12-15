UpgradeRecipes = UpgradeRecipes or {}

UpgradeRecipes.potentialUpgrades = 
{
    HeatUpgrade = false,
    FreezeUpgrade = false,
    RangeUpgrade = false,
    RangeUpgrade2 = false,
    PressureUpgrade = false,
    PressureUpgrade2 = false,
    BombUpgrade = true
}

UpgradeRecipes.completedUpgrades = 
{
    HeatUpgrade = false,
    FreezeUpgrade = false,
    RangeUpgrade = false,
    RangeUpgrade2 = false,
    PressureUpgrade = false,
    PressureUpgrade2 = false,
    BombUpgrade = false
}


UpgradeRecipes.recipes = {
    FreezeUpgrade = {
        Metal = 5,
        Tin = 4
    },

    HeatUpgrade = {
        Wood = 4,
        Copper = 6
    },

    RangeUpgrade = {
        Wood = 6
    },

    RangeUpgrade2 = {
        Copper = 7,
        Tin = 9
    },

    PressureUpgrade = {
        Copper = 3,
        Metal = 8
    },

    PressureUpgrade2 = {
        Wood = 10,
        Metal = 3,
        Tin = 3,
        Copper = 3,
        Goo = 1
    },

    BombUpgrade = {
        Goo = 1,
        ExplosiveShell = 1,
        Gunpowder = 1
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

    local upgradeItems = {
        HeatUpgrade = "upgrade:heat",
        FreezeUpgrade = "upgrade:freeze",
        RangeUpgrade = "upgrade:range",
        RangeUpgrade2 = "upgrade:range2",
        PressureUpgrade = "upgrade:pressure",
        PressureUpgrade2 = "upgrade:pressure2",
        BombUpgrade = "upgrade:bomb"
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

function UpgradeRecipes.SetUpgradeCrafted(pb, upgradeName, owned)
    if UpgradeRecipes.completedUpgrades[upgradeName] == nil then
        print("Unkown uprade: ".. tostring(upgradeName))
        return
    end
    UpgradeRecipes.completedUpgrades[upgradeName] = owned

    if upgradeName == "HeatUpgrade" then
        pb:SetHeatResistance(100)
    elseif upgradeName == "FreezeUpgrade" then
        pb:SetFreezeResistance(150)
    elseif upgradeName == "RangeUpgrade" then
        if not UpgradeRecipes.completedUpgrades["RangeUpgrade2"] then
            pb:SetDroneMaxRange(1)
        end
    elseif upgradeName == "RangeUpgrade2" then
        pb:SetDroneMaxRange(2)
    elseif upgradeName == "PressureUpgrade" then
        if not UpgradeRecipes.completedUpgrades["PressureUpgrade2"] then
            pb:SetPressureLevel(2)
        end
    elseif upgradeName == "PressureUpgrade2" then
        print("Set pressure2")
        pb:SetPressureLevel(5)
    elseif upgradeName == "BombUpgrade" then
        print("Bomba")
    end

end

function UpgradeRecipes.IsUpgradeOwned(upgradeName)
    return UpgradeRecipes.potentialUpgrades[upgradeName] == true
end

function UpgradeRecipes.IsUpgradeCrafted(upgradeName)
    return UpgradeRecipes.completedUpgrades[upgradeName] == true
end


return UpgradeRecipes