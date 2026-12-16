
-- Tunables
local swimRadius = 35.0
local swimSpeed = 5.0
local maxTurnRate = 1.0        -- Max yaw rate in radians per second
local maxTurnAccel = 1.5       -- Max change in yaw rate per second; keeps turns smooth
local slowWhileTurning = 0.0   -- Fraction of speed lost at full turn rate
local minArcRadius = 6.0       -- Tightest arc the shark swims, in world units
local maxArcRadius = 16.0       -- Widest arc the shark swims, in world units
local minArcDuration = 1.0     -- Seconds a single arc is held before picking another
local maxArcDuration = 4.0
local edgeSteerFraction = 0.75 -- Beyond this fraction of swimRadius arcs curl back toward home
local waveFrequency = 3.0      -- Radians per second
local waveSpread = 0.8         -- Phase offset between neighbouring sections
local maxBendAngle = 0.25      -- Radians of wave bend at the tail tip
local turnBendAngle = 0.25     -- Extra bow of the body at full turn rate, curling into the turn
local turnWaveBoost = 0.7      -- Multiplier on wave amplitude at full turn rate
local debugDraw = false

-- State
-- The nose points along local -Z (sections chain along +Z toward the tail)
local UP = Vec3.new(0.0, 1.0, 0.0)
local initialized = false
local trans = nil
local sections = {}
local sectionTrans = {}
local appliedBends = {}
local homePosition = nil
local heading = 0.0            -- World yaw of the nose, rotating about +Y
local angularVel = 0.0         -- Current yaw rate in radians per second
local turnAmount = 0.0         -- angularVel normalised to -1..1
local arcRate = 0.0            -- Yaw rate of the current arc, signed
local arcRemaining = 0.0       -- Seconds left on the current arc
local wavePhase = 0.0

-- Sections are the chain of child nodes under this node, ordered head to tail.
local function CollectSections()
    local node = self
    while true do
        local children = node:GetChildren(false)
        if children[1] == nil then
            break
        end
        node = children[1]
        table.insert(sections, node)
    end
end

local function WrapAngle(angle)
    return math.atan2(math.sin(angle), math.cos(angle))
end

local function NoseDirection(h)
    return Vec3.new(-math.sin(h), 0.0, -math.cos(h))
end

-- Chooses a new arc: a random radius and direction, held for a random duration.
-- Outside the edge band, the arc turns toward home instead.
local function PickArc(pos)
    local radius = minArcRadius + (maxArcRadius - minArcRadius) * math.random()
    local rate = math.min(swimSpeed / radius, maxTurnRate)
    local sign = math.random() < 0.5 and -1.0 or 1.0

    local homeDx = homePosition.x - pos.x
    local homeDz = homePosition.z - pos.z
    if math.sqrt(homeDx * homeDx + homeDz * homeDz) > swimRadius * edgeSteerFraction then
        -- Turn in the direction that brings the nose toward home, with the tightest arc
        local homeError = WrapAngle(math.atan2(-homeDx, -homeDz) - heading)
        sign = homeError >= 0.0 and 1.0 or -1.0
        rate = maxTurnRate
    end

    arcRate = sign * rate
    arcRemaining = minArcDuration + (maxArcDuration - minArcDuration) * math.random()
end

local function Initialize()
    trans = self:GetTransform()
    if trans == nil then
        return
    end

    homePosition = trans:GetPosition(TransformSpace.World)

    CollectSections()
    for i, section in ipairs(sections) do
        sectionTrans[i] = section:GetTransform()
        appliedBends[i] = 0.0
    end

    heading = math.random() * 2.0 * math.pi
    PickArc(homePosition)

    initialized = true

    -- Set starting rotation based on the initial heading
    trans:RotateAxis(heading, UP, TransformSpace.World)
end

