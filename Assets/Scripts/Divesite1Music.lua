local hasStarted = false
local UpgradeSystem = require("UpgradeRecipes")

-- Called every frame
function OnUpdate(dt)
    if hasStarted == false then
        if UpgradeSystem.IsUpgradeCrafted("BombUpgrade") then
            self:GetAudioBehaviour("Music"):PlayTrack("Final Voyage")
            hasStarted = true
        end
    end
end
