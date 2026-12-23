--
-- Member Variables
--
local WORLD_UP = Vec3.new(0.0, 1.0, 0.0)

local trans = nil
local velocity = nil          -- base (player-controlled) velocity
local boostVelocity = nil     -- pulse velocity, decays on its own curve
local physicsComponent = nil

-- Keys (change these in ONE place if your engine names them differently)
local keyForward = Key.W
local keyBack    = Key.S
local keyLeft    = Key.A
local keyRight   = Key.D
local keyUp      = Key.Space   -- was Key.SPACE in one place, Key.Space in another
local keyDown    = Key.LCTRL   -- was Key.CTRL in one place, Key.LCTRL in another

-- Movement settings
local maxSpeed = 8.0
local acceleration = 8.0     -- speeding up along the input direction
local deceleration = 6.0     -- no input: slowing to a stop
local braking = 6.0          -- input opposes current motion: turning around

local moveSpeed = 0.0

-- Engine Audio
local engineSound = nil
local enginePitchMin = 0.90     -- Pitch when starting from a stop / idling
local enginePitchMax = 1.20     -- Pitch at full throttle
local engineRampUpTime = 0.6    -- Seconds to pitch from idle to full
local engineRampDownTime = 0.3  -- Seconds to spin back down
local engineThrottle = 0.0      -- Smoothed 0.0 -> 1.0 value

-- Pulse jet settings
local pulseKey = Key.SHIFT
local minPulseCooldown = 1.0         -- cooldown after a tap
local maxPulseCooldown = 3.0         -- cooldown after a full charge
local currentPulseCooldown = 0.0
local pulseCooldownTotal = 1.0       -- for UI

local pulseCharging = false
local pulseChargeFailed = false
local pulseChargeTime = 0.0
local maxPulseChargeTime = 1.0
local pulseChargeMovementMultiplier = 0.2
local pulseChargeSoundPitchMin = 0.8
local pulseChargeSoundPitchMax = 1.2
local disableChargeSoundTimer = 0.0

local minPulseImpulse = 20.0         -- tap
local maxPulseImpulse = 80.0         -- full charge
local boostDrag = 3.5                -- higher = shorter glide
local pulseRedirect = 0.4            -- how much old velocity survives a pulse (0..1)

local pulseDirection = WORLD_UP
local hasLatchedDirection = false
local uncontrolledVelocityDecayMultiplier = 3.0
local uncontrolledBoostDecayMultiplier = 2.0

-- Camera FOV effects
local cameraComponent = nil
local camera = nil
local defaultFov = 90.0
local fovInitialised = false

local pulseChargeFov = 12.0          -- FOV offset at full charge (negative = pull in, positive = widen)
local chargeFovSmoothing = 10.0      -- how quickly the charge offset follows its target
local minFovKick = 6.0               -- FOV punch on a tap release
local maxFovKick = 16.0              -- FOV punch on a full-charge release
local fovKickDecay = 8.0             -- higher = shorter punch

local chargeFovOffset = 0.0
local fovKick = 0.0

-- Pulse sound
local pulseJetSound = nil
local pulseChargeSound = nil
local pulseFailSound = nil

-- Camera settings
local mouseSensitivity = 0.0012   -- radians per pixel
local maxPitch = math.rad(80.0)      -- pitch limit up/down
local invertY = false

local chargeSensMultiplier = 0.5     -- mouse sensitivity while charging
local sensBlendSpeed = 12.0          -- how quickly sensitivity eases in/out
local sensMultiplier = 1.0

local mouseSmoothFactor = 11
local mouseSmoothTime = 0.8         -- seconds, 0 = raw input
local softMaxMouseDelta = 100.0
local hardMaxMouseDelta = 150.0
local mouseDeltaSmoothingFalloff = 50
local smoothDX = 0.0
local smoothDY = 0.0

local pulseChargeTime = 0

