local trans = nil
local timeElapsed = 0.0
local creditLength = 45.0

function OnStart()
	trans = self:GetTransform()
end

function RollCredits(dt)
	timeElapsed = timeElapsed + dt
	if Input:KeyPressed(Key.Any) or timeElapsed >= creditLength then
		Reset()
	end

	trans:Move(Vec3.new(0.0, dt, 0.0))
end

function Reset()
	timeElapsed = 0.0
	trans:SetPosition(Vec3.new(0.0, -7.0, -11.0))
	
	SceneManagerInstance:LoadFromFile("MainMenu")
	SceneManagerInstance:ActivateScene("MainMenu")
	SceneManagerInstance:DeactivateScene("EndCredits")
end

function OnUpdate(dt)
	RollCredits(dt)
end

function RenderUI()
end