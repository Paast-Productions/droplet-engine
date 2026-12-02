UpgradeRecipes = UpgradeRecipes or {}
UpgradeRecipes.upgrades = UpgradeRecipes.upgrades or {}
UpgradeRecipes.recipes = UpgradeRecipes.recipes or {}

UpgradeRecipes.upgrades = 
{
    HeatUpgrade = 0,
    FreezeUpgrade = 0
}

UpgradeRecipes.recipes["FreezeUpgrade"] = 
{
    [1] = {
        Wood = 1,
        Metal = 2
    },
    [2] = {
        Wood = 5,
        Metal = 7
    },
    [3] = {
        Wood = 10,
        Metal = 12
    }
}

UpgradeRecipes.recipes["HeatUpgrade"] =
{
    [1] = {
        Wood = 10,
        Metal = 20
    },
    [2] = {
        Wood = 50,
        Metal = 70
    },
    [3] = {
        Wood = 90,
        Metal = 88
    }
}


function UpgradeRecipes.GetRecipes(upgrade, level)
    local upgradeRecipes = UpgradeRecipes.recipes[upgrade]

    if upgradeRecipes == nil then
        print("Upgrade recipe not found:" .. upgrade)
        return nil
    end

    local recipe = upgradeRecipes[level]

    if recipe == nil then
        print("Recipe level not found: ".. tostring(level))
        return nil
    end

    return recipe
end

function UpgradeRecipes.RegisterRecipes(pb, itemRegistry)
    local freezeUpgrade = itemRegistry:Find("upgrade:freeze")
    if freezeUpgrade ~= nil then
        if pb:CountItem(InventoryType.Player, freezeUpgrade) > 0 then 
            UpgradeRecipes.upgrades.FreezeUpgrade = 1
        end
    end

    local heatUpgrade = itemRegistry:Find("upgrade:heat")
    if heatUpgrade ~= nil then
        print("Heat", pb:CountItem(InventoryType.Player, heatUpgrade))
        if pb:CountItem(InventoryType.Player, heatUpgrade) > 0 then
            UpgradeRecipes.upgrades.HeatUpgrade = 1
        end
    end
end

function UpgradeRecipes.UpdateRecipeLevel(upgrade)
    if upgrade == "FreezeUpgrade" then
        UpgradeRecipes.upgrades.FreezeUpgrade = UpgradeRecipes.upgrades.FreezeUpgrade + 1
        if UpgradeRecipes.upgrades.FreezeUpgrade > 3 then
            UpgradeRecipes.upgrades.FreezeUpgrade = 3
        end
    elseif upgrade == "HeatUpgrade" then
        UpgradeRecipes.upgrades.HeatUpgrade = UpgradeRecipes.upgrades.HeatUpgrade + 1
        if UpgradeRecipes.upgrades.HeatUpgrade > 3 then
            UpgradeRecipes.upgrades.HeatUpgrade = 3
        end
    end
end

function UpgradeRecipes.GetUpgradeLevel(upgradeName)
    return UpgradeRecipes.upgrades[upgradeName] or 0
end

return UpgradeRecipes