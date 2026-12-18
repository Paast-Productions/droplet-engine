
--
-- Member Variables
--
local suctionSystem = require("SuctionSystem")

local trans = nil
local ffi = require("ffi")

local registered = false

--ffi.cdef [[
--double sin(double x);
--double cos(double x);
--double atan(double x);
--double acos(double x);
--double sqrt(double x);
--]]

-- Points are plain numbers so the per-frame math does not cross into C++
local orbitX, orbitY, orbitZ = 0.0, 0.0, 0.0
local targetX, targetY, targetZ = 0.0, 0.0, 0.0
local fishX, fishY, fishZ = 0.0, 0.0, 0.0
local fishQW, fishQX, fishQY, fishQZ = 1.0, 0.0, 0.0, 0.0
local targetRadius = 6.0
local targetAcceptanceRadius = 0.5

local maxMoveSpeed = 3.0
local maxTurnSpeed = 1.0

local moveSpeedRateOfChange = 0.3
local turnSpeedRateOfChange = 0.8

local moveSpeed = 0.0
local turnSpeedX = 0.0 -- Turn speed around global Y axis (yaw)
local turnSpeedY = 0.0 -- Turn speed around local X axis (pitch)


--
-- Member Functions
--
function Clamp(value, minValue, maxValue)
    return math.max(minValue, math.min(maxValue, value))
end

function MoveTowards(current, target, maxDelta)
    if current < target then
        return math.min(current + maxDelta, target)
    else
        return math.max(current - maxDelta, target)
    end
end

function WrapAngle(angle)
    while angle > math.pi do
        angle = angle - 2.0 * math.pi
    end

    while angle < -math.pi do
        angle = angle + 2.0 * math.pi
    end

    return angle
end

-- Hamilton product of quaternions given as (w, x, y, z)
function QuatMul(aw, ax, ay, az, bw, bx, by, bz)
    return aw*bw - ax*bx - ay*by - az*bz,
           aw*bx + ax*bw + ay*bz - az*by,
           aw*by - ax*bz + ay*bw + az*bx,
           aw*bz + ax*by - ay*bx + az*bw
end

function NewTargetPoint()
	-- Random point on a sphere using spherical coordinates
	local theta = math.random() * 2 * math.pi
    local phi = math.acos(2 * math.random() - 1)

    -- Random distance, uniform by volume
    local r = targetRadius * math.random()^(1/3)

    local sinPhi = math.sin(phi)
    targetX = orbitX + r * sinPhi * math.cos(theta)
    targetY = orbitY + r * sinPhi * math.sin(theta)
    targetZ = orbitZ + r * math.cos(phi)
end

function UpdateVelocity(dt, dx, dy, dz, distance, forwardX, forwardY, forwardZ)
	-- TODO: Steering behavior to move forwards and turn towards target point
    if distance < 0.0001 then
        moveSpeed = MoveTowards(
            moveSpeed, 0.0, moveSpeedRateOfChange * dt
        )
        turnSpeedX = MoveTowards(
            turnSpeedX, 0.0, turnSpeedRateOfChange * dt
        )
        turnSpeedY = MoveTowards(
            turnSpeedY, 0.0, turnSpeedRateOfChange * dt
        )
        return
    end

    local invDistance = 1.0 / distance
    dx = dx * invDistance
    dy = dy * invDistance
    dz = dz * invDistance

    local currentYaw = math.atan2(forwardX, forwardZ)
    local targetYaw = math.atan2(dx, dz)

    local yawError = WrapAngle(targetYaw - currentYaw)

    -- Calculate pitch error.
    local currentPitch = math.atan2(
        forwardY,
        math.sqrt(forwardX * forwardX + forwardZ * forwardZ)
    )

    local targetPitch = math.atan2(
        dy,
        math.sqrt(dx * dx + dz * dz)
    )

    local pitchError = targetPitch - currentPitch

    -- Convert angular errors to desired turn speeds.
    local turnGain = 2.0

    local desiredTurnX = Clamp(
        yawError * turnGain,
        -maxTurnSpeed,
        maxTurnSpeed
    )

    local desiredTurnY = Clamp(
        pitchError * turnGain,
        -maxTurnSpeed,
        maxTurnSpeed
    )

    -- Smoothly change turn speeds.
    turnSpeedX = MoveTowards(
        turnSpeedX,
        desiredTurnX,
        turnSpeedRateOfChange * dt
    )

    turnSpeedY = MoveTowards(
        turnSpeedY,
        desiredTurnY,
        turnSpeedRateOfChange * dt
    )

    -- Move forward, slowing down when misaligned or close to target.
    local yawAlignment = math.cos(yawError)
    local pitchAlignment = math.cos(pitchError)

    local alignment = Clamp(
        yawAlignment * pitchAlignment,
        0.0,
        1.0
    )

    -- Slow down as the fish approaches the target,
	-- but keep moving until it enters the acceptance radius.
	local brakingDistance = math.max(targetAcceptanceRadius * 2.0, 0.5)

	local distanceFactor = Clamp(
		(distance - targetAcceptanceRadius) / brakingDistance,
		0.0,
		1.0
	)

	-- Maintain some forward speed while outside the target radius.
	local minSpeedFactor = 0.2

	local desiredMoveSpeed = maxMoveSpeed *
		math.max(minSpeedFactor, distanceFactor) *
		alignment

	-- Only stop when actually within the acceptance radius.
	if distance <= targetAcceptanceRadius then
		desiredMoveSpeed = 0.0
	end

	moveSpeed = MoveTowards(
		moveSpeed,
		desiredMoveSpeed,
		moveSpeedRateOfChange * dt
	)
