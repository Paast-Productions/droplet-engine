
local playerBehaviour
local uiElement
local healthComponent

local maxHealth

local lastHP = 0

local size = Vec2.new(0.0,0.0)

local flashTimer = 0.0
local flashDuration = 0.15

local damageTaken
-- Called when script starts
function OnStart()

    playerBehaviour = self:GetPlayerBehaviour()
    if not playerBehaviour then
        print("GetPlayerBehaviour returned nil (UI-HP-Controler)")
        return
    end

    uiElement =  self:GetUIElementComponent()
    if not uiElement then
        print("GetUIElementComponent returned nil (UI-HP-Controler)")
        return
    end

    local player = playerBehaviour:GetPlayerNode()
    if not player then
        print("GetPlayerNode returned nil (UI-HP-Controler)")
        return
    end

    healthComponent = player:GetHealthComponent()
    if not healthComponent then
        print("GetHealthComponent returned nil (UI-HP-Controler)")
        return
    end

    size = uiElement:GetSize()
    scale = uiElement:GetScale()
    maxHealth = playerBehaviour:GetMaxHealth()

    lastHP = healthComponent:GetHealth()
    damageTaken = 1.0
end

-- Called every frame
function OnUpdate(dt)

    local currentHealth = healthComponent:GetHealth()
    if currentHealth ~= lastHP then
        uiElement:SetFlashActive(true)  
        flashTimer = flashDuration
        
    elseif flashTimer > 0.0 then
        flashTimer = flashTimer - dt
        damageTaken = 1.8
        if flashTimer <= 0.0 then
            damageTaken = 1.0
            uiElement:SetFlashActive(false)
        end
    end
    local fillAmount = currentHealth / maxHealth
    size = Vec2.new(fillAmount, damageTaken)
    uiElement:SetSize(size)
    if currentHealth == 0 then
       uiElement:SetSize(Vec2.new(-0.01,0.0))
    end
    lastHP = currentHealth
end

-- Called to render variables in the script
function RenderUI()

end
