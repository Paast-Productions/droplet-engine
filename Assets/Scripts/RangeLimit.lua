--[[
    Defines the playable area of the drone using a union of
    overlapping spheres.

    Each child of this node represents a range progression level
    and must follow the naming convention "Range_<level>", e.g. "Range_0", "Range_1".

    The children of each range group represent uniform spherical areas,
    where the world position defines the center and the child's local
    x-scale defines the radius.

    Areas requiring a higher range level than the drone currently
    possesses are excluded from the playable area.

    Noise level is based on the estimated distance to the
    combined area's outer boundary.

    Expected node hierarchy:

    PlayableArea (RangeLimit.lua)
        Range_0
            Area
            Area
        Range_1
            Area
            Area
        Range2
            Area
]]

local json = require("../Include/json")

local deathTimer = 0
local connectionTimeout = 3 -- Grace period before drone is destroyed due to "connection lost"

local player = nil
local playerBehaviour = nil
local playerCam = nil

-- Noise application settings
local fadeDistance = 5.0
local maxNoise = 1.0

-- Number of directions used to estimnate the combined area boundary
local sampleCount = 128

-- Editor/debug visualization settings
local drawAreas = true
local drawOnlyPreviewRange = false
local showLockedAreas = true
local previewRange = 0

-- Colors used for visualization
local rangeColors = {
    [0] = Vec4.new(0.2, 1.0, 0.4, 0.5),
    [1] = Vec4.new(0.2, 0.5, 1.0, 0.5),
    [2] = Vec4.new(1.0, 0.8, 0.2, 0.5),
}
local lockedColor = Vec4.new(0.5, 0.5, 0.5, 0.5)
local defaultColor = Vec4.new(1.0, 1.0, 1.0, 0.5)

-- Generate approximately uniformly distributed unit directions using
-- a Fibonacci sphere distribution. This avoids clustering points around the poles.
local function BuildDirections(count)
    local directions = {}
    local goldenAngle = math.pi * (3.0 - math.sqrt(5.0))
    
    for i = 0, count - 1 do
        -- Distribute points evenly along the y-axis
        local y = 1.0 - 2.0 * (i + 0.5) / count

        -- Calculate the radius of the horizontal cross-section
        local radial = math.sqrt(1.0 - y * y)

        -- Rotate the successive points by the golden angle
        local angle = goldenAngle * i

        directions[#directions+1] = {
            x = math.cos(angle) * radial,
            y = y,
            z = math.sin(angle) * radial
        }
    end

    return directions
end

-- Precompute the sample directions, they don't need to be generated each frame
local directions = BuildDirections(sampleCount)

local function Clamp(value, minValue, maxValue)
    return math.max(minValue, math.min(maxValue, value))
end

-- Recursively find the PipeOverlay camera in the player hierarchy
-- PipeOverlay is overlayed on the main camera, so we want this camera
-- to have the effect apply on the pipe as well.
local function FindCamera(node)
    if node:GetName() == "PipeOverlay" then
        return node:GetCameraComponent()
    end

    for _, child in ipairs(node:GetChildren()) do
        local camera = FindCamera(child)
        if camera then
            return camera
        end
    end

    return nil
end

-- Retrieve and cache the player behaviour and camera, and add the noise effect at zero
-- Returns false if the behaviour or camera is unaccessible.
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

-- Collect all active spheres that are accessible at the provided range level.
-- Spheres requiring a higher range level are excluded from the playable area.
local function GetAreas(currentRange)
    local areas = {}

    for _, group in ipairs(self:GetChildren()) do
        -- Extract the minimum range requirement from the group name
        local requiredRange = tonumber(string.match(group:GetName(), "^Range_(%d+)$"))

        if requiredRange ~= nil then
            if currentRange >= requiredRange then

                for _, child in ipairs(group:GetChildren()) do
                    local transform = child:GetTransform()
                    local center = transform:GetPosition(TransformSpace.World) -- The node position defines the sphere center
                    local radius = transform:GetScale().x -- The x-axis defines the sphere radius
        
                    -- Cache valid spheres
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

    return areas
end


-- Find the distance along a unit direction at which the ray first exits the playable area.
--
-- Ray-sphere intersections provide intervals of covered space.
-- Overlapping intervals are merged to avoid treating internal
-- boundaries between spheres as boundaries of the playable area.
local function GetRayExitDistance(direction, spheres, limit)
    local intervals = {}

    for _, sphere in ipairs(spheres) do
        -- Project the player-relative sphere center onto the ray
        local projection =  sphere.x * direction.x 
                            + sphere.y * direction.y
                            + sphere.z * direction.z

        -- The discriminant of a ray-sphere intersection tells us the number of hits
        local discriminant = projection * projection - sphere.c

        -- There was *some* hit
        if discriminant >= 0.0 then
            local root = math.sqrt(discriminant)

            -- Calculate the entry and exit distances of the intersection
            local near = projection - root
            local far = projection + root

            -- Only consider intersections within the search distance and in front of the origin
            if far >= 0.0 and near <= limit then
                intervals[#intervals+1] = {
                    first = math.max(0.0, near),
                    last = math.min(limit, far)
                }
            end
        end
    end

    -- Sort the intervals by the entry distances, to allow for merging
    table.sort(intervals, function(a, b)
        return a.first < b.first
    end)

    local exitDistance = 0.0

    for _, interval in ipairs(intervals) do
        -- A gap between intervals indicates that the ray left the playable area
        if interval.first > exitDistance then
            break
        end

        -- Extend the continuously covered portion of the ray
        exitDistance = math.max(exitDistance, interval.last)

        -- Intersections beyond the limit are irrelevant
        if exitDistance >= limit then
            return limit
        end
    end

    return exitDistance