local MovementModifiers = require("MovementModifiers")
local GameMath = require("Include/GameMath")
--
-- Member Functions
--
local function HasDroneControl()
    return MovementModifiers.GetHasControl() and not MovementModifiers.GetDroneLock()
end

function Clamp(value, minValue, maxValue)
    return math.max(minValue, math.min(maxValue, value))
end

function Lerp(a, b, t)
    return a + (b - a) * t
end

function SmoothStep(t)
    t = Clamp(t, 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)
end

-- Move a vector toward a target by at most maxDelta (vector version of MoveTowards)
function MoveTowardsV3(current, target, maxDelta)
    local delta = GLM.V3Sub(target, current)
    local dist = GLM.V3Length(delta)

    if dist <= maxDelta or dist < 0.00001 then
        return target
    end

    return GLM.V3Add(current, GLM.V3MulF(delta, maxDelta / dist))
end

-- Fetches the camera once and remembers the base FOV
function EnsureCamera()
    if camera ~= nil then
        return true
    end

    cameraComponent = self:GetCameraComponent()
    if cameraComponent == nil then
        return false
    end

    camera = cameraComponent:GetCamera()
    if camera == nil then
        return false
    end

    if not fovInitialised then
        defaultFov = camera:GetFOV()
        fovInitialised = true
    end
    return true
end

-- Raw (un-normalised) movement input in world space. Shared by movement and pulse aiming.
function GetInputDirection()
    local direction = Vec3.new(0.0, 0.0, 0.0)

    if Input:KeyHeld(keyForward) then
        direction = GLM.V3Add(direction, trans:GetForward(TransformSpace.World))
    end
    if Input:KeyHeld(keyBack) then
        direction = GLM.V3Sub(direction, trans:GetForward(TransformSpace.World))
    end
    if Input:KeyHeld(keyLeft) then
        direction = GLM.V3Add(direction, trans:GetRight(TransformSpace.World))
    end
    if Input:KeyHeld(keyRight) then
        direction = GLM.V3Sub(direction, trans:GetRight(TransformSpace.World))
    end

    -- Vertical movement in world space (independent of drone rotation)
    if Input:KeyHeld(keyUp) then
        direction = GLM.V3Add(direction, WORLD_UP)
    end
    if Input:KeyHeld(keyDown) then
        direction = GLM.V3Sub(direction, WORLD_UP)
    end

    if not HasDroneControl() then
        direction = Vec3.new(0.0, 0.0, 0.0)
    end

    return direction
end

function GetMouseDelta()
    local dx = Input:GetDeltaMouseX()
    local dy = Input:GetDeltaMouseY()

    if not HasDroneControl() then
        dx, dy = 0.0, 0.0
    end

    return dx, dy
end

function ApplyMouseLook(dt)
    if not EnsureCamera() then
        print("No CameraComponent found in DroneControl.lua")
        return
    end

    -- Ease the sensitivity toward the charge/non-charge target.
    local targetSens = 1.0
    if pulseCharging then
        targetSens = chargeSensMultiplier
    end
    sensMultiplier = sensMultiplier + (targetSens - sensMultiplier) * (1.0 - math.exp(-sensBlendSpeed * dt))

    local dx, dy = GetMouseDelta()

    --dx = GameMath.softClamp(dx, -hardMaxMouseDelta, -softMaxMouseDelta, softMaxMouseDelta, hardMaxMouseDelta, mouseDeltaSmoothingFalloff)
    --dy = GameMath.softClamp(dy, -hardMaxMouseDelta, -softMaxMouseDelta, softMaxMouseDelta, hardMaxMouseDelta, mouseDeltaSmoothingFalloff)

    -- Frame-rate independent one-pole filter. Total rotation is preserved,
    -- it's just spread over a few frames.
    smoothDX = GameMath.expDecay(smoothDX, dx, mouseSmoothFactor, dt)
    smoothDY = GameMath.expDecay(smoothDY, dy, mouseSmoothFactor, dt)

    -- Keep running until the tail has decayed, then stop
    if math.abs(smoothDX) < 0.001 and math.abs(smoothDY) < 0.001 then
        smoothDX, smoothDY = 0.0, 0.0
        return
    end

    local sens = mouseSensitivity * sensMultiplier
    local yawDelta = -smoothDX * sens
    local pitchDelta = -smoothDY * sens
    if invertY then pitchDelta = -pitchDelta end

    local forward = trans:GetForward()
    local currentPitch = math.atan(
        forward.y,
        math.sqrt(forward.x * forward.x + forward.z * forward.z)
    )
    local newPitch = Clamp(currentPitch + pitchDelta, -maxPitch, maxPitch)
    pitchDelta = newPitch - currentPitch

    trans:Rotate(GLM.AngleAxis(trans:GetRight(), -pitchDelta))
    trans:Rotate(GLM.AngleAxis(Vec3.new(0.0, 1.0, 0.0), yawDelta), TransformSpace.World)
