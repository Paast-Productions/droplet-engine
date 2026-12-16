--[[
    Quake-style light patterns for a node and any lights under it.
    https://github.com/id-Software/Quake/blob/master/qw-qc/world.qc#L330-L371

    It works by stepping over 10 letters per second and changing the light's intensity. Plays once, then stays on, or be looped.

]]

-- types of flickering
local LightFlicker = {}

LightFlicker.STEPS_PER_SECOND = 10

-- A few patterns from Quake's light styles
LightFlicker.FLUORESCENT = "mmamammmmammamamaaamammma"
LightFlicker.FLICKER = "mmnmmommommnonmmonqnmmo"
LightFlicker.CANDLE = "mmmaaaabcdefgmmmmaaaammmaamm"
LightFlicker.SLOW_PULSE = "abcdefghijklmnopqrstuvwxyzyxwvutsrqponmlkjihgfedcba"

-- influence brightness based on the letter
-- 'a' -> 0, 'm' -> 1, 'z' -> ~2
function LightFlicker.Brightness(letter)
    return (string.byte(letter) - string.byte("a")) / (string.byte("m") - string.byte("a"))
end

-- Get lights for a node. if recursive also gathers child nodes
local function CollectLights(node, recursive, lights)
    local light = node:GetLightComponent()
    if light ~= nil then
        table.insert(lights, { light = light, baseIntensity = light:GetIntensity() })
    end
    if recursive then
        for _, child in ipairs(node:GetChildren()) do
            CollectLights(child, true, lights)
        end
    end
end

local Flicker = {}
Flicker.__index = Flicker

-- Applies flicker to node and all lights it has childed
function LightFlicker.New(node, recursive)
    local self = setmetatable({}, Flicker)

    self.node = node
    self.lights = {}
    self.pattern = nil
    self.time = 0.0
    self.loop = false

    CollectLights(node, recursive ~= false, self.lights)

    return self
end

function Flicker:HasLights()
    return #self.lights > 0
end

-- 0: node off. 
-- >0: node on, its lights at baseIntensity * brightness.
function Flicker:SetBrightness(brightness)
    local on = brightness > 0
    for _, light in ipairs(self.lights) do
        light.light:SetActiveSelf(on)
        if on then
            light.light:SetIntensity(light.baseIntensity * brightness)
        end
    end
end

-- Steady on or off. Stops any pattern when called.
function Flicker:SetOn(on)
    self.pattern = nil
    self:SetBrightness(on and 1.0 or 0.0)
end

-- Starts the pattern after a delay of seconds. Loop to repeat, else stays on
function Flicker:Play(pattern, delay, loop)
    self.pattern = pattern
    self.time = -(delay or 0.0)
    self.loop = loop == true
    self:SetBrightness(0.0)
end

function Flicker:IsPlaying()
    return self.pattern ~= nil
end

-- Advances the pattern, returns true while it is playing.
function Flicker:Update(dt)
    if self.pattern == nil then
        return false
    end

    self.time = self.time + dt
    if self.time < 0.0 then
        return true -- still waiting
    end

    local length = #self.pattern
    local step = math.floor(self.time * LightFlicker.STEPS_PER_SECOND)
    if step >= length then
        if not self.loop then
            self:SetOn(true) -- stays on at saved intensity
            return false
        end
        step = step % length
    end

    self:SetBrightness(LightFlicker.Brightness(self.pattern:sub(step + 1, step + 1)))
    return true
end

return LightFlicker
