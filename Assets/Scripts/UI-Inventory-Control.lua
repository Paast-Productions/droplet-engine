local pickedUpItem = require("PickedUpItem")

local backgroundComponent = nil
local textComponent = nil

local backgroundSize = Vec2.new(1.0,1.0)

local ElementSlotNode = nil
local elementSlots = {}
local maxSlots = 8

local playerBehaviour = nil

local itemRegistry = nil
local pendingRecount = true

local backgroundNode = nil
local resourceNode = nil
local upgradeNode = nil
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
    },
    {
        name = "upgrade:heat",
        inventoryKey = "heat",
        node = nil
    },
    {
        name = "upgrade:freeze",
        inventoryKey ="freeze",
        node = nil
    },
    {
        name = "upgrade:range",
        inventoryKey= "range",
        node = nil
    },
    {
        name = "upgrade:range2",
        inventoryKey = "range2",
        node = nil
    },
    {
        name = "upgrade:pressure",
        inventoryKey = "pressure",
        node = nil
    },
    {
        name = "upgrade:pressure2",
        inventoryKey = "pressure2",
        node= nil
    },
    {
        name = "upgrade:brokenEngine",
        inventoryKey = "brokenEngine",
        node = nil
    }

}

local upgrades = {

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
    brokenEngine = 0
}

function RecountInventory()



    inventory.metal = playerBehaviour:CountItem(InventoryType.Drone,itemRegistry:Find("resource:metal"))
    inventory.wood = playerBehaviour:CountItem(InventoryType.Drone,itemRegistry:Find("resource:wood"))
    inventory.copper = playerBehaviour:CountItem(InventoryType.Drone,itemRegistry:Find("resource:copper"))
    inventory.tin = playerBehaviour:CountItem(InventoryType.Drone,itemRegistry:Find("resource:tin"))
    inventory.goo = playerBehaviour:CountItem(InventoryType.Drone,itemRegistry:Find("resource:goo"))
    inventory.explosiveShell = playerBehaviour:CountItem(InventoryType.Drone,itemRegistry:Find("resource:explosiveshell"))
    inventory.gunpowder = playerBehaviour:CountItem(InventoryType.Drone,itemRegistry:Find("resource:gunpowder"))
    inventory.heat = playerBehaviour:CountItem(InventoryType.Drone,itemRegistry:Find("upgrade:heat"))
    inventory.freeze = playerBehaviour:CountItem(InventoryType.Drone,itemRegistry:Find("upgrade:freeze"))
    inventory.range = playerBehaviour:CountItem(InventoryType.Drone,itemRegistry:Find("upgrade:range"))
    inventory.range2 = playerBehaviour:CountItem(InventoryType.Drone,itemRegistry:Find("upgrade:range2"))
    inventory.pressure = playerBehaviour:CountItem(InventoryType.Drone,itemRegistry:Find("upgrade:pressure"))
    inventory.pressure2 = playerBehaviour:CountItem(InventoryType.Drone,itemRegistry:Find("upgrade:pressure2"))
    inventory.brokenEngine = playerBehaviour:CountItem(InventoryType.Drone,itemRegistry:Find("upgrade:repaired_engine_part"))

    pendingRecount = false
end

function UpdateText()
    for _,slot in ipairs(elementSlots) do

        if slot.occupied then

            local count = 0

            for _,resource in ipairs(resources) do
                if resource.name == slot.resourceType then
                    count = inventory[resource.inventoryKey]
                    break
                end
            end

            slot.textComp:SetActiveSelf(true)
            local comp = slot.textComp:GetTextComponent()
            comp:SetText(string.format("%dx", count))
            print(count)
        else
            slot.textComp:SetActiveSelf(false)
        end
    end
end

function countOccupiedSlots()
    local occupiedCount = 0
    for _, slot in ipairs(elementSlots) do
        if slot.occupied then
            occupiedCount = occupiedCount + 1
        end
    end
    return occupiedCount
end

