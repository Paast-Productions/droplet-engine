local trans = nil

function OnStart()
	trans = self:GetTransform()
end

function OnUpdate(dt)
	trans:RotateAxis(1.0 * dt, Vec3.new(0.0, 1.0, 0.0))
end

function RenderUI()
end