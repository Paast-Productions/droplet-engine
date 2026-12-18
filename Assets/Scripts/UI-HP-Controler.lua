local playerBehaviour
local uiElement
local healthComponent

local maxHealth

local lastHP = 0

local size = Vec2.new(0.0, 0.0)

local flashTimer = 0.0
local flashDuration = 0.6      -- total time the flash lasts after taking damage
local blinkInterval = 0.3    -- time between flash on/off toggles
local blinkTimer = 0.0
local flashOn = false

local damageTaken = 1.0
local damageBarTaken = 1.0

local parentNode = nil
local backgroundUIElement = nil

local backgroundSize = Vec2.new(0.0, 0.0)

-- Called when script starts
function OnStart()

    -- Fetch the parent so that we can reach the background bar
    -- and match both bars' size
    parentNode = self:GetParent()
    if not parentNode then
        print("GetParent returned nil (UI-HP-Controler)")
        return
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

    uiElement = self:GetUIElementComponent()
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
    if not healthComponent or not uiElement then return end

    local currentHealth = healthComponent:GetHealth()

    -- Took damage
    if currentHealth < lastHP then
        if flashTimer <= 0.0 then
            -- Flash is starting fresh: begin the blink cycle
            blinkTimer = 0.0
            flashOn = true
            uiElement:SetFlashActive(true)
        end
        -- Already flashing: just extend it, don't touch the blink phase
        flashTimer = flashDuration
    end

    -- Handle the blinking
    if flashTimer > 0.0 then
        flashTimer = flashTimer - dt
        blinkTimer = blinkTimer + dt

        if blinkTimer >= blinkInterval then
            blinkTimer = blinkTimer - blinkInterval
            flashOn = not flashOn
            uiElement:SetFlashActive(flashOn)
        end

        -- Flash finished: turn it off and reset
        if flashTimer <= 0.0 then
            flashTimer = 0.0
            flashOn = false
            uiElement:SetFlashActive(false)
            damageTaken = 1.0
            damageBarTaken = 1.0
        end
    end

    local fillAmount = currentHealth / maxHealth

    -- Set the new size for both bars (easier with two variables since they scale differently)
    size = Vec2.new(fillAmount, damageTaken)
    uiElement:SetSize(size)
    backgroundSize = Vec2.new(1.0, damageBarTaken)
    backgroundUIElement:SetSize(backgroundSize)

    if currentHealth == 0 then
        uiElement:SetSize(Vec2.new(-0.01, 0.0))
    end

    lastHP = currentHealth
end

-- Called to render variables in the script
function RenderUI()

end