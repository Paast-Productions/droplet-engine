UpgradeRecipes = UpgradeRecipes or {}
UpgradeRecipes.recipes = UpgradeRecipes.recipes or {}

UpgradeRecipes.recipes["SuctionRange"] = 
{
    [1] = {
        Wood = 1,
        Metal = 1
    },
    [2] = {
        Wood = 5,
        Metal = 5
    },
    [3] = {
        Wood = 10,
        Metal = 10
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

return UpgradeRecipes