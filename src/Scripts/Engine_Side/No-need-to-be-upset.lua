jit.off()

local audioEmitter = nil
local transform = nil
local playing = false

local turnSpeed = 1.0

local timer = 0.0

local childNode = nil

local function GetChildNodes()
    if childNode ~= nil then
        return
    end

    local children = self:GetChildren()
    if children ~= nil then
        for _, child in ipairs(children) do
            if child ~= nil then
                local name = child:GetName()
                if name == "Child" and childNode == nil then
                    childNode = child
                end
            end
        end
    end
end

-- Called when script starts
function OnStart()
    print("Script Start")
    audioEmitter = self:GetAudioEmitter("No need to be upset")
    if audioEmitter == nil then  
        print("Unable to find emitter (No-need-to-be-upset.lua)")
        return
    end

    transform = self:GetTransform()
    if transform == nil then  
        print("Unable to find transform")
        return
    end

    playing = false;
end

-- Called every frame
function OnUpdate(dt)
    tracy.ZoneBeginN("No need to be upset OnUpdate")
    if playing == false then
        audioEmitter:Play()
        playing = true;
    end

	local toRotate = GLM.AngleAxis(Vec3.new(0.0, 1.0, 0.0), turnSpeed * dt)
	transform:Rotate(toRotate, TransformSpace.World)

    timer = timer + dt
    if timer >= 1.0 then

        GetChildNodes()
        --print("Pre-Nuke")
        if childNode ~= nil then
            print("Nuke Child")
            self:RemoveChild(childNode, true, true)
            self:Destroy()

            
        end
    end
    tracy.ZoneEnd()
end

function RenderUI()

end     