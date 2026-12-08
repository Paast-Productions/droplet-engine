
local InteractableSystem = require("InteractableSystem")
local PodTransitionSystem = require("PodTransitionSystem")

function OnStart()
    InteractableSystem.RegisterInteractable(self)
end

function OnUpdate(dt)
end

function OnDestroy()
    InteractableSystem.UnregisterInteractable(self)
end

function OnTrigger(dt, node)
    PodTransitionSystem.SetBackInPodScene(true)
    print("divepod trigger")
end

function RenderUI()
end
