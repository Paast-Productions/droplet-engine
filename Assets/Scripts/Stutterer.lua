local json = require("Include/json")

-- Simulates bad performance by periodically performing heavy computations

local skipAllChance = 0.7 -- Chance to skip all computations for the frame
local computationChance = 0.05 -- Chance for each iteration to be performed
local iterationsMin = 10
local iterationsMax = 100

local workFunc = "local x = 0\nfor j = 1, 1000 do\n\tx = x + math.sqrt(j)\nend"

-- Called when script starts
function OnStart()
end

-- Called every frame
function OnUpdate(dt)
    if math.random() < skipAllChance then
        return
    end

    local iterations = math.random(iterationsMin, iterationsMax)
    local func = load(workFunc)

    for i = 1, iterations do
        if math.random() < computationChance then
            func()
        end
    end
end

-- Called to render variables in the script
function RenderUI()
    _, skipAllChance = ImGui.SliderFloat("Skip All Chance", skipAllChance, 0, 1)
    _, computationChance = ImGui.SliderFloat("Computation Chance", computationChance, 0, 1)

    _, iterationsMin = ImGui.DragInt("Iterations Min", iterationsMin, 0.1)
    iterationsMin = math.max(0, math.min(iterationsMin, iterationsMax))

    _, iterationsMax = ImGui.DragInt("Iterations Max", iterationsMax, 0.2)
    iterationsMax = math.max(0, math.max(iterationsMax, iterationsMin))

    workFunc, _ = ImGui.InputTextMultiline("Work Function", workFunc)
end

function Serialize()
    local data = {
        skipAllChance = skipAllChance,
        computationChance = computationChance,
        iterationsMin = iterationsMin,
        iterationsMax = iterationsMax,
        workFunc = workFunc
    }
    return json.encode(data)
end

function Deserialize(data)
    local decoded = json.decode(data)
    if decoded then
        skipAllChance = decoded.skipAllChance or skipAllChance
        computationChance = decoded.computationChance or computationChance
        iterationsMin = decoded.iterationsMin or iterationsMin
        iterationsMax = decoded.iterationsMax or iterationsMax
        workFunc = decoded.workFunc or workFunc
    end
end
