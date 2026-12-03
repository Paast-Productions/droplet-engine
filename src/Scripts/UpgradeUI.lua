local upgradeRecipes = require("UpgradeRecipes")
local pb = nil

local itemRegistry = nil
local selectedUpgrade = nil
local selectedIndex = 1
local fishNodes = {}

local fishNames = {
    "Metal",
    "Wood"
}

local availableUpgrades = {
    "HeatUpgrade",
    "FreezeUpgrade"
}

function ApplyUpgrade(selectedUpgrade)
    if selectedUpgrade == "FreezeUpgrade" then
        print("Upgrade Freezeeeee")
    elseif selectedUpgrade == "HeatUpgrade" then
        print("Heatt Upgradeeee")
    end
    upgradeRecipes.UpdateRecipeLevel(selectedUpgrade)
end

function TryApplyUpgrade(selectedUpgrade)
    if selectedUpgrade == nil then
        return false
    end
    
    local recipe = upgradeRecipes.GetRecipes(selectedUpgrade, upgradeRecipes.GetUpgradeLevel(selectedUpgrade))

    if recipe == nil then
        print("No recipe found", selectedUpgrade)
        return false
    end

    local requireItems = {}

    for material, requiredAmount in pairs(recipe) do
        local resourceName = "resource:" .. string.lower(material)
        local item = itemRegistry:Find(resourceName)

        if item == nil then
            print("Item not found:", resourceName)
            return false
        end

        local inventoryAmount = pb:CountItem(InventoryType.Player, item)

        if inventoryAmount < requiredAmount then
            print("Not enough", material)
            return false
        end

        table.insert(requireItems, {
            item = item,
            amount = requiredAmount
        })
    end

    for _, required in ipairs(requireItems) do
        pb:RemoveItem(InventoryType.Player, required.item, required.amount)
    end

    print("Upgrade can be applired!")
    return true

end

function SetUpgradeButtonColor(r, g, b)
    for _, child in ipairs(self:GetChildren()) do
        if child:GetName() == "UpgradeButton" then
            for _, child2 in ipairs(child:GetChildren()) do
                if child2:GetName() == "Text" then
                    child2:GetTextComponent():SetColor(r, g, b, 1)
                end
            end
        end
    end
end

function CanUpgrade(selectedUpgrade)
    print("Can upgrade", selectedUpgrade)

    local recipe = upgradeRecipes.GetRecipes(
        selectedUpgrade,
        upgradeRecipes.GetUpgradeLevel(selectedUpgrade)
    )

    -- No recipe available: disable visually.
    if recipe == nil then
        SetUpgradeButtonColor(0.5, 0.5, 0.5)
        return false
    end

    local canUpgrade = true

    for material, requiredAmount in pairs(recipe) do
        local resourceName = "resource:" .. string.lower(material)
        local item = itemRegistry:Find(resourceName)

        if item == nil then
            print("Item not found:", resourceName)
            canUpgrade = false
            break
        end

        local inventoryAmount = pb:CountItem(InventoryType.Player, item)

        if inventoryAmount < requiredAmount then
            canUpgrade = false
            break
        end
    end

    if canUpgrade then
        SetUpgradeButtonColor(0, 1, 0) -- Green
    else
        SetUpgradeButtonColor(1, 0, 0) -- Red
    end

    return canUpgrade
end

function SetRecipeText()
    for _, child in ipairs(self:GetChildren()) do
        if child:GetName() == "Recipes" then
            for _, child2 in ipairs(child:GetChildren()) do
                local upgradeName = child2:GetName()

                if upgradeName == "HeatUpgrade" or upgradeName == "FreezeUpgrade" then
                    local isSelected = selectedUpgrade == upgradeName
                    local isUnlocked = upgradeRecipes.GetUpgradeLevel(upgradeName) > 0

                    if isSelected then
                        child2:GetTextComponent():SetColor(0, 0, 1, 1)
                    else
                        child2:GetTextComponent():SetColor(0, 0, 0, 1)
                    end

                    local displayName = "???"

                    if isUnlocked then
                        if upgradeName == "HeatUpgrade" then
                            displayName = "Heat"
                        else
                            displayName = "Freeze"
                        end
                    end

                    if isSelected then
                        displayName = displayName .. " <-"
                    end

                    child2:GetTextComponent():SetText(displayName)
                end
            end
        end
    end

    UpdateFishVisibility(selectedUpgrade, upgradeRecipes.GetUpgradeLevel(selectedUpgrade))
end

