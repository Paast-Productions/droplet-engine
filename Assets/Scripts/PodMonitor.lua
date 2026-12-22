
local InteractableSystem = require("InteractableSystem")
local movementModifiers = require("MovementModifiers")
local PodSounds = require("PodSounds")
local PodButtonSystem = require("PodButtonSystem")
local GameFlags = require("GameFlags")
--
-- Member Variables
--
local podBehaviour = nil

local defaultTransitionDuration = 1.2
local transitionDuration = defaultTransitionDuration
local transitionTimer = 0.0
local isTransitioning = false
local cameraNode = nil
local cameraTransform = nil

local startPosition = nil
local targetPosition = nil

local lookDirection = nil

local stopDistance = 0.15      -- how far in front of the screen the camera stops

local currentPlayer = nil
local sitePod = nil
local pod = nil
local podThudPlayer = nil

local returnDuration = 1.0
local returnTimer = 0.0
local returnProgress = 0.0
local isReturning = false
local awaitingReturn = false   -- true once we've left for the other scene

local isRammedStaggering = false
local rammedStaggerStage = nil
local rammedStaggerTimer = 0.0
local rammedKnockbackStartPosition = nil
local rammedKnockbackTargetPosition = nil
local rammedKnockbackDuration = 0.18
local rammedRecoveryDuration = 0.1
local rammedMonitorReturnDuration = 3.9
local rammedSpeedReference = 40.0
local minRammedKnockbackMultiplier = 0.1
local maxRammedKnockbackMultiplier = 1.5
local rammedBaseKnockbackDistance = 0.03
local rammedKnockbackDistancePerMultiplier = 0.03
local rammedMonitorClearance = 0.02
local rammedLeanAngle = math.rad(5.0)
local rammedLeanAxis = nil
local rammedLeanTargetAngle = 0.0
local rammedAppliedLeanAngle = 0.0
local rammedShakePitchAxis = nil
local rammedShakeYawAxis = nil
local rammedShakePitchPhase = 0.0
local rammedShakeYawPhase = 0.0
local rammedShakePitchMagnitude = 0.0
local rammedShakeYawMagnitude = 0.0
local rammedAppliedShakePitch = 0.0
local rammedAppliedShakeYaw = 0.0

local originalLocalPosition = nil
local originalLocalRotation = nil
local returnStartLocalPosition = nil
local monitorScreenMesh = nil
local monitorTransitionMesh = nil
local transitionProgress = 0.0

local siteReturnDistance = 5.0
local targetDrone = nil
local isLoading = true
local pb = nil
local droneDead = false

local releaseCameraTime = 5.0

--
-- Member Functions
--

function SmoothStep(t)
    return t * t * (3.0 - 2.0 * t)
end

local function EaseOutBack(t)
    local c1 = 1.2
    local c3 = c1 + 1.0
    local x = t - 1.0
    return 1.0 + c3 * x * x * x + c1 * x * x
end

local function Dot(a, b)
    return a.x * b.x + a.y * b.y + a.z * b.z
end

local function GetMonitorSideNormal(cameraPosition)
    local monitorTransform = self:GetTransform()
    local monitorPosition = monitorTransform:GetPosition(TransformSpace.World)
    local axis = GLM.V3Normalize(monitorTransform:GetRight(TransformSpace.World))

    local sign = 1.0
    if Dot(axis, GLM.V3Sub(cameraPosition, monitorPosition)) < 0.0 then
        sign = -1.0
    end

    return GLM.V3MulF(axis, sign), monitorPosition
end

local function SetRammedLean(angle)
    if cameraTransform == nil or rammedLeanAxis == nil then
        return
    end

    if rammedAppliedLeanAngle ~= 0.0 then
        cameraTransform:Rotate(
            GLM.AngleAxis(rammedLeanAxis, -rammedAppliedLeanAngle),
            TransformSpace.World
        )
    end

    if angle ~= 0.0 then
        cameraTransform:Rotate(
            GLM.AngleAxis(rammedLeanAxis, angle),
            TransformSpace.World
        )
    end
    rammedAppliedLeanAngle = angle
end

