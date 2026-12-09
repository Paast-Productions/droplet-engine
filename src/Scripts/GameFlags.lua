--[[
    Flags to mark player progress in the game
]]
local GameFlags = {}

local introFinished = false -- this makes more sense if we're using functions to check the state of flags

GameFlags.engineRepaired = false
GameFlags.EndingTriggered = false
GameFlags.GameEnd = false

function GameFlags.IsIntroFinished()
    return introFinished
end

function GameFlags.SetIntroFinished(state)
    introFinished = state
end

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
