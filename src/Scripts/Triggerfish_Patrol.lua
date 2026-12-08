-- This script should sit on the Patrol Triggerfish's base node.
-- Required child nodes: "Eye", "EyeRed", "Goo", "PatrolRadius" (scale.x = circle radius).

--
-- Dependencies & State
--

local State = {
    Patrol = "Patrol",
    Chase  = "Chase",
    Windup = "Windup",
    Charge = "Charge"
}

local currentState = State.Patrol
local alive = true

-- Refs
local scene = nil
local trans = nil

local eyeNode = nil
local eyeTrans = nil
local eyeRedNode = nil
local eyeRedTrans = nil
local isRedEyeActive = false

local bodyNode = nil
local gooNode = nil
local patrolConfigNode = nil

local playerNode = nil

-- Eye Settings
local eyeTrackSpeed = 8.0      -- How fast the eye snaps onto the player
local eyeIdleSpeed = 2.0       -- How fast the eye drifts when idle
local eyeMaxIdleAngle = 0.6    -- Max horizontal/vertical wander offset (~30 deg)
local eyeIdleHoldMin = 1.2
local eyeIdleHoldMax = 3.0

local eyeIdleTimer = 0.0
local eyeIdleOffsetX = 0.0
local eyeIdleOffsetY = 0.0
local eyeLookTarget = Vec3.new(0.0, 0.0, 0.0)

-- Detection
local detectRadius = 20.0
local chargeRadius = 11.0      -- Starts windup when player enters this range
local playerHitRadius = 2.0    -- Explodes mid-charge if it rams within this distance of the player
local blindSpotAngle = 120.0   -- Total rear blind-spot cone in degrees
local inBlindSpot = false
local hasLineOfSight = false
local losBlockerName = "None"

-- Circular Patrol & Movement
local orbitPoint = Vec3.new(0.0, 0.0, 0.0)
local targetPoint = Vec3.new(0.0, 0.0, 0.0)
local patrolRadius = 6.0       -- Overridden in OnStart by PatrolRadius child's scale.x
local patrolLookahead = 3.0    -- Arc distance ahead on the circle to steer toward
local patrolDirection = 1      -- 1 = counter-clockwise, -1 = clockwise
local currentOrbitAngle = 0.0
local targetAcceptanceRadius = 0.5

local maxMoveSpeed = 3.0
local chaseMoveSpeed = 4.5
local maxTurnSpeed = 1.2

local moveSpeedRateOfChange = 0.3
local turnSpeedRateOfChange = 0.8

-- Windup
local windupDuration = 1.0
local windupLockFraction = 0.95
local windupTurnSpeed = 6.0

local windupTimer = 0.0
local windupAimLocked = false

-- Charge
local chargeDir = Vec3.new(0.0, 0.0, 1.0)
local chargeTargetPoint = Vec3.new(0.0, 0.0, 0.0)
local chargeTargetDistance = 0.0
local chargeMoveSpeed = 20.0
local chargeTurnSpeed = 8.0
local chargeAcceleration = 45.0
local maxChargeDuration = 2.0

local chargeTimer = 0.0
local chargeDistanceTraveled = 0.0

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

local function GetChildNodes()
    if eyeNode ~= nil and eyeRedNode ~= nil and gooNode ~= nil and patrolConfigNode ~= nil then
        return
    end

    local children = self:GetChildren()
    if children ~= nil then
        for _, child in ipairs(children) do
            if child ~= nil then
                local name = child:GetName()
                if name == "Eye" and eyeNode == nil then
                    eyeNode = child
                    eyeTrans = child:GetTransform()
                elseif name == "EyeRed" and eyeRedNode == nil then
                    eyeRedNode = child
                    eyeRedTrans = child:GetTransform()
                elseif name == "Body" and bodyNode == nil then
                    bodyNode = child
                elseif name == "Goo" and gooNode == nil then
                    gooNode = child
                elseif name == "PatrolConfig" and patrolConfigNode == nil then
                    patrolConfigNode = child
                end
            end
        end
    end
end

local function ReadPatrolConfig()
    if patrolConfigNode == nil then
        return
    end

    local configTrans = patrolConfigNode:GetTransform()
    if configTrans ~= nil then
        local configPos = configTrans:GetPosition(TransformSpace.World)
        orbitPoint = Vec3.new(configPos.x, configPos.y, configPos.z)

        local scale = configTrans:GetScale()
        if scale.x > 0.01 then
            patrolRadius = scale.x
        end
    end