end

-- Estimate the shortest distance from the player to the boundary
-- of the combined playable area using directional sampling.
--
-- The returned clearance is capped at fadeDistance, as larger
-- distances do not contribute to noise.
--
-- Returns zero when outside all accessible spheres.
-- The result may overestimate the true clearance if the nearest
-- boundary lies between sampled directions.
local function GetClearance(position, areas, fadeDistance)
    local spheres = {}
    local inside = false

    for _, area in ipairs(areas) do
        -- The sphere center relative to the player
        local x = area.center.x - position.x
        local y = area.center.y - position.y
        local z = area.center.z - position.z

        local distanceSquared = x*x + y*y + z*z

        -- A positive clearance means that the player is inside the sphere
        local clearance = area.radius - math.sqrt(distanceSquared)

        -- A single sphere provides enough clearance - there is no need to sample directions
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
                c = distanceSquared - area.radius * area.radius -- Precompute the constant term of the ray-sphere intersection
            }
        end
    end

    -- The player is not inside any accessible sphere
    if not inside then
        return 0.0
    end

    -- Clearance larger than the fade distance does not affect noise
    local shortest = fadeDistance

    -- Sample directions to estimate the nearest exit from the combined area
    for _, direction in ipairs(directions) do
        local exitDistance = GetRayExitDistance(direction, spheres, shortest)

        -- Restrict searches to only save the shortest distance encountered
        shortest = math.min(shortest, exitDistance)

        if shortest <= 0.0 then
            return 0.0
        end
    end

    return shortest
end

-- Draw the designated areas
local function DrawAreas(currentRange)
    for _, area in ipairs(GetAreas(math.huge)) do

        if drawOnlyPreviewRange and area.requiredRange ~= previewRange then
            goto continue
        end

        local unlocked = currentRange >= area.requiredRange

        if unlocked or showLockedAreas then

            -- Each range has its own color
            local color = rangeColors[area.requiredRange] or defaultColor

            -- Locked areas are drawn with a common color
            if not unlocked then
                color = lockedColor
            end

            DebugDraw.DrawSphere(
                Sphere.new(area.center, area.radius),
                color,
                16,
                true
            )
        end
        ::continue::
    end
end

function OnStart()
end

function OnUpdate(dt)
    if not playerCam then
        if not InitializePlayer() then
            return
        end
    end

    -- Get the current range upgrade level
    local currentRange = playerBehaviour:GetDroneMaxRange()

    local playerPos = player:GetTransform():GetPosition(TransformSpace.World)
    
    local areas = GetAreas(currentRange)

    -- Prevent division by zero
    local fade = math.max(fadeDistance, 0.001)

    local clearance = GetClearance(playerPos, areas, fade)

    -- Normalize the noise level, where 0 is far enough away, and 1 is at or outside a boundary
    local noise = Clamp(1.0 - clearance / fade, 0.0, 1.0)

    -- Apply noise with a smoothstep curve
    -- noise = noise * noise * (3.0 - 2.0 * noise)

    -- Apply noise with a easeInCubic curve
    noise = noise * noise * noise

    playerCam:SetEffectAmount("Noise", noise * maxNoise)

    -- Accumulate the time spent with max noise
    if clearance == 0 then
        deathTimer = deathTimer + dt

        -- Once connection lost has exceeded the allowed time, destroy the drone
        if deathTimer > connectionTimeout then
            playerBehaviour:GetPlayerNode():GetHealthComponent():SetHealth(0)
            deathTimer = 0
        end
    else
        -- Reset the timer once the player is back inside
        deathTimer = 0.0
    end
end

function RenderUI()
    ImGui.Text("INFO: This script creates the playable area.\nChildren of this node and their respective x-scales create the zones.")

    _, fadeDistance = ImGui.DragFloat("Fade distance", fadeDistance, 0.1, 0.01, 100.0)
    _, maxNoise = ImGui.DragFloat("Maximum noise", maxNoise, 0.01, 0.0, 1.0)
    _, connectionTimeout = ImGui.DragFloat("Connection timeout grace period", connectionTimeout, 0.01, 0.0, 10.0)

    ImGui.Separator()
    ImGui.Text("Range Progression")

    
    _, previewRange = ImGui.DragInt("Preview range", previewRange, 0.1, 0, 100)
    _, drawAreas = ImGui.Checkbox("Draw areas", drawAreas)
    _, drawOnlyPreviewRange = ImGui.Checkbox("Draw only preview range", drawOnlyPreviewRange)
    _, showLockedAreas = ImGui.Checkbox("Show locked areas", showLockedAreas)
    
    ImGui.Separator()
    ImGui.Text("Range upgrade status")

    if playerBehaviour then
        ImGui.Text("Current range: " .. playerBehaviour:GetDroneMaxRange())

        -- Modify the player range level, for testing purposes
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
        showLockedAreas = showLockedAreas,
        connectionTimeout = connectionTimeout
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
        sampleCount = math.max(1, math.floor(decoded.sampleCount))
        directions = BuildDirections(sampleCount)
    end

    if decoded.previewRange ~= nil then
        previewRange = decoded.previewRange
    end

    if decoded.showLockedAreas ~= nil then
        showLockedAreas = decoded.showLockedAreas
    end

    if decoded.connectionTimeout ~= nil then
        connectionTimeout = decoded.connectionTimeout
    end
end
