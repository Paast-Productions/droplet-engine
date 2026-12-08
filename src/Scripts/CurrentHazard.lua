local hazardComp = nil
local direction = nil
local currentStrength = nil
local velocity = Vec3.new(0.0, 0.0, 0.0)

local audio = nil

function OnStart()
    hazardComp = self:GetHazardComponent()
    audio = self:GetAudioPlayer("CurrentHazard")
    if hazardComp ~= nil then
		direction = hazardComp:GetDirection()
		currentStrength = hazardComp:GetDamage()
	else
		print(self:GetName() .. " has no HazardComponent")
	end
end

function OnTrigger(dt, node)
    tracy.ZoneBeginN("CurrentHazard OnTrigger")

    local player = node:GetPlayerComponent()
    local physicsComponent = nil
    
    if player ~= nil then
		physicsComponent = node:GetPhysicsComponent()
    end

    if hazardComp ~= nil and physicsComponent ~= nil then
		direction = hazardComp:GetDirection()
        velocity = GLM.V3MulF(direction, currentStrength)
        physicsComponent:SetVelocity(velocity)
        
		if audio ~= nil then
			if not audio:IsPlaying() then
				audio:Play()
			end
		end
    end

    tracy.ZoneEnd()
end

function OnTriggerExit(dt, node)
	local player = node:GetPlayerComponent()
	local physicsComponent = nil
	
	if player ~= nil then
		physicsComponent = node:GetPhysicsComponent()
	end

	if hazardComp ~= nil and physicsComponent ~= nil then
		physicsComponent:SetVelocity(Vec3.new(0.0, 0.0, 0.0))
		if audio ~= nil then
			if audio:IsPlaying() then
				audio:Stop()
			end
		end
	end
end