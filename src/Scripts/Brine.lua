
local MovementModifiers = require("MovementModifiers")

local damageComp = nil

-- Freeze configuration
local brineConfig = {}
brineConfig.speedMultiplier = 0.8
brineConfig.handlingMultiplier = 0.8

local damagePerSecond = 5

function OnStart()
    damageComp = self:GetHazardComponent()

    if damageComp == nil then
        print("ERROR: DamageComponent missing!")
        return
    end
end

function OnTrigger(dt, node)
    local health = node:GetHealthComponent()
    local player = node:GetPlayerComponent()

    if health == nil or player == nil or damageComp == nil then
        return
    end

    local pb = player:GetPlayerBehaviour()

    if pb == nil then
        return
    end

    MovementModifiers.SetSlow(brineConfig.speedMultiplier)
    MovementModifiers.SetHandling(brineConfig.handlingMultiplier)

    health:TakeDamage(damagePerSecond * dt)

    -- Prevent immediate recovery after leaving the hazard.
    pb:SetFreezeTimer(recoveryDelay)
end

function RenderUI()
end

return brineConfig
