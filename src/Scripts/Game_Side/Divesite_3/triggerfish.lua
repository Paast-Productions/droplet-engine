--
-- Dependencies & State
--
local suctionSystem = require("SuctionSystem")

local State = {
    Patrol = "Patrol",
    Chase  = "Chase",
    Charge = "Charge",
    Goo    = "Goo"
}

local currentState = State.Patrol
local alive = true
local isRegisteredCollectible = false

-- Refs
local scene = nil
local trans = nil
local eyeNode = nil
local eyeTrans = nil
local playerNode = nil
local audioEmitterAmbient = nil

-- Eye Settings
local eyeTrackSpeed = 8.0      -- How fast the eye snaps onto the player
local eyeIdleSpeed = 2.0       -- How slowly the eye drifts while patrolling
local eyeMaxIdleAngle = 0.6    -- Max horizontal/vertical wander offset (~30 deg)
local eyeIdleHoldMin = 1.2     -- Min seconds to hold a glance
local eyeIdleHoldMax = 3.0     -- Max seconds to hold a glance

local eyeIdleTimer = 0.0
local eyeIdleOffsetX = 0.0
local eyeIdleOffsetY = 0.0
local eyeLookTarget = Vec3.new(0.0, 0.0, 0.0)

-- Detection
local detectRadius = 10.0
local chargeRadius = 5.0
local explodeRadius = 0.8
local hasLineOfSight = false

-- Movement
local orbitPoint = Vec3.new(0.0, 0.0, 0.0)
local targetPoint = Vec3.new(0.0, 0.0, 0.0)
local targetRadius = 6.0
local targetAcceptanceRadius = 0.5

local maxMoveSpeed = 3.0
local chaseMoveSpeed = 4.5
local maxTurnSpeed = 1.0

local moveSpeedRateOfChange = 0.3
local turnSpeedRateOfChange = 0.8

-- Charge Settings
local chargeTargetPoint = Vec3.new(0.0, 0.0, 0.0)
local chargeMoveSpeed = 12.0
local chargeTurnSpeed = 6.0
local chargeAcceleration = 25.0
local maxChargeDuration = 2.0
local chargeTimer = 0.0

-- Velocity
local moveSpeed = 0.0
local turnSpeedX = 0.0 -- Yaw (global Y)
local turnSpeedY = 0.0 -- Pitch (local X)


--
-- Helper Functions
--

local function Clamp(value, minValue, maxValue)
    return math.max(minValue, math.min(maxValue, value))
end

local function MoveTowards(current, target, maxDelta)
    if current < target then
        return math.min(current + maxDelta, target)
    else
        return math.max(current - maxDelta, target)
    end
end

local function WrapAngle(angle)
    while angle > math.pi do
        angle = angle - 2.0 * math.pi
    end

    while angle < -math.pi do
        angle = angle + 2.0 * math.pi
    end

    return angle
end

local function GetEyeNode()
    if eyeNode ~= nil then
        return eyeNode
    end

    local children = self:GetChildren()
    if children ~= nil then
        for _, child in ipairs(children) do
            if child ~= nil and child:GetName() == "Eye" then
                eyeNode = child
                eyeTrans = child:GetTransform()
                return eyeNode
            end
        end
    end

    return nil
end

local function GetPlayerNode()
    if playerNode ~= nil then
        return playerNode
    end

    local pb = nil
    pb = self:GetPlayerBehaviour()
    if pb ~= nil then
        playerNode = pb:GetPlayerNode()
    end

    return playerNode
end

local function PickNewIdleEyeOffset()
    eyeIdleOffsetX = (math.random() * 2.0 - 1.0) * eyeMaxIdleAngle
    eyeIdleOffsetY = (math.random() * 2.0 - 1.0) * (eyeMaxIdleAngle * 0.7)
    eyeIdleTimer = eyeIdleHoldMin + math.random() * (eyeIdleHoldMax - eyeIdleHoldMin)
end