local function SetRammedShake(pitch, yaw)
    if cameraTransform == nil then
        return
    end

    if rammedAppliedShakeYaw ~= 0.0 and rammedShakeYawAxis ~= nil then
        cameraTransform:Rotate(
            GLM.AngleAxis(rammedShakeYawAxis, -rammedAppliedShakeYaw),
            TransformSpace.World
        )
    end
    if rammedAppliedShakePitch ~= 0.0 and rammedShakePitchAxis ~= nil then
        cameraTransform:Rotate(
            GLM.AngleAxis(rammedShakePitchAxis, -rammedAppliedShakePitch),
            TransformSpace.World
        )
    end

    if pitch ~= 0.0 and rammedShakePitchAxis ~= nil then
        cameraTransform:Rotate(
            GLM.AngleAxis(rammedShakePitchAxis, pitch),
            TransformSpace.World
        )
    end
    if yaw ~= 0.0 and rammedShakeYawAxis ~= nil then
        cameraTransform:Rotate(
            GLM.AngleAxis(rammedShakeYawAxis, yaw),
            TransformSpace.World
        )
    end

    rammedAppliedShakePitch = pitch
    rammedAppliedShakeYaw = yaw
end

local function Cross(a, b)
    return Vec3.new(
        a.y * b.z - a.z * b.y,
        a.z * b.x - a.x * b.z,
        a.x * b.y - a.y * b.x
    )
end

function StartCameraTransition()
    transitionTimer = 0.0
    transitionProgress = 0.0
    isTransitioning = true
end

function UpdateCameraTransition(dt)
    if not isTransitioning then
        return
    end

    transitionTimer = transitionTimer + dt

    local t = SmoothStep(math.min(transitionTimer / transitionDuration, 1.0))

    -- Position: always interpolate from the stored start, in world space.
    local position = GLM.V3Add(
        GLM.V3MulF(startPosition, 1.0 - t),
        GLM.V3MulF(targetPosition, t)
    )

    if cameraTransform == nil then
        print("ERROR: camera transform not found")
        return
    end
    cameraTransform:SetPosition(position, TransformSpace.World)

    -- Rotation: each frame, rotate by this frame's share of the REMAINING error.
    local remaining = 1.0 - transitionProgress

    if remaining > 0.0001 then
        local step = (t - transitionProgress) / remaining

        -- 1) Swing the view toward the screen.
        local f = GLM.V3Normalize(cameraTransform:GetForward(TransformSpace.World))
        local d = lookDirection
        local cosAngle = math.max(-1.0, math.min(1.0, Dot(f, d)))
        local axis = Cross(f, d)
        local axisLength = GLM.V3Length(axis)

        if axisLength > 0.00001 then
            local angle = math.acos(cosAngle)
            cameraTransform:Rotate(
                GLM.AngleAxis(GLM.V3MulF(axis, 1.0 / axisLength), angle * step),
                TransformSpace.World
            )
        elseif cosAngle < 0.0 then
            -- Looking exactly away from the screen: spin around world up.
            cameraTransform:Rotate(
                GLM.AngleAxis(Vec3.new(0.0, 1.0, 0.0), math.pi * step),
                TransformSpace.World
            )
        end

        -- 2) Level out any roll so the screen isn't tilted.
        f = GLM.V3Normalize(cameraTransform:GetForward(TransformSpace.World))
        local right = cameraTransform:GetRight(TransformSpace.World)
        local flatRight = Vec3.new(right.x, 0.0, right.z)

        if GLM.V3Length(flatRight) > 0.0001 then
            flatRight = GLM.V3Normalize(flatRight)
            local rollAngle = math.atan(Dot(f, Cross(right, flatRight)), Dot(right, flatRight))
            cameraTransform:Rotate(GLM.AngleAxis(f, rollAngle * step), TransformSpace.World)
        end
    end

    if isRammedStaggering and rammedStaggerStage == "transition" then
        SetRammedLean(rammedLeanTargetAngle * (1.0 - SmoothStep(t)))
    end

    transitionProgress = t

    -- Finish transition
    if transitionTimer >= transitionDuration then
        isTransitioning = false
        SetRammedLean(0.0)

        print("PodMonitor: transition done, player=" .. tostring(currentPlayer) .. " sitePod=" .. tostring(sitePod))

        if currentPlayer == nil then
            print("ERROR: currentPlayer not found")
            return
        end

        currentPlayer:SetActiveSelf(false)
        if sitePod == nil then
            print("ERROR: sitePod not found")
            return
        end

        local targetDrone = sitePod:GetDroneNode()
        movementModifiers.SetCameraLock(false)
        targetDrone:SetActiveSelf(true)
        movementModifiers.SetDroneLock(false)
        self:GetPauseBehaviour():EnablePausing(true)

        awaitingReturn = true   -- keep cameraNode, cameraTransform and currentPlayer
        if isRammedStaggering then
            isRammedStaggering = false
            rammedStaggerStage = nil
            rammedKnockbackStartPosition = nil
            rammedKnockbackTargetPosition = nil
            rammedLeanAxis = nil
            rammedLeanTargetAngle = 0.0
            rammedAppliedLeanAngle = 0.0
            rammedShakePitchAxis = nil
            rammedShakeYawAxis = nil
            rammedAppliedShakePitch = 0.0
            rammedAppliedShakeYaw = 0.0
            transitionDuration = defaultTransitionDuration
        end
    end