end

function ApplyVelocity(dt, rightX, rightY, rightZ, forwardX, forwardY, forwardZ)
	-- Move along the forward axis
	local moveStep = moveSpeed * dt
	fishX = fishX + forwardX * moveStep
	fishY = fishY + forwardY * moveStep
	fishZ = fishZ + forwardZ * moveStep

	-- Pitch around the local right axis, then yaw around the global Y axis
	local halfPitch = turnSpeedY * dt * 0.5
	local sinPitch = math.sin(halfPitch)
	local pw, px, py, pz = math.cos(halfPitch), rightX * sinPitch, rightY * sinPitch, rightZ * sinPitch

	local halfYaw = turnSpeedX * dt * 0.5
	local sinYaw = math.sin(halfYaw)

	local w1, x1, y1, z1 = QuatMul(pw, px, py, pz, fishQW, fishQX, fishQY, fishQZ)
	fishQW, fishQX, fishQY, fishQZ = QuatMul(math.cos(halfYaw), 0.0, sinYaw, 0.0, w1, x1, y1, z1)

	trans:SetPosition(Vec3.new(fishX, fishY, fishZ), TransformSpace.World)
	trans:SetRotation(Quat.new(fishQW, fishQX, fishQY, fishQZ), TransformSpace.Local)
end


--
-- Auto Functions
--

function OnStart()
    jit.on()
    jit.flush()

    suctionSystem.RegisterCollectible(self)

	trans = self:GetTransform()
	local orbit = trans:GetPosition(TransformSpace.World)
	orbitX, orbitY, orbitZ = orbit.x, orbit.y, orbit.z

	local rot = trans:GetRotation(TransformSpace.Local)
	fishX, fishY, fishZ = orbit.x, orbit.y, orbit.z
	fishQW, fishQX, fishQY, fishQZ = rot.w, rot.x, rot.y, rot.z

	NewTargetPoint()
end

function OnUpdate(dt)

    --HACK
    if not registered then
        suctionSystem.RegisterCollectible(self)
    end 

    local pos = trans:GetPosition(TransformSpace.World)
    fishX = pos.x
    fishY = pos.y
    fishZ = pos.z

	-- The fish has no physics, so its transform is only written from here.
	-- Pose is cached in Lua and pushed to C++ once per frame.
	local posX, posY, posZ = fishX, fishY, fishZ
	local qw, qx, qy, qz = fishQW, fishQX, fishQY, fishQZ

	local dx, dy, dz = targetX - posX, targetY - posY, targetZ - posZ
	local distance = math.sqrt(dx*dx + dy*dy + dz*dz)

	if distance <= targetAcceptanceRadius then
		NewTargetPoint()
		dx, dy, dz = targetX - posX, targetY - posY, targetZ - posZ
		distance = math.sqrt(dx*dx + dy*dy + dz*dz)
	end

	-- Local forward (+Z) and right (+X) axes, taken from the rotation quaternion
	local forwardX = 2.0 * (qx*qz + qw*qy)
	local forwardY = 2.0 * (qy*qz - qw*qx)
	local forwardZ = 1.0 - 2.0 * (qx*qx + qy*qy)
	local rightX = 1.0 - 2.0 * (qy*qy + qz*qz)
	local rightY = 2.0 * (qx*qy + qw*qz)
	local rightZ = 2.0 * (qx*qz - qw*qy)

	UpdateVelocity(dt, dx, dy, dz, distance, forwardX, forwardY, forwardZ)

	ApplyVelocity(dt, rightX, rightY, rightZ, forwardX, forwardY, forwardZ)

    --local sphere = Sphere.new(targetPoint, targetAcceptanceRadius)
    --DebugDraw.DrawSphere(sphere, Vec4.new(1.0, 1.0, 0.0, 0.3), 2, nil)

    --local fishPos = trans:GetPosition(TransformSpace.World)
    --local movement = GLM.V3MulF(trans:GetForward(TransformSpace.World), moveSpeed)
    --DebugDraw.DrawCurveQuadratic(fishPos, movement, targetPoint, Vec4.new(1.0, 0.0, 1.0, 0.7), 32)
