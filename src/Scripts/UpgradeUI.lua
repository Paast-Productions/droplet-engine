
local pb = nil

local itemRegistry = nil
local fishNodes = {}

local fishNames = {
    "Metal",
    "Wood"
}

function SetAmountText(node, count)
    for _, child in ipairs(node:GetChildren()) do
        if child:GetName() == "Text" then
            child:GetTextComponent():SetText(string.format("%d/x", count))
        end
    end
end

function UpdateActiveFish()
    for fish, node in pairs(fishNodes) do
        local resourceName = nil
        if fish == "Wood" then
            resourceName = "resource:wood"
        elseif fish == "Metal" then
            resourceName = "resource:metal"
        else
            break
        end
        
        local item = itemRegistry:Find(resourceName)

        local count = pb:CountItem(InventoryType.Player, item)

        if count > 0 then
            node:SetActiveSelf(true)
            SetAmountText(node, count)
        else
            node:SetActiveSelf(false)
        end
    end
end

function OnStart()
    pb = self:GetPlayerBehaviour()

    if pb == nil then
        print("PlayerBehaviour is unavailable!")
        return
    end

    itemRegistry = pb:GetItemRegistry()
    
    local wood = itemRegistry:Find("resource:wood")
    pb:AddItem(InventoryType.Player, wood, 10)

    if itemRegistry == nil then
        print("Item registry is unavailable!")
        return
    end

    for _, child in ipairs(self:GetChildren()) do
        local nodeName = child:GetName()

        for _, fishName in ipairs(fishNames) do
            print("nodeName", nodeName)
            print("fishName", fishName)
            if nodeName == fishName then
                fishNodes[fishName] = child
                break
            end
        end
    end

    
end

function OnUpdate(dt)
    if Input:KeyHeld(Key.E) then
        UpdateActiveFish()
    end
end

function RenderUI()

end