end

local function GetActiveEyeTransform()
    if isRedEyeActive and eyeRedTrans ~= nil then
        return eyeRedTrans
    end
    return eyeTrans
end

local function SetRedEyeActive(enabled)
    if eyeTrans ~= nil and eyeRedTrans ~= nil then
        if enabled then
            eyeRedTrans:SetRotation(eyeTrans:GetRotation(TransformSpace.Local), TransformSpace.Local)
        else
            eyeTrans:SetRotation(eyeRedTrans:GetRotation(TransformSpace.Local), TransformSpace.Local)
        end
    end

    isRedEyeActive = enabled

    if eyeNode ~= nil then
        eyeNode:SetActiveSelf(not enabled)
    end
    if eyeRedNode ~= nil then
        eyeRedNode:SetActiveSelf(enabled)
    end
end

local function GetPlayerNode()
    if playerNode ~= nil then
        return
    end

    local pb = self:GetPlayerBehaviour()
    if pb ~= nil then
        playerNode = pb:GetPlayerNode()
    end
end

local function PickNewIdleEyeOffset()
    eyeIdleOffsetX = (math.random() * 2.0 - 1.0) * eyeMaxIdleAngle
    eyeIdleOffsetY = (math.random() * 2.0 - 1.0) * (eyeMaxIdleAngle * 0.7)
    eyeIdleTimer = eyeIdleHoldMin + math.random() * (eyeIdleHoldMax - eyeIdleHoldMin)
end

local function UpdateEye(dt, playerPos, distToPlayer)
    tracy.ZoneBeginN("Triggerfish UpdateEye")

    local activeEyeTrans = GetActiveEyeTransform()
    if activeEyeTrans == nil then
        tracy.ZoneEnd()
        return
    end

    local eyePos = activeEyeTrans:GetPosition(TransformSpace.World)
    local fishUp = trans:GetUp(TransformSpace.World)
    local trackingPlayer = (playerPos ~= nil and distToPlayer <= detectRadius and not inBlindSpot)
        or currentState == State.Windup
    local turnSpeed = eyeIdleSpeed

    if currentState == State.Charge then
        eyeLookTarget = GLM.V3Add(eyePos, GLM.V3MulF(chargeDir, 10.0))
        turnSpeed = eyeTrackSpeed * 2.0
    elseif trackingPlayer and playerPos ~= nil then
        eyeLookTarget = playerPos
        turnSpeed = (currentState == State.Windup) and (eyeTrackSpeed * 2.0) or eyeTrackSpeed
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

    local prevLocalRot = activeEyeTrans:GetRotation(TransformSpace.Local)
    activeEyeTrans:LookAt(eyeLookTarget, fishUp, TransformSpace.World)
    local targetLocalRot = activeEyeTrans:GetRotation(TransformSpace.Local)

    activeEyeTrans:SetRotation(prevLocalRot, TransformSpace.Local)
    local blend = 1.0 - math.exp(-turnSpeed * dt)
    activeEyeTrans:SlerpRotation(targetLocalRot, blend, TransformSpace.Local)

    tracy.ZoneEnd()
end

local function IsNodeOrChild(candidate, root)
    if candidate == nil or root == nil then
        return false
    end

    if candidate == root then
        return true
    end

    if candidate:GetName() == root:GetName() then
        local cTrans = candidate:GetTransform()
        local rTrans = root:GetTransform()
        if cTrans ~= nil and rTrans ~= nil then
            local cPos = cTrans:GetPosition(TransformSpace.World)
            local rPos = rTrans:GetPosition(TransformSpace.World)
            if GLM.V3Distance(cPos, rPos) < 0.001 then
                return true
            end
        end
    end

    local children = root:GetChildren()
    if children ~= nil then
        for _, child in ipairs(children) do
            if IsNodeOrChild(candidate, child) then
                return true
            end
        end
    end

    return false
end

local function IsInBlindSpot(origin, targetPos)
    if blindSpotAngle <= 0.0 then
        return false
    end

    local toTarget = GLM.V3Sub(targetPos, origin)
    local dist = GLM.V3Length(toTarget)
    if dist < 0.0001 then
        return false
    end

    local dir = GLM.V3DivF(toTarget, dist)
    local forward = trans:GetForward(TransformSpace.World)
    local dot = GLM.V3Dot(forward, dir)

    local threshold = -math.cos(math.rad(blindSpotAngle * 0.5))
    return dot < threshold
