
local GameFlags = {}

GameFlags.engineRepaired = false
GameFlags.EndingTriggered = false
GameFlags.GameEnd = false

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
