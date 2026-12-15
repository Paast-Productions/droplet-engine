
local MovementModifiers = require("MovementModifiers")
local mesh = nil
local inBrineSound = nil
local isInBrine = false

-- Called when script starts
function OnStart()
    MovementModifiers.SetBrined(false)
    inBrineSound = self:GetAudioPlayer("InBrine")
    mesh = self:GetMeshComponent()
end

-- Called every frame
function OnUpdate(dt)
    if MovementModifiers.GetBrined() and not isInBrine then
        isInBrine = true
        
        if mesh ~= nil then
            mesh:SetActiveSelf(true)
        end

        if inBrineSound ~= nil then
            inBrineSound:Play()
        end
    elseif not MovementModifiers.GetBrined() and isInBrine then
        isInBrine = false

        if mesh ~= nil then
            mesh:SetActiveSelf(false)
        end

        if inBrineSound ~= nil then
            inBrineSound:Stop()
        end
    end
end