end

local function HasLineOfSight(origin, targetPos, targetNode)
    tracy.ZoneBeginN("Triggerfish HasLineOfSight")

    losBlockerName = "None"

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
            if hitNode ~= nil
                and not IsNodeOrChild(hitNode, self)
                and not IsNodeOrChild(hitNode, targetNode)
            then
                local hitTransform = hitNode:GetTransform()
                if hitTransform ~= nil then
                    local hitPos = hitTransform:GetPosition(TransformSpace.World)
                    local toHit = GLM.V3Sub(hitPos, origin)

                    local alongRay = GLM.V3Dot(toHit, dir)
                    if alongRay > 0.2 and alongRay < (distToTarget - 0.5) then
                        losBlockerName = hitNode:GetName()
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

-- Continuously places targetPoint slightly ahead on the horizontal circle around orbitPoint
local function UpdateCircleTarget()
    tracy.ZoneBeginN("UpdateCircleTarget")

    local pos = trans:GetPosition(TransformSpace.World)
    local rx = pos.x - orbitPoint.x
    local rz = pos.z - orbitPoint.z
    local horizDist = math.sqrt(rx * rx + rz * rz)

    if horizDist > 0.25 then
        currentOrbitAngle = math.atan2(rz, rx)
    else
        -- Right at spawn center: steer outward along initial facing direction
        local fwd = trans:GetForward(TransformSpace.World)
        currentOrbitAngle = math.atan2(fwd.z, fwd.x)
    end

    local safeRadius = math.max(patrolRadius, 0.5)
    local lookaheadAngle = Clamp(patrolLookahead / safeRadius, 0.25, 1.1)
    local targetAngle = currentOrbitAngle + (lookaheadAngle * patrolDirection)

    targetPoint = Vec3.new(
        orbitPoint.x + math.cos(targetAngle) * safeRadius,
        orbitPoint.y,
        orbitPoint.z + math.sin(targetAngle) * safeRadius
    )

    tracy.ZoneEnd()
end

local function LockChargeDirection(origin, aimPoint)
    chargeTargetPoint = Vec3.new(aimPoint.x, aimPoint.y, aimPoint.z)
    local toTarget = GLM.V3Sub(chargeTargetPoint, origin)
    local len = GLM.V3Length(toTarget)
    if len > 0.001 then
        chargeDir = GLM.V3DivF(toTarget, len)
        chargeTargetDistance = len
    else
        chargeDir = trans:GetForward(TransformSpace.World)
        chargeTargetDistance = 0.0
    end
    windupAimLocked = true
end

local function StartWindup(playerPos)
    currentState = State.Windup
    windupTimer = 0.0
    windupAimLocked = false
    targetPoint = Vec3.new(playerPos.x, playerPos.y, playerPos.z)

    SetRedEyeActive(true)

    local windupAudio = self:GetAudioEmitter("Triggerfish_Windup")
    if windupAudio ~= nil then
        windupAudio:Play()
    end
end

local function LaunchCharge()
    local pos = trans:GetPosition(TransformSpace.World)
    if not windupAimLocked then
        LockChargeDirection(pos, targetPoint)
    else
        LockChargeDirection(pos, chargeTargetPoint)
    end

    currentState = State.Charge
    chargeTimer = 0.0
    chargeDistanceTraveled = 0.0
    moveSpeed = math.max(moveSpeed, chargeMoveSpeed * 0.4)
    targetPoint = chargeTargetPoint
end

local function Explode()
    if not alive then
        return
    end

    alive = false
    GetChildNodes()

    if gooNode ~= nil then
        self:RemoveChild(gooNode, true, true)
        gooNode:SetActiveSelf(true)
    end

    self:Destroy()
end

