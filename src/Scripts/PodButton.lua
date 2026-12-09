local PodButtonSystem = require("PodButtonSystem")
local InteractableSystem = require("InteractableSystem")

function OnStart()
    InteractableSystem.RegisterInteractable(self)
end

function OnDestroy()
    InteractableSystem.UnregisterInteractable(self)
end

function OnTrigger(dt, node)
    tracy.ZoneBeginN("BoatEngine OnTrigger")

    PodButtonSystem.SetGoingUp(true)

    tracy.ZoneEnd()
end

function RenderUI()
end