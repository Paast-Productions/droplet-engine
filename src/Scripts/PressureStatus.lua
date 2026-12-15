
local PressureStatus = {}

PressureStatus.Status = false

function PressureStatus.SetStatus()
    PressureStatus.Status = true
end

function PressureStatus.GetStatus()
    return PressureStatus.Status
end

return PressureStatus
