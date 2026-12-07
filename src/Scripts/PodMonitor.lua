
local InteractableSystem = require("InteractableSystem")
local movementModifiers = require("MovementModifiers")
--
-- Member Variables
--

local transitionDuration = 3.0
local transitionTimer = 0.0
local isTransitioning = false

local cameraNode = nil
local cameraTransform = nil

local startPosition = nil
local targetPosition = nil

local lookDirection = nil

local stopDistance = 0.15      -- how far in front of the screen the camera stops

local currentDrone = nil
local sitePod = nil

local transitionProgress = 0.0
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

        currentDrone:SetActiveSelf(false)

        local targetDrone = sitePod:GetDroneNode()
        movementModifiers.SetCameraLock(false)
        targetDrone:SetActiveSelf(true)

        cameraNode = nil
        cameraTransform = nil
        currentDrone = nil
        sitePod = nil
    end
end

--
-- Auto Functions
--

function OnStart()
    InteractableSystem.RegisterInteractable(self)
    print("PodMonitor OnStart: Interactable registered")
end

function OnUpdate(dt)
    UpdateCameraTransition(dt)
end

function OnDestroy()
    InteractableSystem.UnregisterInteractable(self)
    print("PodMonitor OnDestroy: Interactable unregistered")
end

function OnTrigger(dt, node)
    print("PodMonitor OnTrigger")

    if isTransitioning then
        print("PodMonitor: Already in transition")
        return
    end
    currentDrone = node
    tracy.ZoneBeginN("podMonitor OnTrigger")
    print("PodMonitor: Tracy zone started")

    local parent = self:GetParent()
    print("Parent:", parent)

    local parent2 = parent:GetParent()
    print("Parent2:", parent2)

    local pod = parent2:GetPodComponent()
    print("PodComponent:", pod)

    if pod == nil then
        print("ERROR: PodComponent not found")
        tracy.ZoneEnd()
        return
    end

    local targetScene = pod:GetTargetSceneName()
    print("Target scene:", targetScene)

    local podBehaviour = self:GetPodBehaviour()
    print("PodBehaviour:", podBehaviour)

    if podBehaviour == nil then
        print("ERROR: PodBehaviour not found")
        tracy.ZoneEnd()
        return
    end

    sitePod = podBehaviour:GetPodInScene(targetScene)
    print("SitePod:", sitePod)

    if sitePod == nil then
        print("ERROR: No PodComponent found in target scene")
        tracy.ZoneEnd()
        return
    end

    -- Get camera node
    print("Searching for Camera child")

    local children = node:GetChildren()
    print("Children:", children)

    for index, value in ipairs(children) do
        print("Child", index, ":", value:GetName())

        if value:GetName() == "Camera" then
            cameraNode = value
            print("Camera node found:", cameraNode)
            break
        end
    end

    if cameraNode == nil then
        print("ERROR: Camera node not found")
        tracy.ZoneEnd()
        return
    end

    cameraTransform = cameraNode:GetTransform()
    print("Camera transform:", cameraTransform)

    -- Store starting and target transforms
    local monitorTransform = self:GetTransform()
    print("Monitor transform:", monitorTransform)

    startPosition = cameraTransform:GetPosition(TransformSpace.World)
    print("Camera start position:", startPosition)

    targetPosition = monitorTransform:GetPosition(TransformSpace.World)
    print("Monitor target position:", targetPosition)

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
    print("Starting camera transition")

    movementModifiers.SetCameraLock(true)

    StartCameraTransition()

    print("PodMonitor OnTrigger completed")

    tracy.ZoneEnd()
end

function RenderUI()
end
