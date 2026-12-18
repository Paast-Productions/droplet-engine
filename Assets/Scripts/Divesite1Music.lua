local hasStarted = false

-- Called every frame
function OnUpdate(dt)
    if hasStarted == false then
        local pb = self:GetPlayerBehaviour()
        local itemRegistry = pb:GetItemRegistry()
        if pb ~= nil then
            local resourceName = "upgrade:" .. string.lower("bomb")
            local item = itemRegistry:Find(resourceName)

            if item == nil then
                print("Item not found:", resourceName)
                return false
            end

            local inventoryAmount = pb:CountItem(InventoryType.Player, item)
            if inventoryAmount >= 1 then
                self:GetAudioBehaviour("Music"):PlayTrack("Final Voyage")
                hasStarted = false
            end

        else
            print("Failed to get player behaviour")
        end
    end
end
