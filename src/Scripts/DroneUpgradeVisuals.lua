local upgradeRecipes = require("UpgradeRecipes")

function OnStart()

end

function OnUpdate(dt)
    for _, upgrade in ipairs(self:GetChildren()) do 
        if upgradeRecipes.IsUpgradeCrafted(upgrade:GetName()) then
            upgrade:SetActiveSelf(true)
        else
            upgrade:SetActiveSelf(false)
        end
    end
end

function RenderUI()
    
end