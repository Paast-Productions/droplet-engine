local PressureStatus = require("PressureStatus")

local textElement = nil

local timer = 0.7
local blinkTimer = timer
local isVisible = true

function OnStart()
    local children = self:GetChildren()

    if not children then
        print("GetChildren returned nil value (ReturnUI)")
        return
    end

    for _, child in ipairs(children) do
        if child:GetName() == "TextElement" then
            textElement = child
            break
        end
    end
end

function OnUpdate(dt)
    if not textElement then
        return
    end

    if PressureStatus.GetStatus() then
        blinkTimer = blinkTimer - dt

        if blinkTimer <= 0 then
            isVisible = not isVisible
            textElement:SetActiveSelf(isVisible)

            blinkTimer = timer
        end
    else
        isVisible = false
        blinkTimer = timer
        textElement:SetActiveSelf(false)
    end
end

function RenderUI()
end