function ResizeBackground()
    local count = countOccupiedSlots()

    if count == 0 then
        backgroundSize = Vec2.new(1.0,1.0)
        backgroundComponent:SetSize(backgroundSize)
        return
    end

    if count == 1 then
        backgroundSize = Vec2.new(1.2,1.8)
    elseif count == 2 then
        backgroundSize = Vec2.new(1.2,2.5)
    elseif count == 3 then
        backgroundSize = Vec2.new(1.2,3.5)
    elseif count == 4 then
        backgroundSize = Vec2.new(1.2,4.5)
    elseif count >= 5 then
        backgroundSize = Vec2.new(2.5,4.5)
    end
    backgroundComponent:SetSize(backgroundSize)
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

    
   
    if not resource.node then
        print("Hasn't found node")
    end

    resource.node:SetActiveSelf(true)
    resource.node:GetTransform():SetPosition(index.position,TransformSpace.Local)

    ResizeBackground()
end

function UnAssignResource(slotIndex)

    local index = elementSlots[slotIndex]
    if not index then
        print("Invalid index (UI-Inventory-controler, UnAssignResource)")
        return
    end

    for _, resource in ipairs(resources) do
        if resource.name == index.resourceType then
            resource.node:SetActiveSelf(false)
        end
    end

    index.occupied = false
    index.resourceType = nil
    index.textComp:SetActiveSelf(false)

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

function Reset()
    for _, slot in ipairs(elementSlots) do
        slot.occupied = false
        slot.resourceType = nil
        slot.textComp:SetActiveSelf(false)
    end

    --Hide 
    for _,resource in ipairs(resources) do
        if resource.node then
            resource.node:SetActiveSelf(false)
        end
    end

    backgroundSize = Vec2.new(1.0,1.0)
    backgroundComponent:SetSize(backgroundSize)
end

function UpdateUI(dt)
    RecountInventory()
    SetElementAtSlot()
    UpdateText()
    ResizeBackground()
end

function FindResourceNodes()
    local succeded = true

    local roots = {
        resourceNode,
        upgradeNode
    }

    for _, root in ipairs(roots) do
        if not root then
            print("Missing inventory element")
            return false
        end
        
        local children = root:GetChildren()
        if not children then
            print("GetChildren returned nil value (UI-Inventory-Controler, FindResourceNodes)")
            succeded = false
            return succeded
        end

        for _,child in ipairs(children) do 
            local childName = child:GetName()
            for _, resource in ipairs(resources) do 
                if childName == resource.name then
                    resource.node = child
                end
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

    for _,child in ipairs(children) do
        if child:GetName() == "ElementSlots" then
            ElementSlotNode = child
        elseif child:GetName() == "resourceElements" then
            resourceNode = child
        elseif child:GetName() == "FullInventoryBackground" then
            backgroundNode = child
        elseif child:GetName() == "upgradeElements" then
            upgradeNode = child
        end
    end

    if not upgradeNode then
        print("Could not find upgradeElements node child (UI-Inventory-Controler)")
        return
    end
    
    if not backgroundNode then
        print("Could not find FullInventoryBackground node child (UI-Inventory-Controler)")
        return
    end

    if not resourceNode then
        print("Could not find resourceElement node child (UI-Inventory-Controler)")
        return
    end


    if not ElementSlotNode then
        print("Could not find element slot node child (UI-Inventory-Controler)")
        return
    end

    backgroundComponent = backgroundNode:GetUIElementComponent()
    if not backgroundComponent then
        print("GetUIElementComponent returned nil value (UI-Inventory-Controer)")
        return 
    end

    local slots = ElementSlotNode:GetChildren()
    if not slots then
        print("GetChildren returned nil value (UI-Inventory-Control)")
        return
    end

    for i, slot in ipairs(slots) do

        local textChild = slot:GetChildren()
        local textNode = nil
        for _,child in ipairs(textChild) do
            if child:GetName() == "TextSlot" then
                textNode = child
            end
        end

        elementSlots[i] = 
        {
            position = slot:GetTransform():GetPosition(TransformSpace.Local),
            occupied = false,
            resourceType = nil,
            textComp = textNode
        }
    end

    local succeded = FindResourceNodes(resourceNode)
    if not succeded then
        print("Did not find all resourceNodes (UI-Inventory-Controler)")
        return
    end

    Reset()
    pendingRecount = true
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
