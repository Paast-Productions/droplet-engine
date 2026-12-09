local json = require("../Include/json")

local deathTimer = 0

local player = nil
local playerBehaviour = nil
local playerCam = nil

local fadeDistance = 5.0
local maxNoise = 1.0
local drawAreas = true
local sampleCount = 128

local previewRange = 0
local showLockedAreas = true

local rangeColors = {
    [0] = Vec4.new(0.2, 1.0, 0.4, 0.5),
    [1] = Vec4.new(0.2, 0.5, 1.0, 0.5),
    [2] = Vec4.new(1.0, 0.8, 0.2, 0.5),
}

local lockedColor = Vec4.new(0.5, 0.5, 0.5, 0.5)
local defaultColor = Vec4.new(1.0, 1.0, 1.0, 0.5)

local function BuildDirections(count)
    local directions = {}
    local goldenAngle = math.pi * (3.0 - math.sqrt(5.0))
    
    for i = 0, count - 1 do
        local y = 1.0 - 2.0 * (i + 0.5) / count
        local radial = math.sqrt(1.0 - y * y)
        local angle = goldenAngle * i

        directions[#directions+1] = {
            x = math.cos(angle) * radial,
            y = y,
            z = math.sin(angle) * radial
        }
    end

    return directions
end
local directions = BuildDirections(sampleCount)

local function Clamp(value, minValue, maxValue)
    return math.max(minValue, math.min(maxValue, value))
end

local function FindCamera(node)
    local camera = node:GetCameraComponent()

    for _, child in ipairs(node:GetChildren()) do
        camera = FindCamera(child)
        if child:GetName() == "PipeOverlay" then
            camera = FindCamera(child)
            return camera
        end
    end

    if camera then
        return camera
    end

    return nil
end

local function InitializePlayer()
    playerBehaviour = self:GetPlayerBehaviour()

    if not playerBehaviour then
        return false
    end

    player = playerBehaviour:GetPlayerNode()

    if not player then
        return false
    end

    playerCam = FindCamera(player)

    if not playerCam then
        return false
    end

    playerCam:AddEffect("Noise")
    playerCam:SetEffectAmount("Noise", 0.0)

    return true
end

local function GetAreas(currentRange)
    local areas = {}

    for _, group in ipairs(self:GetChildren()) do
        local requiredRange = tonumber(string.match(group:GetName(), "^Range_(%d+)$"))

        if requiredRange ~= nil and group:IsActive() then
            if currentRange >= requiredRange then

                for _, child in ipairs(group:GetChildren()) do
                    if child:IsActive() then
                        local transform = child:GetTransform()
                        local center = transform:GetPosition(TransformSpace.World)
                        local radius = transform:GetScale().x
            
                        if radius > 0.0 then
                            areas[#areas+1] = {
                                center = center,
                                radius = radius,
                                requiredRange = requiredRange
                            }
                        end
                    end
                end
            end
        end
    end

    return areas
end

local function GetRayExitDistance(direction, spheres, limit)
    local intervals = {}

    for _, sphere in ipairs(spheres) do
        local projection =  sphere.x * direction.x 
                            + sphere.y * direction.y
                            + sphere.z * direction.z
        local discriminant = projection * projection - sphere.c

        if discriminant >= 0.0 then
            local root = math.sqrt(discriminant)

            local near = projection - root
            local far = projection + root

            if far >= 0.0 and near <= limit then
                intervals[#intervals+1] = {
                    first = math.max(0.0, near),
                    last = math.min(limit, far)
                }
            end
        end
    end

    table.sort(intervals, function(a, b)
        return a.first < b.first
    end)

    local exitDistance = 0.0

    for _, interval in ipairs(intervals) do
        if interval.first > exitDistance then
            break
        end

        exitDistance = math.max(exitDistance, interval.last)

        if exitDistance >= limit then
            return limit
        end
    end

    return exitDistance
end

