local GameFlags = require("GameFlags")

-- Called when script starts
function OnStart()
    local gameEnded = GameFlags.GetGameEnd()
    
    for _, child in ipairs(self:GetChildren()) do
        if (child:GetName() == "fog") then
            child:SetActiveSelf(not gameEnded)
        else
            child:SetActiveSelf(gameEnded)
        end
    end
end

-- Called every frame
function OnUpdate(dt)

end

-- Called to render variables in the script
function RenderUI()

end
