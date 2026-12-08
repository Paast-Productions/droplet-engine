local buttonComp = nil

function OnStart()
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
		local UIQuitComponent = self:GetUIQuitComponent()
		UIQuitComponent:Quit()
	end
end

function RenderUI()
end