
local PodTransitionSystem = {}

PodTransitionSystem.BackInPodSCene = false

function PodTransitionSystem.SetBackInPodScene(value)
    PodTransitionSystem.BackInPodSCene = value
end

function PodTransitionSystem.GetBackInPodScene()
    return PodTransitionSystem.BackInPodSCene
end

return PodTransitionSystem