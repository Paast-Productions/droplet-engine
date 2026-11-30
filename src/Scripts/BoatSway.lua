
local transform = nil

function OnStart()
    transform = self:GetTransform()
end

function OnDestroy()
end

function OnUpdate(dt)

    transform:Rotate(GLM.AngleAxis(Vec3.new(0.0, 0.0, 1.0), math.sin(dt)), TransformSpace.World)
end

function RenderUI()
end