end

-- Fires the pulse. Called on the frame the key is released while charging.
function ReleasePulse()
    if not MovementModifiers.GetAllowPulse() then
        return
    end

    pulseChargeFailed = MovementModifiers.GetPulseClogged()
    local pulseFailSpeedModifier = pulseChargeFailed and 0.05 or 1.0
    local pulseFailRechargeModifier = pulseChargeFailed and 0.3 or 1.0
    local pulseFailFovKickModifier = pulseChargeFailed and 0.25 or 1.0

    local chargeT = SmoothStep(pulseChargeTime / maxPulseChargeTime)

    -- Kill most of the old momentum so the pulse goes where you aimed,
    -- then launch the boost as its own velocity.
    local impulse = Lerp(minPulseImpulse, maxPulseImpulse, chargeT) * pulseFailSpeedModifier
    velocity = GLM.V3MulF(velocity, pulseRedirect)
    boostVelocity = GLM.V3MulF(pulseDirection, impulse)

    -- Bigger charge = longer cooldown
    pulseCooldownTotal = Lerp(minPulseCooldown, maxPulseCooldown, chargeT) * pulseFailRechargeModifier
    currentPulseCooldown = pulseCooldownTotal

    -- FOV punch on release
    fovKick = Lerp(minFovKick, maxFovKick, chargeT) * pulseFailFovKickModifier

    pulseChargeTime = 0
    pulseCharging = false
    pulseChargeTime = 0.0
    hasLatchedDirection = false
    
    if pulseChargeFailed then
        if pulseFailSound ~= nil and not pulseFailSound:IsPlaying() then
            pulseFailSound:Play()
        end
    else
        if pulseJetSound ~= nil and not pulseJetSound:IsPlaying() then
            pulseJetSound:Play()
        end
    end
end

