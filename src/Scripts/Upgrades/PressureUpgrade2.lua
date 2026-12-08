function OnStart()
    local pb = self:GetPlayerBehaviour()
    if pb ~= nil then
        local resourceName = "resource:" .. string.lower("Pressure Upgrade 2")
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