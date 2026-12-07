-- Refs
local player = nil

-- Variables
local explosionDamage = 50
local explosionTimer = 0.0
local explosionTimeout = 0.3
local hasExploded = false
local hasEmitted = false

function GetPlayer()
    if player ~=nil then
        return
    end

    player = self:GetPlayerBehaviour():GetPlayerNode()
end

function OnStart()

end

-- Called every frame
function OnUpdate(dt)
    if hasEmitted == false then
        self:GetAudioEmitter("Triggerfish_Explosion"):Play()
        self:GetParticleEmitterComponent():Emit(1000)
        hasEmitted = true
    end

    -- Let the explosion linger for 0.3s
    explosionTimer = explosionTimer + dt
    if explosionTimer >= explosionTimeout then
        hasExploded = true
    end
end

-- Called to render variables in the script
function RenderUI()
    _, explosionDamage = ImGui.DragFloat("Explosion Damage", explosionDamage, 1, 0, 100)
    _, explosionTimeout = ImGui.DragFloat("Explosion Timeout", explosionTimeout, 0.05, 0, 2)
end

function OnTrigger()
    -- Damage the player once
    if hasExploded == false then
        GetPlayer()
        if player ~= nil then
            player:GetHealthComponent():TakeDamage(explosionDamage)
            print("Damaged player")
            hasExploded = true
        else
            print("Failed to find player node")
        end
    else
        print("Already Exploded")
    end
end
