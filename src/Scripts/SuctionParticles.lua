SuctionParticles = SuctionParticles or {}

local particleEmitter = nil
local suction = false

local emitCount = 0

local spawnPosition = nil
local spawnOffset = 0.0
local followSpeed = 5.0

local targetPoint = nil
local emitterNode = nil
--local playerNode = nil

function SuctionParticles.Initialize(node, child, range)
    
    particleEmitter = child:GetParticleEmitterComponent()

    if not particleEmitter then
        print("SuctionPartcles: ParticleEmitterComponent not found")
        return
    end

    emitterNode = child
    local playerNode = node
    spawnOffset = range

    local trans = playerNode:GetTransform()
    local currentPosition = trans:GetPosition(TransformSpace.World)
    local forward = playerNode:GetTransform():GetForward(TransformSpace.World)

    print("range", spawnOffset)
    print("forawd", forward.x, forward.y, forward.z)
    spawnPosition = Vec3.new(
        currentPosition.x + forward.x * spawnOffset,
        currentPosition.y + forward.y * spawnOffset,
        currentPosition.z + forward.z * spawnOffset
    )

    targetPoint = Vec3.new(1 , -1, (spawnOffset-2))

    particleEmitter:SetTargetPoint(targetPoint)
    particleEmitter:SetLifetimeRange(0.1, spawnOffset/10 - 0.4)
    emitterNode:GetTransform():SetPosition(spawnPosition, TransformSpace.World)


    particleEmitter:Stop(true)
    suction = false
end

function SuctionParticles.Update(dt, playerNode)

    if not particleEmitter or not playerNode then
        return
    end

    local playerTransform = playerNode:GetTransform()
    local playerPosition = playerTransform:GetPosition(TransformSpace.World)
    local forward = playerTransform:GetForward(TransformSpace.World)

    local desiredPosition = Vec3.new(
        playerPosition.x + forward.x * spawnOffset,
        playerPosition.y + forward.y * spawnOffset,
        playerPosition.z + forward.z * spawnOffset
    )

    local t = 1.0 - math.exp(-followSpeed * dt)

    spawnPosition = Vec3.new(
        spawnPosition.x + (desiredPosition.x - spawnPosition.x) * t,
        spawnPosition.y + (desiredPosition.y - spawnPosition.y) * t,
        spawnPosition.z + (desiredPosition.z - spawnPosition.z) * t
    )

    emitterNode:GetTransform():SetPosition(spawnPosition,TransformSpace.World)
    particleEmitter:SetTargetWorldMatrix(playerTransform:GetMatrix(TransformSpace.World))
end

function SuctionParticles.StartSuction()
    if suction == true then
        return
    end

    if not particleEmitter then
        print("SuctionPartcles: ParticleEmitterComponent not found")
        return
    end

    particleEmitter:Play()
    particleEmitter:Emit(emitCount)
    suction = true;
end
 
function SuctionParticles.StopSuction()
    if not particleEmitter then
        print("SuctionPartcles: ParticleEmitterComponent not found")
        return
    end

    particleEmitter:Stop(false)
    suction = false;
end

function SuctionParticles.GetTargetPoint(node)
    local playerTransform = node:GetTransform()

    local playerPosition = playerTransform:GetPosition(TransformSpace.World)
    local forward = playerTransform:GetForward(TransformSpace.World)

    local targetDistance = spawnOffset - 2.0

    local worldTarget = Vec3.new(
        playerPosition.x + forward.x * targetDistance,
        playerPosition.y + forward.y * targetDistance,
        playerPosition.z + forward.z * targetDistance
    )

    return worldTarget
end

return SuctionParticles