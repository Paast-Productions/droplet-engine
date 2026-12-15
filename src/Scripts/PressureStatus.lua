
local PressureStatus = {}

PressureStatus.Status = false

function PressureStatus.SetStatus(value)
    PressureStatus.Status = value
end

function PressureStatus.GetStatus()
    return PressureStatus.Status
end

return PressureStatus
