local selfName = nil
local uiNode = nil -- Node named "UI"
local buttonComp = nil

local trans = nil
local timeElapsed = 0.0

function OnStart()
	selfName = self:GetName()
	uiNode = self:GetParent()
	trans = self:GetTransform()
	
	if selfName == "UI Button" then
		buttonComp = self:GetUIButtonComponent();
		uiNode = uiNode:GetParent()
		if buttonComp == nil then
			print("Could not find UIButtonComponent in Credits.lua")
		end
	end
end

function UIButton()
	if buttonComp == nil then
		print("Could not find UIButtonComponent in Credits.lua")
		return
	end

	if buttonComp:UpdateInteraction() == true then
		local playNode = uiNode:GetChildByName("Play")
		local keybindsNode = uiNode:GetChildByName("Keybinds")
		local creditsNode = uiNode:GetChildByName("Credits")
		local quitNode = uiNode:GetChildByName("Quit")
		local droneNode = uiNode:GetChildByName("D.R.O.N.E.")
		local logoNode = uiNode:GetChildByName("Logo")
		playNode:SetActiveSelf(false)
		keybindsNode:SetActiveSelf(false)
		creditsNode:SetActiveSelf(false)
		quitNode:SetActiveSelf(false)
		droneNode:SetActiveSelf(false)
		logoNode:SetActiveSelf(false)
		
		local creditsList = uiNode:GetChildByName("CreditsList")
		creditsList:SetActiveSelf(true)
	end
end

function RollCredits(dt)
	timeElapsed = timeElapsed + dt
	if Input:KeyPressed(Key.Any) or timeElapsed >= 30.0 then
		Reset()
	end

	trans:Move(Vec3.new(0.0, dt, 0.0))
end

function Reset()
	timeElapsed = 0.0
	trans:SetPosition(Vec3.new(0.0, -7.0, -11.0))
	self:SetActiveSelf(false)
	
	local playNode = uiNode:GetChildByName("Play")
	local keybindsNode = uiNode:GetChildByName("Keybinds")
	local creditsNode = uiNode:GetChildByName("Credits")
	local quitNode = uiNode:GetChildByName("Quit")
	local droneNode = uiNode:GetChildByName("D.R.O.N.E.")
	local logoNode = uiNode:GetChildByName("Logo")
	playNode:SetActiveSelf(true)
	keybindsNode:SetActiveSelf(true)
	creditsNode:SetActiveSelf(true)
	quitNode:SetActiveSelf(true)
	droneNode:SetActiveSelf(true)
	logoNode:SetActiveSelf(true)
end

function OnUpdate(dt)
	if selfName == "CreditsList" then
		RollCredits(dt)
	end

	if selfName == "UI Button" then
		UIButton()
	end
end

function RenderUI()
end