end

local function StartReturn()
    if cameraNode == nil or cameraTransform == nil or currentPlayer == nil then
        return
    end

    pb:SetFreezeLevel(0)
    pb:SetDroneTemp(0)
    pb:SetOutsideTemp(0)

    awaitingReturn = false
    isReturning = true
    returnTimer = 0.0
    returnProgress = 0.0

    -- Reactivate the pod player and camera while leaving the monitor.
    currentPlayer:SetActiveSelf(true)
    cameraNode:SetActiveSelf(true)

    movementModifiers.SetCameraLock(true)
    movementModifiers.SetDroneLock(true)
    self:GetPauseBehaviour():EnablePausing(false)

    returnStartLocalPosition = cameraTransform:GetPosition(TransformSpace.Local)
end

local function StartRammedStagger(impactSpeed, impactDirection)
    if not awaitingReturn
        or isTransitioning
        or isReturning
        or isRammedStaggering
        or isLoading
        or GameFlags.GetGameEnd()
    then
        return
    end

    if cameraNode == nil or cameraTransform == nil or currentPlayer == nil then
        print("Cannot start pod ram stagger: player camera is not available")
        return
    end

    pb:SetFreezeLevel(0)
    pb:SetDroneTemp(0)
    pb:SetOutsideTemp(0)

    local currentPosition = cameraTransform:GetPosition(TransformSpace.World)
    local monitorNormal, monitorPosition = GetMonitorSideNormal(currentPosition)
    local direction = monitorNormal
    if impactDirection ~= nil and GLM.V3Length(impactDirection) >= 0.001 then
        local podOwner = pod:GetOwner()
        if podOwner ~= nil then
            local podTransform = podOwner:GetTransform()
            -- Rebuild the incoming vector in the PodScene pod's coordinate frame.
            direction = GLM.V3Add(
                GLM.V3Add(
                    GLM.V3MulF(podTransform:GetRight(TransformSpace.World), impactDirection.x),
                    GLM.V3MulF(podTransform:GetUp(TransformSpace.World), impactDirection.y)
                ),
                GLM.V3MulF(podTransform:GetForward(TransformSpace.World), impactDirection.z)
            )
            if GLM.V3Length(direction) < 0.001 then
                direction = monitorNormal
            else
                direction = GLM.V3Normalize(direction)
            end
        end
    end

    local intoMonitor = Dot(direction, monitorNormal)
    if intoMonitor < 0.0 then
        direction = GLM.V3Sub(direction, GLM.V3MulF(monitorNormal, intoMonitor))
        if GLM.V3Length(direction) < 0.001 then
            direction = monitorNormal
        else
            direction = GLM.V3Normalize(direction)
        end
    end

    local intensity = math.max(
        minRammedKnockbackMultiplier,
        math.min((impactSpeed or 0.0) / rammedSpeedReference, maxRammedKnockbackMultiplier)
    )
    local variation = 0.9 + math.random() * 0.2
    rammedKnockbackDuration = 0.28 + math.random() * 0.12
    rammedMonitorReturnDuration = 1.25 + math.random() * 0.25
    local knockbackDistance = (rammedBaseKnockbackDistance
        + rammedKnockbackDistancePerMultiplier * intensity) * variation
    local target = GLM.V3Add(currentPosition, GLM.V3MulF(direction, knockbackDistance))
    local currentClearance = Dot(GLM.V3Sub(target, monitorPosition), monitorNormal)
    local startingClearance = Dot(GLM.V3Sub(currentPosition, monitorPosition), monitorNormal)
    local minimumClearance = math.max(stopDistance + rammedMonitorClearance, startingClearance)
    if currentClearance < minimumClearance then
        target = GLM.V3Add(
            target,
            GLM.V3MulF(monitorNormal, minimumClearance - currentClearance)
        )
    end

    local cameraRight = GLM.V3Normalize(cameraTransform:GetRight(TransformSpace.World))
    local cameraUp = GLM.V3Normalize(cameraTransform:GetUp(TransformSpace.World))
    local cameraForward = GLM.V3Normalize(cameraTransform:GetForward(TransformSpace.World))
    local lateralImpact = Dot(direction, cameraRight)
    local verticalImpact = Dot(direction, cameraUp)
    local forwardImpact = Dot(direction, cameraForward)
    local variedLeanAngle = rammedLeanAngle * intensity * variation
    if math.abs(lateralImpact) > math.abs(verticalImpact) and math.abs(lateralImpact) > 0.001 then
        rammedLeanAxis = cameraForward
        rammedLeanTargetAngle = (lateralImpact > 0.0 and -1.0 or 1.0) * variedLeanAngle
    else
        rammedLeanAxis = cameraRight
        local tiltDirection = verticalImpact
        if math.abs(tiltDirection) < 0.001 then
            tiltDirection = forwardImpact
        end
        rammedLeanTargetAngle = (tiltDirection >= 0.0 and 1.0 or -1.0) * variedLeanAngle
    end
    rammedAppliedLeanAngle = 0.0
    rammedShakePitchAxis = cameraRight
    rammedShakeYawAxis = cameraUp
    rammedShakePitchPhase = math.random() * math.pi * 2.0
    rammedShakeYawPhase = math.random() * math.pi * 2.0
    rammedShakePitchMagnitude = math.rad(2.5 + math.random() * 1.5) * intensity
    rammedShakeYawMagnitude = math.rad(2.5 + math.random() * 1.5) * intensity
    rammedAppliedShakePitch = 0.0
    rammedAppliedShakeYaw = 0.0

    rammedKnockbackStartPosition = currentPosition
    rammedKnockbackTargetPosition = target
    rammedStaggerTimer = 0.0
    rammedStaggerStage = "knockback"
    isRammedStaggering = true
    awaitingReturn = false
    isReturning = false

    currentPlayer:SetActiveSelf(true)
    cameraNode:SetActiveSelf(true)
    movementModifiers.SetCameraLock(true)
    movementModifiers.SetDroneLock(true)
    self:GetPauseBehaviour():EnablePausing(false)

    if podThudPlayer == nil then
        podThudPlayer = self:GetAudioPlayer("PodThud")
    end
    
    if podThudPlayer ~= nil and not podThudPlayer:IsPlaying() then
        podThudPlayer:SetStereoPan(lateralImpact * 0.35)
        podThudPlayer:Play()
    end
