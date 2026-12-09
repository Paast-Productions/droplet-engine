local buttonComp = nil
local menuScene = "MainMenu"
local boatScene = "IntroBoatScene" -- intro copy of BoatScene

function OnStart()
	Input:HideCursor(false)
	Input:SetCursorLocked(false)
	
	buttonComp = self:GetUIButtonComponent();
	if buttonComp == nil then
		print("Could not find UIButtonComponent in Play.lua")
	end
end

function OnUpdate(dt)
	if buttonComp == nil then
		print("Could not find UIButtonComponent in Play.lua")
		return
	end

	if buttonComp:UpdateInteraction() == true then
		print("Play")
		Input:HideCursor(true)
		Input:SetCursorLocked(true)
		SceneManagerInstance:LoadFromFile(boatScene)
		SceneManagerInstance:ActivateScene(boatScene)
		SceneManagerInstance:DeactivateScene(menuScene)
	end
end

function RenderUI()
end