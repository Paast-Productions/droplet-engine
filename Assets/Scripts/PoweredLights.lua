--[[
  Turns all lights on and off inside of a scene when the power game flag is turned on. Mainly used for intro.
  Light children need to be saved as inactive.
]]
local json = require("../Include/json")
local GameFlags = require("GameFlags")
local LightFlicker = require("Utils.LightFlicker")

local PATTERN = "mmamammmmamm"
local MAX_START_DELAY = 0.2

local blackout = false -- lights should turn OFF when power is on
local flicker = true
local powered = nil -- unknown until the first update
local flickers = {}

local function IsLit(power)
    return power ~= blackout
end

local function Apply(on)
    powered = on
    for _, flicker in ipairs(flickers) do
        flicker:SetOn(IsLit(on))
    end
end

local function StartFlicker()
    powered = true
    for _, flicker in ipairs(flickers) do
        flicker:Play(PATTERN, MAX_START_DELAY * math.random())
    end
end

function OnStart()
    -- the saved intensities are the "on" brightness
    flickers = {}
    local own = LightFlicker.New(self, false) -- only this node's light; children get their own
    
    if own:HasLights() then
        table.insert(flickers, own)
    end
    
    for _, child in ipairs(self:GetChildren()) do
        child:SetActiveSelf(true)
        local flicker = LightFlicker.New(child)
        if flicker:HasLights() then
            table.insert(flickers, flicker)
        end
    end

    -- No flicker if power is on
    Apply(GameFlags.IsPowerOn())
end

function OnUpdate(dt)
    local on = GameFlags.IsPowerOn()
    if on ~= powered then
        if on and not blackout and flicker then
            StartFlicker()
        else
            Apply(on)
        end
    end

    for _, flicker in ipairs(flickers) do
        flicker:Update(dt)
    end
end

function RenderUI()
    ImGui.Text(blackout and "Lit while the power is off, dark once it's on."
        or "Lights that are turned off until the PowerOn game flag is on.")
    _, blackout = ImGui.Checkbox("Blackout", blackout) -- NEW
    _, flicker = ImGui.Checkbox("Flicker on power on", flicker)
end

function Serialize()
    return json.encode({ blackout = blackout, flicker = flicker })
end

function Deserialize(data)
    local decoded = json.decode(data)
    if decoded then
        if decoded.blackout ~=  nil then blackout = decoded.blackout end
        if decoded.flicker ~= nil then flicker = decoded.flicker end
    end
end
