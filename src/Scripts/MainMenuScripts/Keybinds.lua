local buttonComp = nil

local uiNode = nil -- Node named "UI"

function OnStart()
	buttonComp = self:GetUIButtonComponent();
	if buttonComp == nil then
		print("Could not find UIButtonComponent in Keybinds.lua")
	end

	uiNode = self:GetParent():GetParent()
end

function OnUpdate(dt)
	if buttonComp == nil then
		print("Could not find UIButtonComponent in Keybinds.lua")
		return
	end

	if buttonComp:UpdateInteraction() == true then
		local keybindListNode = uiNode:GetChildByName("KeybindsList")
		local backNode = uiNode:GetChildByName("Back")
		keybindListNode:SetActiveSelf(true)
		backNode:SetActiveSelf(true)
		
		local playNode = uiNode:GetChildByName("Play")
		local keybindsNode = uiNode:GetChildByName("Keybinds")
		local creditsNode = uiNode:GetChildByName("Credits")
		local quitNode = uiNode:GetChildByName("Quit")
		playNode:SetActiveSelf(false)
		keybindsNode:SetActiveSelf(false)
		creditsNode:SetActiveSelf(false)
		quitNode:SetActiveSelf(false)
	end
end

function RenderUI()
end