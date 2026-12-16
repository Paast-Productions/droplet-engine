local textComponent = nil
local playerBehaviour = nil
-- Called when script starts
function OnStart()
    textComponent = self:GetTextComponent()
    if not textComponent then
        print("GetTextComponent returned nil value (UI-CompactedInventory-Controler)")
        return
    end

    playerBehaviour = self:GetPlayerBehaviour()
    if not playerBehaviour then
        print("GetPlayerBehaviour returned nil value (UI-CompactedInventory-Controler)")
        return
    end
end

-- Called every frame
function OnUpdate(dt)
    local itemCount = playerBehaviour:CountAllItems(InventoryType.Drone)
    textComponent:SetText(string.format("Items: %dx", itemCount))
        
end

-- Called to render variables in the script
function RenderUI()

end
