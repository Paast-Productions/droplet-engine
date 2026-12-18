
-- Called when script starts
function OnStart()
	print("ui pressed")
end

-- Called every frame
function OnUpdate(dt)
	local buttonComp = self:GetUIButtonComponent();

	if buttonComp == nil then
		print("nil buttonComp")
		return
	end
	local isPressed = buttonComp:UpdateInteraction()
	if isPressed == nil then
		print("nil UpdateInteraction")
		return
	end

	if(isPressed) then
		print("Button pressed!")
	end
end

-- Called to render variables in the script
function RenderUI()

end
