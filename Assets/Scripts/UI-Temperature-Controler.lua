local textElement = nil
local playerBehaviour = nil

local lastTemp = 0

function UpdateElement(droneTemperature)
    
    local freezeResistance = playerBehaviour:GetFreezeResistance()
    local heatResistance = playerBehaviour:GetHeatResistance()

    if(droneTemperature < -freezeResistance/4) then
        textElement:SetColor(0.4,0.4,1,1)
    elseif droneTemperature > heatResistance then
        textElement:SetColor(0.8,0,0,1)
    else
        textElement:SetColor(0.9,0.9,0.9,1)
    end

    lastTemp = droneTemperature


    textElement:SetText(string.format("%d°C", droneTemperature))
end

-- Called when script starts
function OnStart()
    textElement = self:GetTextComponent()
    if not textElement then
        print("GetTextElement returned nil value (UI-Temperature-Controler)")
        return
    end

   playerBehaviour = self:GetPlayerBehaviour()
    if not playerBehaviour then
        print("GetPlayerBehaviour returned nil (UI-Temperature-Controler)")
        return
    end

end

-- Called every frame
function OnUpdate(dt)
    local droneTemp = playerBehaviour:GetDroneTemp()
    if droneTemp < 0 then
        droneTemp = droneTemp/4
    end
    if droneTemp ~= lastTemp then
        UpdateElement(droneTemp)
    end
end

-- Called to render variables in the script
function RenderUI()

end
