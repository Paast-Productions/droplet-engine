local GameFlags = require("GameFlags")

local endingRoot = nil
local playerNode = nil
local playerTransform = nil

local playerCamera = nil
local cinematicCamera = nil
local cinematicCameraTransform = nil
local wayPointA = nil
local wayPointB = nil

local startPosition = nil
local startRotation = nil
local timer = 0.0

local lookDuration = 8.0
local lookAmplitude = math.rad(55.0)
local doorDuration = 3.0
local steeringDuration = 2.0

local boatNode = nil
local boatTransform = nil
local boatPosition = nil
local podNode = nil
local podTransform = nil
local podPosition = nil
local driveDuration = 10.0

local fadeDuration = 6.0
local fadeAlpha = 0.0

local initialPosition = nil
local initialRotation = nil
local targetRotation = nil
local MoveToStartDuration = 2.0

-- These states represents a part of the cutscene different states makes it more 
-- modular to create a cutscene by dividing it to clear parts that are easy to control
local State = {
    Idle = 0,
    MoveToStart = 1,
    LookAround = 2,
    WalkToDriverSeat = 3,
    StartEngine = 4,
    DriveBoat = 5,
    Fadout = 6,
    Credits = 7
}

local function FindNodeByName(node, name)
    if node == nil then
        return nil
    end
    if node:GetName() == name then
        return node
    end

    for _, child in ipairs(node:GetChildren()) do
        local result = FindNodeByName(child, name)
        if result ~= nil then
            return result
        end
    end
    return nil
end


local currentState = State.Idle
local duration = 3.0

local function ChangeState(newState)
    currentState = newState
    timer = 0.0
end

local function SmoothStep(t)
    t = math.max(0.0, math.min(t, 1.0))
    return t * t * (3.0 - 2.0 * t)
end

local function SwitchCamera()
    playerCamera:SetAutoRender(false)

    cinematicCamera:SetPriority(-1)
    cinematicCamera:SetAutoRender(true)

    cinematicCamera:AddEffect("Fade")
    cinematicCamera:SetEffectAmount("Fade", 0.0)
    print("EndingAnimation: Camera switched")
end

-- Called when script starts
function OnStart()

    if not GameFlags.GetGameEnd() then
        return
    end
    endingRoot = self:GetParent()

    playerNode = FindNodeByName(endingRoot, "Player")

    if playerNode ~= nil then
        print("HurraY!")
    end

    local playerLanternNode = FindNodeByName(endingRoot, "Lantern")
    playerLanternNode:SetActiveSelf(false)

    local playerCameraNode = FindNodeByName(endingRoot, "Camera")
    local cinematicCameraNode = FindNodeByName(endingRoot, "CinematicCamera")

    if cinematicCameraNode == nil then
        print("EndingAnimation: Missing cameras")
    end

    playerCamera = playerCameraNode:GetCameraComponent()
    cinematicCamera = cinematicCameraNode:GetCameraComponent()
    cinematicCameraTransform = cinematicCameraNode:GetTransform()

    local pointA = FindNodeByName(endingRoot, "WaypointA")
    local pointB = FindNodeByName(endingRoot, "WaypointB")

    if playerNode == nil then
        print("EndingAnimation: Missing nodes!")
        return
    end

    playerTransform = playerNode:GetTransform()

    if playerTransform == nil then
        print("EndingAnimation: Could not find player transform")
    end

    wayPointA = pointA:GetTransform():GetPosition(TransformSpace.World)
    wayPointB =pointB:GetTransform():GetPosition(TransformSpace.World)
    
    
    local startNode = FindNodeByName(endingRoot, "WaypointStart")
    
    if startNode == nil then
        print("EndingAnimation: Missing WaypointStart")
        return
    end
    
    local startTransform = startNode:GetTransform()
    
    initialPosition = playerTransform:GetPosition(TransformSpace.World)
    initialRotation = playerTransform:GetRotation(TransformSpace.World)

    startPosition = startTransform:GetPosition(TransformSpace.World)
    targetRotation = startTransform:GetRotation(TransformSpace.World)

    boatNode = FindNodeByName(endingRoot, "Boat")
    podNode = FindNodeByName(endingRoot, "Pod")

    boatTransform = boatNode:GetTransform()
    podTransform = podNode:GetTransform()

    boatPosition = boatTransform:GetPosition(TransformSpace.World)
    podPosition = podTransform:GetPosition(TransformSpace.World)
    boatFinish = GLM.V3Add(boatPosition, Vec3.new(0.0, 0.0, -15.0))
    podFinish = GLM.V3Add(podPosition, Vec3.new(0.0, 0.0, -15.0))
    
    ChangeState(State.MoveToStart)

    print("EndingAnimation: All nodes found")
end
 
-- Called every frame
function OnUpdate(dt)
    if currentState == State.Idle then
        return
    end
    timer = timer + dt
    
    if currentState == State.MoveToStart then
        local t = SmoothStep(timer / MoveToStartDuration)

        local position = GLM.V3Lerp(initialPosition, startPosition, t)
        playerTransform:SetPosition(position, TransformSpace.World)

        playerTransform:SetRotation(initialRotation, TransformSpace.World)
        playerTransform:SlerpRotation(targetRotation, t, TransformSpace.World)

        if timer >= MoveToStartDuration then
            startRotation = playerTransform:GetEuler()
            ChangeState(State.LookAround)
        end
    
    elseif currentState == State.LookAround then
    -- do camera thingies   
        if startRotation == nil then
            startRotation = playerTransform:GetEuler()
        end
        local t = SmoothStep(timer / lookDuration)
        
        local phase = t * 2.0 * math.pi
        local yaw = math.sin(phase) * lookAmplitude
        
        playerTransform:SetEuler(Vec3.new(startRotation.x, startRotation.y + yaw, startRotation.z))
        if timer >= lookDuration then
            ChangeState(State.WalkToDriverSeat)
        end
    
    elseif currentState == State.WalkToDriverSeat then
        local position = nil

        if timer < doorDuration then
            local t = SmoothStep(timer / doorDuration)
            position = GLM.V3Lerp(startPosition, wayPointA, t)
            
        else
            local t = SmoothStep((timer - doorDuration) / steeringDuration) 
            position = GLM.V3Lerp(wayPointA, wayPointB, t)

        end
        playerTransform:SetPosition(position, TransformSpace.World)
            
        if timer >= doorDuration + steeringDuration then
            ChangeState(State.StartEngine)
        end
    
    elseif currentState == State.StartEngine then
        -- play motor sound
        if timer >= 1 then
            SwitchCamera()
            ChangeState(State.DriveBoat)
        end
    
    elseif currentState == State.DriveBoat then
        local t = SmoothStep(timer / driveDuration)
        local boatPos =  GLM.V3Lerp(boatPosition, boatFinish, t)
        local podPos = GLM.V3Lerp(podPosition, podFinish, t)
        boatTransform:SetPosition(boatPos, TransformSpace.World)
        podTransform:SetPosition(podPos, TransformSpace.World)

        local fadeStart = driveDuration - fadeDuration
        fadeAlpha = SmoothStep((timer - fadeStart) / fadeDuration)

        cinematicCamera:SetEffectAmount("Fade", fadeAlpha)

        if timer >= 10 then
            ChangeState(State.Credits)
        end

    elseif currentState == State.Credits then

        SceneManagerInstance:LoadFromFile("EndCredits")
        SceneManagerInstance:ActivateScene("EndCredits")
        SceneManagerInstance:DeactivateScene("BoatScene")
        ChangeState(State.Idle)
    end
end

-- Called to render variables in the script
function RenderUI()

end