function UpdatePulseJet(dt)
    pulseChargeTime = pulseChargeTime + dt

    -- Cooldown
    if currentPulseCooldown > 0.0 then
        currentPulseCooldown = math.max(0.0, currentPulseCooldown - dt)
    end

    local pulseFailDecayModifier = pulseChargeFailed and 1.5 or 1.0
    local boostDecayMultiplier = HasDroneControl() and 1.0 or uncontrolledBoostDecayMultiplier

    -- Decay the boost on its own curve (frame-rate independent)
    boostVelocity = GLM.V3MulF(
        boostVelocity,
        math.exp(-(boostDrag * pulseFailDecayModifier * boostDecayMultiplier) * dt)
    )
    if GLM.V3Length(boostVelocity) < 0.05 then
        boostVelocity = Vec3.new(0.0, 0.0, 0.0)
    end

    local hasControl = HasDroneControl()

    if pulseCharging and not hasControl then
        pulseCharging = false
        pulseChargeTime = 0.0
        hasLatchedDirection = false
        disableChargeSoundTimer = 0.0
        if pulseChargeSound ~= nil and pulseChargeSound:IsPlaying() then
            pulseChargeSound:Stop()
        end
    end

    if not MovementModifiers.GetAllowPulse() then
        return
    end

    local pulseHeld = Input:KeyHeld(pulseKey) and hasControl

    -- Start charging
    if pulseHeld and not pulseCharging and currentPulseCooldown <= 0.0 then
        pulseCharging = true
        pulseChargeTime = 0.0
        hasLatchedDirection = false
        pulseDirection = trans:GetForward(TransformSpace.World)

        if pulseChargeSound ~= nil and not pulseChargeSound:IsPlaying() then
            pulseChargeSound:Play()
        end
    end

    if pulseCharging then
        pulseChargeTime = math.min(pulseChargeTime + dt, maxPulseChargeTime)

        if pulseChargeSound ~= nil and pulseChargeSound:IsPlaying() then
            pulseChargeSound:SetPitch(Lerp(pulseChargeSoundPitchMin, pulseChargeSoundPitchMax, pulseChargeTime / maxPulseChargeTime))
        end

        -- Latch the most recent non-zero input direction so letting go of a key
        -- a few ms early doesn't change where the pulse goes. With no input at all,
        -- aim along the camera.
        local input = GetInputDirection()
        if GLM.V3Length(input) > 0.001 then
            pulseDirection = GLM.V3Normalize(input)
            hasLatchedDirection = true
        elseif not hasLatchedDirection then
            pulseDirection = trans:GetForward(TransformSpace.World)
        end

        if not pulseHeld then
            disableChargeSoundTimer = 0.1
            ReleasePulse()
        end
    end

    if disableChargeSoundTimer > 0.0 then
        disableChargeSoundTimer = math.max(0.0, disableChargeSoundTimer - dt)
        if disableChargeSoundTimer == 0.0 and pulseChargeSound ~= nil and pulseChargeSound:IsPlaying() then
            pulseChargeSound:Stop()
        end
    end
end

-- FOV is set in one place, every frame, so it can never get stuck.
function UpdateCamera(dt)
    if not EnsureCamera() then
        return
    end

    local targetOffset = 0.0
    if pulseCharging then
        targetOffset = pulseChargeFov * (pulseChargeTime / maxPulseChargeTime)
    end
    chargeFovOffset = chargeFovOffset + (targetOffset - chargeFovOffset) * (1.0 - math.exp(-chargeFovSmoothing * dt))

    local pulseFailKickDecayModifier = pulseChargeFailed and 0.1 or 1.0

    fovKick = fovKick * math.exp(-(fovKickDecay * pulseFailKickDecayModifier) * dt)
    if math.abs(fovKick) < 0.01 then
        fovKick = 0.0
    end

    camera:SetFOV(defaultFov + chargeFovOffset + fovKick)
end

