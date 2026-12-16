PickedUpItem = PickedUpItem or {}
PickedUpItem.item = nil

function PickedUpItem.SetItem(value)
    PickedUpItem.item = value
    
end

function PickedUpItem.GetItem()
    return PickedUpItem.item
end

return PickedUpItem

