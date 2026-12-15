
local upgradeRecipes = require("UpgradeRecipes")
local pb = nil
local itemRegistry = nil
local isStarted = false

local selectedUpgrade = nil
local selectedIndex = 1
local fishNodes = {}

local fishNames = {
    "Metal",
    "Wood",
    "Tin",
    "Copper",
    "Goo",
    "ExplosiveShell",
    "Gunpowder"
}

local availableTabs = {
    "Inventory",
    "HeatUpgrade",
    "RangeUpgrade",
    "FreezeUpgrade",
    "PressureUpgrade",
    "RangeUpgrade2",
    "PressureUpgrade2",
    "BombUpgrade"
}

function ApplyUpgrade(selectedUpgrade)
    upgradeRecipes.SetUpgradeCrafted(pb, selectedUpgrade, true)
    ApplyCheckmark(selectedUpgrade, true)
end

function ApplyCheckmark(selectedUpgrade, marked)
    for _, child in ipairs(self:GetChildren()) do
        if child:GetName() == "Recipes" then
            for _, child2 in ipairs(child:GetChildren()) do
                if child2:GetName() == selectedUpgrade then
                    for _, mark in ipairs(child2:GetChildren()) do
                        if mark:GetName() == "Mark" then
                            mark:SetActiveSelf(marked)
                        end
                    end
                end
            end
        end
    end
end

function TryApplyUpgrade(selectedUpgrade)
    if selectedUpgrade == nil then
        return false
    end

    if not upgradeRecipes.IsUpgradeOwned(selectedUpgrade) then
        return
    end

    if upgradeRecipes.IsUpgradeCrafted(selectedUpgrade) then
        return
    end
    
    local recipe = upgradeRecipes.GetRecipes(selectedUpgrade)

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

function SetUpgradeButtonColor(r, g, b, a)
    for _, child in ipairs(self:GetChildren()) do
        if child:GetName() == "UpgradeButton" then
            for _, child2 in ipairs(child:GetChildren()) do
                if child2:GetName() == "Text" then
                    child2:GetTextComponent():SetColor(r, g, b, a)
                end
            end
        end
    end
end

function SetUpgradeText(canCraft)
    for _, child in ipairs(self:GetChildren()) do
        if child:GetName() == "UpgradeButton" then
            for _, child2 in ipairs(child:GetChildren()) do
                if child2:GetName() == "Text" then
                    if canCraft then
                        child2:GetTextComponent():SetText("Craft!")
                    else
                        child2:GetTextComponent():SetText("Craft?")
                    end
                end
            end
        end
    end
end

function CanUpgrade(selectedUpgrade)

    local recipe = upgradeRecipes.GetRecipes(selectedUpgrade)

    if not upgradeRecipes.IsUpgradeOwned(selectedUpgrade) then
        print(upgradeRecipes.IsUpgradeOwned(selectedUpgrade))
        SetUpgradeButtonColor(0.3, 0.3, 0.3, 1)
        SetUpgradeText(false)
        return false
    end

    if upgradeRecipes.IsUpgradeCrafted(selectedUpgrade) then
        SetUpgradeButtonColor(0.3, 0.3, 0.3, 0)
        SetUpgradeText(false)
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

        if upgradeRecipes.IsUpgradeOwned(selectedUpgrade) == false then
            print("what", selectedUpgrade)
            canUpgrade = false
            break
        end

    end

    if canUpgrade then
        SetUpgradeButtonColor(0, 0.5, 0.3, 1) -- Green
        SetUpgradeText(true)
    else
        SetUpgradeButtonColor(0.3, 0.3, 0.3, 1) -- Red
        SetUpgradeText(false)
    end

    return canUpgrade
end

