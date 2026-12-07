
local playerBehaviour
local uiElement
local healthComponent

local maxHealth


local size = Vec2.new(0.0,0.0)
local scale = Vec2.new(0.0,0.0)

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
    

    size = uiElement:GetSize()
    scale = uiElement:GetScale()
    maxHealth = playerBehaviour:GetMaxHealth()
end

-- Called every frame
function OnUpdate(dt)

    local currentHealh = playerBehaviour:GetHealthComponent()

end

-- Called to render variables in the script
function RenderUI()

end
