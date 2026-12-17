
local playerBehaviour
local uiElement
local healthComponent

local maxHealth

local lastHP = 0

local size = Vec2.new(0.0,0.0)

local flashTimer = 0.0
local flashDuration = 0.15

local damageTaken = 1.0
local damageBarTaken = 1.0

local parentNode = nil
local backgroundUIElement = nil

local backgroundSize = Vec2.new(0.0, 0.0)
-- Called when script starts
function OnStart()

    -- Fetch the parent so that we can reach the backgroundbar
    -- And match the both bars size
    parentNode = self:GetParent()
    if not parentNode then
        print("GetParent return nil (UI-HP-Controler)")
    end

    for _, child in ipairs(parentNode:GetChildren()) do
        if child:GetName() == "background" then
            backgroundUIElement = child:GetUIElementComponent()
        end
    end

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
    backgroundSize = backgroundUIElement:GetSize()

    lastHP = healthComponent:GetHealth()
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
        damageBarTaken = 1.5
        -- When timer goes off reset size and color
        if flashTimer <= 0.0 then
            damageTaken = 1.0
            damageBarTaken = 1.0
            uiElement:SetFlashActive(false)
        end
    end
    local fillAmount = currentHealth / maxHealth
    
    -- Set the new size for both bars (easier with two variables since they scale different)
    size = Vec2.new(fillAmount, damageTaken)
    uiElement:SetSize(size)
    backgroundSize = Vec2.new(1.0, damageBarTaken)
    backgroundUIElement:SetSize(backgroundSize)

    if currentHealth == 0 then
       uiElement:SetSize(Vec2.new(-0.01,0.0))
    end
    lastHP = currentHealth
end

-- Called to render variables in the script
function RenderUI()

end
