local pickedUpItem = require("PickedUpitem")
local suctionSystem = require("SuctionSystem")

local hasPickedUpItem = false
local showUI = false

local textChild = nil
local backgroundChild = nil

local textComponent = nil
local uiComponent = nil

local activationDuration = 0.0
local duration = 3.0
function SetMode(value)
    textChild:SetActiveSelf(value)
    backgroundChild:SetActiveSelf(value)
end

function IsItemUpgrade(item)

    if item == CollectibleType.Upgrade then
        textComponent:SetText("Picked up upgrade part")
        return true
    end

    if item == CollectibleType.BrokenPart then
        textComponent:SetText("Engine part found!")
        return true
    end

    return false
end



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

    if pickedUpItem.GetItem() then

        item = pickedUpItem.GetItem()
        --Check if item is an upgrade part
        if IsItemUpgrade(item) then
            hasPickedUpItem = true
            activationDuration = duration
            print("Picked Up Upgrade")
        end
        
        pickedUpItem.SetItem(nil)
        --If we have picked up item show text and background in a certain amount of time
    end

    if hasPickedUpItem then
        --show notification
        SetMode(true)
        activationDuration = activationDuration - dt
        if activationDuration <= 0.0 then
            hasPickedUpItem = false
        end
    else
        SetMode(false)
    end


    --duration timer, hasPickedUpItem should be set to false it is true after a certain time

end

-- Called to render variables in the script
function RenderUI()

end
