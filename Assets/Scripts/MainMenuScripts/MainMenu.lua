local buttonComp = nil
local keyScene = "Keybinds"
local menuScene = "MainMenu"

function OnStart()
	buttonComp = self:GetUIButtonComponent();
	if buttonComp == nil then
		print("Could not find UIButtonComponent in Keybinds.lua")
	end
end

function OnUpdate(dt)
	if buttonComp == nil then
		print("Could not find UIButtonComponent in Keybinds.lua")
		return
	end

	if buttonComp:UpdateInteraction() == true then
		print("Changed to Keybinds")
		SceneManagerInstance:LoadFromFile(menuScene)
		SceneManagerInstance:ActivateScene(menuScene)
		SceneManagerInstance:DeactivateScene(keyScene)
	end
end

function RenderUI()
end