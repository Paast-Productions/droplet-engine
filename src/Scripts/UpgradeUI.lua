local upgradeRecipes = require("UpgradeRecipes")
local pb = nil

local itemRegistry = nil
local fishNodes = {}

local fishNames = {
    "Metal",
    "Wood"
}

function SetAmountText(node, countInventory, countRecipe)
    for _, child in ipairs(node:GetChildren()) do
        if child:GetName() == "Text" then
            child:GetTextComponent():SetText(string.format("%d/%d", countInventory, countRecipe))
        end
    end
end

function UpdateActiveFish(upgradeName, upgradeLevel)
    local recipe = upgradeRecipes.GetRecipes(upgradeName, upgradeLevel)

    if recipe == nil then
        return
    end

    for fish, node in pairs(fishNodes) do
        local resourceName = nil
        if fish == "Wood" then
            resourceName = "resource:wood"
        elseif fish == "Metal" then
            resourceName = "resource:metal"
        else
            break
        end

        if resourceName ~= nil then
            local item = itemRegistry:Find(resourceName)

            if item ~= nil then
                local countInventory = pb:CountItem(InventoryType.Player, item)
                local countRecipe = recipe[fish] or 0

                if countInventory > 0 and countRecipe > 0 then
                    node:SetActiveSelf(true)
                    SetAmountText(node, countInventory, countRecipe)
                else
                    node:SetActiveSelf(false)
                end
            end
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
            if nodeName == fishName then
                fishNodes[fishName] = child
                break
            end
        end
    end

    
end

function OnUpdate(dt)
    if Input:KeyHeld(Key.E) then
        UpdateActiveFish("SuctionRange", 1)
    end

    if Input:KeyHeld(Key.Escape) then
        local ladder = self:GetLadderComponent()

        if ladder == nil then
            print("ajsing")
            tracy.ZoneEnd()
            return
        end

        ladder:BeginTransition()
    end
end

function RenderUI()

end