local function UpdateEye(dt, playerPos, distToPlayer)
    tracy.ZoneBeginN("Triggerfish UpdateEye")

    if eyeTrans == nil then
        GetEyeNode()
        if eyeTrans == nil then
            tracy.ZoneEnd()
            return
        end
    end

    local eyePos = eyeTrans:GetPosition(TransformSpace.World)
    local fishUp = trans:GetUp(TransformSpace.World)
    local trackingPlayer = (playerPos ~= nil and distToPlayer <= detectRadius)
    local turnSpeed = eyeIdleSpeed

    if trackingPlayer then
        eyeLookTarget = playerPos
        turnSpeed = eyeTrackSpeed
    else
        eyeIdleTimer = eyeIdleTimer - dt
        if eyeIdleTimer <= 0.0 then
            PickNewIdleEyeOffset()
        end

        local fishForward = trans:GetForward(TransformSpace.World)
        local fishRight   = trans:GetRight(TransformSpace.World)

        local lookDir = GLM.V3Add(
            fishForward,
            GLM.V3Add(
                GLM.V3MulF(fishRight, eyeIdleOffsetX),
                GLM.V3MulF(fishUp, eyeIdleOffsetY)
            )
        )
        eyeLookTarget = GLM.V3Add(eyePos, lookDir)
    end

    -- Compute desired orientation via LookAt, then smoothly slerp from current local rotation
    local prevLocalRot = eyeTrans:GetRotation(TransformSpace.Local)
    eyeTrans:LookAt(eyeLookTarget, fishUp, TransformSpace.World)
    eyeTrans:RecalculateMatrices()
    local targetLocalRot = eyeTrans:GetRotation(TransformSpace.Local)

    eyeTrans:SetRotation(prevLocalRot, TransformSpace.Local)
    local blend = 1.0 - math.exp(-turnSpeed * dt)
    eyeTrans:SlerpRotation(targetLocalRot, blend, TransformSpace.Local)

    tracy.ZoneEnd()
end

local function HasLineOfSight(origin, targetPos, targetNode)
    tracy.ZoneBeginN("Triggerfish HasLineOfSight")

    if scene == nil then
        tracy.ZoneEnd()
        return false
    end

    local dx = targetPos.x - origin.x
    local dy = targetPos.y - origin.y
    local dz = targetPos.z - origin.z
    local distToTarget = math.sqrt(dx * dx + dy * dy + dz * dz)

    if distToTarget < 0.0001 then
        tracy.ZoneEnd()
        return true
    end

    local invDist = 1.0 / distToTarget
    local dir = Vec3.new(dx * invDist, dy * invDist, dz * invDist)
    local ray = Ray.new(origin, dir)
    local hits = scene:RaycastNodes(ray)

    if hits ~= nil then
        for _, hitNode in ipairs(hits) do
            -- Ignore self, eye, and player nodes
            if hitNode ~= nil and hitNode ~= self and hitNode ~= eyeNode and hitNode ~= targetNode then
                local hitTransform = hitNode:GetTransform()
                if hitTransform ~= nil then
                    local hitPos = hitTransform:GetPosition(TransformSpace.World)
                    local hdx = hitPos.x - origin.x
                    local hdy = hitPos.y - origin.y
                    local hdz = hitPos.z - origin.z
                    local hitDist = math.sqrt(hdx * hdx + hdy * hdy + hdz * hdz)

                    -- Something is between the fish and the player
                    if hitDist < (distToTarget - 0.5) then
                        tracy.ZoneEnd()
                        return false
                    end
                end
            end
        end
    end

    tracy.ZoneEnd()
    return true
end

local function NewTargetPoint()
    tracy.ZoneBeginN("NewTargetPoint")

    local theta = math.random() * 2.0 * math.pi
    local phi = math.acos(2.0 * math.random() - 1.0)
    local r = targetRadius * math.random() ^ (1.0 / 3.0)

    local v = Vec3.new(
        r * math.sin(phi) * math.cos(theta),
        r * math.sin(phi) * math.sin(theta),
        r * math.cos(phi)
    )

    targetPoint = GLM.V3Add(orbitPoint, v)

    tracy.ZoneEnd()
end

local function IsWithinTarget(acceptance)
    tracy.ZoneBeginN("IsWithinTarget")

    local pos = trans:GetPosition(TransformSpace.World)
    local dist = GLM.V3Distance(pos, targetPoint)

    tracy.ZoneEnd()
    return dist <= acceptance
end

