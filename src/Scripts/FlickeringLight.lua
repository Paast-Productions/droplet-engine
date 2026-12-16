--[[
  Makes a single light flicker forever, attach as script component. Child lights below it will also flicker.
]]

local LightFlicker = require("Utils.LightFlicker")

local PATTERN = LightFlicker.FLICKER
local MAX_START_DELAY = 0.5 -- seconds

local flicker = nil

function OnStart()
    flicker = LightFlicker.New(self) -- the saved intensity is the "on" brightness
    flicker:Play(PATTERN, MAX_START_DELAY * math.random(), true)
end

function OnUpdate(dt)
    flicker:Update(dt)
end

function RenderUI()
    ImGui.Text("Flickers this light forever unless deactivated.")
end
