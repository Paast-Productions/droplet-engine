local pickedUpItem = require("PickedUpItem")

local backgroundComponent = nil
local textComponent = nil


local ElementSlotNode = nil
local elementSlots = {}
local maxSlots = 8

local playerBehaviour = nil

local itemRegistry = nil
local pendingRecount = true

-- ultimate resource table
local resources = {
    {
        name = "resource:Metal",
        inventoryKey = "metal",
        node = nil
    },
    {
        name = "resource:Wood",
        inventoryKey = "wood",
        node = nil
    },
    {
        name = "resource:Copper",
        inventoryKey = "copper",
        node = nil
    },
    {
        name = "resource:Tin",
        inventoryKey = "tin",
        node = nil
    },
    {
        name = "resource:Goo",
        inventoryKey = "goo",
        node = nil
    },
    {
        name = "resource:ExplosiveShell",
        inventoryKey = "explosiveShell",
        node = nil
    },
    {
        name = "resource:Gunpowder",
        inventoryKey = "gunpowder",
        node = nil
    }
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

    pendingRecount = false
end



function AssignResource(slotIndex,resource)
    local index = elementSlots[slotIndex]

    if not index then
        print("Invalid index (UI-Inventory-controler, AssignResource)")
        return
    end
    
    index.occupied = true
    index.resourceType = resource.name

    --todo find the resourceElement with that name and move it's position to the indexes transform

end

function UnAssignResource(slotIndex)

    local index = elementSlots[slotIndex]
    if not index then
        print("Invalid index (UI-Inventory-controler, UnAssignResource)")
        return
    end

    index.occupied = false
    index.resourceType = nil

    -- todo move the previous resource away from here so we don't see it
end

function CheckAlreadyAssigned(resourceName)
    for i = 1, #elementSlots do
        if resourceName == elementSlots[i].resourceType then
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

    -- Remove resources first
    --i don't know a scenario where this happens - Gupta

    for i, slot in ipairs(elementSlots) do
        if slot.occupied then
            local shouldUnAssign = true

            for _, resource in ipairs(resources) do
                if resource.name == slot.resourceType then
                    local count = inventory[resource.inventoryKey]
                    if count > 0 then
                        shouldUnAssign = false
                    end
                    
                end
            end

            if shouldUnAssign then
                UnAssignResource(i)
            end
        end
    end

    --display resources that are not displayed
    for _,resource in ipairs(resources) do
        local count = inventory[resource.inventoryKey]
        if count > 0 then
            
            local isAssigned = CheckAlreadyAssigned(resource.name)
            -- Has more than 0 items and has no slots means it needs it must be assigned a free slot
            if not isAssigned then
                local freeSlot = FindFreeSlot()
                if not freeSlot then
                    print("Max slot capacity reached (UI-Inventory-Controler)") -- Will probably never happen, we have 8 slots so we would need 9 unique items for this to happen, outside of in editor us giving ourself every resource
                    return
                else
                    AssignResource(freeSlot,resource)
                end
            end

        end

    end

end


function UpdateUI(dt)
    RecountInventory()
end

function FindResourceNodes(resourceRoot)
    local succeded = true

    -- collect the children, yes collect (:
    local children = resourceRoot:GetChildren()
    if not children then
        print("GetChildren returned nil value (UI-Inventory-Controler, FindResourceNodes)")
        succeded = false
        return succeded
    end

    -- find children with the names 
    for _,child in ipairs(children) do 
        local childName = child:GetName()
        for _, resource in ipairs(resources) do 
            if childName == resource.name then
                resource.node = child
            end
        end
    end

    -- check if we found all the children, no one can get away
    for _, resource in ipairs(resources) do
        if not resource.node then
            print("Could not find resource node: ".. resource.name)
            succeded = false
        end
    end

    return succeded 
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

    local resourceNode = nil
    for _,child in ipairs(children) do
        if child:GetName() == "ElementSlots" then
            ElementSlotNode = child
        elseif child:GetName() == "resourceElements" then
            resourceNode = child
        end

    end

    if not resourceNode then
        print("Could not find resourceElement node child (UI-Inventory-Controler)")
        return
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

    local succeded = FindResourceNodes(resourceNode)
    if not succeded then
        print("Did not find all resourceNodes (UI-Inventory-Controler)")
        return
    end
end

-- Called every frame
function OnUpdate(dt)

    if pickedUpItem.GetHasItem() then 
        pendingRecount = true
        pickedUpItem.SetHasItem(false)
    end

    if pendingRecount then
        UpdateUI()
        pendingRecount = false
    end

end

-- Called to render variables in the script
function RenderUI()

end