function UpdateMovement(dt)
    UpdatePulseJet(dt)

    if physicsComponent == nil then
        physicsComponent = self:GetPhysicsComponent()
        if physicsComponent == nil then
            print("No PhysicsComponent found in DroneControl.lua")
            return
        end
    end

    local chargeMovementMultiplier = 1.0
    if pulseCharging then
        chargeMovementMultiplier = pulseChargeMovementMultiplier
    end

    local inputDirection = GetInputDirection()

    -- Get movement modifiers.
    local speedModifier = MovementModifiers.GetSpeedMultiplier()
    local handlingModifier = MovementModifiers.GetHandling()

    -- The charge multiplier only affects the TARGET velocity and acceleration,
    -- not the hard speed clamp, so starting a charge eases you down instead of
    -- snapping your speed.
    local effectiveMaxSpeed = maxSpeed * speedModifier
    local effectiveAcceleration = acceleration * speedModifier * chargeMovementMultiplier
    local controlDecayMultiplier = HasDroneControl() and 1.0 or uncontrolledVelocityDecayMultiplier
    local effectiveDeceleration = deceleration * handlingModifier * controlDecayMultiplier
    local effectiveBraking = braking * handlingModifier

    -- Normalize only if the direction is longer than 1
    -- This prevents diagonal movement from increasing speed
    local inputLength = GLM.V3Length(inputDirection)
    if inputLength > 1.0 then
        inputDirection = GLM.V3Normalize(inputDirection)
        inputLength = 1.0
    end

    local targetVelocity = GLM.V3MulF(inputDirection, effectiveMaxSpeed * chargeMovementMultiplier)
    local targetSpeed = GLM.V3Length(targetVelocity)
    local currentSpeed = GLM.V3Length(velocity)

    -- Engine sound pitch & playback
    if engineSound ~= nil then
        -- Desired throttle based on input (also eases down while charging pulse jet)
        local desiredThrottle = 0.0
        if targetSpeed > 0.0 then
            desiredThrottle = math.min(inputLength * chargeMovementMultiplier, 1.0)
        end

        -- Smoothly ramp throttle over engineRampUpTime / engineRampDownTime
        if engineThrottle < desiredThrottle then
            local step = dt / math.max(engineRampUpTime, 0.01)
            engineThrottle = math.min(engineThrottle + step, desiredThrottle)
        else
            local step = dt / math.max(engineRampDownTime, 0.01)
            engineThrottle = math.max(engineThrottle - step, desiredThrottle)
        end

        local pitch = enginePitchMin + (enginePitchMax - enginePitchMin) * engineThrottle
        engineSound:SetPitch(pitch)

        -- Start immediately on input, and wait until spin-down finishes before stopping
        if desiredThrottle > 0.0 and not engineSound:IsPlaying() then
            engineSound:Play()
        elseif desiredThrottle <= 0.0 and engineThrottle <= 0.001 and engineSound:IsPlaying() then
            engineSound:Stop()
        end
    end

    -- Pick the rate depending on the situation.
    local rate = effectiveDeceleration

    if inputLength > 0.0 then
        local dot = velocity.x * inputDirection.x
                  + velocity.y * inputDirection.y
                  + velocity.z * inputDirection.z

        if dot < 0.0 then
            rate = effectiveBraking
        else
            rate = effectiveAcceleration
        end
    end

    -- Charging while faster than the reduced target: ease down at the normal
    -- deceleration rate rather than the (slowed) charge acceleration.
    if pulseCharging and currentSpeed > targetSpeed then
        rate = math.max(rate, effectiveDeceleration)
    end

    velocity = MoveTowardsV3(velocity, targetVelocity, rate * dt)

    -- Hard cap on base movement only. The pulse lives in boostVelocity,
    -- so it never needs special-casing here.
    local speed = GLM.V3Length(velocity)
    if speed > effectiveMaxSpeed then
        velocity = GLM.V3MulF(GLM.V3Normalize(velocity), effectiveMaxSpeed)
    end

    physicsComponent:SetPlayerVelocity(GLM.V3Add(velocity, boostVelocity))
end

function OnDeath()
    velocity = Vec3.new(0.0, 0.0, 0.0)
    boostVelocity = Vec3.new(0.0, 0.0, 0.0)
    currentPulseCooldown = 0.0
    pulseCharging = false

    if pulseChargeSound ~= nil then
        pulseChargeSound:Stop()
    end

    if pulseJetSound ~= nil then
        pulseJetSound:Stop()
    end
    
    if pulseFailSound ~= nil then
        pulseFailSound:Stop()
    end
end

--
-- Auto Functions
--