local function GetClearance(position, areas, fadeDistance)
    local spheres = {}
    local inside = false

    for _, area in ipairs(areas) do
        -- The sphere center relative to the player
        local x = area.center.x - position.x
        local y = area.center.y - position.y
        local z = area.center.z - position.z

        local distanceSquared = x*x + y*y + z*z
        local clearance = area.radius - math.sqrt(distanceSquared)

        -- The player is sufficiently inside the sphere, simple check
        if clearance >= fadeDistance then
            return fadeDistance
        end

        if clearance >= 0.0 then
            inside = true
        end

        -- Ignore spheres that are beyond the relevant search distance
        if clearance >= -fadeDistance then
            spheres[#spheres+1] = {
                x = x,
                y = y, 
                z = z,
                c = distanceSquared - area.radius * area.radius
            }
        end
    end

    if not inside then
        return 0.0
    end

    -- Check only distances inside the fadeDistance
    local shortest = fadeDistance

    for _, direction in ipairs(directions) do
        local exitDistance = GetRayExitDistance(direction, spheres, shortest)

        shortest = math.min(shortest, exitDistance)

        if shortest <= 0.0 then
            return 0.0
        end
    end

    return shortest
end

local function DrawAreas(currentRange)
    for _, area in ipairs(GetAreas(math.huge)) do
        local unlocked = currentRange >= area.requiredRange

        if unlocked or showLockedAreas then
            local color = rangeColors[area.requiredRange] or defaultColor

            if not unlocked then
                color = lockedColor
            end

            DebugDraw.DrawSphere(
                Sphere.new(area.center, area.radius),
                color,
                2,
                true
            )
        end
    end
end

-- Called when script starts
function OnStart()
end

-- Called every frame
function OnUpdate(dt)
    if not playerCam then
        if not InitializePlayer() then
            return
        end
    end

    local currentRange = playerBehaviour:GetDroneMaxRange()

    local playerPos = player:GetTransform():GetPosition(TransformSpace.World)
    
    local areas = GetAreas(currentRange)
    local fade = math.max(fadeDistance, 0.001)

    local clearance = GetClearance(playerPos, areas, fade)

    local noise = Clamp(1.0 - clearance / fade, 0.0, 1.0)

    noise = noise * noise * (3.0 - 2.0 * noise)

    playerCam:SetEffectAmount("Noise", noise * maxNoise)

    -- Death timer
    if clearance == 0 then
        deathTimer = deathTimer + dt

        -- Player lost connection
        if deathTimer > 3 then
            playerBehaviour:GetPlayerNode():GetHealthComponent():SetHealth(0)
            deathTimer = 0
        end
    end
end

-- Called to render variables in the script
function RenderUI()
    ImGui.Text("INFO: This script creates the playable area.\nChildren of this node and their respective x-scales create the zones.")

    _, fadeDistance = ImGui.DragFloat("Fade distance", fadeDistance, 0.1, 0.01, 100.0)
    _, maxNoise = ImGui.DragFloat("Maximum noise", maxNoise, 0.01, 0.0, 1.0)

    ImGui.Separator()

    ImGui.Text("Range Progression")

    if playerBehaviour then
        ImGui.Text("Current range: " .. playerBehaviour:GetDroneMaxRange())
    end

    _, previewRange = ImGui.DragInt("Preview range", previewRange, 1.0, 0, 100)

    _, drawAreas = ImGui.Checkbox("Draw areas", drawAreas)

    _, showLockedAreas = ImGui.Checkbox("Show locked areas", showLockedAreas)

    if (ImGui.Button("Increase range level")) then
        local current = playerBehaviour:GetDroneMaxRange()
        playerBehaviour:SetDroneMaxRange(current + 1.0)
    end

    if (ImGui.Button("Decrease range level")) then
        local current = playerBehaviour:GetDroneMaxRange()
        if current > 0 then
            playerBehaviour:SetDroneMaxRange(current - 1.0)
        end
    end


    if drawAreas then
        DrawAreas(previewRange)
    end
end

function Serialize()
    local data = {
        fadeDistance = fadeDistance,
        maxNoise = maxNoise,
        drawAreas = drawAreas,
        sampleCount = sampleCount,
        previewRange = previewRange,
        showLockedAreas = showLockedAreas
    }
    return json.encode(data)
end

function Deserialize(data)
    if data == nil or data == "" then
        return
    end

    local decoded = json.decode(data)

    if decoded == nil then
        return
    end

    if decoded.fadeDistance ~= nil then
        fadeDistance = decoded.fadeDistance
    end

    if decoded.maxNoise ~= nil then
        maxNoise = decoded.maxNoise
    end

    if decoded.drawAreas ~= nil then
        drawAreas = decoded.drawAreas
    end

    if decoded.sampleCount ~= nil then
        sampleCount = decoded.sampleCount
    end

    if decoded.previewRange ~= nil then
        previewRange = decoded.previewRange
    end

    if decoded.showLockedAreas ~= nil then
        showLockedAreas = decoded.showLockedAreas
    end
end