end

function OnPodRammed(impactSpeed, impactDirection)
    StartRammedStagger(impactSpeed, impactDirection)
end

local function UpdateRammedStagger(dt)
    if not isRammedStaggering or rammedStaggerStage == "transition" then
        return
    end

    if cameraTransform == nil then
        print("Cannot update pod ram stagger: camera transform is not available")
        return
    end

    rammedStaggerTimer = rammedStaggerTimer + dt

    if rammedStaggerStage == "knockback" then
        local t = EaseOutBack(math.min(rammedStaggerTimer / rammedKnockbackDuration, 1.0))
        local shakeEnvelope = 1.0 - SmoothStep(math.min(rammedStaggerTimer / rammedKnockbackDuration, 1.0))
        local position = GLM.V3Add(
            GLM.V3MulF(rammedKnockbackStartPosition, 1.0 - t),
            GLM.V3MulF(rammedKnockbackTargetPosition, t)
        )
        cameraTransform:SetPosition(position, TransformSpace.World)
        SetRammedShake(0.0, 0.0)
        SetRammedLean(rammedLeanTargetAngle * t)
        SetRammedShake(
            math.sin(rammedStaggerTimer * 2.0 * math.pi * 3.158 + rammedShakePitchPhase)
                * rammedShakePitchMagnitude * shakeEnvelope,
            math.sin(rammedStaggerTimer * 2.0 * math.pi * 7.475 + rammedShakeYawPhase)
                * rammedShakeYawMagnitude * shakeEnvelope
        )

        if rammedStaggerTimer >= rammedKnockbackDuration then
            SetRammedShake(0.0, 0.0)
            rammedStaggerStage = "recover"
            rammedStaggerTimer = 0.0
        end
        return
    end

    if rammedStaggerStage ~= "recover" then
        return
    end

    if rammedStaggerTimer < rammedRecoveryDuration then
        return
    end

    local currentPosition = cameraTransform:GetPosition(TransformSpace.World)
    local monitorNormal, monitorPosition = GetMonitorSideNormal(currentPosition)
    startPosition = currentPosition
    targetPosition = GLM.V3Add(monitorPosition, GLM.V3MulF(monitorNormal, stopDistance))
    lookDirection = GLM.V3MulF(monitorNormal, -1.0)
    transitionDuration = rammedMonitorReturnDuration
    rammedStaggerStage = "transition"
    StartCameraTransition()
