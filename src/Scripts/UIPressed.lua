
-- Called when script starts
function OnStart()
	print("ui pressed")
end

local wasPressed = false
local cooldown = 0.0
local interval = 0.5 

function OnUpdate(dt)

	local buttonComp = self:GetUIButtonComponent()
	if buttonComp == nil then
		print("nil buttonComp")
		return
	end

	
	if buttonComp:UpdateInteraction(Mouse.LMB) then
		print("Button pressed!")
	end
	
end

-- Called to render variables in the script
function RenderUI()

end
