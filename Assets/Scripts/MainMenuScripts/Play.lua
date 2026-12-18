local buttonComp = nil
local menuScene = "MainMenu"
local boatScene = "BoatScene"

local mainThemePlaying = false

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

	-- Music
	if mainThemePlaying == false then
		self:GetAudioBehaviour("Music"):PlayTrack("Main Theme", 0.0)
		mainThemePlaying = true
	end

	if buttonComp:UpdateInteraction() == true then
		print("Play")
		Input:HideCursor(true)
		Input:SetCursorLocked(true)
		SceneManagerInstance:LoadFromFile(boatScene)
		SceneManagerInstance:ActivateScene(boatScene)
		SceneManagerInstance:DeactivateScene(menuScene)

		self:GetAudioBehaviour("Music"):StopTracks(1.0)
	end
end

function RenderUI()
end