function SetRecipeText()
    for _, child in ipairs(self:GetChildren()) do
        if child:GetName() == "Recipes" then
            for _, child2 in ipairs(child:GetChildren()) do
                local upgradeName = child2:GetName()

                if upgradeName == "HeatUpgrade" or
                   upgradeName == "FreezeUpgrade" or
                   upgradeName == "RangeUpgrade" or
                   upgradeName == "RangeUpgrade2" or
                   upgradeName == "PressureUpgrade" or
                   upgradeName == "PressureUpgrade2" or
                   upgradeName == "BombUpgrade" then

                    local isSelected = selectedUpgrade == upgradeName
                    local isUnlocked = upgradeRecipes.IsUpgradeOwned(upgradeName)
                    
                    local displayName = "???"

                    if isUnlocked then
                        if upgradeName == "HeatUpgrade" then
                            displayName = "Heat Shield"
                        elseif upgradeName == "FreezeUpgrade" then
                            displayName = "Freeze Resist"
                        elseif upgradeName == "RangeUpgrade" then
                            displayName = "Connection"
                        elseif upgradeName == "RangeUpgrade2" then
                            displayName = "Connection 2"
                        elseif upgradeName == "PressureUpgrade" then
                            displayName = "Pressure"
                        elseif upgradeName == "PressureUpgrade2" then
                            displayName = "Pressure 2"
                        elseif upgradeName == "BombUpgrade" then
                            displayName = "Bomb"
                        else
                            displayName = "???"
                        end
                    end

                    if isSelected then
                        displayName = displayName .. " <-"
                        child2:GetTextComponent():SetColor(0.1, 0.1, 0.8, 1)
                    else
                        child2:GetTextComponent():SetColor(0, 0, 0, 1)
                    end

                    child2:GetTextComponent():SetText(displayName)
                end

                if child2:GetName() == "Inventory" then
                    child2:GetTextComponent():SetText("Inventory")
                    child2:GetTextComponent():SetColor(0, 0, 0, 1)
                end
            end
        end
    end

    UpdateFishVisibility(selectedUpgrade)
end

function ShowcaseButtons(visible)
    for  _, child in ipairs(self:GetChildren()) do
        if child:GetName() == "UpgradeButton" or child:GetName() == "Description" then
            child:SetActiveSelf(visible)
        end
    end
end

function SetAmountText(node, countInventory, countRecipe, inventoryOnly)
    for _, child in ipairs(node:GetChildren()) do
        if child:GetName() == "Text" then
            if inventoryOnly then
                child:GetTextComponent():SetText(string.format("%dx", countInventory))
            else
                child:GetTextComponent():SetText(string.format("%d/%d", countInventory, countRecipe))
            end
        end
    end
end

function SetInventoryText()
    for _, child in ipairs(self:GetChildren()) do
        if child:GetName() == "Recipes" then
            for _, child2 in ipairs(child:GetChildren()) do
                local nodeName = child2:GetName()

                if nodeName == "Inventory" then
                    if selectedUpgrade == "Inventory" then
                        child2:GetTextComponent():SetColor(0, 0, 0.8, 1)
                        child2:GetTextComponent():SetText("Inventory <-")
                    else
                        child2:GetTextComponent():SetColor(0, 0, 0, 1)
                        child2:GetTextComponent():SetText("Inventory")
                    end
                end

                if nodeName == "HeatUpgrade" or nodeName == "FreezeUpgrade" then
                    child2:GetTextComponent():SetColor(0, 0, 0, 1)

                    local displayName = "???"

                    if upgradeRecipes.IsUpgradeOwned(nodeName) then
                        if nodeName == "HeatUpgrade" then
                            displayName = "Heat Shield"
                        elseif nodeName == "FreezeUpgrade" then
                            displayName = "Freeze Resist"
                        elseif nodeName == "RangeUpgrade" then
                            displayName = "Connection"
                        elseif nodeName == "RangeUpgrade2" then
                            displayName = "Connection 2"
                        elseif nodeName == "PressureUpgrade" then
                            displayName = "Pressure"
                        elseif nodeName == "PressureUpgrade2" then
                            displayName = "Pressure 2"
                        elseif nodeName == "BombUpgrade" then
                            displayName = "Bomb"
                        else
                            displayName = "???"
                        end
                            
                    end

                    child2:GetTextComponent():SetText(displayName)

                end
            end
        end
    end

    SetUpgradeButtonColor(0, 0, 0, 0)
end

function UpdateDescriptionText()

    for _, child in ipairs(self:GetChildren()) do
        if child:GetName() == "Description" then
            for _, child2 in ipairs(child:GetChildren()) do
                if child2:GetName() == "Text" then

                    local text = ""
                    if selectedUpgrade == "HeatUpgrade" then
                        text = "This heat shield helps\n the drone avoid damage to\n internal drone components,\n allowing it to withstand\n temperatures up to 100°C."
                    elseif selectedUpgrade == "FreezeUpgrade" then
                        text = "This mounted heater helps\n the drone avoid damage to\n internal drone components,\n allowing it to withstand \n temperatures as low as -38°C."
                    elseif selectedUpgrade == "RangeUpgrade" then
                        text = "This connection upgrade makes\n the drone capable of reaching\n further areas without\n losing connection."
                    elseif selectedUpgrade == "RangeUpgrade2" then
                        text = "This connection upgrade makes\n the drone capable of reaching\n EVEN further areas without\n losing connection."
                    elseif selectedUpgrade == "PressureUpgrade" then
                        text = "This pressure upgrade makes\n the drone capable of reaching\n deeper areas without\n taking any damage."
                    elseif selectedUpgrade == "PressureUpgrade2" then
                        text = "This pressure upgrade makes\n the drone capable of reaching\n EVEN deeper areas without\n taking any damage."
                    elseif selectedUpgrade == "BombUpgrade" then
                        text = "A present for Dr. One"
                    else
                        text = ""
                    end

                    if not upgradeRecipes.IsUpgradeOwned(selectedUpgrade) then
                        text = ""
                    end

                    child2:GetTextComponent():SetText(text)
                end
            end
        end
    end