local function UpdateAI(dt)
    tracy.ZoneBeginN("Triggerfish UpdateAI")

    local pos = trans:GetPosition(TransformSpace.World)
    local playerPos = nil
    local distToPlayer = math.huge

    hasLineOfSight = false
    inBlindSpot = false

    GetPlayerNode()
    if playerNode ~= nil then
        local playerTrans = playerNode:GetTransform()
        if playerTrans ~= nil then
            playerPos = playerTrans:GetPosition(TransformSpace.World)
            distToPlayer = GLM.V3Distance(pos, playerPos)

            local activeDetectRange = (currentState == State.Chase) and (detectRadius * 1.2) or detectRadius
            if distToPlayer <= activeDetectRange then
                inBlindSpot = IsInBlindSpot(pos, playerPos)
                if inBlindSpot then
                    losBlockerName = "Blind Spot"
                else
                    hasLineOfSight = HasLineOfSight(pos, playerPos, playerNode)
                end
            end
        end
    end

    UpdateEye(dt, playerPos, distToPlayer)

    if currentState == State.Patrol then
        if hasLineOfSight and distToPlayer <= detectRadius then
            if distToPlayer <= chargeRadius then
                StartWindup(playerPos)
            else
                currentState = State.Chase
                targetPoint = playerPos
            end
        else
            UpdateCircleTarget()
        end

    elseif currentState == State.Chase then
        if not hasLineOfSight or distToPlayer > (detectRadius * 1.2) then
            -- Return to Patrol WITHOUT overwriting orbitPoint so it circles its starting point again
            currentState = State.Patrol
            UpdateCircleTarget()
        elseif distToPlayer <= chargeRadius then
            StartWindup(playerPos)
        else
            targetPoint = playerPos
        end

    elseif currentState == State.Windup then
        windupTimer = windupTimer + dt
        local progress = Clamp(windupTimer / math.max(windupDuration, 0.05), 0.0, 1.0)

        if not windupAimLocked then
            if playerPos ~= nil then
                targetPoint = Vec3.new(playerPos.x, playerPos.y, playerPos.z)
            end

            if progress >= windupLockFraction then
                LockChargeDirection(pos, targetPoint)
                targetPoint = chargeTargetPoint
            end
        end

        if windupTimer >= windupDuration then
            LaunchCharge()
        end

    elseif currentState == State.Charge then
        chargeTimer = chargeTimer + dt

        if (playerPos ~= nil and distToPlayer <= playerHitRadius)
            or chargeDistanceTraveled >= (chargeTargetDistance - 0.05)
            or chargeTimer >= maxChargeDuration
        then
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

    local forward = trans:GetForward(TransformSpace.World)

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

    local isWindup = (currentState == State.Windup)
    local isCharging = (currentState == State.Charge)

    local activeMaxTurn = maxTurnSpeed
    local activeTurnRate = turnSpeedRateOfChange
    local turnGain = 2.0

    if isWindup then
        activeMaxTurn = windupTurnSpeed
        activeTurnRate = windupTurnSpeed * 4.0
        turnGain = 5.0
    elseif isCharging then
        activeMaxTurn = chargeTurnSpeed
        activeTurnRate = chargeTurnSpeed * 4.0
        turnGain = 6.0
    end

    local desiredTurnX = Clamp(yawError * turnGain, -activeMaxTurn, activeMaxTurn)
    local desiredTurnY = Clamp(pitchError * turnGain, -activeMaxTurn, activeMaxTurn)

    turnSpeedX = MoveTowards(turnSpeedX, desiredTurnX, activeTurnRate * dt)
    turnSpeedY = MoveTowards(turnSpeedY, desiredTurnY, activeTurnRate * dt)

    local yawAlignment = math.cos(yawError)
    local pitchAlignment = math.cos(pitchError)
    local alignment = Clamp(yawAlignment * pitchAlignment, 0.0, 1.0)

    local desiredMoveSpeed = 0.0
    local activeAccel = moveSpeedRateOfChange

    if isWindup then
        desiredMoveSpeed = 0.0
        activeAccel = 12.0
    elseif isCharging then
        desiredMoveSpeed = chargeMoveSpeed
        activeAccel = chargeAcceleration
    elseif currentState == State.Patrol then
        -- Smooth constant-speed orbit without braking at waypoints
        desiredMoveSpeed = maxMoveSpeed * math.max(0.25, alignment)
    else
        local brakingDistance = math.max(targetAcceptanceRadius * 2.0, 0.5)
        local distanceFactor = Clamp(
            (distance - targetAcceptanceRadius) / brakingDistance,
            0.0,
            1.0
        )
        local minSpeedFactor = 0.2

        desiredMoveSpeed = chaseMoveSpeed * math.max(minSpeedFactor, distanceFactor) * alignment

        if distance <= targetAcceptanceRadius then
            desiredMoveSpeed = 0.0
        end
    end

    moveSpeed = MoveTowards(moveSpeed, desiredMoveSpeed, activeAccel * dt)

    tracy.ZoneEnd()
end

