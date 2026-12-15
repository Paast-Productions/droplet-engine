
local health = nil
local playerBeh = nil
local podComponent = nil

-- Called when script starts
function OnStart()
    health = self:GetHealthComponent()

    local player = self:GetPlayerComponent()
    playerBeh = player:GetPlayerBehaviour()
    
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
end

-- Called every frame
function OnUpdate(dt)
    if health == nil or playerBeh == nil or podComponent == nil then
        return
    end

    if health:GetHealth() <= 0 then
        health:Heal(health:GetMaxHealth())
        local freezeLevel = playerBeh:GetFreezeLevel()
        playerBeh:IncreaseFreezeLevel(-freezeLevel)
        playerBeh:ClearDroneInventory()

        podComponent:TriggerDeath(self)
    end
end

-- Called to render variables in the script
function RenderUI()

end