function OnStart()
    trans = self:GetTransform()
    moveSpeed = 2.5
    mouseSmoothTime = 0.050
    velocity = Vec3.new(0.0, 0.0, 0.0)
    boostVelocity = Vec3.new(0.0, 0.0, 0.0)

    if not EnsureCamera() then
        print("No CameraComponent found in DroneControl.lua")
    end

    physicsComponent = self:GetPhysicsComponent()
    if physicsComponent == nil then
        print("No PhysicsComponent found in DroneControl.lua")
    end

    pulseChargeSound = self:GetAudioPlayer("DronePulseCharge")
    if pulseChargeSound == nil then
        print("Unable to find DronePulseCharge sound (DroneControl.lua)")
    end

    pulseJetSound = self:GetAudioPlayer("pulse-jet")
    if pulseJetSound == nil then
        print("Unable to find pulse-jet sound (DroneControl.lua)")
    end

    pulseFailSound = self:GetAudioPlayer("DronePulseFail")
    if pulseFailSound == nil then
        print("Unable to find DronePulseFail sound (DroneControl.lua)")
    end

    engineSound = self:GetAudioPlayer("DroneEngine")
    if engineSound == nil then
        print("Unable to find DroneEngine sound (DroneControl.lua)")
    end

    MovementModifiers.SetPulseClogged(false)
end

function OnUpdate(dt)
    if trans == nil then
        trans = self:GetTransform()
        if trans == nil then
            print("No trans found in DroneControl.lua")
            return
        end
    end

    if physicsComponent == nil then
        physicsComponent = self:GetPhysicsComponent()
        if physicsComponent == nil then
            print("No PhysicsComponent found in DroneControl.lua")
            return
        end
    end

    if not EnsureCamera() then
        print("No CameraComponent found in DroneControl.lua")
        return
    end

    if HasDroneControl() then
        ApplyMouseLook(dt)
    else
        smoothDX = 0.0
        smoothDY = 0.0
    end
    UpdateMovement(dt)
    UpdateCamera(dt)
end

local function FindPodComponent(node)
    while node ~= nil do
        local podComponent = node:GetPodComponent()
        if podComponent ~= nil then
            return podComponent
        end
        node = node:GetParent()
    end

    return nil
end

local function HandlePulseJetPodCollision(otherNode, info)
    if boostVelocity == nil or GLM.V3Length(boostVelocity) < 0.1 then
        return
    end

    local collidedPod = FindPodComponent(otherNode)
    if collidedPod == nil then
        return
    end

    local podBehaviour = self:GetPodBehaviour()
    if podBehaviour == nil then
        print("No PodBehaviour found in DroneControl.lua")
        return
    end

    local playerPod = podBehaviour:GetPodInScene("PodScene")
    if playerPod == nil then
        print("No player pod found in PodScene")
        return
    end

    local monitorNode = playerPod:GetMonitorNode()
    if monitorNode == nil then
        print("No monitor node found in PodScene")
        return
    end

    local monitorScript = monitorNode:GetScriptComponent("PodMonitor.lua")
    if monitorScript == nil then
        print("No PodMonitor script found in PodScene")
        return
    end

    local impactVelocity = GLM.V3Add(velocity, boostVelocity)
    local impactSpeed = GLM.V3Length(impactVelocity)
    local impactDirection = info.normal

    if impactDirection == nil or GLM.V3Length(impactDirection) < 0.001 then
        print("Impact direction is invalid, using forward direction instead")
        impactDirection = trans:GetForward(TransformSpace.World)
    end

    if impactSpeed > 0.001 then
        impactDirection = GLM.V3MulF(impactVelocity, 1.0 / impactSpeed)
    end

    -- Pass the hit direction in the collided pod's local basis for the PodScene to reuse.
    local podOwner = collidedPod:GetOwner()
    if podOwner == nil then
        print("Collided pod has no owner in DroneControl.lua")
        return
    end
    local podTransform = podOwner:GetTransform()
    impactDirection = GLM.V3Normalize(Vec3.new(
        GLM.V3Dot(impactDirection, podTransform:GetRight(TransformSpace.World)),
        GLM.V3Dot(impactDirection, podTransform:GetUp(TransformSpace.World)) * 0.5,
        GLM.V3Dot(impactDirection, podTransform:GetForward(TransformSpace.World))
    ))
    monitorScript:Call("OnPodRammed", impactSpeed, impactDirection)
end

