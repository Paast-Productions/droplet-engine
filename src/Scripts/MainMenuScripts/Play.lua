
-- function OnPressedUI()
-- 			SceneManagerInstance:LoadFromFile(boatScene)
--     		SceneManagerInstance:ActivateScene(boatScene)
--     		SceneManagerInstance:DeactivateScene(menuScene)
-- end

local menuScene = "MainMenu"
local boatScene = "BoatScene"

function OnUpdate(dt)
	if Input:KeyPressed(Key.Space) then
		SceneManagerInstance:LoadFromFile(boatScene)
		SceneManagerInstance:ActivateScene(boatScene)
		SceneManagerInstance:DeactivateScene(menuScene)
	end
end

function RenderUI()
end