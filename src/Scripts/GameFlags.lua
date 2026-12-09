
local GameFlags = {}

GameFlags.engineRepaired = false

function GameFlags.RepairEngine()
    GameFlags.engineRepaired = true 
end

function GameFlags.GetEngineRepairStatus()
    return GameFlags.engineRepaired
end

return GameFlags 
