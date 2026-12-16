local GameFlags = require("GameFlags")
local gameEnded = nil
local timer = 0.0
local duration = 5.0

local fogNode = nil
local fogTransform = nil
local startScale = nil
local endScale = nil
local scaleMultiplier = 3.0
-- Called when script starts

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

local function SmoothStep(t)
    t = math.max(0.0, math.min(t, 1.0))
    return t * t * (3.0 - 2.0 * t)
end

function OnStart()
    gameEnded = GameFlags.GetGameEnd()
    
    endingRoot = self:GetParent()
    fogNode = FindNodeByName(endingRoot, "Fog above")

    if fogNode == nil then
        print("Did not find fognode")
        return
    end

    fogTransform = fogNode:GetTransform()
    --fogTransform = self:GetTransform()
    startScale = fogTransform:GetScale()
    endScale = GLM.V3MulF(startScale, scaleMultiplier)
    -- for _, child in ipairs(self:GetChildren()) do
    --     if (child:GetName() == "fog") then
    --         child:SetActiveSelf(not gameEnded)
    --     else
    --         child:SetActiveSelf(gameEnded)
    --     end
    -- end
end

-- Called every frame
function OnUpdate(dt)
    if not gameEnded then
        return
    end
    for _, child in ipairs(endingRoot:GetChildren()) do
        if (child:GetName() == "Moon" or child:GetName() == "Light") then
            child:SetActiveSelf(true)
        end
    end

    timer = timer + dt
    local t = SmoothStep(timer / duration)
    local scale = GLM.V3Lerp(startScale, endScale, t)

    fogTransform:SetScale(scale)

    if timer >= duration then
        for _, child in ipairs(self:GetChildren()) do
            if (child:GetName() == "fog") then
                child:SetActiveSelf(not gameEnded)
            end
        end
        gameEnded = false
    end
end

-- Called to render variables in the script
function RenderUI()

end