function SetAmountText(node, countInventory, countRecipe)
    for _, child in ipairs(node:GetChildren()) do
        if child:GetName() == "Text" then
            child:GetTextComponent():SetText(string.format("%d/%d", countInventory, countRecipe))
        end
    end
end

function UpdateFishVisibility(upgradeName, upgradeLevel)
    for _, node in pairs(fishNodes) do
        node:SetActiveSelf(false)
    end

    if upgradeLevel <= 0 then
        return
    end

    local recipe = upgradeRecipes.GetRecipes(upgradeName, upgradeLevel)

    if recipe == nil then
        return
    end

    for material, _ in pairs(recipe) do
        local node = fishNodes[material]

        if node ~= nil then
            node:SetActiveSelf(true)
        end
    end
end

function UpdateActiveFish(upgradeName, upgradeLevel)
    CanUpgrade(selectedUpgrade)

    local recipe = upgradeRecipes.GetRecipes(upgradeName, upgradeLevel)

    if recipe == nil then
        return
    end

    for fish, node in pairs(fishNodes) do
        local resourceName = "resource:" .. string.lower(fish)
        local item = itemRegistry:Find(resourceName)

        if item ~= nil then
            local countInventory = pb:CountItem(InventoryType.Player, item)
            local countRecipe = recipe[fish] or 0

            SetAmountText(node, countInventory, countRecipe)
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

    if itemRegistry == nil then
        print("Item registry is unavailable!")
        return
    end
    
    --temp, will be removed
    local wood = itemRegistry:Find("resource:metal")
    local wood2 = itemRegistry:Find("resource:wood")
    local heat = itemRegistry:Find("upgrade:heat")
    pb:AddItem(InventoryType.Player, wood, 2)
    pb:AddItem(InventoryType.Player, wood2, 2)
    pb:AddItem(InventoryType.Player, heat, 1)


    for _, child in ipairs(self:GetChildren()) do
        local nodeName = child:GetName()

        for _, fishName in ipairs(fishNames) do
            if nodeName == fishName then
                fishNodes[fishName] = child
                break
            end
        end
    end

    selectedUpgrade = "HeatUpgrade"
    upgradeRecipes.RegisterRecipes(pb, itemRegistry)
    UpdateActiveFish(selectedUpgrade, upgradeRecipes.GetUpgradeLevel(selectedUpgrade))
    SetRecipeText()
end

function OnUpdate(dt)
    
    if Input:KeyPressed(Key.S) or Input:KeyPressed(Key.ArrowDown) then
        selectedIndex = selectedIndex + 1
        selectedIndex = math.max(1, math.min(selectedIndex, #availableUpgrades))
        selectedUpgrade = availableUpgrades[selectedIndex]
        UpdateActiveFish(selectedUpgrade, upgradeRecipes.GetUpgradeLevel(selectedUpgrade))
        SetRecipeText()
    end
    
    if Input:KeyPressed(Key.W) or Input:KeyPressed(Key.ArrowUp) then
        selectedIndex = selectedIndex - 1
        selectedIndex = math.max(1, math.min(selectedIndex, #availableUpgrades))
        selectedUpgrade = availableUpgrades[selectedIndex]
        UpdateActiveFish(selectedUpgrade, upgradeRecipes.GetUpgradeLevel(selectedUpgrade))
        SetRecipeText()
    end

    

    if Input:KeyPressed(Key.Enter) then    
        print("selectedIndex", selectedIndex)
        print("selectedUpgrade", selectedUpgrade)
        if TryApplyUpgrade(selectedUpgrade) then
            ApplyUpgrade(selectedUpgrade)
            UpdateActiveFish(selectedUpgrade, upgradeRecipes.GetUpgradeLevel(selectedUpgrade))
        end
    end

    if Input:KeyPressed(Key.Escape) then
        local ladder = self:GetLadderComponent()

        if ladder == nil then
            print("ajsing")
            tracy.ZoneEnd()
            return
        end

        ladder:BeginTransition()
        Input:HideCursor(true)
    end


    if Input:KeyPressed(Key.R) then
        selectedUpgrade = "FreezeUpgrade"
        UpdateActiveFish(selectedUpgrade, upgradeRecipes.GetUpgradeLevel(selectedUpgrade))
        SetRecipeText()
    end

        if Input:KeyPressed(Key.E) then
        selectedUpgrade = "HeatUpgrade"
        UpdateActiveFish(selectedUpgrade, upgradeRecipes.GetUpgradeLevel(selectedUpgrade))
        SetRecipeText()
    end
end

function RenderUI()
    
end