local function StartCharge(lockedPlayerPos)
    currentState = State.Charge
    chargeTargetPoint = Vec3.new(lockedPlayerPos.x, lockedPlayerPos.y, lockedPlayerPos.z)
    targetPoint = chargeTargetPoint
    chargeTimer = 0.0
end

local function Explode()
    if not alive then
        return
    end

    alive = false
    currentState = State.Goo
    moveSpeed = 0.0
    turnSpeedX = 0.0
    turnSpeedY = 0.0

    -- TODO: Trigger explosion VFX, explosion sound, and player area damage here
    -- self:GetAudioEmitter("Explosion"):Play()

    -- TODO: Swap mesh component to goo form here

    if not isRegisteredCollectible then
        suctionSystem.RegisterCollectible(self)
        isRegisteredCollectible = true
    end
end

local function UpdateAI(dt)
    tracy.ZoneBeginN("Triggerfish UpdateAI")

    local pos = trans:GetPosition(TransformSpace.World)
    local player = GetPlayerNode()
    local playerPos = nil
    local distToPlayer = math.huge

    hasLineOfSight = false

    if player ~= nil then
        local playerTrans = player:GetTransform()
        if playerTrans ~= nil then
            playerPos = playerTrans:GetPosition(TransformSpace.World)
            distToPlayer = GLM.V3Distance(pos, playerPos)

            if distToPlayer <= detectRadius then
                hasLineOfSight = HasLineOfSight(pos, playerPos, player)
            end
        end
    end

    UpdateEye(dt, playerPos, distToPlayer)

    if currentState == State.Patrol then
        if hasLineOfSight and distToPlayer <= detectRadius then
            if distToPlayer <= chargeRadius then
                StartCharge(playerPos)
            else
                currentState = State.Chase
                targetPoint = playerPos
            end
        elseif IsWithinTarget(targetAcceptanceRadius) then
            NewTargetPoint()
        end

    elseif currentState == State.Chase then
        if not hasLineOfSight or distToPlayer > (detectRadius * 1.2) then
            currentState = State.Patrol
            orbitPoint = pos
            NewTargetPoint()
        elseif distToPlayer <= chargeRadius then
            StartCharge(playerPos)
        else
            -- Track player until close enough to lock on and charge
            targetPoint = playerPos
        end

    elseif currentState == State.Charge then
        chargeTimer = chargeTimer + dt

        if IsWithinTarget(explodeRadius) or chargeTimer >= maxChargeDuration then
            Explode()
        end
    end

    tracy.ZoneEnd()
end

local function UpdateVelocity(dt)
    tracy.ZoneBeginN("UpdateVelocity")

    local pos = trans:GetPosition(TransformSpace.World)
    local dx = targetPoint.x - pos.x
    local dy = targetPoint.y - pos.y
    local dz = targetPoint.z - pos.z
    local distance = math.sqrt(dx * dx + dy * dy + dz * dz)

    if distance < 0.0001 then
        moveSpeed = MoveTowards(moveSpeed, 0.0, moveSpeedRateOfChange * dt)
        turnSpeedX = MoveTowards(turnSpeedX, 0.0, turnSpeedRateOfChange * dt)
        turnSpeedY = MoveTowards(turnSpeedY, 0.0, turnSpeedRateOfChange * dt)
        tracy.ZoneEnd()
        return
    end

    local invDistance = 1.0 / distance
    dx = dx * invDistance
    dy = dy * invDistance
    dz = dz * invDistance

    local forward = trans:GetForward()

    local currentYaw = math.atan2(forward.x, forward.z)
    local targetYaw = math.atan2(dx, dz)
    local yawError = WrapAngle(targetYaw - currentYaw)

    local currentPitch = math.atan2(
        forward.y,
        math.sqrt(forward.x * forward.x + forward.z * forward.z)
    )
    local targetPitch = math.atan2(
        dy,
        math.sqrt(dx * dx + dz * dz)
    )
    local pitchError = targetPitch - currentPitch

    local isCharging = (currentState == State.Charge)
    local activeMaxTurn = isCharging and chargeTurnSpeed or maxTurnSpeed
    local activeTurnRate = isCharging and (chargeTurnSpeed * 4.0) or turnSpeedRateOfChange
    local turnGain = isCharging and 6.0 or 2.0

    local desiredTurnX = Clamp(yawError * turnGain, -activeMaxTurn, activeMaxTurn)
    local desiredTurnY = Clamp(pitchError * turnGain, -activeMaxTurn, activeMaxTurn)

    turnSpeedX = MoveTowards(turnSpeedX, desiredTurnX, activeTurnRate * dt)
    turnSpeedY = MoveTowards(turnSpeedY, desiredTurnY, activeTurnRate * dt)

    local yawAlignment = math.cos(yawError)
    local pitchAlignment = math.cos(pitchError)
    local alignment = Clamp(yawAlignment * pitchAlignment, 0.0, 1.0)

    local desiredMoveSpeed = 0.0
    local activeAccel = moveSpeedRateOfChange

    if isCharging then
        desiredMoveSpeed = chargeMoveSpeed * math.max(0.25, alignment)
        activeAccel = chargeAcceleration
    else
        local topSpeed = (currentState == State.Chase) and chaseMoveSpeed or maxMoveSpeed
        local brakingDistance = math.max(targetAcceptanceRadius * 2.0, 0.5)
        local distanceFactor = Clamp(
            (distance - targetAcceptanceRadius) / brakingDistance,
            0.0,
            1.0
        )
        local minSpeedFactor = 0.2

        desiredMoveSpeed = topSpeed * math.max(minSpeedFactor, distanceFactor) * alignment

        if distance <= targetAcceptanceRadius then
            desiredMoveSpeed = 0.0
        end
    end

    moveSpeed = MoveTowards(moveSpeed, desiredMoveSpeed, activeAccel * dt)

    tracy.ZoneEnd()
