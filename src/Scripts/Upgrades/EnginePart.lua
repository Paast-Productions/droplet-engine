function OnStart()
    local pb = self:GetPlayerBehaviour()
    local itemRegistry = pb:GetItemRegistry()
    if pb ~= nil then
        local resourceName = "upgrade:" .. string.lower("repaired_engine_part")
        local item = itemRegistry:Find(resourceName)

        if item == nil then
            print("Item not found:", resourceName)
            return false
        end

        local inventoryAmount = pb:CountItem(InventoryType.Player, item)
        if inventoryAmount >= 1 then
            self:Destroy()
        end

    else
        print("Failed to get player behaviour")
    end
end