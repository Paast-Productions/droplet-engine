local lightComponent = nil

local maxIntensity = 25
local totalTime = 0

function OnStart()
end

function OnUpdate(dt)

    -- Should honestly be in OnStart() but we do not initialise the scene which can therefore cause weird issues before OnStart
    if lightComponent == nil then
        lightComponent = self:GetLightComponent()   
        
        if lightComponent == nil then
            return
        end
    end

    totalTime = totalTime + dt

    local amplitude = maxIntensity / 2
    local offset = amplitude + 35

    lightComponent:SetOuterAngle(amplitude * math.sin(totalTime * 3) + offset)
end

function OnDestroy()

end

function RenderUI()
end
