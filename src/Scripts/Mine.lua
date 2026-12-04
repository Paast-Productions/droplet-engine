local damage = 9999.0
local exploded = false

-- Shared effect window (seconds).
local effectDuration = 1
local effectTimer = 0.0

-- Launch
local launchSpeed = 40.0     -- how hard the drone is thrown
local launchUpBias = 0.5     -- extra upward component (0 = straight away from the mine)
local launchDrag = 3.5       -- higher = shorter glide
local launchVelocity = nil
local physicsComponent = nil

-- Push the drone back before turning
local pushbackDistance = 5   -- world units, directly away from the mine

local minIncomingSpeed = 1.0   -- below this, fall back to the mine-to-drone direction

-- FOV punch
local fovKick = 25.0
local camera = nil
local baseFov = 90.0

-- Camera shake
local shakeMagnitude = math.rad(6.0)
local shakeTrans = nil
local appliedPitch = 0.0
local appliedYaw = 0.0

local mineMesh = nil
local audioEmitter = nil

local hitNode = nil
local staticEnabled = false

local function UndoShake()
    if shakeTrans == nil then
        return
    end

    if appliedPitch ~= 0.0 or appliedYaw ~= 0.0 then
        shakeTrans:Rotate(GLM.AngleAxis(Vec3.new(0.0, 1.0, 0.0), -appliedYaw), TransformSpace.World)
        shakeTrans:Rotate(GLM.AngleAxis(shakeTrans:GetRight(), -appliedPitch))
        appliedPitch = 0.0
        appliedYaw = 0.0
    end
end

local function ApplyShake(strength)
    appliedPitch = (math.random() * 2.0 - 1.0) * strength
    appliedYaw = (math.random() * 2.0 - 1.0) * strength

    shakeTrans:Rotate(GLM.AngleAxis(shakeTrans:GetRight(), appliedPitch))
    shakeTrans:Rotate(GLM.AngleAxis(Vec3.new(0.0, 1.0, 0.0), appliedYaw), TransformSpace.World)
end

local function EnableStatic()
    if camera ~= nil then
        print("adads")
        if hitNode ~= nil then
            local cameraComponent = hitNode:GetCameraComponent()

            if cameraComponent ~= nil then
                camera = cameraComponent:GetCamera()
                print("1")
                if camera ~= nil then
                    print("2")
                    local Children = hitNode:GetChildren()
                    for index, value in ipairs(Children) do
                        print(value:GetName())
                        if(value:GetName() == "NoiseCamera") then
                            --camera:SetActiveSelf(false)
                            value:SetActiveSelf(true)
                        end
                    end
                end
            end
        end
    end
end

local function OnEffectFinished()
    UndoShake()

    camera = nil
    shakeTrans = nil
    launchVelocity = nil
end

function OnStart()
    exploded = false
    effectTimer = 0.0
    appliedPitch = 0.0
    appliedYaw = 0.0
    launchVelocity = nil
    staticEnabled = false

    audioEmitter = self:GetAudioEmitter("large-underwater-explosion2")

    if audioEmitter == nil then
        print("Unable to find emitter (Fwomp)")
    end
end

function OnUpdate(dt)
    -- Find child nodes.
    if mineMesh == nil then
        local parent = self:GetParent()

        if parent ~= nil then
            for _, child in ipairs(parent:GetChildren()) do
                if child:GetName() == "MineMesh" then
                    mineMesh = child
                end
            end
        end
    end

    -- Explosion effect window.
    if effectTimer > 0.0 then
        UndoShake()

        effectTimer = effectTimer - dt
        if staticEnabled == false then
            EnableStatic()
            staticEnabled = true
        end
        if effectTimer <= 0.0 then
            OnEffectFinished()
        else
            local t = effectTimer / effectDuration

            if camera ~= nil then
                camera:SetFOV(baseFov + fovKick * t)
            end

            if shakeTrans ~= nil then
                ApplyShake(shakeMagnitude * t)
            end

            -- Launch: drive the velocity ourselves, since the movement script is off.
            if launchVelocity ~= nil and physicsComponent ~= nil then
                launchVelocity = GLM.V3MulF(launchVelocity, math.exp(-launchDrag * dt))
                physicsComponent:SetVelocity(launchVelocity)

                local v = physicsComponent:GetVelocity()
            end
        end
    end
end

function OnTrigger(dt, node)
    if exploded or node == nil then
        return
    end

    hitNode = node
    local health = node:GetHealthComponent()
    local player = node:GetPlayerComponent()

    if health == nil or player == nil then
        return
    end

    exploded = true

    -- Kill first. This only disables the movement scripts.
    health:TakeDamage(damage)

        local droneTrans = node:GetTransform()
    physicsComponent = node:GetPhysicsComponent()

    -- Read the incoming velocity BEFORE the kill, in case death touches physics.
    local incoming = Vec3.new(0.0, 0.0, 0.0)

    if physicsComponent ~= nil then
        incoming = physicsComponent:GetVelocity()
    end

    -- Kill first. This only disables the movement scripts.
    health:TakeDamage(damage)

    -- Direction from the mine to the drone (fallback).
    local minePos = self:GetTransform():GetPosition(TransformSpace.World)
    local dronePos = droneTrans:GetPosition(TransformSpace.World)
    local away = GLM.V3Sub(dronePos, minePos)

    -- "Back" = the way we came from, i.e. opposite to our travel direction.
    local back = away

    if GLM.V3Length(incoming) > minIncomingSpeed then
        back = GLM.V3MulF(incoming, -1.0)
    end

    if GLM.V3Length(back) < 0.001 then
        back = Vec3.new(0.0, 0.0, 1.0)   -- no information at all: pick any direction
    end

    back = GLM.V3Normalize(back)

    -- Launch back along the way we came (with upward bias).
    local dir = GLM.V3Add(back, Vec3.new(0.0, launchUpBias, 0.0))
    launchVelocity = GLM.V3MulF(GLM.V3Normalize(dir), launchSpeed)

    if physicsComponent ~= nil then
        physicsComponent:SetVelocity(launchVelocity)
    end

    -- Move the drone back along the same direction.
    droneTrans:SetPosition(
        GLM.V3Add(dronePos, GLM.V3MulF(back, pushbackDistance)),
        TransformSpace.World
    )

    -- Camera effects.
    local cameraComponent = node:GetCameraComponent()

    if cameraComponent ~= nil then
        camera = cameraComponent:GetCamera()

        if camera ~= nil then
            baseFov = camera:GetFOV()
        end
    end

    shakeTrans = droneTrans
    effectTimer = effectDuration

    if mineMesh ~= nil then
        mineMesh:SetActiveSelf(false)
    end

    if audioEmitter ~= nil then
        audioEmitter:Play()
    end
end