local json = require("../Include/json")

-- Variables
local trans = nil
local startPosition = nil
local CurrentRotation = 0

local moveSpeed = 1
local targetRadius = 1

local timerActive = false
local respawnTimerCount = 0
local respawnTime = 2 -- TODO render UI


function MoveOrbit(dt)
    if trans == nil or startPosition == nil then
        return
    end

    local turnSpeedY = moveSpeed/targetRadius

    local toMove = GLM.V3MulF(trans:GetForward(), moveSpeed * dt)
	trans:Move(toMove, TransformSpace.World)

	local toRotateY = GLM.AngleAxis(trans:GetUp(), turnSpeedY * dt)
	trans:Rotate(toRotateY)
    CurrentRotation = CurrentRotation + turnSpeedY * dt

    -- Reset the position to the start to not clip into play area on other parts
    if CurrentRotation > math.pi then
        local currentPosition = trans:GetPosition(TransformSpace.Local)

        local toMoveBack = GLM.V3Sub(startPosition, currentPosition)
	    trans:Move(toMoveBack, TransformSpace.World)

        local toRotateYBack = GLM.AngleAxis(trans:GetUp(), -CurrentRotation)
	    trans:Rotate(toRotateYBack)

        CurrentRotation = 0
        timerActive = true
    end
end

function OnStart()
    jit.on()
    jit.flush()

	trans = self:GetTransform()
    if trans == nil then
        return
    end

    startPosition = trans:GetPosition(TransformSpace.Local)
end

function OnUpdate(dt)
    if timerActive then
        respawnTimerCount = respawnTimerCount + dt
        if respawnTimerCount < respawnTime then
            return
        end
        respawnTimerCount = 0
        timerActive = false
    end

    MoveOrbit(dt)
end

function RenderUI()
	trans = self:GetTransform()
	ImGui.Spacing()

    _, moveSpeed = ImGui.DragFloat("Move Speed", moveSpeed, 0.1)
	_, targetRadius = ImGui.DragFloat("Target Radius", targetRadius, 0.1)
    _, respawnTime = ImGui.DragFloat("respawnTime", respawnTime, 0.1)

	ImGui.Text("Current Move Speed: " .. moveSpeed)
	ImGui.Text("Current Radius: " .. targetRadius)
    ImGui.Text("Current Respawn Time: " .. respawnTime)

    if trans then
        local fishPos = trans:GetPosition(TransformSpace.World)
        local targetPoint = Vec3.new(fishPos.x + targetRadius, fishPos.y, fishPos.z)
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

        local acceptedRadiusSphere = Sphere.new(targetPoint, 0.2)
        DebugDraw.DrawSphere(
            acceptedRadiusSphere,
            Vec4.new(0.0, 1.0, 0.0, 0.2),
            1,
            true
        )

        DebugDraw.DrawCircle(
            targetPoint,
            Vec3.new(1.0, 0.0, 0.0),
            targetRadius,
            Vec4.new(1.0, 1.0, 1.0, 0.3),
            32,
            true,
            true
        )
        DebugDraw.DrawCircle(
            targetPoint,
            Vec3.new(0.0, 1.0, 0.0),
            targetRadius,
            Vec4.new(1.0, 1.0, 1.0, 0.3),
            32,
            true,
            true
        )
        DebugDraw.DrawCircle(
            targetPoint,
            Vec3.new(0.0, 0.0, 1.0),
            targetRadius,
            Vec4.new(1.0, 1.0, 1.0, 0.3),
            32,
            true,
            true
        )
    end
end

function Serialize()
    local data = {
        speed = moveSpeed,
        radius = targetRadius,
        respawn = respawnTime
    }
    return json.encode(data)
end

function Deserialize(data)
    local decoded = json.decode(data)
    if decoded then
        if decoded.speed then
            moveSpeed = decoded.speed
        end
        if decoded.radius then
            targetRadius = decoded.radius
        end
        if decoded.respawn then
            respawnTime = decoded.respawn
        end
    end
end