-- Swims along committed arcs. The yaw rate is slew-limited toward the arc rate,
-- so the shark never swims straight and never snaps into a turn.
local function UpdateWander(dt)
    local pos = trans:GetPosition(TransformSpace.World)

    arcRemaining = arcRemaining - dt
    if arcRemaining <= 0.0 then
        PickArc(pos)
    end

    -- Inside the edge band, keep the arc turning toward home at the tightest rate
    local offX = pos.x - homePosition.x
    local offZ = pos.z - homePosition.z
    if math.sqrt(offX * offX + offZ * offZ) > swimRadius * edgeSteerFraction then
        local homeError = WrapAngle(math.atan2(offX, offZ) - heading)
        local wantRate = (homeError >= 0.0 and 1.0 or -1.0) * maxTurnRate
        if arcRate ~= wantRate then
            PickArc(pos)
        end
    end

    local maxDelta = maxTurnAccel * dt
    local yawChange = math.max(-maxDelta, math.min(maxDelta, arcRate - angularVel))
    angularVel = angularVel + yawChange

    local yawStep = angularVel * dt
    heading = WrapAngle(heading + yawStep)
    trans:RotateAxis(yawStep, UP, TransformSpace.World)

    turnAmount = math.max(-1.0, math.min(1.0, angularVel / maxTurnRate))
    local speed = swimSpeed * (1.0 - slowWhileTurning * math.abs(turnAmount))
    local stride = speed * dt
    local nose = NoseDirection(heading)
    local newX = pos.x + nose.x * stride
    local newZ = pos.z + nose.z * stride

    local offX = newX - homePosition.x
    local offZ = newZ - homePosition.z
    local offDist = math.sqrt(offX * offX + offZ * offZ)
    if offDist > swimRadius and offDist > 0.0 then
        local scale = swimRadius / offDist
        newX = homePosition.x + offX * scale
        newZ = homePosition.z + offZ * scale
    end

    trans:SetPosition(Vec3.new(newX, pos.y, newZ), TransformSpace.World)
end

-- Bends each section around the Y axis. A travelling wave swims the body, and
-- turning adds a bow that grows toward the tail and a larger wave amplitude.
local function UpdateSections(dt)
    local turnMagnitude = math.abs(turnAmount)
    wavePhase = wavePhase + waveFrequency * dt
    local amplitude = maxBendAngle * (1.0 + turnWaveBoost * turnMagnitude)

    local count = #sections
    local denom = math.max(count - 1, 1)

    for i = 1, count do
        local t = (i - 1) / denom
        local wave = amplitude * t * math.sin(wavePhase - (i - 1) * waveSpread)
        local bow = -turnBendAngle * turnAmount * t
        local bend = wave + bow
        sectionTrans[i]:RotateAxis(bend - appliedBends[i], UP, TransformSpace.Local)
        appliedBends[i] = bend
    end
end

local function DrawDebug()
    local pos = trans:GetPosition(TransformSpace.World)
    local nose = NoseDirection(heading)
    local headPos = sectionTrans[1]:GetPosition(TransformSpace.World)

    -- Swim boundary
    DebugDraw.DrawCircle(homePosition, UP, swimRadius, Vec4.new(0.0, 1.0, 1.0, 0.5), 48, true, true)

    -- Heading ray from the nose
    DebugDraw.DrawLine(headPos, Vec3.new(headPos.x + nose.x * 2.0, headPos.y, headPos.z + nose.z * 2.0),
        Vec4.new(1.0, 1.0, 0.0, 1.0), true)

    -- Current arc: centre lies on the inside of the turn, radius = speed / yaw rate
    local yawRate = math.abs(angularVel)
    if yawRate > 0.05 then
        local speed = swimSpeed * (1.0 - slowWhileTurning * math.abs(turnAmount))
        local radius = speed / yawRate
        local side = angularVel > 0.0 and 1.0 or -1.0
        local center = Vec3.new(pos.x - math.cos(heading) * radius * side, pos.y, pos.z + math.sin(heading) * radius * side)
        DebugDraw.DrawCircle(center, UP, radius, Vec4.new(1.0, 0.5, 0.0, 0.6), 48, true, true)
        DebugDraw.DrawSphere(Sphere.new(center, 0.1), Vec4.new(1.0, 0.5, 0.0, 0.8), 1, true)
    end

    -- Body chain
    for i = 1, #sections - 1 do
        local a = sectionTrans[i]:GetPosition(TransformSpace.World)
        local b = sectionTrans[i + 1]:GetPosition(TransformSpace.World)
        DebugDraw.DrawLine(a, b, Vec4.new(1.0, 1.0, 1.0, 1.0), true)
        DebugDraw.DrawSphere(Sphere.new(b, 0.05), Vec4.new(1.0, 1.0, 1.0, 1.0), 1, true)
    end