local function ApplyVelocity(dt)
    tracy.ZoneBeginN("ApplyVelocity")

    if currentState == State.Charge then
        local remaining = math.max(chargeTargetDistance - chargeDistanceTraveled, 0.0)
        local step = math.min(moveSpeed * dt, remaining)
        trans:Move(GLM.V3MulF(chargeDir, step), TransformSpace.World)
        chargeDistanceTraveled = chargeDistanceTraveled + step
    else
        local toMove = GLM.V3MulF(trans:GetForward(), moveSpeed * dt)
        trans:Move(toMove, TransformSpace.World)
    end

    local worldUp = Vec3.new(0.0, 1.0, 0.0)
    local fwd = trans:GetForward()
    local toRotateY = GLM.AngleAxis(GLM.V3Cross(fwd, worldUp), turnSpeedY * dt)
    trans:Rotate(toRotateY)

    local toRotateX = GLM.AngleAxis(worldUp, turnSpeedX * dt)
    trans:Rotate(toRotateX, TransformSpace.World)

    tracy.ZoneEnd()
end


function OnStart()
    tracy.ZoneBeginN("Triggerfish_Patrol OnStart")
    jit.on()
    jit.flush()

    scene = self:GetScene()
    trans = self:GetTransform()

    GetChildNodes()

    SetRedEyeActive(false)
    PickNewIdleEyeOffset()

    -- Default to fish position if PatrolConfig is missing, then override with PatrolConfig
    orbitPoint = trans:GetPosition(TransformSpace.World)
    ReadPatrolConfig()
    UpdateCircleTarget()

    tracy.ZoneEnd()
end

function OnUpdate(dt)
    tracy.ZoneBeginN("Triggerfish OnUpdate")

    if not alive then
        tracy.ZoneEnd()
        return
    end

    -- Ambient Audio
    if audioEmitterIdle ~= nil and audioEmitterIdle:IsPlaying() == false then
        audioEmitterIdle:Play()
    end

    -- AI & Movement
    UpdateAI(dt)
    if alive then
        UpdateVelocity(dt)
        ApplyVelocity(dt)
    end

    tracy.ZoneEnd()
end

