
local MovementModifiers = require("MovementModifiers")

-- Brine configuration
local brineConfig = {}
brineConfig.speedMultiplier = 0.4
brineConfig.handlingMultiplier = 0.15

local damagePerSecond = 5

function OnStart()
end

function OnTriggerEnter(dt, node)
    local player = node:GetPlayerComponent()

    if player == nil then
        return
    end

    local pb = player:GetPlayerBehaviour()

    if pb == nil then
        return
    end

    MovementModifiers.SetPulseClogged(true)
    MovementModifiers.SetBrined(true) -- HACK: check when camera enters brine instead
end

function OnTrigger(dt, node)
    local hazard = self:GetHazardComponent()
    local health = node:GetHealthComponent()
    local player = node:GetPlayerComponent()

    if health == nil or player == nil or hazard == nil then
        return
    end

    local pb = player:GetPlayerBehaviour()

    if pb == nil then
        return
    end

    MovementModifiers.SetSlow(brineConfig.speedMultiplier)
    MovementModifiers.SetHandling(brineConfig.handlingMultiplier)
    --MovementModifiers.SetPulseClogged(true)

    local damageMult = hazard:GetDamage()
    health:TakeDamage(damagePerSecond * damageMult * dt)
end

function OnTriggerExit(dt, node)
    local player = node:GetPlayerComponent()

    if player == nil then
        return
    end

    MovementModifiers.SetSlow(1.0)
    MovementModifiers.SetHandling(1.0)
    MovementModifiers.SetPulseClogged(false)
    MovementModifiers.SetBrined(false) -- HACK: check when camera enters brine instead
end

function RenderUI()
end

return brineConfig
