
local isDead = false
local deathScreenCamera = nil
local connectionLostText = nil
local deathTimer = 0.0
local deathDuration = 8.0
local endScreenFadeInStart = 2.0
local endScreenFadeInDuration = 1.0
local podComponent = nil
local staticPlayer = nil
local staticFadeInTime = 0.5
local staticStartDb = -32.0
local staticEndDb = -12.0
local staticGainCurve = 0.2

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
            print("ERROR: Could not find Camera on DeathScreen")
        end

        connectionLostText = self:GetChildByName("ConnectionLostText", true)
        if connectionLostText == nil then
            print("ERROR: Could not find ConnectionLostText on DeathScreen")
        end
        
        local staticPlayerNode = self:GetChildByName("StaticAudio", true)
        if staticPlayerNode == nil then
            print("ERROR: Could not find StaticPlayerNode on DeathScreen")
        else
            staticPlayer = staticPlayerNode:GetAudioPlayer("Noise")
            if staticPlayer == nil then
                print("ERROR: Could not find AudioPlayer on StaticPlayerNode")
            end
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

        if staticPlayer ~= nil then
            local staticFadeInStrength = math.min(deathTimer / staticFadeInTime, 1.0)
            staticPlayer:SetVolumeDb(Lerp(staticStartDb, staticEndDb, staticFadeInStrength ^ staticGainCurve))
        end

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

        if staticPlayer ~= nil then
            print("BBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBB")
            staticPlayer:Stop()
        end
        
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
        
    local staticPlayerNode = self:GetChildByName("StaticAudio", true)
    if staticPlayerNode == nil then
        print("ERROR: Could not find StaticPlayerNode on DeathScreen")
    else
        staticPlayer = staticPlayerNode:GetAudioPlayer("Noise")
        if staticPlayer == nil then
            print("ERROR: Could not find AudioPlayer on StaticPlayerNode")
        end
    end

    if staticPlayer ~= nil then
        print("AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA")
        staticPlayer:Play()
        staticPlayer:SetVolumeDb(staticStartDb)
    end
end
