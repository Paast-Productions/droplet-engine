function OnUpdate(dt)
	if Input:KeyPressed(Key.Backspace) then
		local UIQuitComponent = self:GetUIQuitComponent()
		UIQuitComponent:Quit()
	end
end

function RenderUI()end