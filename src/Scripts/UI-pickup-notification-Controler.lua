local PickedUpItem = require("PickedUpitem")

local hasPickedUpItem = false
local showUI = false

local textChild = nil
local backgroundChild = nil

local textComponent = nil
local uiComponent = nil

local standardString = "Picked up: "


-- Called when script starts
function OnStart()
    local children = self:GetChildren()
    if not children then 
        print("GetChildren returned nil value (UI-pickup-notification-Controler)")
        return
    end

    for _,child in ipairs(children) do
        if child:GetName() == "PickUpText" then
            textChild = child
        elseif child:GetName() == "PickUpBackground" then
            backgroundChild = child
        end
    end

    if not textChild then
        print("Could not find PickUpText node (UI-pickup-notification-Controler)")
        return
    end

    if not backgroundChild then
        print("Could not find PickUpBackground node (UI-pickup-notification-Controler)")
        return
    end

    textComponent = textChild:GetTextComponent()
    if not textComponent then
        print("GetTextComponent returned nil value  (UI-pickup-notification-Controler)")
        return
    end

    uiComponent = backgroundChild:GetUIElementComponent()
    if not uiComponent then
        print("GetUIElementComponent returned nil value  (UI-pickup-notification-Controler)")
        return
    end

end

-- Called every frame
function OnUpdate(dt)

    if hasPickedUpItem or PickedUpItem.GetItem() then
        --If we have picked up item show text and background in a certain amount of time
        print("Picked up item and show ui")
    end

end

-- Called to render variables in the script
function RenderUI()

end
