
local PodButtonSystem = {}


PodButtonSystem.GoingUp = false
PodButtonSystem.CanEnterPod = false

function PodButtonSystem.SetGoingUp(value)
    PodButtonSystem.GoingUp = value
end

function PodButtonSystem.IsGoingUp()
    return PodButtonSystem.GoingUp
end

function PodButtonSystem.SetCanEnterPod(value)
    PodButtonSystem.CanEnterPod = value
end

function PodButtonSystem.GetCanEnterPod()
    return PodButtonSystem.CanEnterPod
end

return PodButtonSystem
