
local playerBehaviour
local uiElement
local healthComponent

local maxHealth

local lastHP = 0

local size = Vec2.new(0.0,0.0)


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
    
end

-- Called every frame
function OnUpdate(dt)

    local currentHealth = healthComponent:GetHealth()
    if currentHealth ~= lastHP then


    end
    local fillAmount = currentHealth / maxHealth
    size = Vec2.new(fillAmount,1.0)
    uiElement:SetSize(size)
    print(fillAmount)
    if currentHealth == 0 then
       uiElement:SetSize(Vec2.new(-0.01,0.0))
    end

end

-- Called to render variables in the script
function RenderUI()

end