end

function RenderUI()
	trans = self:GetTransform()
	ImGui.Spacing()

	local orbitPoint = Vec3.new(orbitX, orbitY, orbitZ)
	_, orbitPoint = ImGui.DragFloat3("Orbit Point", orbitPoint, 0.2)
	orbitX, orbitY, orbitZ = orbitPoint.x, orbitPoint.y, orbitPoint.z
	_, targetRadius = ImGui.DragFloat("Target Radius", targetRadius, 0.1)
	_, targetAcceptanceRadius = ImGui.DragFloat("Target Acceptance Radius", targetAcceptanceRadius, 0.1)

	_, maxMoveSpeed = ImGui.DragFloat("Move Speed", maxMoveSpeed, 0.1)
	_, moveSpeedRateOfChange = ImGui.DragFloat("Move Rate of Change", moveSpeedRateOfChange, 0.01)

	_, maxTurnSpeed = ImGui.DragFloat("Turn Speed", maxTurnSpeed, 0.01)
	_, turnSpeedRateOfChange = ImGui.DragFloat("Turn Rate of Change", turnSpeedRateOfChange, 0.01)

	local targetPoint = Vec3.new(targetX, targetY, targetZ)
	ImGui.Text("Current Move Speed: " .. moveSpeed)
	ImGui.Text("Current Turn Speed: (" .. turnSpeedX .. ", " .. turnSpeedY .. ")")
	ImGui.Text("Current Target Point: (" .. targetPoint.x .. ", " .. targetPoint.y .. ", " .. targetPoint.z .. ")")
	ImGui.Text("Distance to Target: " .. GLM.V3Length(GLM.V3Sub(trans:GetPosition(TransformSpace.World), targetPoint)))

    if trans then
        local fishPos = trans:GetPosition(TransformSpace.World)
        local movement = GLM.V3MulF(trans:GetForward(TransformSpace.World), moveSpeed)
        local distToTarget = GLM.V3Length(GLM.V3Sub(targetPoint, fishPos))

        DebugDraw.DrawCurveQuadratic(
            fishPos, 
            GLM.V3MulF(movement, distToTarget), 
            targetPoint, 
            Vec4.new(1.0, 0.0, 1.0, 0.7), 
            16,
            true
        )

        local ray = Ray.new(fishPos, movement)
        DebugDraw.DrawRay(
            ray, 
            Vec4.new(1.0, 1.0, 0.0, 0.3), 
            true
        )

        local acceptedRadiusSphere = Sphere.new(targetPoint, targetAcceptanceRadius)
        DebugDraw.DrawSphere(
            acceptedRadiusSphere, 
            Vec4.new(0.0, 1.0, 0.0, 0.2), 
            1, 
            true
        )

        DebugDraw.DrawCircle(
            orbitPoint,
            Vec3.new(1.0, 0.0, 0.0),
            targetRadius,
            Vec4.new(1.0, 1.0, 1.0, 0.3),
            32,
            true,
            true
        )
        DebugDraw.DrawCircle(
            orbitPoint,
            Vec3.new(0.0, 1.0, 0.0),
            targetRadius,
            Vec4.new(1.0, 1.0, 1.0, 0.3),
            32,
            true,
            true
        )
        DebugDraw.DrawCircle(
            orbitPoint,
            Vec3.new(0.0, 0.0, 1.0),
            targetRadius,
            Vec4.new(1.0, 1.0, 1.0, 0.3),
            32,
            true,
            true
        )
    end
end

function OnDestroy()
    suctionSystem.UnregisterCollectible(self)
end