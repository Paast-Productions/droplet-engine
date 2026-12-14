--- This script should sit on the Goo-node (child to Triggerfish)

-- Refs
local playerNode = nil

-- Variables
local explosionDamage = 40
local explosionTimer = 0.0
local explosionTimeout = 0.3
local hasExploded = false
local hasEmitted = false

-- Post explosion lifetime
local selfDestructTimer = 0.0
local selfDestructTimeout = 3.0

local function GetPlayerNode()
    if playerNode ~= nil then
        return
    end

    local pb = self:GetPlayerBehaviour()
    if pb ~= nil then
        playerNode = pb:GetPlayerNode()
    end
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

    -- Let the explosion hitbox linger for 0.3s
    explosionTimer = explosionTimer + dt
    if explosionTimer >= explosionTimeout then
        hasExploded = true
    end

    -- Self destruct after 3.0s
    selfDestructTimer = selfDestructTimer + dt
    if selfDestructTimer >= selfDestructTimeout then
        self:Destroy()
    end

end

-- Called to render variables in the script
function RenderUI()
    _, explosionDamage = ImGui.DragFloat("Explosion Damage", explosionDamage, 1, 0, 100)
    _, explosionTimeout = ImGui.DragFloat("Explosion Timeout", explosionTimeout, 0.05, 0, 2)
end

function OnTrigger()
    -- Damage the player once
    print("OnTrigger")
    if hasExploded == false then
        print("Has not exploded yet. Getting player node")
        GetPlayerNode()

        if playerNode ~= nil then
            playerNode:GetHealthComponent():TakeDamage(explosionDamage)
            print("Damaged player")
            hasExploded = true
            
            -- local parent = self:GetParent() 
            -- if parent ~= nil then
            --     parent:RemoveChild(self, true, true)
            --     parent:Destroy()
            --     print("Disconnected from- and destroyed parent")
            -- else
            --     print("Failed to destroy parent")
            -- end
        else
            print("Falied to get player node")
        end
    end
end