end

local function UpdateReturn(dt)
    if not isReturning then
        return
    end

    returnTimer = returnTimer + dt
    local t = SmoothStep(math.min(returnTimer / returnDuration, 1.0))

    local position = GLM.V3Add(
        GLM.V3MulF(returnStartLocalPosition, 1.0 - t),
        GLM.V3MulF(originalLocalPosition, t)
    )

    if cameraTransform == nil then
        print("camera transform nil")
        return
    end
    cameraTransform:SetPosition(position, TransformSpace.Local)

    local remaining = 1.0 - returnProgress
    if remaining > 0.0001 then
        cameraTransform:SlerpRotation(originalLocalRotation, (t - returnProgress) / remaining)
    end
    returnProgress = t

    if returnTimer >= returnDuration then
        cameraTransform:SetPosition(originalLocalPosition, TransformSpace.Local)
        cameraTransform:SetRotation(originalLocalRotation, TransformSpace.Local)

        isReturning = false
        movementModifiers.SetCameraLock(false)

        cameraNode = nil
        cameraTransform = nil
        currentPlayer = nil
        originalLocalPosition = nil
        originalLocalRotation = nil
        returnStartLocalPosition = nil
        if monitorScreenMesh == nil then
            print("monitorScreenMesh nil")
            return
        end
    end
end

-- 
-- Auto Functions
--

function OnSpawn()
    local parent = self:GetParent()
    local parent2 = parent:GetParent()
    local parent3 = parent2:GetParent()
    local parent4 = parent3:GetParent()

    pod = parent4:GetPodComponent()
    pb = self:GetPlayerBehaviour()
    podBehaviour = self:GetPodBehaviour()
    
    local children = self:GetParent():GetChildren()

    for index, value in ipairs(children) do
        if value:GetName() == "MonitorScreen" then
            monitorScreenMesh = value:GetMeshComponent()
            
            if monitorScreenMesh == nil then
                print("ERROR: MonitorScreen mesh component not found")
            end
            break
        end
    end
end

function ReInitTargetScene(targetScene)
    print("ReInitTargetScene: " .. targetScene)
    
    if podBehaviour == nil then
        print("ERROR: PodBehaviour not found")
        return
    end

    sitePod = podBehaviour:GetPodInScene(targetScene)

    if sitePod == nil then
        print("ERROR: No PodComponent found in target scene")
        return
    end

    targetDrone = sitePod:GetDroneNode()
    if targetDrone == nil then
        print("ERROR: targetDrone not found")
        return
    end
    
    local siteCamera = targetDrone:GetCameraComponent()

    if monitorScreenMesh == nil then
        print("ERROR: monitorScreenMesh not found")
        return
    end

    if GameFlags.GetGameEnd() then
        droneDead = true
        return
    end

    monitorScreenMesh:ShowCamera(siteCamera, "siteCamera")
