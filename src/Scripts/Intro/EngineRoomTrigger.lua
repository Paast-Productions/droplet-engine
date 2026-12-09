--[[
    Marks the engine room as visited when the player comes within radius
    of a node. Doing this because TriggerComponent doesn't work.
    The intro pod door will open when the player is back on deck
]]
local json = require("../Include/json")
local IntroState = require("Intro.IntroState")

local radius = 3.0
local playerNode = nil
local debugPrint = true

local function MarkVisited(reason)
    if IntroState.HasVisitedEngineRoom() then
        return
    end
    IntroState.SetEngineRoomVisited()
    print("EngineRoomTrigger: engine room reached (" .. reason .. "), pod door will open")
end

local function FindPlayer()
    local pb = self:GetPlayerBehaviour()
    if pb == nil then
        return nil
    end
    return pb:GetPlayerNode()
end

function OnStart()
    playerNode = FindPlayer()
    print("EngineRoomTrigger: started on '" .. self:GetName() .. "', player found: " .. tostring(playerNode ~= nil))
end

function OnUpdate(dt)
    if IntroState.HasVisitedEngineRoom() then
        return
    end

    if playerNode == nil then
        playerNode = FindPlayer()
        if playerNode == nil then
            return
        end
    end

    local myPos = self:GetTransform():GetPosition(TransformSpace.World)
    local playerPos = playerNode:GetTransform():GetPosition(TransformSpace.World)

    if GLM.V3Distance(myPos, playerPos) <= radius then
        MarkVisited("distance")
    end
end

-- Only runs if this node also has a TriggerComponent and it actually works
function OnTriggerEnter(dt, node)
    if debugPrint and node ~= nil then
        print("EngineRoomTrigger: trigger entered by '" .. node:GetName() .. "'")
    end

    local current = node
    while current ~= nil do
        if current:GetPlayerComponent() ~= nil then
            MarkVisited("trigger")
            return
        end
        current = current:GetParent()
    end
end

function RenderUI()
    _, radius = ImGui.DragFloat("Radius", radius, 0.05)
    _, debugPrint = ImGui.Checkbox("Print trigger hits", debugPrint)
    ImGui.Text("Engine room visited: " .. tostring(IntroState.HasVisitedEngineRoom()))

    if playerNode ~= nil then
        local myPos = self:GetTransform():GetPosition(TransformSpace.World)
        local playerPos = playerNode:GetTransform():GetPosition(TransformSpace.World)
        ImGui.Text(string.format("Distance to player: %.2f", GLM.V3Distance(myPos, playerPos)))
    end
end

function Serialize()
    return json.encode({ radius = radius, debugPrint = debugPrint })
end

function Deserialize(data)
    if data == nil or data == "" then
        return
    end

    local ok, decoded = pcall(json.decode, data)
    if ok and decoded then
        if decoded.radius then radius = decoded.radius end
        if decoded.debugPrint ~= nil then debugPrint = decoded.debugPrint end
    end
end
