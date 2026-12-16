local fullInventoryNode = nil
local compactedInventoryNode = nil

local playerBehaviour = nil

local showFullInventory = false


function SwitchMode(value)
    if value then
        fullInventoryNode:SetActiveSelf(true)
        compactedInventoryNode:SetActiveSelf(false)

    else
        fullInventoryNode:SetActiveSelf(false)
        compactedInventoryNode:SetActiveSelf(true)        
    end

end

-- Called when script starts
function OnStart()
    local children = self:GetChildren()
    if not children then
        print("GetChildren returned nil value (UI-Inventory-Switch)")
        return
    end
    for _,child in ipairs(children) do
        if child:GetName() == "FullInventory" then
            fullInventoryNode = child
        elseif child:GetName() == "CompactedInventory" then
            compactedInventoryNode = child
        end
    end

    if not fullInventoryNode then
        print("Could not find full inventory child (UI-Inventory-Switch)")
        return
    end

    if not compactedInventoryNode then
        print("Could not find compacted inventory child (UI-Inventory-Switch)")
        return
    end

    playerBehaviour = self:GetPlayerBehaviour()
    if not playerBehaviour then
        print( "GetPlayerBehaviour returned nil value (UI-Inventory-Switch)")
        return
    end

end

-- Called every frame
function OnUpdate(dt)

    if Input:KeyHeld(Key.Tab) then
        SwitchMode(true)
    else
        SwitchMode(false)
    end
end

-- Called to render variables in the script
function RenderUI()

end
