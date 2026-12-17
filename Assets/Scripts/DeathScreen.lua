
local isDead = false
local deathScreenCamera = nil
local connectionLostText = nil
local deathTimer = 0.0
local deathDuration = 8.0
local endScreenFadeInStart = 2.0
local endScreenFadeInDuration = 1.0
local podComponent = nil

function Lerp(a, b, t)
    return a + (b - a) * t
end

function OnStart()
end

-- Called every frame
function OnUpdate(dt)
    if deathScreenCamera == nil then
        deathScreenCamera = self:GetCameraComponent()

        if deathScreenCamera == nil then
            print("ERROR: Could not find CameraComponent on DeathScreen")
        end

        local childNodes = self:GetChildren()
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
    
    local podBehaviour = self:GetPodBehaviour()
    if podBehaviour == nil then
        print("ERROR: PodBehaviour is nil")
        return
    end

    podComponent = podBehaviour:GetPodInScene("PodScene")
    if podComponent == nil then
        print("ERROR: PodComponent is nil")
        return
    end

    if isDead then
        deathTimer = math.min(
            deathTimer + dt, 
            deathDuration
        )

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

    if deathTimer >= deathDuration then
        isDead = false
        
        if podComponent ~= nil then
            podComponent:TriggerRespawn()
        else
            print("ERROR: PodComponent is nil, cannot trigger respawn")
        end
    end
end

function RenderUI()
end

function OnDeath()
    isDead = true
    deathTimer = 0.0
end
