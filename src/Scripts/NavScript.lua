local InteractableSystem = require("InteractableSystem")
local currentScene = require("CurrentScene")
local json = require("../Include/json")
local GameFlags = require("GameFlags")

local Updated = false

local diveSite = currentScene.GetCurrentScene()
local Nav = nil
local Meshes = {0, 0, 0, 0}
local Text = {0, 0, 0}

function OnStart()
    InteractableSystem.RegisterInteractable(self)
    diveSite = currentScene.GetCurrentScene()

    Nav = self:GetNavComponent()
    if Nav == nil then
        print("Nav component is unavailable!")
        return
    end

    local Children = self:GetChildren()

    for _, value in ipairs(Children) do

        if (value:GetName() == "Mesh Leave") then
            Meshes[1] = value
            Meshes[1]:SetActiveSelf(true)
        end

        if (value:GetName() == "Mesh Divesite 1") then
            Meshes[2] = value
            Meshes[2]:SetActiveSelf(false)
        end

        if (value:GetName() == "Mesh Divesite 2") then
            Meshes[3] = value
            Meshes[3]:SetActiveSelf(false)
        end

        if (value:GetName() == "Mesh Divesite 3") then
            Meshes[4] = value
            Meshes[4]:SetActiveSelf(false)
        end

        if (value:GetName() == "Text Divesite 1") then
            Text[1] = value
            Text[1]:SetActiveSelf(false)
        end

        if (value:GetName() == "Text Divesite 2") then
            Text[2] = value
            Text[2]:SetActiveSelf(false)
        end

        if (value:GetName() == "Text Divesite 3") then
            Text[3] = value
            Text[3]:SetActiveSelf(false)
        end
    end

    for index, value in ipairs(Meshes) do
        if value == 0 then
            print("[NavScript.lua]: Mesh at index: " .. index .. " is invalid")
            return
        end
    end

    Nav:SetTargetSceneName("Divesite1")
end

function OnUpdate()
    
    if GameFlags.GetEngineRepairStatus() == true then
        print("true")
    else
        print("false")
    end

    if (GameFlags.GetEngineRepairStatus() == true and Updated == false) then
        Updated = true

        Meshes[1]:SetActiveSelf(false)
        Meshes[2]:SetActiveSelf(true)
        
        for _, value in ipairs(Text) do
            value:SetActiveSelf(true)
        end
        
        diveSite = 1
        
        SelectedScene()
        currentScene.SetCurrentScene(diveSite)
    end 
end

function OnDestroy()
    InteractableSystem.UnregisterInteractable(self)
end

function SelectedScene() 
    if diveSite == 1 then
        Nav:SetTargetSceneName("Divesite1")
    elseif diveSite == 2 then
        Nav:SetTargetSceneName("Divesite2")
    elseif diveSite == 3 then
        Nav:SetTargetSceneName("Divesite3")
    end

    for _, value in ipairs(Meshes) do
        value:SetActiveSelf(false)
    end

    Meshes[diveSite + 1]:SetActiveSelf(true)

    print("scene set:", Nav:GetTargetSceneName())
end

function OnTrigger(dt, node)
    tracy.ZoneBeginN("BoatEngine OnTrigger")

    if GameFlags.GetEngineRepairStatus() == false then
        tracy.ZoneEnd()
        return
    end
        
    local player = node:GetPlayerComponent()

    if player == nil then
        tracy.ZoneEnd()
        return
    end

    local pb = player:GetPlayerBehaviour()

    if pb == nil then
        tracy.ZoneEnd()
        return
    end

    if diveSite < 3 then
        diveSite = diveSite + 1
    else
        diveSite = 1
    end

    SelectedScene()
    currentScene.SetCurrentScene(diveSite)
    tracy.ZoneEnd()
end 

function RenderUI()
end

function Serialize()
    local data = {
        currentSite = diveSite
    }

    return json.encode(data)
end

function Deserialize(data)
    print("Deserialize raw:", type(data), data)
    if data == nil or data == "" then
        print("No saved data, defaulting to 0")
        diveSite = 0
        return
    end

    local ok, decoded = pcall(json.decode, data)
    if not ok or type(decoded) ~= "table" then
        print("Bad JSON:", decoded)
        diveSite = 0
        return
    end

    print("decoded.currentSite =", decoded.currentSite)
    diveSite = decoded.currentSite or 0
end