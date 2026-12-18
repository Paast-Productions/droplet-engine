--[[
    Blocking helpers. 
    
    Call inside a routine started with Await.Start.
]]

local Await = {}


-- Blocks until seconds have passed
function Await.Seconds(seconds)
    local remaining = seconds
    while remaining > 0 do
        local dt = coroutine.yield()
        remaining = remaining - dt
    end
end

-- Blocks until condition() returns true
function Await.Until(condition)
    while not condition() do
        coroutine.yield()
    end
end

-- Blocks for exactly one frame
function Await.Frame()
    coroutine.yield()
end

-- Routine runner
local Routine = {}
Routine.__index = Routine

-- Starts fn as a routine
function Await.Start(fn, name)
    local self = setmetatable({}, Routine)
    self.co = coroutine.create(fn)
    self.name = name or "Routine"
    return self
end

-- Advances the routine
function Routine:Update(dt)
    if self.co == nil then
        return false
    end

    local ok, err = coroutine.resume(self.co, dt)
    if not ok then
        print(self.name .. " error: " .. tostring(err))
    end

    if coroutine.status(self.co) == "dead" then
        self.co = nil
        return false
    end
    return true
end

-- Returns true if coroutine is no longer running
function Routine:IsDone()
    return self.co == nil
end

return Await