end

function OnStart()
end

function OnUpdate(dt)
    if not initialized then
        Initialize()
        if not initialized then
            return
        end
    end

    UpdateWander(dt)
    UpdateSections(dt)

    if debugDraw then
        DrawDebug()
    end
end

function RenderUI()
    _, debugDraw = ImGui.Checkbox("Debug Draw", debugDraw)
    _, swimRadius = ImGui.DragFloat("Swim Radius", swimRadius, 0.1)
    _, swimSpeed = ImGui.DragFloat("Swim Speed", swimSpeed, 0.1)
    _, maxTurnRate = ImGui.DragFloat("Max Turn Rate", maxTurnRate, 0.05)
    _, maxTurnAccel = ImGui.DragFloat("Max Turn Accel", maxTurnAccel, 0.05)
    _, slowWhileTurning = ImGui.DragFloat("Slow While Turning", slowWhileTurning, 0.01)
    _, minArcRadius = ImGui.DragFloat("Min Arc Radius", minArcRadius, 0.05)
    _, maxArcRadius = ImGui.DragFloat("Max Arc Radius", maxArcRadius, 0.05)
    _, minArcDuration = ImGui.DragFloat("Min Arc Duration", minArcDuration, 0.1)
    _, maxArcDuration = ImGui.DragFloat("Max Arc Duration", maxArcDuration, 0.1)
    _, edgeSteerFraction = ImGui.DragFloat("Edge Steer Fraction", edgeSteerFraction, 0.01)
    _, waveFrequency = ImGui.DragFloat("Wave Frequency", waveFrequency, 0.1)
    _, waveSpread = ImGui.DragFloat("Wave Spread", waveSpread, 0.05)
    _, maxBendAngle = ImGui.DragFloat("Max Bend Angle", maxBendAngle, 0.01)
    _, turnBendAngle = ImGui.DragFloat("Turn Bend Angle", turnBendAngle, 0.01)
    _, turnWaveBoost = ImGui.DragFloat("Turn Wave Boost", turnWaveBoost, 0.05)

    -- Clamp values to reasonable ranges
    swimRadius = math.max(0.001, swimRadius)
    swimSpeed = math.max(0.0, swimSpeed)
    maxTurnRate = math.max(0.001, maxTurnRate)
    maxTurnAccel = math.max(0.001, maxTurnAccel)
    slowWhileTurning = math.max(0.0, slowWhileTurning)
    minArcRadius = math.max(0.001, minArcRadius)
    maxArcRadius = math.max(0.001, maxArcRadius)
    minArcDuration = math.max(0.001, minArcDuration)
    maxArcDuration = math.max(0.001, maxArcDuration)
    edgeSteerFraction = math.max(0.0, edgeSteerFraction)
    waveFrequency = math.max(0.001, waveFrequency)
    waveSpread = math.max(0.0, waveSpread)
    maxBendAngle = math.max(0.0, maxBendAngle)
    turnBendAngle = math.max(0.0, turnBendAngle)
    turnWaveBoost = math.max(0.0, turnWaveBoost)

    ImGui.Text("Turn Amount: " .. string.format("%.2f", turnAmount))
    ImGui.Text("Sections: " .. #sections)
    for _, section in ipairs(sections) do
        ImGui.Text("Section " .. section:GetName())
    end
end
