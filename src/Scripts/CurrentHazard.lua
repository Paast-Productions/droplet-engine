local hazardComp = nil
local direction = nil
local currentStrength = nil
local velocity = Vec3.new(0.0, 0.0, 0.0)
local newStrength = nil
local newDirection = Vec3.new(0.0, 0.0, 0.0)

function OnStart()
    hazardComp = self:GetHazardComponent()
    if hazardComp ~= nil then
		direction = hazardComp:GetDirection()
		newDirection = direction
		currentStrength = hazardComp:GetDamage()
		newStrength = currentStrength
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
        velocity = GLM.V3MulF(direction, currentStrength)
        physicsComponent:SetVelocity(velocity)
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
	end
end

function RenderUI()
    if hazardComp ~= nil then
		local hasChanged = false
		hasChanged, newStrength = ImGui.DragFloat("Strength", newStrength, 0.1, 0.0)
		hazardComp:SetDamage(newStrength)
		if hasChanged then
			currentStrength = newStrength
		end
		
        hasChanged, newDirection = ImGui.DragFloat3("Direction", newDirection, 0.1)
        hazardComp:SetDirection(newDirection)
		if hasChanged then
			direction = newDirection
		end
    end
end