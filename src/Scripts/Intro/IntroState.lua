--[[
    Shared game intro progress
    Reset() is called by the intro pod door's OnStart, at the start of each run
]]
local IntroState = {}

local engineRoomVisited = false
local podDoorOpenRequested = false

function IntroState.Reset()
    engineRoomVisited = false
    podDoorOpenRequested = false
end

-- Called by the engine room trigger
function IntroState.SetEngineRoomVisited()
    if engineRoomVisited then
        return
    end
    engineRoomVisited = true
    podDoorOpenRequested = true
end

function IntroState.HasVisitedEngineRoom()
    return engineRoomVisited
end

-- Returns true once per request, so the door only opens one time
function IntroState.OpenPodDoorOnce()
    local requested = podDoorOpenRequested
    podDoorOpenRequested = false
    return requested
end

return IntroState
