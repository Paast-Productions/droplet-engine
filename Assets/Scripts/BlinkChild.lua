local json = require("Include/json")

local childName = ""
local child = nil
local blinkInterval = 0.5
local blinkTimer = 0.0
local blinkState = true

-- Called when script starts
function OnStart()
    child = self:GetChildByName(childName)
end

-- Called every frame
function OnUpdate(dt)
    blinkTimer = blinkTimer + dt
    if blinkTimer >= blinkInterval then
        blinkTimer = blinkTimer - blinkInterval
        blinkState = not blinkState
        if child then
            child:SetActiveSelf(blinkState)
        end
    end
end

-- Called to render variables in the script
function RenderUI()
    _, childName = ImGui.InputText("Child Name", childName)
    _, blinkInterval = ImGui.InputFloat("Blink Interval", blinkInterval)
end

function Serialize()
    local data = {
        childName = childName,
        blinkInterval = blinkInterval
    }
    return json.encode(data)
end

function Deserialize(data)
    local decoded = json.decode(data)
    if decoded then
        if decoded.childName then
            childName = decoded.childName
        end
        if decoded.blinkInterval then
            blinkInterval = decoded.blinkInterval
        end
    end
end