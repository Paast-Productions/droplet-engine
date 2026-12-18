local InteractableSystem = require("InteractableSystem")
local MeshToggleSystem = require("MeshToggleSystem")
local GameFlags = require("GameFlags")
local UpgradeRecipes = require("UpgradeRecipes")
local ExplosiveButtonSystem = require("ExplosiveButtonSystem")

local bomb
local bombDetonated = false
local explosionActive = false
local explosionTimer = 0.0
local explosionIgnition = 0.5
local explosionDuration = 1.5
local explostionStrength = 15.0
local explosionFrequency = 3.0  

local previousPitch = 0.0
local previousYaw = 0.0

local playerNode = nil
local player = nil
local timer = 0.0

local function StartExplosion()
    self:GetAudioBehaviour("Music"):StopTracks(0.0)

    explosionActive = true
    bombDetonated = true
    explosionTimer = 0.0

    previousPitch = 0.0
    previousYaw = 0.0

    ExplosiveButtonSystem.SetCanExplode(false)
end

-- Called when script starts
function OnStart()
    InteractableSystem.RegisterInteractable(self)
    if InteractableSystem == nil then
        print("interactableSystem non available")
    end
end

-- Called every frame
function OnUpdate(dt)
    timer = timer - dt
    if timer > 0  and explosionActive == false then
        if (ExplosiveButtonSystem.GetCanExplode() and Input:KeyPressed(Key.E)) then
            print("Bomb placed!")

            local Children = self:GetChildren()
            for index, value in ipairs(Children) do
                print(value:GetName()) 
                if (value:GetName() == "bomb") then
                    print("it do something?")
                    value:SetActiveSelf(true)
                end
            end
            -- Play schhhhh sound
            StartExplosion()
        end
    else
        ExplosiveButtonSystem.SetCanExplode(false)
    end

    if not explosionActive then
        return
    end

    explosionTimer = explosionTimer + dt

    if explosionTimer < explosionIgnition then
        return
    end

    local elapsed = explosionTimer - explosionIgnition
    local t = math.min(elapsed / explosionDuration, 1.0)

    local decay = math.exp(-3.0 * t ) * (1.0 - t)^2
    local phase = elapsed * explosionFrequency * 2.0 * math.pi

    local pitch = math.sin(phase) * explostionStrength * decay
    local yaw = math.sin(phase * 0.5) * explostionStrength * decay * 0.5

    local deltaPitch = pitch - previousPitch
    local deltaYaw = yaw - previousYaw
    local transform = playerNode:GetTransform()

    transform:RotateEuler(Vec3.new(deltaPitch, deltaYaw, 0.0))

    previousPitch = pitch
    previousYaw = yaw


    if explosionTimer >= explosionDuration + explosionIgnition then
        -- play kaboom 
        local camera = playerNode:GetCameraComponent()
        camera:AddEffect("Noise")
        GameFlags.SetEndingTriggered(true)
        explosionActive = false
    end
end

function OnTrigger(dt, node)
    player = node:GetPlayerComponent()
    playerNode = node
    if player == nil then
        return
    end

    local pb = player:GetPlayerBehaviour()

    if pb == nil then
        print("pb nil?")
        return
    end

    local registry = pb:GetItemRegistry()

    if registry  == nil then
        print("Item registry is unavailable")
        tracy.ZoneEnd()
        return
    end

    local canBomb = UpgradeRecipes.IsUpgradeCrafted("BombUpgrade")
   if not explosionActive and not bombDetonated then
        ExplosiveButtonSystem.SetCanExplode(canBomb)
        timer = 0.5
    end
end


-- Called to render variables in the script
function RenderUI()

end
