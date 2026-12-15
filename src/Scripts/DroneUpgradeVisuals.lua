local upgradeRecipes = require("UpgradeRecipes")
local GameFlags = require("GameFlags")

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

    if GameFlags.GetGameEnd() then
        local drone = self:GetParent()
        local scene = self:GetScene()
        scene:RemoveNode(drone)
    end
end

function RenderUI()
    
end