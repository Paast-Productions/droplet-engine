
local PodSounds = {}

PodSounds.IsTraveling = true


function PodSounds.SetIsTraveling(value)
    PodSounds.IsTraveling = value
end

function PodSounds.GetIsTraveling()
    return PodSounds.IsTraveling
end

return PodSounds
