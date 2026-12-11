local PodButtonSystem = require("PodButtonSystem")
local InteractableSystem = require("InteractableSystem")

function OnStart()
    InteractableSystem.RegisterInteractable(self)
end

function OnDestroy()
    InteractableSystem.UnregisterInteractable(self)
end

function OnTrigger(dt, node)
    PodButtonSystem.SetGoingUp(true)
end

function RenderUI()
end