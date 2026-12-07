
local playerBehaviour
local uiElement
local playerComponent

local size = Vec2.new(0.0,0.0)
local scale = Vec2.new(0.0,0.0)

-- Called when script starts
function OnStart()

    playerComponent = self:GetPlayerComponent()
    if not playerComponent then
        print("GetPlayerComponent returned nil (UI-HP-Controler)")
        return
    end

    playerBehaviour = playerComponent:GetPlayerBehaviour()
    if not playerBehaviour then
        print("GetPlayerBehaviour returned nil (UI-HP-Controler)")
        return
    end

    uiElement =  self:GetUIElementComponent()
    if not uiElement then
        print("GetUIElementComponent returned nil (UI-HP-Controler)")
        return
    end

    size = uiElement:GetSize()
    scale = uiElement:GetScale()
end

-- Called every frame
function OnUpdate(dt)
    
end

-- Called to render variables in the script
function RenderUI()

end
