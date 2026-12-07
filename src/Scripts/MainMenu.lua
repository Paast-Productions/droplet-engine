function OnUpdate(dt)
	if Input:KeyPressed(Key.Any) or Input:MousePressed(Key.Any) then
		local trans = self:GetTransform()
			trans:Move(Vec3.new(dt*10.0, 0.0, 0.0))
	end
end

function RenderUI()
	
end