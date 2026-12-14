local state = "ALIVE"

local deathScreen = nil
local deathScreenCamera = nil
local connectionLostText = nil
local deathTimer = 0.0
local deathDuration = 8.0
local endScreenFadeInStart = 2.0
local endScreenFadeInDuration = 1.0
local sinkSpeed = 0.0
local respawnPos = nil

local screenAlpha = 0.0

local health = nil
local physics = nil
local trans = nil
local pb = nil

local movementScript = nil

function Lerp(a, b, t)
    return a + (b - a) * t
end

-- Called when script starts
function OnStart()
    health = self:GetHealthComponent()
    physics = self:GetPhysicsComponent()
    trans = self:GetTransform()
    respawnPos = trans:GetPosition(TransformSpace.World)

    local player = self:GetPlayerComponent()
    pb = player:GetPlayerBehaviour()
    movementScript = self:GetScriptComponent("DroneControl.lua")

    if movementScript == nil then
        print("ERROR: Can find movement script")
    end
end

-- Called every frame
function OnUpdate(dt)

    if deathScreen == nil then
        -- Get "DeathScreen" childNode
        local childNodes = self:GetChildren()
        for i = 1, #childNodes do
            if childNodes[i]:GetName() == "DeathScreen" then
                deathScreen = childNodes[i]
                break
            end
        end
        
        if deathScreen == nil then
            print("ERROR: Could not find DeathScreen child node")
        else
            deathScreenCamera = deathScreen:GetCameraComponent()

            if deathScreenCamera == nil then
                print("ERROR: Could not find CameraComponent on DeathScreen")
            end

            childNodes = deathScreen:GetChildren()
            for i = 1, #childNodes do
                if childNodes[i]:GetName() == "ConnectionLostText" then
                    connectionLostText = childNodes[i]
                    break
                end
            end

            if connectionLostText == nil then
                print("ERROR: Could not find ConnectionLostText on DeathScreen")
            end
        end
    end

    if health == nil or physics == nil or trans == nil then
        return
    end

    if state == "ALIVE" then
        if health:GetHealth() <= 0 then
            state = "DYING"
            deathTimer = 0.0
            movementScript:Call("OnDeath")
            movementScript:SetActiveSelf(false)
        end

    elseif state == "DYING" then
        deathTimer = math.min(
            deathTimer + dt, 
            deathDuration
        )

        if deathScreen ~= nil then
            deathScreen:SetActiveSelf(true)

            if deathScreenCamera ~= nil then
                local fadeInStrength = math.min(
                    math.max((deathTimer - endScreenFadeInStart) / endScreenFadeInDuration, 0.0),
                    1.0
                )
                deathScreenCamera:SetEffectAmount("Noise", Lerp(1.0, 0.2, fadeInStrength))
            end

            if connectionLostText ~= nil then
                local blinkOn = math.floor(deathTimer * 2.0) % 2 == 0
                connectionLostText:SetActiveSelf(blinkOn)
            end
        end

        local progress = deathTimer / deathDuration

        screenAlpha = progress * progress * (3.0 - 2.0 * progress)

        physics:SetVelocity(Vec3.new(0.0, -sinkSpeed * dt, 0.0))

        pb:SetFreezeLevel(0)
        pb:SetDroneTemp(0)
        pb:SetOutsideTemp(0)

        if deathTimer >= deathDuration then
            state = "RESPAWNING"
        end
    elseif state == "RESPAWNING" then
        if deathScreen ~= nil then
            deathScreen:SetActiveSelf(false)
        end

        -- local newPos = Vec3.new(46.000, 12.000, -20.000)        
        trans:SetPosition(respawnPos)
        health:Heal(health:GetMaxHealth())
        local freezeLevel = pb:GetFreezeLevel()
        pb:IncreaseFreezeLevel(-freezeLevel)
        pb:ClearDroneInventory()
        physics:SetVelocity(Vec3.new(0.0, 0.0, 0.0))

        deathTimer = 0.0
        state = "ALIVE"
        screenAlpha = 0.0
        movementScript:SetActiveSelf(true)
    end
end

-- Called to render variables in the script
function RenderUI()

end