end

local function ApplyVelocity(dt)
    tracy.ZoneBeginN("ApplyVelocity")

    local toMove = GLM.V3MulF(trans:GetForward(), moveSpeed * dt)
    trans:Move(toMove, TransformSpace.World)

    local worldUp = Vec3.new(0.0, 1.0, 0.0)
    local fwd = trans:GetForward()
    local toRotateY = GLM.AngleAxis(GLM.V3Cross(fwd, worldUp), turnSpeedY * dt)
    trans:Rotate(toRotateY)

    local toRotateX = GLM.AngleAxis(Vec3.new(0.0, 1.0, 0.0), turnSpeedX * dt)
    trans:Rotate(toRotateX, TransformSpace.World)

    tracy.ZoneEnd()
end


--
-- Lifecycle Callbacks
--

function OnStart()
    tracy.ZoneBeginN("Triggerfish OnStart")
    jit.on()
    jit.flush()

    scene = self:GetScene()
    trans = self:GetTransform()
    audioEmitterAmbient = self:GetAudioEmitter("Maxwell-song")

    GetEyeNode()
    PickNewIdleEyeOffset()

    orbitPoint = trans:GetPosition(TransformSpace.World)
    NewTargetPoint()

    tracy.ZoneEnd()
end

function OnUpdate(dt)
    tracy.ZoneBeginN("Triggerfish OnUpdate")

    if not alive then
        -- Fish is now a collectible goo object -> stop swimming AI
        tracy.ZoneEnd()
        return
    end

    -- Audio
    if audioEmitterAmbient ~= nil and audioEmitterAmbient:IsPlaying() == false then
        audioEmitterAmbient:Play()
    end


    -- AI
    UpdateAI(dt)

    -- Movement
    UpdateVelocity(dt)
    ApplyVelocity(dt)

    tracy.ZoneEnd()
end

