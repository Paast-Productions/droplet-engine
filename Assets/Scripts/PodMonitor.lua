
local InteractableSystem = require("InteractableSystem")
local movementModifiers = require("MovementModifiers")
local PodSounds = require("PodSounds")
local PodButtonSystem = require("PodButtonSystem")
local GameFlags = require("GameFlags")
--
-- Member Variables
--
local podBehaviour = nil

local transitionDuration = 1.2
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

local returnDuration = 1.0
local returnTimer = 0.0
local returnProgress = 0.0
local isReturning = false
local awaitingReturn = false   -- true once we've left for the other scene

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

local function Dot(a, b)
    return a.x * b.x + a.y * b.y + a.z * b.z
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

    transitionProgress = t

    -- Finish transition
    if transitionTimer >= transitionDuration then
        isTransitioning = false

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

    -- The camera is a child of the drone, so the drone has to come back too.
    currentPlayer:SetActiveSelf(true)
    cameraNode:SetActiveSelf(true)

    movementModifiers.SetCameraLock(true)
    movementModifiers.SetDroneLock(true)
    self:GetPauseBehaviour():EnablePausing(false)

    returnStartLocalPosition = cameraTransform:GetPosition(TransformSpace.Local)
end

local function UpdateReturn(dt)
    if not isReturning then
        return
    end

    returnTimer = returnTimer + dt

    local t = SmoothStep(math.min(returnTimer / returnDuration, 1.0))

    -- Position: lerp in the drone's local space.
    local position = GLM.V3Add(
        GLM.V3MulF(returnStartLocalPosition, 1.0 - t),
        GLM.V3MulF(originalLocalPosition, t)
    )

    if cameraTransform == nil then
        print("camera transform nil")
        return
    end
    cameraTransform:SetPosition(position, TransformSpace.Local)

    -- Rotation: same "share of the remaining distance" trick as before.
    local remaining = 1.0 - returnProgress
    if remaining > 0.0001 then
        if cameraTransform == nil then
            print("cameraTransform nil")
            return
        end
        cameraTransform:SlerpRotation(originalLocalRotation, (t - returnProgress) / remaining)
    end
    returnProgress = t

    if returnTimer >= returnDuration then
        -- Land exactly on the original pose, whatever the lerp did.
        if cameraTransform == nil then
            print("camertans nul")
            return 
        end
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

    if distance < siteReturnDistance and not isTransitioning then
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

    if isTransitioning or isReturning or isLoading or GameFlags.GetGameEnd() then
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
    local monitorTransform = self:GetTransform()

    startPosition = cameraTransform:GetPosition(TransformSpace.World)
    
    originalLocalPosition = cameraTransform:GetPosition(TransformSpace.Local)
    originalLocalRotation = cameraTransform:GetRotation(TransformSpace.Local)

    targetPosition = monitorTransform:GetPosition(TransformSpace.World)

    startPosition = cameraTransform:GetPosition(TransformSpace.World)

    startPosition = cameraTransform:GetPosition(TransformSpace.World)

    local monitorPos = monitorTransform:GetPosition(TransformSpace.World)
    local axis = GLM.V3Normalize(monitorTransform:GetRight(TransformSpace.World))

    -- Use whichever side of the screen the player is already on.
    local sign = 1.0
    if Dot(axis, GLM.V3Sub(startPosition, monitorPos)) < 0.0 then
        sign = -1.0
    end

    local normal = GLM.V3MulF(axis, sign)

    targetPosition = GLM.V3Add(monitorPos, GLM.V3MulF(normal, stopDistance))
    lookDirection = GLM.V3MulF(normal, -1.0)

    movementModifiers.SetCameraLock(true)

    StartCameraTransition()

end


function RenderUI()
end