end

function OnStart()
    InteractableSystem.RegisterInteractable(self)
    self:GetPauseBehaviour():EnablePausing(true)

    OnSpawn()
end

function OnUpdate(dt)
    if podBehaviour == nil then
        podBehaviour = self:GetPodBehaviour()
    end

    UpdateCameraTransition(dt)
    UpdateReturn(dt)
    UpdateRammedStagger(dt)
    
    if podBehaviour:GetTransitionTimer() > 0 then
        isLoading = true
    else
        if isLoading == true then
            isLoading = false

            PodSounds.SetIsTraveling(false)
            movementModifiers.SetDroneLock(true)
            self:GetPauseBehaviour():EnablePausing(false)

            if pod == nil then
                print("ERROR: pod not found")
                return
            end

            local targetScene = pod:GetTargetSceneName()

            if podBehaviour == nil then
                print("ERROR: PodBehaviour not found")
                return
            end

            sitePod = podBehaviour:GetPodInScene(targetScene)

            if sitePod == nil then
                print("ERROR: No PodComponent found in target scene")
                return
            end

            targetDrone = sitePod:GetDroneNode()
            if targetDrone == nil then
                print("ERROR: targetDrone not found")
                return
            end
            
            local siteCamera = targetDrone:GetCameraComponent()

            if monitorScreenMesh == nil then
                print("ERROR: monitorScreenMesh not found")
                return
            end

            if GameFlags.GetGameEnd() then
                droneDead = true
                return
            end

            monitorScreenMesh:ShowCamera(siteCamera, "siteCamera")
        end
    end
  
    if PodButtonSystem.IsGoingUp() then
        if isLoading == false then
            --going up to boat
            if droneDead == false then
                monitorScreenMesh:StopShowingCamera()
            end

            PodSounds.SetIsTraveling(true)
            sitePod:OnTransitionFromThisPod()
            PodButtonSystem.SetGoingUp(false)
        else
            PodButtonSystem.SetGoingUp(false)
        end
    end

    if GameFlags.IsEndingTriggered() then
        StartReturn()
        GameFlags.SetEndingTriggered(false)
        GameFlags.SetGameEnd(true)
    end

    if targetDrone == nil or sitePod == nil then
        return
    end

    local podNode = sitePod:GetOwner()
    if podNode == nil then
        return
    end

    local dronePos = targetDrone:GetTransform():GetPosition(TransformSpace.World)
    local podPos = podNode:GetTransform():GetPosition(TransformSpace.World)
    local distance = GLM.V3Length(GLM.V3Sub(dronePos, podPos))

    if distance < siteReturnDistance and not isTransitioning and not isRammedStaggering then
        PodButtonSystem.SetCanEnterPod(true)
        if Input:KeyPressed(Key.E) then
            StartReturn()
        end
    else
        PodButtonSystem.SetCanEnterPod(false)
    end

end

function OnDestroy()
    InteractableSystem.UnregisterInteractable(self)
end

function OnTrigger(dt, node)
    print("OnTrigger called in PodMonitor")

    if isTransitioning or isReturning or isRammedStaggering or isLoading or GameFlags.GetGameEnd() then
        return
    end
    currentPlayer = node

    if pod == nil then
        print("ERROR: PodComponent not found")
        return
    end

    -- Get camera node
    local children = node:GetChildren()

    for index, value in ipairs(children) do
        if value:GetName() == "Camera" then
            cameraNode = value
            break
        end
    end

    if cameraNode == nil then
        print("ERROR: Camera node not found")
        return
    end

    cameraTransform = cameraNode:GetTransform()

    -- Store starting and target transforms
    startPosition = cameraTransform:GetPosition(TransformSpace.World)
    
    originalLocalPosition = cameraTransform:GetPosition(TransformSpace.Local)
    originalLocalRotation = cameraTransform:GetRotation(TransformSpace.Local)

    local normal, monitorPos = GetMonitorSideNormal(startPosition)

    targetPosition = GLM.V3Add(monitorPos, GLM.V3MulF(normal, stopDistance))
    lookDirection = GLM.V3MulF(normal, -1.0)

    movementModifiers.SetCameraLock(true)

    StartCameraTransition()

end


function RenderUI()
end
