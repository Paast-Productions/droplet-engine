--[[
    Put this on the Breaker switch in the insideboatscene.

    Controls the Breaker switch in the intro. When the player pulls it, all the lights turn on and the pod door opens.
    PoweredLights.lua and IntroPod.lua react once, after that the lights stay turned on.
]]

local GameFlags = require("GameFlags")
local Await = require("Utils.Await")

local LEVER_NAME = "BreakerLever" -- name of breaker node's child, the lever that flips
local OFF_ANGLE = 45.0           -- degrees around its local x-axis
local ON_ANGLE = 135.0
local FLIP_TIME = 0.6 -- seconds to flip the lever
local POWER_DELAY = 0.3 -- seconds from lever flip to lights turning on

local trans = nil   -- the lever's transform
local pull = nil    -- running pull routine if any
local power = false

local function FindLever()
    for _, child in ipairs(self:GetChildren()) do
        if child:GetName() == LEVER_NAME then
            return child
        end
    end
    print("Breaker: no child named '" .. LEVER_NAME .. "'")
    return nil
end

-- t = 0, static, t = 1 -> flipped. Works like PodDoor.lua, the angle is set, not added.
local function SetLeverAngle(t)
    if trans == nil then
        return
    end

    local angle = OFF_ANGLE + (ON_ANGLE - OFF_ANGLE) * t
    local euler = trans:GetEuler(TransformSpace.Local)
    euler.x = angle * (math.pi / 180.0) -- degrees to radians
    euler.y = 0.0
    euler.z = 0.0
    trans:SetEuler(euler, TransformSpace.Local)
end

local function SetInteractable(on)
    local interactable = self:GetInteractableComponent()

    if interactable ~= nil then
        interactable:SetActiveSelf(on) -- PlayerInteraction skips it, no prompt and no interaction
    end
end

local function Pull()
    local elapsed = 0.0
    while elapsed < FLIP_TIME do
        SetLeverAngle(elapsed / FLIP_TIME)
        elapsed = elapsed + coroutine.yield() -- Routine:Update gives dt
    end
    
    SetLeverAngle(1.0)
    -- TODO: insert switch 'CLUNK' sound here

    -- wait for a little bit before turning the lights on
    Await.Seconds(POWER_DELAY)
    -- TODO: possibly play some buzzing sound to indicate lights are on
    GameFlags.SetPowerOn(true)
end

-- Sets the power instantly, without the pull animation (editor testing)
local function SetPower(on)
    if not on then
        ResetPower()
        return
    end

    pull = nil -- stops a pull in progress
    SetLeverAngle(1.0)
    SetInteractable(false)
    GameFlags.SetPowerOn(true)
end

-- Sets poweron game flag to false and unflips the lever
local function ResetPower()
    pull = nil -- stops a pull in progress

    GameFlags.SetPowerOn(false)
    SetLeverAngle(0.0)
    SetInteractable(true)
end

-- ======================================================
-- ScriptComponent funcs
-- ======================================================
function OnStart()
    local lever = FindLever()
    if lever ~= nil then
        trans = lever:GetTransform()
    end

    -- match the power flag, whatever state the scene was saved in
    local on = GameFlags.IsPowerOn()
    SetLeverAngle(on and 1.0 or 0.0)
    SetInteractable(not on)
end

function OnUpdate(dt)
    if pull ~= nil and not pull:Update(dt) then
        pull = nil
    end
end

function OnTrigger(dt, node)
    -- skip interaction if lever has already been pulled
    if node:GetPlayerComponent() == nil or GameFlags.IsPowerOn() or pull ~= nil then
        return
    end

    SetInteractable(false) -- lever no longer interactable
    pull = Await.Start(Pull, "Breaker pull")
    -- TODO: insert switch pull sound
end

function RenderUI()
    ImGui.Text("Flips to turn the power on. Works once.")
    ImGui.Text("Power: " .. (GameFlags.IsPowerOn() and "on" or "off"))

    if ImGui.Button("Reset power") then
        ResetPower()
    end
    if ImGui.Button("Toggle power") then
        SetPower(not GameFlags.IsPowerOn())
    end
end