function RenderUI()
    tracy.ZoneBeginN("Triggerfish RenderUI")

    if trans == nil then
        trans = self:GetTransform()
    end

    ImGui.Text("State: " .. currentState .. " | Alive: " .. tostring(alive))
    ImGui.Text("Line of Sight: " .. tostring(hasLineOfSight))
    ImGui.Separator()

    ImGui.Separator()
    _, eyeTrackSpeed = ImGui.DragFloat("Eye Track Speed", eyeTrackSpeed, 0.2, 0.5, 30.0)
    _, eyeIdleSpeed = ImGui.DragFloat("Eye Idle Speed", eyeIdleSpeed, 0.1, 0.1, 10.0)
    _, eyeMaxIdleAngle = ImGui.DragFloat("Eye Idle Range", eyeMaxIdleAngle, 0.05, 0.1, 1.5)

    _, detectRadius = ImGui.DragFloat("Detect Radius", detectRadius, 0.2, 1.0, 100.0)
    _, chargeRadius = ImGui.DragFloat("Charge Radius", chargeRadius, 0.2, 0.5, 50.0)
    _, explodeRadius = ImGui.DragFloat("Explode Radius", explodeRadius, 0.05, 0.1, 5.0)
    ImGui.Separator()

    _, orbitPoint = ImGui.DragFloat3("Orbit Point", orbitPoint, 0.2)
    _, targetRadius = ImGui.DragFloat("Target Radius", targetRadius, 0.1)
    _, targetAcceptanceRadius = ImGui.DragFloat("Target Acceptance Radius", targetAcceptanceRadius, 0.1)

    _, maxMoveSpeed = ImGui.DragFloat("Patrol Speed", maxMoveSpeed, 0.1)
    _, chaseMoveSpeed = ImGui.DragFloat("Chase Speed", chaseMoveSpeed, 0.1)
    _, moveSpeedRateOfChange = ImGui.DragFloat("Move Rate of Change", moveSpeedRateOfChange, 0.01)

    _, maxTurnSpeed = ImGui.DragFloat("Turn Speed", maxTurnSpeed, 0.01)
    _, turnSpeedRateOfChange = ImGui.DragFloat("Turn Rate of Change", turnSpeedRateOfChange, 0.01)
    ImGui.Separator()

    _, chargeMoveSpeed = ImGui.DragFloat("Charge Speed", chargeMoveSpeed, 0.2)
    _, chargeTurnSpeed = ImGui.DragFloat("Charge Turn Speed", chargeTurnSpeed, 0.1)
    _, chargeAcceleration = ImGui.DragFloat("Charge Acceleration", chargeAcceleration, 0.5)
    _, maxChargeDuration = ImGui.DragFloat("Max Charge Duration", maxChargeDuration, 0.1)

    if trans ~= nil then
        local eyePos = eyeTrans:GetPosition(TransformSpace.World)
        local eyeDir = GLM.V3Normalize(GLM.V3Sub(eyeLookTarget, eyePos))
        DebugDraw.DrawRay(Ray.new(eyePos, eyeDir), Vec4.new(0.0, 1.0, 1.0, 0.8), true)

        local fishPos = trans:GetPosition(TransformSpace.World)
        ImGui.Text("Current Move Speed: " .. string.format("%.2f", moveSpeed))
        ImGui.Text("Distance to Target: " .. string.format("%.2f", GLM.V3Length(GLM.V3Sub(fishPos, targetPoint))))

        -- Detect radius (yellow), Charge radius (red)
        DebugDraw.DrawCircle(fishPos, Vec3.new(0.0, 1.0, 0.0), detectRadius, Vec4.new(1.0, 1.0, 0.0, 0.35), 32, true, true)
        DebugDraw.DrawCircle(fishPos, Vec3.new(0.0, 1.0, 0.0), chargeRadius, Vec4.new(1.0, 0.2, 0.2, 0.5), 32, true, true)

        -- Current target sphere (orange when charging, otherwise green)
        local targetColor = (currentState == State.Charge)
            and Vec4.new(1.0, 0.4, 0.0, 0.5)
            or Vec4.new(0.0, 1.0, 0.0, 0.2)
        DebugDraw.DrawSphere(Sphere.new(targetPoint, targetAcceptanceRadius), targetColor, 1, true)

        -- Patrol sphere
        DebugDraw.DrawCircle(orbitPoint, Vec3.new(1.0, 0.0, 0.0), targetRadius, Vec4.new(1.0, 1.0, 1.0, 0.2), 32, true, true)
        DebugDraw.DrawCircle(orbitPoint, Vec3.new(0.0, 1.0, 0.0), targetRadius, Vec4.new(1.0, 1.0, 1.0, 0.2), 32, true, true)
        DebugDraw.DrawCircle(orbitPoint, Vec3.new(0.0, 0.0, 1.0), targetRadius, Vec4.new(1.0, 1.0, 1.0, 0.2), 32, true, true)
    end

    tracy.ZoneEnd()
end

function OnDestroy()
    if isRegisteredCollectible then
        suctionSystem.UnregisterCollectible(self)
        isRegisteredCollectible = false
    end
end