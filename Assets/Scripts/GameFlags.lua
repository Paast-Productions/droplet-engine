
local GameFlags = {}


-- intro flags
GameFlags.introFinished = false
GameFlags.powerOn = false -- the intro's breaker (Breaker.lua)

GameFlags.engineRepaired = false
GameFlags.EndingTriggered = false
GameFlags.GameEnd = false

-- Intro
function GameFlags.IsIntroFinished()
    return GameFlags.introFinished
end

function GameFlags.SetIntroFinished(state)
    GameFlags.introFinished = state
end

function GameFlags.ResetIntro()
    GameFlags.powerOn = false
    GameFlags.introFinished = false
end

function GameFlags.SetPowerOn(value)
    GameFlags.powerOn = value
end

function GameFlags.IsPowerOn()
    return GameFlags.powerOn
end

-- /Intro

function GameFlags.RepairEngine()
    GameFlags.engineRepaired = true
end

function GameFlags.GetEngineRepairStatus()
    return GameFlags.engineRepaired
end

function GameFlags.SetEndingTriggered(value)
    GameFlags.EndingTriggered = value
end

function GameFlags.IsEndingTriggered()
    return GameFlags.EndingTriggered
end

function GameFlags.SetGameEnd(value)
    GameFlags.GameEnd = value
end

function GameFlags.GetGameEnd()
    return GameFlags.GameEnd
end

return GameFlags
