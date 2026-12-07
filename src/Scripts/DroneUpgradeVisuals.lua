local upgradeRecipes = require("UpgradeRecipes")

function OnStart()
    for _, upgrade in ipairs(self:GetChildren()) do 
        print(upgradeRecipes.IsUpgradeCrafted(upgrade))
        if upgradeRecipes.IsUpgradeCrafted(upgrade:GetName()) then
            upgrade:SetActiveSelf(true)
        else
            upgrade:SetActiveSelf(false)
        end
    end
end

function OnUpdate(dt)

end

function RenderUI()
    
end