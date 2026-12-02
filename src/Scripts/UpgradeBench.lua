
local InteractableSystem = require("InteractableSystem")

function OnStart()
    InteractableSystem.RegisterInteractable(self)
end

function OnDestroy()
    InteractableSystem.UnregisterInteractable(self)
end

function OnTrigger(dt, node)
    print("Interact with table")
    
    local ladder = self:GetLadderComponent()

    if ladder == nil then
        print("ajsing")
        tracy.ZoneEnd()
        return
    end

    print("Work Work Bench Bench")
    ladder:BeginTransition()
    Input:HideCursor(false)

end

function RenderUI()
end

