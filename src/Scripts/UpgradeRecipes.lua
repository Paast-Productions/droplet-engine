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
        Wood = 3,
        Metal = 1
    },
    [2] = {
        Wood = 5,
        Metal = 7
    },
    [3] = {
        Wood = 9,
        Metal = 8
    }
}


function UpgradeRecipes.GetRecipes(upgrade, level)
    local upgradeRecipes = UpgradeRecipes.recipes[upgrade]

    if upgradeRecipes == nil then
        print("Upgrade recipe not found")
        return nil
    end

    local recipe = upgradeRecipes[level]

    if recipe == nil then
        print("Recipe level not found: ".. tostring(level)) --This gives nil not sure why
        return nil
    end

    return recipe
end

function UpgradeRecipes.RegisterRecipes(pb, itemRegistry)
    UpgradeRecipes.upgrades.HeatUpgrade = 0
    UpgradeRecipes.upgrades.FreezeUpgrade = 0

    local heatUpgrade = itemRegistry:Find("upgrade:heat")
    if heatUpgrade ~= nil then
        if pb:CountItem(InventoryType.Player, heatUpgrade) > 0 then
            UpgradeRecipes.upgrades.HeatUpgrade = 1
        end
    end

    local freezeUpgrade = itemRegistry:Find("upgrade:freeze")
    if freezeUpgrade ~= nil then
        if pb:CountItem(InventoryType.Player, freezeUpgrade) > 0 then
            UpgradeRecipes.upgrades.FreezeUpgrade = 1
        end
    end
end

function UpgradeRecipes.UpdateRecipeLevel(upgrade)
    if upgrade == "FreezeUpgrade" then
        if UpgradeRecipes.upgrades.FreezeUpgrade == 0 then
            return
        end
        UpgradeRecipes.upgrades.FreezeUpgrade = UpgradeRecipes.upgrades.FreezeUpgrade + 1
        if UpgradeRecipes.upgrades.FreezeUpgrade > 3 then
            UpgradeRecipes.upgrades.FreezeUpgrade = 3
        end
    elseif upgrade == "HeatUpgrade" then
        if UpgradeRecipes.upgrades.HeatUpgrade == 0 then
            return
        end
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