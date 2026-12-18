--[[
    The intro's pod is different from the main pod scene. It stays closed until GameFlags:PowerOn is true and its light is turned off
]]
local GameFlags = require("GameFlags")

local DOOR_NAME = "Pod Door"             -- child with PodDoor.lua
local BUTTON_NAME = "Interaction Button" -- child the PodComponent's button points at
local OPEN_DURATION = 1.5

local powered = nil -- unknown until the first update

local function FindChild(node, name)
    for _, child in ipairs(node:GetChildren()) do
        if child:GetName() == name then
            return child
        end
        local found = FindChild(child, name)
        if found ~= nil then
            return found
        end
    end
    return nil
end

local function SetPowered(on, animate)
    local pod = self:GetPodComponent()
    if pod ~= nil then
        pod:SetActiveSelf(on) -- inactive: E on the button does nothing
    end

    local button = FindChild(self, BUTTON_NAME)
    local interactable = button ~= nil and button:GetInteractableComponent() or nil
    if interactable ~= nil then
        interactable:SetActiveSelf(on) -- no prompt on the button while the pod is off
    end

    local door = FindChild(self, DOOR_NAME)
    local doorScript = door ~= nil and door:GetScriptComponent("PodDoor.lua") or nil
    if doorScript == nil then
        print("IntroPod: no script on '" .. DOOR_NAME .. "'")
    elseif not on then
        doorScript:Call("SetDoorClosed")
    elseif animate then
        doorScript:Call("OpenDoor", OPEN_DURATION)
    else
        doorScript:Call("SetDoorOpen")
    end

    powered = on
end

function OnUpdate(dt)
    local on = GameFlags.IsPowerOn()
    if on ~= powered then
        SetPowered(on, powered ~= nil) -- animate only a change seen while the scene runs
    end

        -- the pod closes its door before it leaves; Intro is unloaded once it's gone, so check now
    if powered and not GameFlags.IsIntroFinished() then
        local pod = self:GetPodComponent()
        if pod ~= nil and pod:IsLeaving() then
            GameFlags.SetIntroFinished(true)
        end
    end
end

function RenderUI()
    ImGui.Text("Opens the intro pod when power is on.")
end
