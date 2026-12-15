local maxHeight = 1.0
local floatingSpeed = 1.0
local elapsedTime = 0.0
local trans = nil
local startPos = Vec3.new(0.0, 0.0, 0.0)

function OnStart()
	trans = self:GetTransform()
	startPos = trans:GetPosition()
end

function OnUpdate(dt)
	elapsedTime = elapsedTime + dt
	local newPos = startPos
	newPos.y = math.sin(floatingSpeed * elapsedTime) * maxHeight
	trans:SetPosition(newPos)
end

function RenderUI()end