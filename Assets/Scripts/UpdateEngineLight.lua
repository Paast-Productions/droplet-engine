local GameFlags = require("GameFlags")
local updates = {false, false}

local engineIndicators = { nil, nil }

local children = {nil}

function OnStart()
end

function OnUpdate(dt)

    children = self:GetChildren()

    -- Should honestly be in OnStart() but we do not initialise the scene which can therefore cause weird issues before OnStart
    if (engineIndicators[1] == nil or engineIndicators[2] == nil) then
        for _, value in ipairs(children) do
            if value:GetName() == "Mesh EngineIndicator On" then
                engineIndicators[1] = value
            end

            if value:GetName() == "Mesh EngineIndicator Off" then
                engineIndicators[2] = value
            end
        end

        if (engineIndicators[1] == nil or engineIndicators[2] == nil) then
            print("here")
            return
        end
    end

    -- Initialise the engine indicator to be ON (happens once)
    if (GameFlags.GetEngineRepairStatus() == false and updates[1] == false) then
        print("HERE")

        engineIndicators[1]:SetActiveSelf(true)
        engineIndicators[2]:SetActiveSelf(false)
        updates[1] = true
    end

    -- Turn engine indicator OFF (happens once)
    if (GameFlags.GetEngineRepairStatus() == true and updates[2] == false) then
        print("HERE 2")
        engineIndicators[1]:SetActiveSelf(false)
        engineIndicators[2]:SetActiveSelf(true)
        updates[2] = true
    end
end

function OnDestroy()

end

function RenderUI()
end