end

function UpdateFishVisibility(upgradeName)
    for _, node in pairs(fishNodes) do
        node:SetActiveSelf(false)
    end

    if not upgradeRecipes.IsUpgradeOwned(upgradeName) then
        return
    end

    local recipe = upgradeRecipes.GetRecipes(upgradeName)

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

function UpdateActiveFish(upgradeName)
    CanUpgrade(selectedUpgrade)

    local recipe = upgradeRecipes.GetRecipes(upgradeName)

    if recipe == nil then
        return
    end

    for fish, node in pairs(fishNodes) do
        local resourceName = "resource:" .. string.lower(fish)
        local item = itemRegistry:Find(resourceName)

        if item ~= nil then
            local countInventory = pb:CountItem(InventoryType.Player, item)
            local countRecipe = recipe[fish] or 0

            SetAmountText(node, countInventory, countRecipe, false)
        end
    end
end

function UpdateInventoryDisplay()
    for fish, node in pairs(fishNodes) do
        local resourceName = "resource:" .. string.lower(fish)
        local item = itemRegistry:Find(resourceName)

        if item ~= nil then
            local countInventory = pb:CountItem(InventoryType.Player, item)

            if (countInventory > 0) then
                node:SetActiveSelf(true)
            else
                node:SetActiveSelf(false)
            end 
            SetAmountText(node, countInventory, 0, true)
        end
    end
end

function UpdateSelectedTab()
    if selectedUpgrade == "Inventory" then
        UpdateInventoryDisplay()
        SetInventoryText()
        ShowcaseButtons(false)
    else
        UpdateActiveFish(selectedUpgrade)
        SetRecipeText()
        ShowcaseButtons(true)
    end
    UpdateDescriptionText()
end

function OnStart()
    pb = self:GetPlayerBehaviour()

    if pb == nil then
        print("PlayerBehaviour is unavailable!")
        return
    end
end

function StartUI()
    itemRegistry = pb:GetItemRegistry()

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

    for _, tabName in ipairs(availableTabs) do
        if upgradeRecipes.IsUpgradeCrafted(tabName) then
            ApplyCheckmark(tabName, true)    
        else
            ApplyCheckmark(tabName, false)
        end        
    end

    selectedUpgrade = "Inventory"
    upgradeRecipes.RegisterRecipes(pb, itemRegistry)
    SetRecipeText()
    UpdateSelectedTab()
end

function OnUpdate(dt)

    if not isStarted then
        StartUI()
        isStarted = true
    end
    
    if Input:KeyPressed(Key.S) or Input:KeyPressed(Key.ArrowDown) then
        selectedIndex = selectedIndex + 1
        selectedIndex = math.max(1, math.min(selectedIndex, #availableTabs))
        selectedUpgrade = availableTabs[selectedIndex]
        UpdateSelectedTab()
    end
    
    if Input:KeyPressed(Key.W) or Input:KeyPressed(Key.ArrowUp) then
        selectedIndex = selectedIndex - 1
        selectedIndex = math.max(1, math.min(selectedIndex, #availableTabs))
        selectedUpgrade = availableTabs[selectedIndex]
        UpdateSelectedTab()
    end

    

    if Input:KeyPressed(Key.Enter) or Input:KeyPressed(Key.Space) then    
        if selectedUpgrade ~= "Inventory" then
            if TryApplyUpgrade(selectedUpgrade) then
                ApplyUpgrade(selectedUpgrade)
                UpdateSelectedTab()
            end
        end
    end

    if Input:KeyPressed(Key.Escape) then
        local ladder = self:GetLadderComponent()

        if ladder == nil then
            print("ajsing")
            return
        end

        isStarted = false
        selectedIndex = 1
        ladder:BeginTransition()
    end
end

function RenderUI()
end
