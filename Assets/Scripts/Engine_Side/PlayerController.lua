local VMath = require("Include/VecMath")

local trans = nil
local phys = nil

local mouseSensitivity = 0.0025   -- radians per pixel
local moveSpeed = 5.0

function OnStart()
	trans = self:GetTransform()
end

function OnUpdate(dt)
    if trans == nil then
	    trans = self:GetTransform()
        if trans == nil then
            print("PlayerController: No transform found")
            return
        end
    end
    
    if phys == nil then
        phys = self:GetPhysicsComponent()
        if phys == nil then
            print("PlayerController: No physics component found")
            return
        end
    end
    
    -- HACK: This rotation code should've been in CameraController.lua but doesn't work there
    local dx = Input:GetDeltaMouseX()
    local yawDelta = -dx * mouseSensitivity
    trans:RotateAxis(yawDelta, Vec3.new(0.0, 1.0, 0.0), TransformSpace.World)

    local walkDir = VMath.vec(0.0, 0.0, 0.0)
	if Input:KeyHeld(Key.W) then
        local forward = trans:GetForward()
        walkDir = VMath.vAdd(walkDir, forward)
    end

    if Input:KeyHeld(Key.A) then
        local right = trans:GetRight()
        walkDir = VMath.vAdd(walkDir, right)
    end

    if Input:KeyHeld(Key.S) then
        local forward = trans:GetForward()
        walkDir = VMath.vSub(walkDir, forward)
    end

    if Input:KeyHeld(Key.D) then
        local right = trans:GetRight()
        walkDir = VMath.vSub(walkDir, right)
    end

    if walkDir.x ~= 0.0 or walkDir.y ~= 0.0 or walkDir.z ~= 0.0 then
        walkDir = VMath.vMul(VMath.vNorm(walkDir), moveSpeed)
    end

    walkDir.y = phys:GetVelocity().y
    phys:SetVelocity(Vec3.new(walkDir.x, walkDir.y, walkDir.z))
end

function RenderUI()
    ImGui.Text("WARNING: This script rotates the node around the world y-axis using the mouse.")
end