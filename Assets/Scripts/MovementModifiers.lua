
local MovementModifiers = {}
print("Input in module:", Input) 

MovementModifiers.hasControl = true
MovementModifiers.receivedFirstInput = false
MovementModifiers.allowPulse = true
MovementModifiers.pulseClogged = false
MovementModifiers.speedMultiplier = 1.0
MovementModifiers.handlingMultiplier = 1.0
MovementModifiers.gravityMultiplier = 1.0
MovementModifiers.isBrined = false
MovementModifiers.CameraLock = false
MovementModifiers.DroneLock = false
MovementModifiers.walkSpeedOverride = nil -- set by the intro

function MovementModifiers.SetWalkSpeedOverride(speed)
    MovementModifiers.walkSpeedOverride = speed
end

function MovementModifiers.ClearWalkSpeedOverride()
    MovementModifiers.walkSpeedOverride = nil
end

function MovementModifiers.GetWalkSpeed(defaultSpeed)
    return MovementModifiers.walkSpeedOverride or defaultSpeed
end

function MovementModifiers.SetHasControl(hasControl)
    MovementModifiers.hasControl = hasControl
end

function MovementModifiers.GetHasControl()
    return MovementModifiers.hasControl
end

function MovementModifiers.GetReceivedFirstInput()
    return MovementModifiers.receivedFirstInput
end

-- Waits for first input again
function MovementModifiers.ResetFirstInput()
    MovementModifiers.receivedFirstInput = false
end

-- Checks if player controls are allowed and flags first input
function MovementModifiers.CanMove(anyKeyHeld)
    if anyKeyHeld then
        MovementModifiers.receivedFirstInput = true
    end
    return MovementModifiers.hasControl and MovementModifiers.receivedFirstInput
end

function MovementModifiers.SetSlow(multiplier)
    MovementModifiers.speedMultiplier =
        math.max(0.0, math.min(1.0, multiplier))
end

function MovementModifiers.ClearSlow()
    MovementModifiers.speedMultiplier = 1.0
end

function MovementModifiers.GetSpeedMultiplier()
    return MovementModifiers.speedMultiplier
end

function MovementModifiers.SetHandling(multiplier)
    MovementModifiers.handlingMultiplier =
        math.max(0.0, math.min(1.0, multiplier))
end

function MovementModifiers.GetHandling()
    return MovementModifiers.handlingMultiplier
end

function MovementModifiers.SetGravityPull(multiplier)
    MovementModifiers.gravityMultiplier = multiplier
end

function MovementModifiers.ClearGravityPull()
    MovementModifiers.gravityMultiplier = 1.0
end

function MovementModifiers.GetGravityPull()
    return MovementModifiers.gravityMultiplier
end

function MovementModifiers.SetAllowPulse(allow)
    MovementModifiers.allowPulse = allow
end

function MovementModifiers.GetAllowPulse()
    return MovementModifiers.allowPulse
end

function MovementModifiers.SetPulseClogged(clogged)
    MovementModifiers.pulseClogged = clogged
end

function MovementModifiers.GetPulseClogged()
    return MovementModifiers.pulseClogged
end

function MovementModifiers.SetBrined(brined)
    MovementModifiers.isBrined = brined
end

function MovementModifiers.GetBrined()
    return MovementModifiers.isBrined
end

function MovementModifiers.SetCameraLock(lock)
    MovementModifiers.CameraLock = lock
end

function MovementModifiers.GetCameraLock()
    return MovementModifiers.CameraLock
end

function MovementModifiers.GetDroneLock()
    return MovementModifiers.DroneLock
end

function MovementModifiers.SetDroneLock(lock)
    MovementModifiers.DroneLock = lock
end

return MovementModifiers
