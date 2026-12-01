
local pb = nil

local itemRegistry = nil
local fishNodes = {}

local fishNames = {
    "Metal",
    "Wood"
}

function UpdateActiveFish()
    for fish, node in pairs(fishNodes) do
        local item = nil
        if fish == "Wood" then
            item = itemRegistry:Find("resouce:wood")
        elseif fish == "Metal" then
            item = itemRegistry:Find("resource:metal")
        else
            break
        end

        if pb:CountItem(InventoryType.Player, item) > 0 then
            node:SetActiveSelf(true)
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
