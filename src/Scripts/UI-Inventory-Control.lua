local pickedUpItem = require("PickedUpItem")

local backgroundComponent = nil
local textComponent = nil


local ElementSlotNode = nil
local elementSlots = {}
local maxSlots = 8

local playerBehaviour = nil

local itemRegistry = nil
local pendingRecount = true

resourceNames = {
    "resource:Metal",
    "resource:Wood",
    "resource:Copper",
    "resource:Tin",
    "resource:Goo",
    "resource:ExplosiveShell",
    "resource:Gunpowder"
}

upgradeNames = {
    "upgrade:heat",
    "upgrade:freeze",
    "upgrade:range",
    "upgrade:range2",
    "upgrade:pressure",
    "upgrade:pressure2",
    "upgrade:bomb"
}

local inventory = 
{
    metal = 0,
    wood = 0,
    copper = 0,
    tin = 0,
    goo = 0,
    explosiveShell = 0,
    gunpowder = 0,
    heat= 0,
    freeze = 0,
    range = 0,
    range2 = 0,
    pressure = 0,
    pressure2 = 0,
    bomb = 0
}

function RecountInventory()
    inventory.metal = playerBehaviour:CountItem(InventoryType.Drone,itemRegistry:Find("resource:Metal"))
    inventory.wood = playerBehaviour:CountItem(InventoryType.Drone,itemRegistry:Find("resource:Wood"))
    inventory.copper = playerBehaviour:CountItem(InventoryType.Drone,itemRegistry:Find("resource:Copper"))
    inventory.tin = playerBehaviour:CountItem(InventoryType.Drone,itemRegistry:Find("resource:Tin"))
    inventory.goo = playerBehaviour:CountItem(InventoryType.Drone,itemRegistry:Find("resource:Goo"))
    inventory.explosiveShell = playerBehaviour:CountItem(InventoryType.Drone,itemRegistry:Find("resource:ExplosiveShell"))
    inventory.gunpowder = playerBehaviour:CountItem(InventoryType.Drone,itemRegistry:Find("resource:Gunpowder"))
    inventory.heat = playerBehaviour:CountItem(InventoryType.Drone,itemRegistry:Find("upgrade:heat"))
    inventory.freeze = playerBehaviour:CountItem(InventoryType.Drone,itemRegistry:Find("upgrade:freeze"))
    inventory.range = playerBehaviour:CountItem(InventoryType.Drone,itemRegistry:Find("upgrade:range"))
    inventory.range2 = playerBehaviour:CountItem(InventoryType.Drone,itemRegistry:Find("upgrade:range2"))
    inventory.pressure = playerBehaviour:CountItem(InventoryType.Drone,itemRegistry:Find("upgrade:pressure"))
    inventory.pressure2 = playerBehaviour:CountItem(InventoryType.Drone,itemRegistry:Find("upgrade:pressure2"))
    inventory.bomb = playerBehaviour:CountItem(InventoryType.Drone,itemRegistry:Find("upgrade:bomb"))
    print("Recounted inventory")
    pendingRecount = false
end

function AssignResource(slotIndex,name)
    local index = elementSlots[slotIndex]

    index.occupied = true
    index.resourceType = name
end

function CheckAlreadyAssigned(name)
    for i = 1, #elementSlots do
        if name == elementSlots[i].resourceType then
            return true
        end
    end
    return false
end

function FindFreeSlot()

    for i = 1 , #elementSlots do
        if not elementSlots[i].occupied then
            return i
        end
    end

    return nil

end

function SetElementAtSlot()
    for name, count in pairs(inventory) do
        --Check if the element has more than 0 items, and also if the item already has been assigned in that case

        if count > 0 then
            if not CheckAlreadyAssigned(name) then
                local freeSlot = FindFreeSlot()
                AssignResource(freeSlot, name)
            end
        end

    end
end


function UpdateUI(dt)
    RecountInventory()
end

-- Called when script starts
function OnStart()
    playerBehaviour = self:GetPlayerBehaviour()
    if not playerBehaviour then
        print("GetPlayerBehaviour returned nil value (UI-Inventory-Control)")
        return
    end

    itemRegistry = playerBehaviour:GetItemRegistry()
    if not itemRegistry then
        print("GetItemRegistry returned nil value (UI-Inventory-Control)")
        return
    end

    local children = self:GetChildren()
    if not children then 
        print("GetChildren returned nil value (UI-Inventory-Control)")
        return
    end

    for _,child in ipairs(children) do
        if child:GetName() == "ElementSlots" then
            ElementSlotNode = child
        end
    end

    if not ElementSlotNode then
        print("Could not find element slot node child (UI-Inventory-Controler)")
        return
    end

    local slots = ElementSlotNode:GetChildren()
    if not slots then
        print("GetChildren returned nil value (UI-Inventory-Control)")
        return
    end

    for i, slot in ipairs(slots) do
        elementSlots[i] = 
        {
            transform = slot:GetTransform(),
            occupied = false,
            resourceType = nil
        }
    end

end

-- Called every frame
function OnUpdate(dt)

    if pickedUpItem.GetHasItem() then 
        UpdateUI(dt)
        pickedUpItem.SetHasItem(false)
    end

    if pendingRecount then
        UpdateUI()
    end

end

-- Called to render variables in the script
function RenderUI()

end
