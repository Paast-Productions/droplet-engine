local InteractableSystem = require("InteractableSystem")
local MeshToggleSystem = require("MeshToggleSystem")
local GameFlags = require("GameFlags")

local engineRepairSound = nil;
local engineRepairFailedSound = nil;

local function ApplyRepairedVisuals(engineMesh)
    if engineMesh ~= nil then
        MeshToggleSystem.SetActive(engineMesh, true)
    end
    local Children = self:GetChildren()
    for index, value in ipairs(Children) do
        print(value:GetName())
        if(value:GetName() == "BlackParticleSystem") then
            value:SetActiveSelf(false)
        end
        if(value:GetName() == "WhiteParticleSystem") then
            value:SetActiveSelf(true)
        end
    end
end

local function PlayFailedSound()
    if engineRepairFailedSound ~= nil then
        engineRepairFailedSound:Play()
    end
end

function OnStart()
    InteractableSystem.RegisterInteractable(self)

    engineRepairSound = self:GetAudioEmitter("Repair Engine")
    if engineRepairSound == nil then  
        print("Unable to find repair sound emitter")
        return
    end

    engineRepairFailedSound = self:GetAudioEmitter("Repair Engine Failed")
    if engineRepairSound == nil then  
        print("Unable to find repair failed sound emitter")
        return
    end

    if GameFlags.GetEngineRepairStatus() then
        local engineMesh = MeshToggleSystem.GetByName("wheel")
        ApplyRepairedVisuals(engineMesh)
    end
end

function OnDestroy()
    InteractableSystem.UnregisterInteractable(self)
end

function OnTrigger(dt, node)
    local player = node:GetPlayerComponent()

    if player == nil then
        return
    end

    if GameFlags.GetEngineRepairStatus() then
        PlayFailedSound()
        return
    end

    local pb = player:GetPlayerBehaviour()

    if pb == nil then
        return
    end

    local registry = pb:GetItemRegistry()

    if registry == nil then
        print("Item registry is unavailable!")
        return
    end

    local repairedPartId = registry:Find("upgrade:repaired_engine_part")

    if pb:CountItem(InventoryType.Player, repairedPartId) < 1 then
        PlayFailedSound()
        return
    end

    local engineMesh = MeshToggleSystem.GetByName("wheel")

    if engineMesh == nil then
        print("BoatEngine: Engine meshes has not been registered!")
    end

    pb:RemoveItem(InventoryType.Player, repairedPartId, 1)
    GameFlags.RepairEngine()

    ApplyRepairedVisuals(engineMesh)

    if engineRepairSound ~= nil then
        engineRepairSound:Play()
    end
    -- local pb = player:GetPlayerBehaviour()

    -- if pb == nil then
    --     return
    -- end

    -- local registry = pb:GetItemRegistry()

    -- if registry == nil then
    --     print("Item registry is unavailable!")
    --     return
    -- end

    -- local repairedPartId = registry:Find("upgrade:repaired_engine_part")

    -- if repairedEngine == nil then
    --     repairedEngine = MeshToggleSystem.GetByName("wheel")
    -- end

    -- if repairedEngine == nil then
    --     print("BoatEngine: Engine meshes have not been registered!")
    --     return
    -- end
    -- if (pb:CountItem(InventoryType.Player, repairedPartId) >= 1) or (partReplaced) then

    --     if (partReplaced == false) then
    --         MeshToggleSystem.SetActive(repairedEngine, true)
    --         pb:RemoveItem(InventoryType.Player, repairedPartId, 1)
    --         engineRepairSound:Play()
    --         partReplaced = true
    --     end

    --     if (GameFlags.GetEngineRepairStatus() == false) then
    --         engineRepairSound:Play()

    --         local Children = self:GetChildren()
    --         for index, value in ipairs(Children) do
    --             print(value:GetName())
    --             if(value:GetName() == "BlackParticleSystem") then
    --                 value:SetActiveSelf(false)
    --             end
    --             if(value:GetName() == "WhiteParticleSystem") then
    --                 value:SetActiveSelf(true)
    --             end
    --         end
    --         GameFlags.RepairEngine()
    --     else
    --         print("Can't do anything with the engine")
    --         engineRepairFailedSound:Play()
    --     end
    -- else
    --     print("Can't do anything with the engine")
    --     engineRepairFailedSound:Play()
    -- end
end

-- function OnUpdate(dt)
--     if (GameFlags.GetEngineRepairStatus() == false and updates[1] == false) then
--         local Children = self:GetChildren()
--         for index, value in ipairs(Children) do
--             print(value:GetName())
--             if(value:GetName() == "BlackParticleSystem") then
--                 value:SetActiveSelf(false)
--             end
--             if(value:GetName() == "WhiteParticleSystem") then
--                 value:SetActiveSelf(true)
--             end
--         end
--         updates[1] = true
--     end
-- end

function RenderUI()
end