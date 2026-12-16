PickedUpItem = PickedUpItem or {}
PickedUpItem.item = nil
PickedUpItem.hasItem = false

--functions with .item is used by the notification script
function PickedUpItem.SetItem(value)
    PickedUpItem.item = value
end

function PickedUpItem.GetItem()
    return PickedUpItem.item
end

-- functions with .hasItem is used by the inventory script
function PickedUpItem.SetHasItem(value)
    PickedUpItem.hasItem = value
end

function PickedUpItem.GetHasItem()
    return PickedUpItem.hasItem
end
return PickedUpItem