function RenderUI()
    tracy.ZoneBeginN("Triggerfish RenderUI")

    if trans == nil then
        trans = self:GetTransform()
    end

    ImGui.Text("State: " .. currentState .. " | Alive: " .. tostring(alive))
    ImGui.Text("Line of Sight: " .. tostring(hasLineOfSight) .. " (Blocker: " .. losBlockerName .. ")")

    ImGui.Separator()

    _, eyeTrackSpeed = ImGui.DragFloat("Eye Track Speed", eyeTrackSpeed, 0.2, 0.5, 30.0)
    _, eyeIdleSpeed = ImGui.DragFloat("Eye Idle Speed", eyeIdleSpeed, 0.1, 0.1, 10.0)
    _, eyeMaxIdleAngle = ImGui.DragFloat("Eye Idle Range", eyeMaxIdleAngle, 0.05, 0.1, 1.5)
    ImGui.Separator()

    _, detectRadius = ImGui.DragFloat("Detect Radius", detectRadius, 0.2, 1.0, 100.0)
    _, blindSpotAngle = ImGui.DragFloat("Blind Spot Angle", blindSpotAngle, 1.0, 0.0, 180.0)
    _, chargeRadius = ImGui.DragFloat("Charge Trigger Radius", chargeRadius, 0.2, 1.0, 50.0)
    _, playerHitRadius = ImGui.DragFloat("Player Hit Radius", playerHitRadius, 0.1, 0.5, 10.0)
    ImGui.Separator()

    _, windupDuration = ImGui.DragFloat("Windup Duration", windupDuration, 0.05, 0.2, 3.0)
    _, windupLockFraction = ImGui.DragFloat("Windup Aim Lock %", windupLockFraction, 0.05, 0.0, 1.0)
    ImGui.Separator()

    _, chargeMoveSpeed = ImGui.DragFloat("Charge Speed", chargeMoveSpeed, 0.2, 1.0, 40.0)
    _, chargeTurnSpeed = ImGui.DragFloat("Charge Turn Speed", chargeTurnSpeed, 0.1)
    _, chargeAcceleration = ImGui.DragFloat("Charge Acceleration", chargeAcceleration, 0.5)
    _, maxChargeDuration = ImGui.DragFloat("Max Charge Duration", maxChargeDuration, 0.1)
    ImGui.Separator()

    _, orbitPoint = ImGui.DragFloat3("Orbit Point", orbitPoint, 0.2)
    _, patrolRadius = ImGui.DragFloat("Patrol Radius", patrolRadius, 0.1, 0.5, 100.0)
    _, patrolLookahead = ImGui.DragFloat("Patrol Lookahead", patrolLookahead, 0.1, 0.5, 15.0)
    if ImGui.Button(patrolDirection == 1 and "Orbit: Counter-Clockwise" or "Orbit: Clockwise") then
        patrolDirection = -patrolDirection
    end
    _, maxMoveSpeed = ImGui.DragFloat("Patrol Speed", maxMoveSpeed, 0.1)
    _, chaseMoveSpeed = ImGui.DragFloat("Chase Speed", chaseMoveSpeed, 0.1)
    _, moveSpeedRateOfChange = ImGui.DragFloat("Move Rate of Change", moveSpeedRateOfChange, 0.01)
    _, maxTurnSpeed = ImGui.DragFloat("Turn Speed", maxTurnSpeed, 0.01)
    _, turnSpeedRateOfChange = ImGui.DragFloat("Turn Rate of Change", turnSpeedRateOfChange, 0.01)

    if trans ~= nil then
        local fishPos = trans:GetPosition(TransformSpace.World)

        local eyeTransform = GetActiveEyeTransform()
        if eyeTransform ~= nil then
            local eyePos = eyeTransform:GetPosition(TransformSpace.World)
            local eyeDir = GLM.V3Normalize(GLM.V3Sub(eyeLookTarget, eyePos))
            DebugDraw.DrawRay(Ray.new(eyePos, eyeDir), Vec4.new(0.0, 1.0, 1.0, 0.8), true)
        end

        ImGui.Text("Current Move Speed: " .. string.format("%.2f", moveSpeed))
        ImGui.Text("Charge Traveled: " .. string.format("%.2f / %.2f", chargeDistanceTraveled, chargeTargetDistance))

        DebugDraw.DrawCircle(fishPos, Vec3.new(0.0, 1.0, 0.0), detectRadius, Vec4.new(1.0, 1.0, 0.0, 0.35), 32, true, true)
        DebugDraw.DrawCircle(fishPos, Vec3.new(0.0, 1.0, 0.0), chargeRadius, Vec4.new(1.0, 0.2, 0.2, 0.5), 32, true, true)

        if currentState == State.Charge or (currentState == State.Windup and windupAimLocked) then
            DebugDraw.DrawRay(
                Ray.new(fishPos, GLM.V3Sub(chargeTargetPoint, fishPos)),
                Vec4.new(1.0, 0.1, 0.1, 0.9),
                true
            )
        end

        local targetColor = (currentState == State.Charge or currentState == State.Windup)
            and Vec4.new(1.0, 0.4, 0.0, 0.5)
            or Vec4.new(0.0, 1.0, 0.0, 0.2)
        DebugDraw.DrawSphere(Sphere.new(targetPoint, targetAcceptanceRadius), targetColor, 1, true)

        -- Circular patrol path
        DebugDraw.DrawCircle(orbitPoint, Vec3.new(0.0, 1.0, 0.0), patrolRadius, Vec4.new(0.2, 0.9, 1.0, 0.5), 48, true, true)

        -- Blindspot cone
        if blindSpotAngle > 0.0 then
            local fwd = trans:GetForward(TransformSpace.World)
            local right = trans:GetRight(TransformSpace.World)
            local back = GLM.V3MulF(fwd, -1.0)
            local halfRad = math.rad(blindSpotAngle * 0.5)
            local cosA = math.cos(halfRad)
            local sinA = math.sin(halfRad)

            local coneLeft = GLM.V3Add(GLM.V3MulF(back, cosA), GLM.V3MulF(right, sinA))
            local coneRight = GLM.V3Add(GLM.V3MulF(back, cosA), GLM.V3MulF(right, -sinA))
            local coneColor = Vec4.new(0.5, 0.5, 1.0, 0.6)

            DebugDraw.DrawRay(Ray.new(fishPos, GLM.V3MulF(coneLeft, detectRadius)), coneColor, true)
            DebugDraw.DrawRay(Ray.new(fishPos, GLM.V3MulF(coneRight, detectRadius)), coneColor, true)
        end
    end

    tracy.ZoneEnd()
end

function OnDestroy()

end