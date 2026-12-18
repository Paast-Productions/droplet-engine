local GameFlags = require("GameFlags")
-- RootNode that hold important nodes
local endingRoot = nil
local playerNode = nil
local playerTransform = nil

-- Cameras and waypoints for the cutscene
local playerCamera = nil
local cinematicCamera = nil
local cinematicCameraTransform = nil
local wayPointA = nil
local wayPointB = nil

-- Start values that the player lerps to, for correct cutscene
local startPosition = nil
local startRotation = nil
local timer = 0.0

-- The values of where the player is when starting the cutscene
local initialPosition = nil
local initialRotation = nil
local targetRotation = nil
local MoveToStartDuration = 4.0

-- Values for how we look around the boat before entering the driveseat
local lookDuration = 8.0
local lookAmplitude = math.rad(55.0)
local doorDuration = 3.0
local steeringDuration = 2.0

-- Values that enables in how we move the boat
local boatNode = nil
local boatTransform = nil
local boatPosition = nil
local podNode = nil
local podTransform = nil
local podPosition = nil
local driveDuration = 10.0

-- Fade variables
local fadeDuration = 6.0
local fadeAlpha = 0.0

local rotationLeft = nil
local turnDuration = 0.8

-- Set the first state to Idle to ensure that OnUpdate don't run when
-- initialization has gone wrong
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

local currentState = State.Idle

-- Music
local playingEndTheme = false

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

    if playerNode == nil then
        return
    end

    local playerLanternNode = FindNodeByName(endingRoot, "Lantern")
    if playerLanternNode == nil then
        return
    end
    playerLanternNode:SetActiveSelf(false)

    local playerCameraNode = FindNodeByName(endingRoot, "Camera")
    local cinematicCameraNode = FindNodeByName(endingRoot, "CinematicCamera")

    if playerCameraNode == nil or cinematicCameraNode == nil then
        print("EndingAnimation: Missing cameras")
    end

    playerCamera = playerCameraNode:GetCameraComponent()
    cinematicCamera = cinematicCameraNode:GetCameraComponent()
    cinematicCameraTransform = cinematicCameraNode:GetTransform()

    if playerCamera == nil or cinematicCamera == nil or cinematicCameraTransform == nil then
        return
    end

    local pointA = FindNodeByName(endingRoot, "WaypointA")
    local pointB = FindNodeByName(endingRoot, "WaypointB")

    playerTransform = playerNode:GetTransform()
    if playerTransform == nil then
        print("EndingAnimation: Could not find player transform")
    end

    wayPointA = pointA:GetTransform():GetPosition(TransformSpace.World)
    wayPointB = pointB:GetTransform():GetPosition(TransformSpace.World)
    rotationLeft = pointA:GetTransform():GetRotation(TransformSpace.World)

    if wayPointA == nil or wayPointB == nil or rotationLeft == nil then
        return
    end
    
    local startNode = FindNodeByName(endingRoot, "WaypointStart")
    if startNode == nil then
        print("EndingAnimation: Missing WaypointStart")
        return
    end
    
    local startTransform = startNode:GetTransform()
    if startTransform == nil then
        return
    end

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
    
end
 
-- Called every frame
function OnUpdate(dt)
    if currentState == State.Idle then
        return
    end
    timer = timer + dt

    if playingEndTheme == false then
        local endTheme = self:GetAudioBehaviour("Music")
        if endTheme ~= nil then
            endTheme:PlayTrack("End Theme", 0.5)
        end
        playingEndTheme = true
    end
    
    -- Move player to start point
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
        if startRotation == nil then
            startRotation = playerTransform:GetEuler()
        end
        local t = SmoothStep(timer / lookDuration)
        
        local phase = t * 2.0 * math.pi
        local yaw = math.sin(phase) * lookAmplitude
        local pitch = math.sin(phase) * (lookAmplitude / 3)
        
        playerTransform:SetEuler(Vec3.new(startRotation.x, startRotation.y + yaw, startRotation.z + pitch))
        if timer >= lookDuration then
            ChangeState(State.WalkToDriverSeat)
        end
        
    -- Walk to the steeringwheel
    elseif currentState == State.WalkToDriverSeat then
        local position = nil
        local turnEnd = doorDuration + turnDuration
        local totalDuration = turnEnd + steeringDuration
        -- Walk to the door
        if timer < doorDuration then
            local t = SmoothStep(timer / doorDuration)
            position = GLM.V3Lerp(startPosition, wayPointA, t)
        -- rotate camera to the left 
        elseif timer < turnEnd then
            
            local t = SmoothStep((timer - doorDuration)/ turnDuration)
            
            position = wayPointA

            playerTransform:SetRotation(targetRotation, TransformSpace.World)
            playerTransform:SlerpRotation(rotationLeft, t, TransformSpace.World)
        -- Walk to the steeringwheel
        elseif timer < totalDuration then
            local t = SmoothStep((timer - turnEnd) / steeringDuration) 
            position = GLM.V3Lerp(wayPointA, wayPointB, t)
            playerTransform:SetRotation(rotationLeft, TransformSpace.World)
        -- Rotate back and look forward
        else
            local t = SmoothStep((timer - totalDuration)/ turnDuration)
            
            position = wayPointB

            playerTransform:SetRotation(rotationLeft, TransformSpace.World)
            playerTransform:SlerpRotation(targetRotation, t, TransformSpace.World)
        end
        playerTransform:SetPosition(position, TransformSpace.World)
            
        if timer >= (totalDuration + turnDuration) then
            ChangeState(State.StartEngine)
        end
    -- Start engine
    elseif currentState == State.StartEngine then
        -- play motor sound
        if timer >= 1 then
            SwitchCamera()
            ChangeState(State.DriveBoat)
        end
    -- Change camera and move the boat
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
            GameFlags.SetGameEnd(false)
        end
    -- Play the EndCredits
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