function OnCollisionEnter(dt, otherNode, info)
    HandlePulseJetPodCollision(otherNode, info)
end

function OnCollisionStay(dt, otherNode, info)
    local normal = info.normal


    -- Diminish velocity along normal
    local velAlongNormal = GLM.V3Dot(velocity, normal)
    if velAlongNormal > 0 then
        local correction = GLM.V3MulF(normal, velAlongNormal)
        velocity = GLM.V3Sub(velocity, correction)
    end

    local boostVelAlongNormal = GLM.V3Dot(boostVelocity, normal)
    if boostVelAlongNormal > 0 then
        local correction = GLM.V3MulF(normal, boostVelAlongNormal * 0.1)
        boostVelocity = GLM.V3Sub(boostVelocity, correction)
    end
end

function RenderUI()  
    ImGui.Spacing()
    _, mouseSmoothTime = ImGui.DragFloat("Mouse Smoothing (s)", mouseSmoothTime, 0.005, 0.0, 0.3)
    _, acceleration = ImGui.SliderFloat("Acceleration", acceleration, 0.5, 20.0)
    _, maxSpeed = ImGui.SliderFloat("Maximum Speed", maxSpeed, 1.0, 30.0)
    _, deceleration = ImGui.SliderFloat("Deceleration", deceleration, 0.5, 40.0)
    _, braking = ImGui.SliderFloat("Braking", braking, 0.5, 40.0)

    ImGui.Separator()
    ImGui.Text("Pulse Jet")

    _, minPulseImpulse = ImGui.SliderFloat("Min Impulse", minPulseImpulse, 1.0, 60.0)
    _, maxPulseImpulse = ImGui.SliderFloat("Max Impulse", maxPulseImpulse, 1.0, 80.0)
    _, boostDrag = ImGui.SliderFloat("Boost Drag", boostDrag, 0.5, 10.0)
    _, pulseRedirect = ImGui.SliderFloat("Redirect (keep old vel)", pulseRedirect, 0.0, 1.0)
    _, minPulseCooldown = ImGui.SliderFloat("Min Cooldown", minPulseCooldown, 0.0, 5.0)
    _, maxPulseCooldown = ImGui.SliderFloat("Max Cooldown", maxPulseCooldown, 0.0, 8.0)
    _, chargeSensMultiplier = ImGui.SliderFloat("Charge Sensitivity", chargeSensMultiplier, 0.1, 1.0)
    _, pulseChargeFov = ImGui.SliderFloat("Charge FOV Offset", pulseChargeFov, -20.0, 20.0)
    _, maxFovKick = ImGui.SliderFloat("Max FOV Kick", maxFovKick, 0.0, 30.0)
    _, fovKickDecay = ImGui.SliderFloat("FOV Kick Decay", fovKickDecay, 1.0, 20.0)
    _, maxVelocityDifference = ImGui.SliderFloat("Max Velocity Difference", maxVelocityDifference, 0.01, 5.0)

    local chargePercent = pulseChargeTime / maxPulseChargeTime

    ImGui.Text("Charging: " .. tostring(pulseCharging))
    ImGui.Text("Charge Failed: " .. tostring(pulseChargeFailed))
    ImGui.Text("Pulse Jet Clogged: " .. tostring(MovementModifiers.GetPulseClogged()))
    ImGui.Text("Charge: " .. string.format("%.0f%%", chargePercent * 100.0))
    ImGui.Text("Boost Speed: " .. string.format("%.2f", GLM.V3Length(boostVelocity)))
    ImGui.Text("Cooldown: " .. string.format("%.2f / %.2f s", currentPulseCooldown, pulseCooldownTotal))
    ImGui.Text("Current Move Speed: " .. moveSpeed)
    ImGui.Text("Current Velocity: " .. string.format("%.2f", GLM.V3Length(velocity)))
    ImGui.Text("Boost Velocity: " .. string.format("%.2f", GLM.V3Length(boostVelocity)))
end