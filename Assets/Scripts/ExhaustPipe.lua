local GameFlags = require("GameFlags")

local engineFixed = false
 
-- Called when script starts
function OnStart()
end

-- Called every frame --> 
function OnUpdate(dt)
	if not engineFixed then
		if GameFlags.GetEngineRepairStatus() then
			local Children = self:GetChildren()
		    for index, value in ipairs(Children) do
		        if(value:GetName() == "BlackParticleSystem") then
		            value:SetActiveSelf(false)
		        end
		        if(value:GetName() == "WhiteParticleSystem") then
		            value:SetActiveSelf(true)
		        end
		    end
		    engineFixed = true
	        return
	    else
	    	local Children = self:GetChildren()
		    for index, value in ipairs(Children) do
		        if(value:GetName() == "BlackParticleSystem") then
		            value:SetActiveSelf(true)
		        end
		        if(value:GetName() == "WhiteParticleSystem") then
		            value:SetActiveSelf(false)
		        end
		    end
	        return
	    end
	end
end

-- Called to render variables in the script
function RenderUI()

end
