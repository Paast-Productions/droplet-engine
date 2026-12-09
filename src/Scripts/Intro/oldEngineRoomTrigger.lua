--[[
    Attach to a node with a TriggerComponent in the intro's inside-boat scene
    When the player enters, the intro pod door opens the next time the boat
    scene is active

    Not doing this one because trigger component doesn't fecking work
]]
local IntroState = require("Intro.IntroState")

local function IsPlayer(node)
    local current = node
    while current ~= nil do
        if current:GetPlayerComponent() ~= nil then
            return true
        end
        current = current:GetParent()
    end
    return false
end

function OnTriggerEnter(dt, node)
    if IntroState.HasVisitedEngineRoom() or node == nil then
        return
    end

    if not IsPlayer(node) then
        return
    end

    IntroState.SetEngineRoomVisited()
    print("EngineRoomTrigger: engine room reached, pod door will open")
end

function RenderUI()
    ImGui.Text("Engine room visited: " .. tostring(IntroState.HasVisitedEngineRoom()))
end
